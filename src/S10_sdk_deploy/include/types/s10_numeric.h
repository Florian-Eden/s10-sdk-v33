#pragma once
// The GCC fast path uses the same scalar builtins as libstdc++'s <cmath>.
// Keep float trig/sqrt, and double precision in the trajectory helpers.
#if defined(S10_FIXED) && defined(__GNUC__)
namespace s10::numeric {
inline float sqrt(float x) { return __builtin_sqrtf(x); }
inline float sin(float x) { return __builtin_sinf(x); }
inline float cos(float x) { return __builtin_cosf(x); }
inline bool is_nan(float x) { return __builtin_isnan(x); }
inline bool is_finite(float x) { return __builtin_isfinite(x); }
inline double acos(double x) { return __builtin_acos(x); }
inline double fabs(double x) { return __builtin_fabs(x); }
inline double pow(double x, double p) { return __builtin_pow(x,p); }
inline double fmod(double x, double y) { return __builtin_fmod(x,y); }
}
#else
#include <cmath>
namespace s10::numeric {
using std::sqrt;
using std::sin;
using std::cos;
inline bool is_nan(float x) { return std::isnan(x); }
inline bool is_finite(float x) { return std::isfinite(x); }
inline double acos(double x) { return std::acos(x); }
inline double fabs(double x) { return std::fabs(x); }
inline double pow(double x, double p) { return std::pow(x,p); }
inline double fmod(double x, double y) { return std::fmod(x,y); }
}
#endif
namespace s10::numeric {
inline constexpr double pi = 3.14159265358979323846;
}
