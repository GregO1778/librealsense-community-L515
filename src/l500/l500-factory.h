// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <src/platform/platform-device-info.h>
namespace librealsense {
class l500_info : public platform::platform_device_info {
public:
    l500_info(std::shared_ptr<context> const & ctx,
              std::vector<platform::uvc_device_info> depth,
              platform::usb_device_info hwm,
              std::vector<platform::hid_device_info> hid)
        : platform_device_info(ctx, {std::move(depth), hwm.id.empty() ? std::vector<platform::usb_device_info>{} : std::vector<platform::usb_device_info>{hwm}, std::move(hid)}) {}
    std::shared_ptr<device_interface> create_device() override;
    static std::vector<std::shared_ptr<l500_info>> pick_l500_devices(
        std::shared_ptr<context> ctx, platform::backend_device_group & group);
};
}
