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
    static Mat4 ortho(float l, float r, float b, float t, float n, float f) {
        Mat4 m;
        m.m[0] = 2 / (r - l); m.m[5] = 2 / (t - b); m.m[10] = -2 / (f - n);
        m.m[12] = -(r + l) / (r - l); m.m[13] = -(t + b) / (t - b); m.m[14] = -(f + n) / (f - n);
        return m;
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
        r.m[5] = c; r.m[9] = -s; r.m[6] = s; r.m[10] = c; return r; // regra da mao direita (igual ao Roblox/glTF)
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

// Frustum (6 planos) extraido de uma matriz view-projection column-major
struct Frustum {
    float pl[6][4];
    void de(const Mat4& vp) {
        const float* m = vp.m;
        for (int i = 0; i < 4; i++) {
            pl[0][i] = m[i*4+3] + m[i*4+0]; pl[1][i] = m[i*4+3] - m[i*4+0];
            pl[2][i] = m[i*4+3] + m[i*4+1]; pl[3][i] = m[i*4+3] - m[i*4+1];
            pl[4][i] = m[i*4+3] + m[i*4+2]; pl[5][i] = m[i*4+3] - m[i*4+2];
        }
        for (auto& p : pl) { float n = std::sqrt(p[0]*p[0] + p[1]*p[1] + p[2]*p[2]); if (n > 1e-8f) for (float& v : p) v /= n; }
    }
    bool esferaVisivel(Vec3 c, float r) const {
        for (auto& p : pl) if (p[0]*c.x + p[1]*c.y + p[2]*c.z + p[3] < -r) return false;
        return true;
    }
};

// Inversa de uma matriz afim (T*R*S). Retorna identidade se singular.
inline Mat4 inversaAfim(const Mat4& a) {
    const float* m = a.m;
    // 3x3 em linhas: [m0 m4 m8; m1 m5 m9; m2 m6 m10]
    float a00 = m[0], a01 = m[4], a02 = m[8];
    float a10 = m[1], a11 = m[5], a12 = m[9];
    float a20 = m[2], a21 = m[6], a22 = m[10];
    float c00 = a11 * a22 - a12 * a21, c01 = a12 * a20 - a10 * a22, c02 = a10 * a21 - a11 * a20;
    float det = a00 * c00 + a01 * c01 + a02 * c02;
    Mat4 r;
    if (std::fabs(det) < 1e-12f) return r;
    float id = 1.0f / det;
    float i00 = c00 * id, i01 = (a02 * a21 - a01 * a22) * id, i02 = (a01 * a12 - a02 * a11) * id;
    float i10 = c01 * id, i11 = (a00 * a22 - a02 * a20) * id, i12 = (a02 * a10 - a00 * a12) * id;
    float i20 = c02 * id, i21 = (a01 * a20 - a00 * a21) * id, i22 = (a00 * a11 - a01 * a10) * id;
    r.m[0] = i00; r.m[4] = i01; r.m[8]  = i02;
    r.m[1] = i10; r.m[5] = i11; r.m[9]  = i12;
    r.m[2] = i20; r.m[6] = i21; r.m[10] = i22;
    float tx = m[12], ty = m[13], tz = m[14];
    r.m[12] = -(i00 * tx + i01 * ty + i02 * tz);
    r.m[13] = -(i10 * tx + i11 * ty + i12 * tz);
    r.m[14] = -(i20 * tx + i21 * ty + i22 * tz);
    r.m[3] = r.m[7] = r.m[11] = 0; r.m[15] = 1;
    return r;
}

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

// Raio contra a caixa [mn,mx] no espaco LOCAL de um objeto com matriz de modelo
// (respeita rotacao e escala). Retorna a distancia no espaco do mundo ou -1.
inline float rayCaixaOrientada(const Ray& ray, const Mat4& modelo, Vec3 mn, Vec3 mx) {
    Mat4 inv = inversaAfim(modelo);
    Vec3 o = inv.transformPoint(ray.origin);
    Vec3 f = inv.transformPoint(ray.origin + ray.dir) - o; // direcao local (sem normalizar)
    return rayAabb(Ray{o, f}, mn, mx);
}

// Quaternion (x,y,z,w) da rotacao Ry * Rx * Rz (mesma ordem de Mat4::compose)
struct Quat { float x = 0, y = 0, z = 0, w = 1; };
inline Quat quatMul(const Quat& a, const Quat& b) {
    return {a.w*b.x + a.x*b.w + a.y*b.z - a.z*b.y, a.w*b.y - a.x*b.z + a.y*b.w + a.z*b.x,
            a.w*b.z + a.x*b.y - a.y*b.x + a.z*b.w, a.w*b.w - a.x*b.x - a.y*b.y - a.z*b.z};
}
inline Quat quatEulerYXZ(Vec3 rotDeg) {
    auto eixo = [](float deg, int e) {
        float h = deg2rad(deg) * 0.5f, s = std::sin(h), c = std::cos(h);
        return Quat{e == 0 ? s : 0.0f, e == 1 ? s : 0.0f, e == 2 ? s : 0.0f, c};
    };
    return quatMul(quatMul(eixo(rotDeg.y, 1), eixo(rotDeg.x, 0)), eixo(rotDeg.z, 2));
}

} // namespace mf
