// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
namespace librealsense {
// Rotate the portrait wire image and expand low/high nibbles to RAW8 pixels.
// Wire width and stride are byte counts; the result is height x (2 * width).
inline void l500_rotate_confidence(uint8_t const * input, size_t input_size,
                                  size_t width, size_t height, size_t stride,
                                  uint8_t * output, size_t output_size)
{
    auto maximum = std::numeric_limits<size_t>::max();
    if(!input || !output || !width || !height || stride < width
       || height > maximum / stride || width > maximum / height / 2)
        throw std::invalid_argument("Invalid L515 confidence layout");
    size_t required_input = (height - 1) * stride + width;
    size_t required_output = width * height * 2;
    if(input_size < required_input || output_size < required_output)
        throw std::invalid_argument("Truncated L515 confidence buffer");
    for(size_t y=0; y<height; ++y)
        for(size_t x=0; x<width; ++x)
        {
            uint8_t value = input[y*stride+x];
            size_t index = (2*(width-1-x))*height + (height-1-y);
            output[index] = (value & 0x0f) << 4;
            output[index+height] = value & 0xf0;
        }
}
}
