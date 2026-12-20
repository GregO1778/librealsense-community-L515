// License: Apache 2.0. See LICENSE file in root directory.
#pragma once
#include <src/proc/synthetic-stream.h>
#include <src/core/frame-callback.h>
namespace librealsense {
// L500 rotations must pass through the internal syncer before exposing depth/confidence.
class l500_processing_chain : public processing_block {
    std::vector<std::shared_ptr<processing_block>> _blocks;
public:
    l500_processing_chain() : processing_block("L500 Processing Chain") {}
    void add(std::shared_ptr<processing_block> block) { _blocks.push_back(std::move(block)); }
    void set_output_callback(rs2_frame_callback_sptr cb) override {
        for (size_t i = 1; i < _blocks.size(); ++i) {
            auto next = _blocks[i];
            _blocks[i-1]->set_output_callback(make_frame_callback([next](frame_interface * f) {
                next->invoke(frame_holder(f));
            }));
        }
        _blocks.back()->set_output_callback(std::move(cb));
    }
    void invoke(frame_holder frames) override { _blocks.front()->invoke(std::move(frames)); }
};
}
