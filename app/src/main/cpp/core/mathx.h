#pragma once
// Core math primitives: vectors, quaternions, matrices, hashing and RNG.
// Positions in the star-system frame are stored as doubles (Vec3d) to keep
// precision over hundreds of kilometres; rendering uses camera-relative floats.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sg {

constexpr float kPi = 3.14159265358979f;
constexpr double kPiD = 3.14159265358979323846;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
inline float smoothstepf(float e0, float e1, float x) {
  float t = saturate((x - e0) / (e1 - e0));
  return t * t * (3.0f - 2.0f * t);
}

// ---------------------------------------------------------------- Vec3 (float)
struct Vec3 {
  float x, y, z;
  Vec3() : x(0), y(0), z(0) {}
  Vec3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
  Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
  Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
  Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }
  Vec3 operator/(float s) const { return Vec3(x / s, y / s, z / s); }
  Vec3 operator-() const { return Vec3(-x, -y, -z); }
  Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
  Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
  Vec3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline Vec3 operator*(float s, const Vec3& v) { return v * s; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(const Vec3& a, const Vec3& b) {
  return Vec3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline Vec3 normalize(const Vec3& v) {
  float l = length(v);
  if (l < 1e-20f) return Vec3(0, 1, 0);
  return v / l;
}
inline Vec3 lerp(const Vec3& a, const Vec3& b, float t) { return a + (b - a) * t; }
inline Vec3 mulc(const Vec3& a, const Vec3& b) { return Vec3(a.x * b.x, a.y * b.y, a.z * b.z); }
inline Vec3 clamp01(const Vec3& v) { return Vec3(saturate(v.x), saturate(v.y), saturate(v.z)); }

// ---------------------------------------------------------------- Vec3d (double)
struct Vec3d {
  double x, y, z;
  Vec3d() : x(0), y(0), z(0) {}
  Vec3d(double X, double Y, double Z) : x(X), y(Y), z(Z) {}
  Vec3d operator+(const Vec3d& o) const { return Vec3d(x + o.x, y + o.y, z + o.z); }
  Vec3d operator-(const Vec3d& o) const { return Vec3d(x - o.x, y - o.y, z - o.z); }
  Vec3d operator*(double s) const { return Vec3d(x * s, y * s, z * s); }
  Vec3d operator/(double s) const { return Vec3d(x / s, y / s, z / s); }
  Vec3d operator-() const { return Vec3d(-x, -y, -z); }
  Vec3d& operator+=(const Vec3d& o) { x += o.x; y += o.y; z += o.z; return *this; }
  Vec3d& operator-=(const Vec3d& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};
inline double dot(const Vec3d& a, const Vec3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3d cross(const Vec3d& a, const Vec3d& b) {
  return Vec3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
inline double length(const Vec3d& v) { return std::sqrt(dot(v, v)); }
inline Vec3d normalize(const Vec3d& v) {
  double l = length(v);
  if (l < 1e-30) return Vec3d(0, 1, 0);
  return v / l;
}
inline Vec3d lerp(const Vec3d& a, const Vec3d& b, double t) { return a + (b - a) * t; }
inline Vec3 toF(const Vec3d& v) { return Vec3((float)v.x, (float)v.y, (float)v.z); }
inline Vec3d toD(const Vec3& v) { return Vec3d(v.x, v.y, v.z); }

// Rodrigues rotation of v around a unit axis.
inline Vec3 rotateAround(const Vec3& v, const Vec3& axis, float ang) {
  float c = std::cos(ang), s = std::sin(ang);
  return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1.0f - c));
}

// Builds two tangent vectors perpendicular to a unit "up" vector.
inline void tangentBasis(const Vec3& up, Vec3& t1, Vec3& t2) {
  Vec3 ref = std::fabs(up.y) < 0.95f ? Vec3(0, 1, 0) : Vec3(1, 0, 0);
  t1 = normalize(cross(ref, up));
  t2 = cross(up, t1);
}

// ---------------------------------------------------------------- Quaternion
struct Quat {
  float w, x, y, z;
  Quat() : w(1), x(0), y(0), z(0) {}
  Quat(float W, float X, float Y, float Z) : w(W), x(X), y(Y), z(Z) {}
};
inline Quat operator*(const Quat& a, const Quat& b) {
  return Quat(a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
              a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
              a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
              a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w);
}
inline Quat normalize(const Quat& q) {
  float l = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  if (l < 1e-12f) return Quat();
  return Quat(q.w / l, q.x / l, q.y / l, q.z / l);
}
inline Quat conj(const Quat& q) { return Quat(q.w, -q.x, -q.y, -q.z); }
inline Quat quatAxisAngle(const Vec3& axis, float ang) {
  float s = std::sin(ang * 0.5f);
  return Quat(std::cos(ang * 0.5f), axis.x * s, axis.y * s, axis.z * s);
}
inline Vec3 rotate(const Quat& q, const Vec3& v) {
  Vec3 u(q.x, q.y, q.z);
  Vec3 t = cross(u, v) * 2.0f;
  return v + t * q.w + cross(u, t);
}
// Rotates a double-precision vector by a (float) quaternion.
inline Vec3d rotate(const Quat& q, const Vec3d& v) {
  Vec3d u((double)q.x, (double)q.y, (double)q.z);
  Vec3d t = cross(u, v) * 2.0;
  return v + t * (double)q.w + cross(u, t);
}
// Quaternion whose local X/Y/Z axes map to the given world right/up/back vectors.
inline Quat quatFromBasis(const Vec3& r, const Vec3& u, const Vec3& b) {
  float m00 = r.x, m01 = u.x, m02 = b.x;
  float m10 = r.y, m11 = u.y, m12 = b.y;
  float m20 = r.z, m21 = u.z, m22 = b.z;
  float tr = m00 + m11 + m22;
  Quat q;
  if (tr > 0.0f) {
    float s = std::sqrt(tr + 1.0f) * 2.0f;
    q = Quat(0.25f * s, (m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s);
  } else if (m00 > m11 && m00 > m22) {
    float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
    q = Quat((m21 - m12) / s, 0.25f * s, (m01 + m10) / s, (m02 + m20) / s);
  } else if (m11 > m22) {
    float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
    q = Quat((m02 - m20) / s, (m01 + m10) / s, 0.25f * s, (m12 + m21) / s);
  } else {
    float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
    q = Quat((m10 - m01) / s, (m02 + m20) / s, (m12 + m21) / s, 0.25f * s);
  }
  return normalize(q);
}
inline Quat nlerp(const Quat& a, Quat b, float t) {
  float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
  if (d < 0.0f) b = Quat(-b.w, -b.x, -b.y, -b.z);
  return normalize(Quat(a.w + (b.w - a.w) * t, a.x + (b.x - a.x) * t,
                        a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t));
}

// ---------------------------------------------------------------- Mat4 (column-major)
struct Mat4 {
  float m[16];
};
inline Mat4 mul(const Mat4& a, const Mat4& b) {
  Mat4 r;
  for (int c = 0; c < 4; c++)
    for (int rr = 0; rr < 4; rr++) {
      float s = 0;
      for (int k = 0; k < 4; k++) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
      r.m[c * 4 + rr] = s;
    }
  return r;
}
inline Mat4 perspective(float fovY, float aspect, float n, float f) {
  Mat4 r;
  for (int i = 0; i < 16; i++) r.m[i] = 0;
  float t = 1.0f / std::tan(fovY * 0.5f);
  r.m[0] = t / aspect;
  r.m[5] = t;
  r.m[10] = (f + n) / (n - f);
  r.m[11] = -1.0f;
  r.m[14] = 2.0f * f * n / (n - f);
  return r;
}
// Rotation-only view matrix (camera sits at the origin of camera-relative space).
inline Mat4 viewFromBasis(const Vec3& r, const Vec3& u, const Vec3& f) {
  Mat4 v;
  for (int i = 0; i < 16; i++) v.m[i] = 0;
  v.m[0] = r.x; v.m[4] = r.y; v.m[8] = r.z;
  v.m[1] = u.x; v.m[5] = u.y; v.m[9] = u.z;
  v.m[2] = -f.x; v.m[6] = -f.y; v.m[10] = -f.z;
  v.m[15] = 1.0f;
  return v;
}
// Model matrix from basis vectors (columns), per-axis scale and translation.
inline Mat4 modelFromBasis(const Vec3& r, const Vec3& u, const Vec3& b, const Vec3& pos,
                           float sx, float sy, float sz) {
  Mat4 m;
  m.m[0] = r.x * sx; m.m[1] = r.y * sx; m.m[2] = r.z * sx; m.m[3] = 0;
  m.m[4] = u.x * sy; m.m[5] = u.y * sy; m.m[6] = u.z * sy; m.m[7] = 0;
  m.m[8] = b.x * sz; m.m[9] = b.y * sz; m.m[10] = b.z * sz; m.m[11] = 0;
  m.m[12] = pos.x; m.m[13] = pos.y; m.m[14] = pos.z; m.m[15] = 1;
  return m;
}

// ---------------------------------------------------------------- Frustum
// Side planes in camera-relative space; a point P is inside if dot(n, P) >= 0.
struct Frustum {
  Vec3 n[4];
  Vec3 fwd;
  bool sphereVisible(const Vec3& rel, float radius) const {
    if (dot(rel, fwd) < -radius) return false;
    for (int i = 0; i < 4; i++)
      if (dot(n[i], rel) < -radius) return false;
    return true;
  }
};
inline Frustum makeFrustum(const Vec3& r, const Vec3& u, const Vec3& f, float fovY, float aspect) {
  float ty = std::tan(fovY * 0.5f), tx = ty * aspect;
  Frustum fr;
  fr.fwd = f;
  fr.n[0] = normalize(r + f * tx);
  fr.n[1] = normalize(-r + f * tx);
  fr.n[2] = normalize(u + f * ty);
  fr.n[3] = normalize(-u + f * ty);
  return fr;
}

// ---------------------------------------------------------------- Hashing / RNG
inline uint64_t splitmix64(uint64_t x) {
  x += 0x9E3779B97F4A7C15ull;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
  return x ^ (x >> 31);
}
inline uint64_t hashCombine(uint64_t a, uint64_t b) {
  return splitmix64(a ^ (b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2)));
}
inline float u01(uint64_t h) { return (float)((h >> 40) & 0xFFFFFFull) / 16777216.0f; }

struct Rng {
  uint64_t s;
  explicit Rng(uint64_t seed = 1) : s(seed) {}
  uint64_t nextU64() {
    s += 0x9E3779B97F4A7C15ull;
    uint64_t z = s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  }
  float next() { return u01(nextU64()); }
  float range(float a, float b) { return a + (b - a) * next(); }
};

}  // namespace sg
