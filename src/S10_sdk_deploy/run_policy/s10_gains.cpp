#include "s10_gains.h"

#if defined(S10_GAIN_SECTIONS)
// The joint build writes the two read-only arrays in the final packaging step.
// Keep both references in other translation units. No runtime config files.
namespace s10 {
const float kp[4] __attribute__((section(".s10_kp"), used)) = {};
const float kd[4] __attribute__((section(".s10_kd"), used)) = {};
}
#elif defined(S10_RCL) && !defined(S10_EMBED_GAINS)
#include <fcntl.h>
#include <limits.h>
#include <string.h>
#include <unistd.h>
#include <stdexcept>

namespace s10 {
Gains load_gains() {
    char path[PATH_MAX];
    constexpr char name[] = "s10_gains.bin";
    const ssize_t n = readlink("/proc/self/exe", path, sizeof(path));
    if (n <= 0 || size_t(n) >= sizeof(path)) throw std::runtime_error("Cannot resolve executable");
    path[n] = 0;
    auto* file = strrchr(path, '/');
    if (!file || size_t(file + 1 - path) + sizeof(name) > sizeof(path))
        throw std::runtime_error("Cannot locate S10 gains");
    memcpy(file + 1, name, sizeof(name));
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) throw std::runtime_error("Missing s10_gains.bin beside executable");
    unsigned char bytes[sizeof(Gains) + 1];
    const auto count = read(fd, bytes, sizeof(bytes));
    close(fd);
    if (count != sizeof(Gains)) throw std::runtime_error("Invalid S10 gain record size");
    Gains gains;
    memcpy(&gains, bytes, sizeof(gains));
    if (!valid_gains(gains)) throw std::runtime_error("Invalid S10 gain record");
    return gains;
}
}  // namespace s10
#else
namespace s10 {
#define S10_KP(...) const float kp[4] = {__VA_ARGS__};
#define S10_KD(...) const float kd[4] = {__VA_ARGS__};
#include "s10_gains.def"
#undef S10_KD
#undef S10_KP
}  // namespace s10
#endif
