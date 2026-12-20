// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2019 Intel Corporation. All Rights Reserved.

#pragma once

#include "fw-update/fw-update-device.h"

namespace librealsense
{
    class sr300_update_device : public update_device
    {
    public:
        sr300_update_device(std::shared_ptr<const device_info> const & dev_info, std::shared_ptr<platform::usb_device> usb_device);
        virtual ~sr300_update_device() = default;
        virtual void update(const void* fw_image, int fw_image_size, rs2_update_progress_callback_sptr = nullptr) const override;
        virtual bool check_fw_compatibility(const std::vector<uint8_t>& image) const override;

    protected:
        std::string parse_serial_number(const std::vector<uint8_t>& buffer) const;

    };
}
