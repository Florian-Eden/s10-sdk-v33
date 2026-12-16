#ifdef S10_RCL
#include "s10_console.h"
#include <iomanip>
#include <iostream>

namespace s10 {
Console cout(false), cerr(true);
// A static state-feedback object logs before main. Guarantee that the
// standard streams exist regardless of object-file link order.
static std::ostream& stream(bool error) {
    static std::ios_base::Init ready;
    return error ? std::cerr : std::cout;
}

Console& Console::operator<<(Format opt) {
    auto& out = stream(error_);
    switch (opt) {
        case endl: out << std::endl; break;
        case right: out << std::right; break;
        case hex: out << std::hex; break;
        case dec: out << std::dec; break;
        case uppercase: out << std::uppercase; break;
    }
    return *this;
}
Console& Console::operator<<(Width width) {
    (stream(error_)) << std::setw(width.n);
    return *this;
}
Console& Console::operator<<(Precision precision) {
    (stream(error_)) << std::setprecision(precision.n);
    return *this;
}
#define S10_STREAM(type) \
    Console& Console::operator<<(type value) { \
        (stream(error_)) << value; \
        return *this; \
    }
S10_STREAM(const std::string&)
S10_STREAM(const char*)
S10_STREAM(const void*)
S10_STREAM(char)
S10_STREAM(unsigned char)
S10_STREAM(signed char)
S10_STREAM(int)
S10_STREAM(unsigned)
S10_STREAM(long)
S10_STREAM(unsigned long)
S10_STREAM(long long)
S10_STREAM(unsigned long long)
S10_STREAM(float)
S10_STREAM(double)
#undef S10_STREAM
}  // namespace s10
#endif
