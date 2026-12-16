#pragma once

#include "s10_numeric.h"
#include <cstring>
#include "s10_console.h"
#include <stdexcept>

// Small S10 buffers only. Largest tensors: 57 inputs, 20x3 history and
// 16x5 command matrix. The standard colcon target continues to use Eigen.
namespace types {
struct View {
    float* ptr;
    int length;
    int stride;
    void setZero() {
        for (int i = 0; i < length; ++i) ptr[stride*i] = 0;
    }
    int size() const { return length; }
    float operator()(int i) const { return ptr[stride*i]; }
    template<class V>
    void assign(const V& v) {
        if (length != v.size()) throw std::invalid_argument("S10 dimension mismatch");
        for (int i = 0; i < length; ++i) ptr[stride*i] = v(i);
    }
    void operator=(const View& v) { assign(v); }
    template<class V> void operator=(const V& v) { assign(v); }
};

struct Fill {
    float* ptr;
    int left;
    Fill& operator,(float x) {
        if (left <= 0) throw std::length_error("S10 vector overflow");
        *ptr++ = x;
        --left;
        return *this;
    }
    template<class V> auto operator,(const V& v) -> decltype(v.size(), *this) {
        for (int i = 0; i < v.size(); ++i) (*this, v(i));
        return *this;
    }
};

template<int N> struct Vec;
using Vec3f = Vec<3>;
using Vec4f = Vec<4>;
using VecXf = Vec<0>;

template<int N>
struct Vec {
    using Index = int;
    static constexpr int capacity = N ? N : 57;
    float values[capacity]{};
    int length = N;
    Vec() = default;
    explicit Vec(int n) { setZero(n); }
    Vec(float x, float y, float z) : values{x,y,z} {}
    Vec(float x, float y, float z, float w) : values{x,y,z,w} {}
    explicit Vec(const float* v) { std::memcpy(values, v, N*sizeof(float)); }
    Vec(const View& v) : Vec(v.size()) {
        for (int i = 0; i < size(); ++i) values[i] = v(i);
    }
    int size() const { return N ? N : length; }
    int rows() const { return size(); }
    float* data() { return values; }
    float& operator()(int i) { return values[i]; }
    float operator()(int i) const { return values[i]; }
    float& operator[](int i) { return values[i]; }
    float operator[](int i) const { return values[i]; }
    const Vec& transpose() const { return *this; }
    friend s10::Console& operator<<(s10::Console& stream, const Vec& v) {
        for (int i=0; i<v.size(); ++i) stream << (i ? " " : "") << v(i);
        return stream;
    }
    template<class V> Fill operator<<(const V& v) {
        Fill it{values, size()};
        return (it, v);
    }
    void setZero() { for (int i=0; i<size(); ++i) values[i] = 0.f; }
    void setZero(int n) {
        if (n < 0 || n > capacity || (N && n != N)) throw std::length_error("S10 vector size");
        length = n;
        setZero();
    }
    static Vec Zero(int n) { return Vec(n); }
    static Vec Ones(int n) {
        Vec v(n);
        for (int i=0; i<n; ++i) v.values[i] = 1.f;
        return v;
    }
    View segment(int i, int n) { return {values+i, n, 1}; }
    VecXf replicate(int count, int cols) const {
        if (cols != 1) throw std::invalid_argument("expected vector");
        VecXf result(count*size());
        for (int i=0; i<count; ++i) std::memcpy(result.values+i*size(), values, size()*sizeof(float));
        return result;
    }
    Vec& operator*=(float scale) {
        for (int i=0; i<size(); ++i) values[i] *= scale;
        return *this;
    }
    friend Vec operator*(Vec v, float scale) { v *= scale; return v; }
    friend Vec operator*(float scale, Vec v) { v *= scale; return v; }
    Vec& operator+=(const Vec& v) {
        for (int i=0; i<size(); ++i) values[i] += v(i);
        return *this;
    }
    Vec& operator-=(const Vec& v) {
        for (int i=0; i<size(); ++i) values[i] -= v(i);
        return *this;
    }
    float norm() const {
        static_assert(N == 3);
        return s10::numeric::sqrt(values[0]*values[0] + (values[1]*values[1] + values[2]*values[2]));
    }
    float minCoeff(Index* i) const {
        *i = 0;
        for (int j = 1; j < size(); ++j) if (values[j] < values[*i]) *i = j;
        return values[*i];
    }
    float maxCoeff(Index* i) const {
        *i = 0;
        for (int j = 1; j < size(); ++j) if (values[j] > values[*i]) *i = j;
        return values[*i];
    }
};

struct MatXf {
    float values[80]{};
    int nr = 0, nc = 0;
    MatXf() = default;
    MatXf(int r, int c) : nr(r), nc(c) {
        if (r < 0 || c <= 0 || r > 80/c) throw std::length_error("S10 matrix size");
    }
    static MatXf Zero(int r, int c) { return MatXf(r,c); }
    int rows() const { return nr; }
    int cols() const { return nc; }
    bool allFinite() const {
        for (int i=0; i<nr*nc; ++i) if (!s10::numeric::is_finite(values[i])) return false;
        return true;
    }
    float& operator()(int i, int j) { return values[i + j*nr]; }
    float operator()(int i, int j) const { return values[i + j*nr]; }
    View col(int i) { return {values + nr*i, nr, 1}; }
    View row(int i) { return {values + i, nc, nr}; }
};

struct Mat3f {
    float m[3][3]{};
    void setIdentity() { *this = {{{1,0,0},{0,1,0},{0,0,1}}}; }
    float operator()(int i, int j) const { return m[i][j]; }
    Mat3f inverse() const {
        Mat3f out;
        for (int i=0; i<3; ++i) {
            const int a=(i+1)%3, b=(i+2)%3;
            for (int j=0; j<3; ++j) {
                const int c=(j+1)%3, d=(j+2)%3;
                out.m[j][i] = m[a][c]*m[b][d] - m[a][d]*m[b][c];
            }
        }
        const float inv = 1.f/(out.m[0][0]*m[0][0] + (out.m[0][1]*m[1][0] + out.m[0][2]*m[2][0]));
        for (auto& row : out.m) for (float& val : row) val *= inv;
        return out;
    }
    Vec3f operator*(const Vec3f& v) const {
        Vec3f out;
        for (int i=0; i<3; ++i) out(i) = m[i][0]*v(0) + (m[i][1]*v(1) + m[i][2]*v(2));
        return out;
    }
};

inline Mat3f rotation(const Vec3f& rpy) {
    const float cr=s10::numeric::cos(rpy(0)/2), cp=s10::numeric::cos(rpy(1)/2), cy=s10::numeric::cos(rpy(2)/2);
    const float sr=s10::numeric::sin(rpy(0)/2), sp=s10::numeric::sin(rpy(1)/2), sy=s10::numeric::sin(rpy(2)/2);
    const float w=(cy*cp)*cr + (sy*sp)*sr, x=(cy*cp)*sr - (sy*sp)*cr;
    const float y=(cy*sp)*cr + (sy*cp)*sr, z=(sy*cp)*cr - (cy*sp)*sr;
    const float tx=2*x, ty=2*y, tz=2*z;
    return {{{1-(ty*y+tz*z), ty*x-tz*w, tz*x+ty*w},
             {ty*x+tz*w, 1-(tx*x+tz*z), tz*y-tx*w},
             {tz*x-ty*w, tz*y+tx*w, 1-(tx*x+ty*y)}}};
}
}  // namespace types
