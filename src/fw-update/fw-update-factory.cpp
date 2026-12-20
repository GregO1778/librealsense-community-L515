// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2019-2024 RealSense, Inc. All Rights Reserved.

#include "fw-update-factory.h"
#include <src/ivcam/sr300.h>
#include <src/ivcam/sr300-fw-update-device.h>
#include "fw-update-device.h"
#include "usb/usb-enumerator.h"
#include "ds/d400/d400-private.h"
#include "ds/d500/d500-private.h"
#include "ds/d400/d400-fw-update-device.h"
#include "ds/d500/d500-fw-update-device.h"
#include "l500/l500-private.h"
#include "l500/l500-fw-update-device.h"

#include <rsutils/string/from.h>


#define FW_UPDATE_INTERFACE_NUMBER 0
#define DEFAULT_TIMEOUT 100

namespace librealsense
{
    bool is_l500_recovery(platform::rs_usb_device usb, bool &is_l500_device)
    {
        dfu_fw_status_payload payload{};

        auto messenger = usb->open(FW_UPDATE_INTERFACE_NUMBER);
        if (!messenger)
        {
            LOG_ERROR("Unable to open USB device: " << usb->get_info().id);
            return false;
        }

        // Step 1 - Detach device - mandatory before communicating with the DFU
        {
            auto timeout = 1000;
            uint32_t transferred = 0;
            auto res = messenger->control_transfer(0x21, RS2_DFU_DETACH, timeout, 0, NULL, 0, transferred, timeout);
            if (res != platform::RS2_USB_STATUS_SUCCESS)
                LOG_WARNING("DFU - failed to detach device: " << platform::usb_status_to_string.at(res));
        }

        // Step 2 - Verify device entered DFU idle state and ready to communicate with the host
        {
            uint8_t state = RS2_DFU_STATE_DFU_ERROR;
            uint32_t transferred = 0;
            auto res = messenger->control_transfer(0xa1, RS2_DFU_GET_STATE, 0, 0, &state, 1, transferred, DEFAULT_TIMEOUT);
            if (res != platform::RS2_USB_STATUS_SUCCESS)
            {
                LOG_ERROR("Failed to get DFU device state! status is : " << platform::usb_status_to_string.at(res) << ", device ID is : " << usb->get_info().id);
                return false;
            }

            if (state != RS2_DFU_STATE_DFU_IDLE)
            {
                LOG_ERROR("DFU is not on detach state! state is : " << state << ", device ID is : " << usb->get_info().id);
                return false;
            }
        }
        // Step 3 - Query DFU information
        {
            uint32_t transferred = 0;
            auto sts = messenger->control_transfer(0xa1, RS2_DFU_UPLOAD, 0, 0, reinterpret_cast<uint8_t*>(&payload), sizeof(payload), transferred, DEFAULT_TIMEOUT);
            if (sts != platform::RS2_USB_STATUS_SUCCESS || transferred != sizeof(payload))
            {
                LOG_ERROR("Failed to read info from DFU device! , status is :" << platform::usb_status_to_string.at(sts));
                return false;
            }
        }

        is_l500_device = ((payload.dfu_version & l500_update_device::DFU_VERSION_MASK) == l500_update_device::DFU_VERSION_VALUE);
        return true;
    }

    int get_product_line(const platform::usb_device_info &usb_info)
    {
        if( SR300_RECOVERY == usb_info.pid )
            return RS2_PRODUCT_LINE_SR300;
        if( ds::RS_D400_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_D400;
        if( ds::D555_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_D500;
        if( ds::D585S_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_D500;
        if( ds::D500_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_D500;
        if( ds::D500_USB2_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_D500;
        if( L500_RECOVERY_PID == usb_info.pid )
            return RS2_PRODUCT_LINE_L500;
        if( ds::RS_D400_USB2_RECOVERY_PID == usb_info.pid || L500_USB2_RECOVERY_PID_OLD == usb_info.pid )
        {
            bool is_l500 = false;
            {
                auto usb = platform::usb_enumerator::create_usb_device(usb_info);
                if (usb)
                {
                    // This function is a SW patch that overcome a problem found on FW of old L515 devices.
                    // The L515 units declare DS-5 PID while on DFU and connected as USB2
                    // Using the DFU version we identify L515 VS DS-5 devices.
                    // This issue is fixed on newer unit
                    if (!is_l500_recovery(usb, is_l500))
                        return 0;
                }
            }

            if (is_l500)
                return RS2_PRODUCT_LINE_L500;
            else
                return RS2_PRODUCT_LINE_D400;
        }
        return 0;
    }


    std::vector< std::shared_ptr< fw_update_info > > fw_update_info::pick_recovery_devices(
        std::shared_ptr< context > ctx, const std::vector< platform::usb_device_info > & usb_devices, int mask )
    {
        std::vector< std::shared_ptr< fw_update_info > > list;
        for (auto&& usb : usb_devices)
        {
            auto pl = get_product_line(usb);
            if(pl & mask)
                list.push_back(std::make_shared<fw_update_info>(ctx, usb));
        }
        return list;
    }

    std::vector< std::shared_ptr< fw_update_info > > fw_update_info::pick_recovery_devices(
        std::shared_ptr< context > ctx, const std::vector< platform::mipi_device_info > & mipi_devices, int mask )
    {
        std::vector< std::shared_ptr< fw_update_info > > list;
        for (auto&& mipi : mipi_devices)
        {
            list.push_back(std::make_shared<fw_update_info>(ctx, mipi));
        }
        return list;
    }


    std::shared_ptr<device_interface> fw_update_info::create_device()
    {
        auto usb_devices = get_group().usb_devices;
        if (!usb_devices.empty())
        {
            auto& dfu_id = usb_devices.front().id;

            if (&dfu_id != nullptr) {
                for (auto&& info : usb_devices)
                {
                    if (info.id == dfu_id)
                    {
                        auto usb = platform::usb_enumerator::create_usb_device(info);
                        if (!usb)
                            continue;
                        switch (info.pid)
                        {
                        case SR300_RECOVERY:
                            return std::make_shared< sr300_update_device >(shared_from_this(), usb);
                        case ds::RS_D400_RECOVERY_PID:
                            return std::make_shared< ds_d400_update_device >(shared_from_this(), usb);
                        case L500_RECOVERY_PID:
                            return std::make_shared< l500_update_device >(shared_from_this(), usb);
                        case ds::RS_D400_USB2_RECOVERY_PID:
                        {
                            bool is_l500 = false;
                            if (!is_l500_recovery(usb, is_l500))
                                throw std::runtime_error("Failed to identify USB2 recovery device");
                            if (is_l500)
                                return std::make_shared< l500_update_device >(shared_from_this(), usb);
                            return std::make_shared< ds_d400_update_device >(shared_from_this(), usb);
                        }
                        case ds::D555_RECOVERY_PID:
                        case ds::D585S_RECOVERY_PID:
                        case ds::D500_RECOVERY_PID:
                        case ds::D500_USB2_RECOVERY_PID:
                            return std::make_shared< ds_d500_update_device >(shared_from_this(), usb);
                        default:
                            // Do nothing
                            break;
                        }
                    }
                }
            }
            throw std::runtime_error(rsutils::string::from()
                << "Failed to create FW update device, device id: " << dfu_id);
        }

        auto mipi_devices = get_group().mipi_devices;
        if (!mipi_devices.empty())
        {
            auto const& mipi_id = mipi_devices.front().id;
            for (auto&& info : mipi_devices)
            {
                auto mipi = platform::mipi_device::create_mipi_device(info);
                if (!mipi)
                    continue;
                switch (info.pid)
                {
                case ds::RS400_MIPI_RECOVERY_PID:
                    return std::make_shared< ds_d400_update_device >(shared_from_this(), mipi);
                case ds::D500_MIPI_RECOVERY_PID:
                    return std::make_shared< ds_d500_update_device >(shared_from_this(), mipi);
                default:
                    // Do nothing
                    break;
                }
            }
            throw std::runtime_error(rsutils::string::from()
                << "Failed to create FW update device, device id: " << mipi_id);
        }
        throw std::runtime_error(rsutils::string::from()
            << "Failed to create FW update device - device not found");
    }

}
