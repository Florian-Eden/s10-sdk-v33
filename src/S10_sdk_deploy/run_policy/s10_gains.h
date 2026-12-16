#pragma once
#if defined(S10_RCL) && !defined(S10_EMBED_GAINS)
#include <stddef.h>
#include <stdint.h>

namespace s10 {
// Native little-endian IEEE binary32. The standalone driver and the SDK
// are built on the same host. Slot order is hip x, hip y, knee, wheel.
struct Gains {
    uint32_t magic;
    uint32_t version;
    float kp[4];
    float kd[4];
    uint32_t checksum;
};
static_assert(sizeof(float) == 4 && sizeof(Gains) == 44);
inline constexpr uint32_t gain_magic = 0x47303153;  // S10G
inline constexpr uint32_t gain_version = 1;

inline uint32_t checksum(const Gains& gains) {
    const auto* bytes = reinterpret_cast<const unsigned char*>(&gains);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(Gains, checksum); ++i) {
        h = (h ^ bytes[i]) * 16777619u;
    }
    return h;
}

inline bool valid_gains(const Gains& gains) {
    if (gains.magic != gain_magic || gains.version != gain_version ||
        gains.checksum != checksum(gains)) return false;
    for (int i = 0; i < 4; ++i) {
        if (!__builtin_isfinite(gains.kp[i]) || !__builtin_isfinite(gains.kd[i])) return false;
    }
    return true;
}

Gains load_gains();
}  // namespace s10
#else
namespace s10 {
extern const float kp[4];
extern const float kd[4];
}  // namespace s10
#endif
