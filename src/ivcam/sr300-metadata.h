// License: Apache 2.0. See LICENSE file in root directory.
// Copyright(c) 2015 Intel Corporation. All Rights Reserved.
#pragma once
#include <src/metadata-parser.h>
namespace librealsense {
#pragma pack(push, 1)
    // SR300 Metadata definitions
    struct md_sr300_rgb
    {
        uint32_t        uvc_timestamp;      // Modify spec to align with UVC protocol
        //******* General *****************
        uint8_t         version;
        uint8_t         image_info_bits;
        uint32_t        frame_counter;
        uint8_t         reserved0[2];
        //******* Configuration ***********
        uint8_t         format;
        uint16_t        height;
        uint16_t        width;
        uint16_t        fps;
        uint8_t         reserved1[1];
        //******* Controls ****************
        int8_t          brightness;
        uint8_t         contrast;
        uint8_t         saturation;
        uint8_t         sharpness;
        uint8_t         auto_exp_mode;
        uint8_t         auto_wb_temp;
        uint8_t         gain;
        uint8_t         backlightComp;
        uint16_t        gamma;
        int16_t         hue;
        uint16_t        manual_exp;
        uint16_t        manual_wb;
        uint8_t         power_line_frequency;
        uint8_t         reserved2[7];
        //******* Capture Info ************
        uint16_t        actual_fps;
        uint16_t        actual_trigger_fps;
        uint16_t        actual_exposure;
        uint16_t        color_temperature;
        uint16_t        frame_latency;
        uint8_t         reserved3[78];
    };

    struct md_sr300_depth
    {
        uint32_t        uvc_timestamp;      // Modify spec to align with UVC protocol
        //******* General ***************** [0:7]
        uint8_t         version;
        uint8_t         image_info_bits;
        uint32_t        frame_counter;
        uint8_t         reserved0[2];
        //******* Configuration *********** [8:15]
        uint8_t         format;
        uint16_t        height;
        uint16_t        width;
        uint16_t        fps;
        uint8_t         reserved1[1];
        //******* External Trigger ******** [16:23]
        uint8_t         external_triggerenable;
        uint8_t         external_trigger_delay_ms;
        uint8_t         reserved2[6];
        //******* Controls **************** [24:31]
        uint8_t         laser_power;
        uint8_t         accuracy;
        uint8_t         motion_vs_range;
        uint8_t         filter;
        uint8_t         confidence;
        uint8_t         reserved3[3];
        //******* Capture Info ************ [32:47]
        uint16_t        actual_exposure;
        uint16_t        frame_latency;
        uint8_t         actual_laser_power;
        int16_t         sync_delta;
        uint16_t        actual_fps;
        uint8_t         reserved4[7];
        //******* Debug Info ************  [48:127]
        uint8_t         thermal_loop_enable;
        int32_t         oac_voltage;
        int8_t          oac_stability;
        int8_t          ir_temperature;
        uint8_t         reserved5[73];
    };

#pragma pack(pop)
template<class S, class Attribute>
class md_sr300_attribute_parser : public md_attribute_parser_base
{
    Attribute S::* _attribute;
    size_t _offset;
    attrib_modifyer _modify;
public:
    md_sr300_attribute_parser(Attribute S::* attribute, size_t offset, attrib_modifyer modify)
        : _attribute(attribute), _offset(offset), _modify(modify) {}
    bool find(const frame & frm, rs2_metadata_type * value) const override
    {
        size_t size = frm.additional_data.metadata_size;
        if (size > frm.additional_data.metadata_blob.size() || _offset > size || sizeof(S) > size - _offset)
            return false;
        if (value)
        {
            S metadata;
            std::memcpy(&metadata, frm.additional_data.metadata_blob.data() + _offset, sizeof(metadata));
            *value = static_cast<rs2_metadata_type>(metadata.*_attribute);
            if (_modify) *value = _modify(*value);
        }
        return true;
    }
};
template<class S, class Attribute>
std::shared_ptr<md_attribute_parser_base> make_sr300_attribute_parser(Attribute S::* attribute, size_t offset, attrib_modifyer modify = nullptr)
{
    return std::make_shared<md_sr300_attribute_parser<S, Attribute>>(attribute, offset, modify);
}
}
