// MAPFORGE — matemática da engine (vetores, matrizes, raios)
#pragma once
#include <cmath>
#include <algorithm>

namespace mf {

inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float deg2rad(float d) { return d * 3.14159265358979f / 180.0f; }

struct Vec2 { float x = 0, y = 0; };
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    float length() const { return std::sqrt(x * x + y * y + z * z); }
    Vec3 normalized() const { float l = length(); return l > 1e-6f ? Vec3{x / l, y / l, z / l} : Vec3{0, 1, 0}; }
};
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Color { float r = 1, g = 1, b = 1, a = 1; };
inline Color mixColor(const Color& a, const Color& b, float t) {
    return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t), lerpf(a.a, b.a, t)};
}

// Matriz 4x4 column-major (formato do OpenGL)
struct Mat4 {
    float m[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    static Mat4 identity() { return Mat4(); }
    static Mat4 multiply(const Mat4& a, const Mat4& b) {
        Mat4 r;
        for (int c = 0; c < 4; c++)
            for (int row = 0; row < 4; row++) {
                float s = 0;
                for (int k = 0; k < 4; k++) s += a.m[k * 4 + row] * b.m[c * 4 + k];
                r.m[c * 4 + row] = s;
            }
        return r;
    }
    static Mat4 perspective(float fovDeg, float aspect, float nearZ, float farZ) {
        Mat4 r; float f = 1.0f / std::tan(deg2rad(fovDeg) * 0.5f);
        r.m[0] = f / aspect; r.m[5] = f;
        r.m[10] = (farZ + nearZ) / (nearZ - farZ); r.m[11] = -1;
        r.m[14] = 2 * farZ * nearZ / (nearZ - farZ); r.m[15] = 0;
        r.m[1] = r.m[2] = r.m[3] = r.m[4] = r.m[6] = r.m[7] = r.m[8] = r.m[9] = r.m[12] = r.m[13] = 0;
        return r;
    }
    static Mat4 lookAt(Vec3 eye, Vec3 center, Vec3 up) {
        Vec3 f = (center - eye).normalized();
        Vec3 s = cross(f, up).normalized();
        Vec3 u = cross(s, f);
        Mat4 r;
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -dot(s, eye);
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -dot(u, eye);
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] = dot(f, eye);
        r.m[3] = r.m[7] = r.m[11] = 0; r.m[15] = 1;
        return r;
    }
    static Mat4 translate(Vec3 t) { Mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
    static Mat4 scale(Vec3 s) { Mat4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
    static Mat4 rotateY(float deg) {
        float a = deg2rad(deg), c = std::cos(a), s = std::sin(a); Mat4 r;
        r.m[0] = c; r.m[8] = s; r.m[2] = -s; r.m[10] = c; return r;
    }
    static Mat4 rotateX(float deg) {
        float a = deg2rad(deg), c = std::cos(a), s = std::sin(a); Mat4 r;
        r.m[5] = c; r.m[9] = s; r.m[6] = -s; r.m[10] = c; return r;
    }
    static Mat4 rotateZ(float deg) {
        float a = deg2rad(deg), c = std::cos(a), s = std::sin(a); Mat4 r;
        r.m[0] = c; r.m[4] = -s; r.m[1] = s; r.m[5] = c; return r;
    }
    // Modelo: T * Ry * Rx * Rz * S
    static Mat4 compose(Vec3 pos, Vec3 rotDeg, Vec3 scl) {
        Mat4 r = translate(pos);
        r = multiply(r, rotateY(rotDeg.y));
        r = multiply(r, rotateX(rotDeg.x));
        r = multiply(r, rotateZ(rotDeg.z));
        r = multiply(r, scale(scl));
        return r;
    }
    Vec3 transformPoint(Vec3 p) const {
        float x = m[0]*p.x + m[4]*p.y + m[8]*p.z + m[12];
        float y = m[1]*p.x + m[5]*p.y + m[9]*p.z + m[13];
        float z = m[2]*p.x + m[6]*p.y + m[10]*p.z + m[14];
        float w = m[3]*p.x + m[7]*p.y + m[11]*p.z + m[15];
        if (std::fabs(w) > 1e-6f) { x /= w; y /= w; z /= w; }
        return {x, y, z};
    }
};

struct Ray { Vec3 origin; Vec3 dir; };

// Intersecção raio x caixa alinhada aos eixos. Retorna distância ou -1.
inline float rayAabb(const Ray& ray, Vec3 mn, Vec3 mx) {
    float tmin = 0.0f, tmax = 1e9f;
    const float o[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
    const float d[3] = {ray.dir.x, ray.dir.y, ray.dir.z};
    const float lo[3] = {mn.x, mn.y, mn.z};
    const float hi[3] = {mx.x, mx.y, mx.z};
    for (int i = 0; i < 3; i++) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (o[i] < lo[i] || o[i] > hi[i]) return -1;
        } else {
            float inv = 1.0f / d[i];
            float t0 = (lo[i] - o[i]) * inv, t1 = (hi[i] - o[i]) * inv;
            if (inv < 0) std::swap(t0, t1);
            tmin = std::max(tmin, t0); tmax = std::min(tmax, t1);
            if (tmax < tmin) return -1;
        }
    }
    return tmin;
}

} // namespace mf
