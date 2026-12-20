// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <src/proc/rotation-transform.h>
#include <src/stream.h>
#include "l500-confidence.h"

namespace librealsense {

// Modern UVC frames retain raw dimensions. Allocate rotated output here rather
// than relying on the removed L500 special cases in the generic image helpers.
// Confidence expands two packed nibbles per byte into two output pixels.
template<class Base, bool Confidence>
class l500_frame_rotation : public Base
{
public:
    using Base::Base;

protected:
    rs2::frame process_frame(rs2::frame_source const & source, rs2::frame const & input) override
    {
        if(!Confidence) return Base::process_frame(source, input);
        auto result = prepare_frame(source, input);
        auto video = input.as<rs2::video_frame>();
        l500_rotate_confidence(static_cast<uint8_t const *>(video.get_data()), video.get_data_size(),
                               video.get_width(), video.get_height(), video.get_stride_in_bytes(),
                               const_cast<uint8_t *>(static_cast<uint8_t const *>(result.get_data())),
                               result.get_data_size());
        return result;
    }

    rs2::frame prepare_frame(rs2::frame_source const & source, rs2::frame const & input) override
    {
        this->init_profiles_info(&input);
        auto video = input.as<rs2::video_frame>();
        if (!video) throw invalid_value_exception("L500 rotation requires a video frame");
        uint32_t width = video.get_height();
        uint32_t height = video.get_width() * (Confidence ? 2 : 1);
        auto profile = dynamic_cast<video_stream_profile_interface *>(this->_target_stream_profile.get()->profile);
        profile->set_dims(width, height);
        return source.allocate_video_frame(this->_target_stream_profile, input, this->_target_bpp,
                                           width, height, width * this->_target_bpp, this->_extension_type);
    }
};

using l500_rotation_transform = l500_frame_rotation<rotation_transform, false>;
using l500_confidence_rotation_transform = l500_frame_rotation<confidence_rotation_transform, true>;
}
