#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace pd {

constexpr float PI = 3.14159265358979323846f;

struct Vec2 {
    float x = 0.0f, y = 0.0f;
};

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;

    Vec3 operator+(const Vec3& b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(const Vec3& b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3 operator-() const { return {-x, -y, -z}; }
};

inline float dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

inline float length(const Vec3& v) {
    return std::sqrt(dot(v, v));
}

inline Vec3 normalize(const Vec3& v) {
    float l = length(v);
    return (l > 1e-6f) ? (v / l) : Vec3{0.0f, 1.0f, 0.0f};
}

inline float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}

inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
    return a * (1.0f - t) + b * t;
}

// Column-major 4x4 matrix (OpenGL convention)
struct Mat4 {
    float m[16] = {
        1,0,0,0,
        0,1,0,0,
        0,0,1,0,
        0,0,0,1
    };

    static Mat4 identity() { return Mat4{}; }

    static Mat4 perspective(float fovYRad, float aspect, float zNear, float zFar) {
        Mat4 r{};
        for (int i = 0; i < 16; ++i) r.m[i] = 0.0f;
        float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0]  = f / aspect;
        r.m[5]  = f;
        r.m[10] = (zFar + zNear) / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        Vec3 f = normalize(center - eye);
        Vec3 s = normalize(cross(f, up));
        Vec3 u = cross(s, f);
        Mat4 r = identity();
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
        r.m[12] = -dot(s, eye);
        r.m[13] = -dot(u, eye);
        r.m[14] =  dot(f, eye);
        return r;
    }

    Mat4 operator*(const Mat4& b) const {
        Mat4 r{};
        for (int c = 0; c < 4; ++c) {
            for (int row = 0; row < 4; ++row) {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k) {
                    sum += m[k * 4 + row] * b.m[c * 4 + k];
                }
                r.m[c * 4 + row] = sum;
            }
        }
        return r;
    }
};

struct Quat {
    float w = 1.0f, x = 0.0f, y = 0.0f, z = 0.0f;

    static Quat fromMat3RowMajor(const float r[9]) {
        // r[row*3 + col]
        Quat q;
        float trace = r[0] + r[4] + r[8];
        if (trace > 0.0f) {
            float s = 0.5f / std::sqrt(trace + 1.0f);
            q.w = 0.25f / s;
            q.x = (r[7] - r[5]) * s;
            q.y = (r[2] - r[6]) * s;
            q.z = (r[3] - r[1]) * s;
        } else if (r[0] > r[4] && r[0] > r[8]) {
            float s = 2.0f * std::sqrt(1.0f + r[0] - r[4] - r[8]);
            q.w = (r[7] - r[5]) / s;
            q.x = 0.25f * s;
            q.y = (r[1] + r[3]) / s;
            q.z = (r[2] + r[6]) / s;
        } else if (r[4] > r[8]) {
            float s = 2.0f * std::sqrt(1.0f + r[4] - r[0] - r[8]);
            q.w = (r[2] - r[6]) / s;
            q.x = (r[1] + r[3]) / s;
            q.y = 0.25f * s;
            q.z = (r[5] + r[7]) / s;
        } else {
            float s = 2.0f * std::sqrt(1.0f + r[8] - r[0] - r[4]);
            q.w = (r[3] - r[1]) / s;
            q.x = (r[2] + r[6]) / s;
            q.y = (r[5] + r[7]) / s;
            q.z = 0.25f * s;
        }
        return normalize(q);
    }

    static Quat normalize(Quat q) {
        float l = std::sqrt(q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z);
        if (l > 1e-6f) { q.w/=l; q.x/=l; q.y/=l; q.z/=l; }
        return q;
    }

    static Quat slerp(Quat a, Quat b, float t) {
        float cosTheta = a.w*b.w + a.x*b.x + a.y*b.y + a.z*b.z;
        if (cosTheta < 0.0f) {
            b = {-b.w, -b.x, -b.y, -b.z};
            cosTheta = -cosTheta;
        }
        if (cosTheta > 0.9995f) {
            return normalize({
                a.w + t*(b.w - a.w),
                a.x + t*(b.x - a.x),
                a.y + t*(b.y - a.y),
                a.z + t*(b.z - a.z)
            });
        }
        float theta = std::acos(std::clamp(cosTheta, -1.0f, 1.0f));
        float sinTheta = std::sin(theta);
        float w1 = std::sin((1.0f - t) * theta) / sinTheta;
        float w2 = std::sin(t * theta) / sinTheta;
        return normalize({
            w1*a.w + w2*b.w,
            w1*a.x + w2*b.x,
            w1*a.y + w2*b.y,
            w1*a.z + w2*b.z
        });
    }

    void toMat3RowMajor(float out[9]) const {
        float xx = x*x, yy = y*y, zz = z*z;
        float xy = x*y, xz = x*z, yz = y*z;
        float wx = w*x, wy = w*y, wz = w*z;
        out[0] = 1 - 2*(yy + zz); out[1] = 2*(xy - wz);     out[2] = 2*(xz + wy);
        out[3] = 2*(xy + wz);     out[4] = 1 - 2*(xx + zz); out[5] = 2*(yz - wx);
        out[6] = 2*(xz - wy);     out[7] = 2*(yz + wx);     out[8] = 1 - 2*(xx + yy);
    }
};

inline uint16_t readBE16(const uint8_t* p) {
    return uint16_t((uint16_t(p[0]) << 8) | uint16_t(p[1]));
}
inline int16_t readBE16s(const uint8_t* p) {
    return int16_t(readBE16(p));
}
inline uint32_t readBE32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) |
           (uint32_t(p[2]) << 8)  | uint32_t(p[3]);
}
inline int32_t readBE32s(const uint8_t* p) {
    return int32_t(readBE32(p));
}

} // namespace pd
