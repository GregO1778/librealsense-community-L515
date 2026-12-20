// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2017 Intel Corporation. All Rights Reserved.

#include <mutex>
#include <chrono>
#include <vector>
#include <iterator>
#include <cstddef>
#include <thread>

#include "tm-info.h"
#include "tm-device.h"
#include <src/platform/platform-utils.h>

namespace librealsense
{
    tm2_info::tm2_info(std::shared_ptr<context> ctx, platform::usb_device_info hwm)
        : platform_device_info(ctx, platform::backend_device_group({}, {hwm})), _hwm(std::move(hwm))
    {
        LOG_DEBUG("tm2_info created for " << this);
    }

    tm2_info::~tm2_info()
    {
        LOG_DEBUG("tm2_info destroyed for " << this);
    }

    std::shared_ptr<device_interface> tm2_info::create_device()
    {
        LOG_DEBUG("tm2_info::create " << this);
        return std::make_shared<tm2_device>(shared_from_this());
    }


    std::vector<std::shared_ptr<tm2_info>> tm2_info::pick_tm2_devices(
        std::shared_ptr<context> ctx,
        std::vector<platform::usb_device_info>& usb)
    {
        std::vector<std::shared_ptr<tm2_info>> results;
        // We shouldn't talk to the device here, it might not
        // even be around anymore (this gets called with an out of
        // date list on disconnect).
        auto correct_pid = filter_by_product(usb, { 0x0B37 });
        if (correct_pid.size())
        {
            LOG_INFO("Picked " << correct_pid.size() << "/" << usb.size() << " devices");

            for(auto & dev : correct_pid)
                results.push_back(std::make_shared<tm2_info>(ctx, dev));
        }

        return results;
    }
}
