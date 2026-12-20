// License: Apache 2.0. See LICENSE file in root directory.
#include <librealsense2/rs.hpp>
#include <src/l500/l500-profile.h>
#include <src/l500/l500-confidence.h>
#include <vector>
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <cstddef>
#include <string>

static void require(bool condition, char const * message)
{
    if (!condition) throw std::runtime_error(message);
}

int main()
{
    try
    {
        // Exact nibble order/orientation with padded wire stride and guard bytes.
        uint8_t packed[] = {0x12,0x34,0xee,0xee,0x56,0x78,0xee,0xee};
        uint8_t expected[] = {0x80,0x40,0x70,0x30,0x60,0x20,0x50,0x10};
        std::vector<uint8_t> guarded(10,0xab);
        librealsense::l500_rotate_confidence(packed,8,2,2,4,guarded.data()+1,8);
        require(std::equal(expected,expected+8,guarded.begin()+1), "Confidence nibble order/rotation");
        require(guarded.front()==0xab && guarded.back()==0xab, "Confidence output overflow");
        bool rejected=false;
        try { librealsense::l500_rotate_confidence(packed,3,2,2,4,guarded.data()+1,8); }
        catch(std::invalid_argument const &) { rejected=true; }
        require(rejected,"Truncated confidence input accepted");
        rejected=false;
        try { librealsense::l500_rotate_confidence(packed,8,2,2,4,guarded.data()+1,7); }
        catch(std::invalid_argument const &) { rejected=true; }
        require(rejected,"Truncated confidence output accepted");
        for(auto dims : {std::pair<size_t,size_t>{240,640}, {384,1024}}) {
            std::vector<uint8_t> raw(dims.first*dims.second,0xa5);
            std::vector<uint8_t> output(raw.size()*2+2,0xab);
            librealsense::l500_rotate_confidence(raw.data(),raw.size(),dims.first,dims.second,dims.first,output.data()+1,output.size()-2);
            require(output.front()==0xab && output.back()==0xab,"Full-resolution confidence overflow");
            rejected=false;
            try { librealsense::l500_rotate_confidence(raw.data(),raw.size()/2,dims.first,dims.second,dims.first,output.data()+1,output.size()-2); }
            catch(std::invalid_argument const &) { rejected=true; }
            require(rejected,"Half-sized wire confidence buffer accepted");
            require(std::count(output.begin()+1,output.end()-1,uint8_t(0x50))==raw.size(),"Confidence low nibble count");
            require(std::count(output.begin()+1,output.end()-1,uint8_t(0xa0))==raw.size(),"Confidence high nibble count");
        }
        // Existing extension IDs remain unchanged; DSM firmware layout is packed.
        static_assert(sizeof(rs2_dsm_params) == 48, "DSM firmware layout changed");
        static_assert(offsetof(rs2_dsm_params, mc_h_scale) == 37, "DSM packing changed");
        for (auto dims : {std::pair<uint32_t,uint32_t>{480,640}, {768,1024}})
        {
            auto w=dims.first, h=dims.second;
            librealsense::stream_profile::rotate_resolution(w,h);
            require(w==dims.second && h==dims.first, "Depth/IR rotation dimensions");
        }
        for (auto dims : {std::pair<uint32_t,uint32_t>{240,640}, {384,1024}})
        {
            auto w=dims.first, h=dims.second;
            librealsense::l500_confidence_resolution(w,h);
            require(w==dims.second && h==dims.first*2, "Confidence unpack dimensions");
        }
        rs2::zero_order_invalidation zero_order;
        require(zero_order.is<rs2::zero_order_invalidation>(), "Zero-order extension unavailable");
        auto options=zero_order.get_supported_options();
        require(options.size()>=9, "Zero-order options missing");
        for (auto option : options)
        {
            require(zero_order.get_option_name(option) != nullptr, "Option name unavailable");
            zero_order.get_option_range(option);
        }
        // Existing filters and the current API version remain usable.
        rs2::decimation_filter decimation;
        rs2::spatial_filter spatial;
        require(decimation && spatial, "Existing filters regressed");
        rs2_error * error=nullptr;
        require(rs2_get_api_version(&error)==RS2_API_VERSION && !error, "SDK version changed");
        rs2_dsm_params params{};
        rs2_get_dsm_params(nullptr,&params,&error);
        require(error!=nullptr, "DSM null-sensor validation missing");
        rs2_free_error(error); error=nullptr;
        rs2_override_dsm_params(nullptr,&params,&error);
        require(error!=nullptr, "DSM override null-sensor validation missing");
        rs2_free_error(error);
        rs2::context context("{\"inherit\":false,\"device-mask\":"+std::to_string(RS2_PRODUCT_LINE_SW_ONLY)+"}");
        require(context.query_devices().size()==0, "Software-only context exposed hardware");
        std::cout << "L515 restoration checks passed (no camera required)\n";
        return 0;
    }
    catch (std::exception const & e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
