#pragma once

// Only the S10 standalone path needs the small out-of-line stream interface.
// Keep stream state, locale, precision, pointer formatting and flushing on the
// same std::cout and std::cerr as the rest of the process.
#ifdef S10_RCL
#include <string>

namespace s10 {
enum Format { endl, right, hex, dec, uppercase };
struct Width { int n; };
struct Precision { int n; };
inline Width setw(int n) { return {n}; }
inline Precision setprecision(int n) { return {n}; }

class Console {
    bool error_;
public:
    constexpr explicit Console(bool error) : error_(error) {}
    Console& operator<<(Format);
    Console& operator<<(Width);
    Console& operator<<(Precision);
    Console& operator<<(const std::string&);
    Console& operator<<(const char*);
    Console& operator<<(const void*);
    Console& operator<<(char);
    Console& operator<<(unsigned char);
    Console& operator<<(signed char);
    Console& operator<<(int);
    Console& operator<<(unsigned);
    Console& operator<<(long);
    Console& operator<<(unsigned long);
    Console& operator<<(long long);
    Console& operator<<(unsigned long long);
    Console& operator<<(float);
    Console& operator<<(double);
};
extern Console cout, cerr;
}  // namespace s10
#else
#include <iomanip>
#include <iostream>
namespace s10 {
using Console = std::ostream;
using std::cout;
using std::cerr;
using std::endl;
using std::right;
using std::hex;
using std::dec;
using std::uppercase;
using std::setw;
using std::setprecision;
}
#endif
