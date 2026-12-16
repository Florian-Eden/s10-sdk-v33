#pragma once
#include "common_types.h"
#include "publisher.hpp"

struct JointConfig {
    float dir;
    float offset;
};

namespace s10 {
void reset_joints(const CommandPublisher&, int count, const uint16_t* words);
void publish_joints(const CommandPublisher&, int count, const JointConfig* config,
                    const float* direction, const types::JointMatrix& input, bool wheels);
}  // namespace s10
