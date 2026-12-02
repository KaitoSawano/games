#include "meshes.h"

#include <cmath>

namespace sg {

namespace {

// Marks a colour as tintable (see meshes.h).
Vec3 T(float r, float g, float b) { return Vec3(-std::max(r, 0.02f), -g, -b); }

class Builder {
 public:
  explicit Builder(MeshData& d) : d_(d) {}

  // Adds one flat-shaded triangle whose normal faces away from `center`.
  void tri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& col, const Vec3& center) {
    Vec3 n = cross(b - a, c - a);
    float l = length(n);
    if (l < 1e-9f) return;
    n = n / l;
    Vec3 cen = (a + b + c) * (1.0f / 3.0f);
    const Vec3 *p0 = &a, *p1 = &b, *p2 = &c;
    if (dot(n, cen - center) < 0.0f) {
      n = -n;
      p1 = &c;
      p2 = &b;
    }
    uint16_t base = (uint16_t)d_.verts.size();
    push(*p0, n, col);
    push(*p1, n, col);
    push(*p2, n, col);
    d_.indices.push_back(base);
    d_.indices.push_back((uint16_t)(base + 1));
    d_.indices.push_back((uint16_t)(base + 2));
  }

  void quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& dd, const Vec3& col, const Vec3& center) {
    tri(a, b, c, col, center);
    tri(a, c, dd, col, center);
  }

  // Hexahedron from 8 corners: 0-3 bottom ring, 4-7 top ring (same cyclic order).
  void hexa(const Vec3 p[8], const Vec3& col) {
    Vec3 c;
    for (int i = 0; i < 8; i++) c += p[i];
    c = c * (1.0f / 8.0f);
    quad(p[0], p[1], p[2], p[3], col, c);
    quad(p[4], p[5], p[6], p[7], col, c);
    quad(p[0], p[1], p[5], p[4], col, c);
    quad(p[1], p[2], p[6], p[5], col, c);
    quad(p[2], p[3], p[7], p[6], col, c);
    quad(p[3], p[0], p[4], p[7], col, c);
  }

  void box(const Vec3& c, const Vec3& h, const Vec3& col) {
    Vec3 p[8] = {Vec3(c.x - h.x, c.y - h.y, c.z - h.z), Vec3(c.x + h.x, c.y - h.y, c.z - h.z),
                 Vec3(c.x + h.x, c.y - h.y, c.z + h.z), Vec3(c.x - h.x, c.y - h.y, c.z + h.z),
                 Vec3(c.x - h.x, c.y + h.y, c.z - h.z), Vec3(c.x + h.x, c.y + h.y, c.z - h.z),
                 Vec3(c.x + h.x, c.y + h.y, c.z + h.z), Vec3(c.x - h.x, c.y + h.y, c.z + h.z)};
    hexa(p, col);
  }

  // Truncated cone between two arbitrary points (radius 0 gives a pointed tip).
  void cone(const Vec3& a, const Vec3& b, float ra, float rb, int seg, const Vec3& col) {
    Vec3 axis = b - a;
    float len = length(axis);
    if (len < 1e-6f) return;
    Vec3 ax = axis / len, t1, t2;
    tangentBasis(ax, t1, t2);
    for (int i = 0; i < seg; i++) {
      float a0 = 2.0f * kPi * (float)i / (float)seg, a1 = 2.0f * kPi * (float)(i + 1) / (float)seg;
      Vec3 d0 = t1 * std::cos(a0) + t2 * std::sin(a0), d1 = t1 * std::cos(a1) + t2 * std::sin(a1);
      Vec3 pa0 = a + d0 * ra, pa1 = a + d1 * ra, pb0 = b + d0 * rb, pb1 = b + d1 * rb;
      Vec3 mid = (pa0 + pa1 + pb0 + pb1) * 0.25f;
      Vec3 onAxis = a + ax * dot(mid - a, ax);
      tri(pa0, pa1, pb1, col, onAxis);
      tri(pa0, pb1, pb0, col, onAxis);
      Vec3 cm = (a + b) * 0.5f;
      if (ra > 1e-4f) tri(a, pa1, pa0, col, cm);
      if (rb > 1e-4f) tri(b, pb0, pb1, col, cm);
    }
  }

  // Flat-shaded UV ellipsoid.
  void sphere(const Vec3& c, const Vec3& r, int lon, int lat, const Vec3& col) {
    for (int j = 0; j < lat; j++) {
      float t0 = kPi * (float)j / (float)lat, t1 = kPi * (float)(j + 1) / (float)lat;
      for (int i = 0; i < lon; i++) {
        float f0 = 2.0f * kPi * (float)i / (float)lon, f1 = 2.0f * kPi * (float)(i + 1) / (float)lon;
        auto P = [&](float t, float f) {
          return Vec3(c.x + r.x * std::sin(t) * std::cos(f), c.y + r.y * std::cos(t), c.z + r.z * std::sin(t) * std::sin(f));
        };
        Vec3 p00 = P(t0, f0), p01 = P(t0, f1), p10 = P(t1, f0), p11 = P(t1, f1);
        tri(p00, p10, p11, col, c);
        tri(p00, p11, p01, col, c);
      }
    }
  }

  // Smooth unit cube-sphere (shared by planets, oceans, atmosphere shells).
  void smoothSphere(int seg, const Vec3& col) {
    for (int face = 0; face < 6; face++) {
      uint16_t base = (uint16_t)d_.verts.size();
      for (int j = 0; j <= seg; j++)
        for (int i = 0; i <= seg; i++) {
          double u = -1.0 + 2.0 * i / seg, v = -1.0 + 2.0 * j / seg;
          Vec3 p = toF(cubeFaceDir(face, u, v));
          push(p, p, col);
        }
      auto idx = [&](int i, int j) { return (uint16_t)(base + j * (seg + 1) + i); };
      const Vertex &v00 = d_.verts[idx(0, 0)], &v10 = d_.verts[idx(1, 0)], &v01 = d_.verts[idx(0, 1)];
      Vec3 p00(v00.px, v00.py, v00.pz), p10(v10.px, v10.py, v10.pz), p01(v01.px, v01.py, v01.pz);
      bool flip = dot(cross(p10 - p00, p01 - p00), p00) < 0.0f;
      for (int j = 0; j < seg; j++)
        for (int i = 0; i < seg; i++) {
          uint16_t a0 = idx(i, j), b0 = idx(i + 1, j), c0 = idx(i, j + 1), d0 = idx(i + 1, j + 1);
          if (!flip) { addIdx(a0, b0, c0); addIdx(b0, d0, c0); }
          else { addIdx(a0, c0, b0); addIdx(b0, c0, d0); }
        }
    }
  }

 private:
  void push(const Vec3& p, const Vec3& n, const Vec3& c) {
    Vertex v;
    v.px = p.x; v.py = p.y; v.pz = p.z;
    v.nx = n.x; v.ny = n.y; v.nz = n.z;
    v.r = c.x; v.g = c.y; v.b = c.z;
    d_.verts.push_back(v);
  }
  void addIdx(uint16_t a, uint16_t b, uint16_t c) {
    d_.indices.push_back(a);
    d_.indices.push_back(b);
    d_.indices.push_back(c);
  }
  MeshData& d_;
};

}  // namespace

void buildPrefabMesh(int id, MeshData& out) {
  out.verts.clear();
  out.indices.clear();
  Builder b(out);
  const Vec3 O(0, 0, 0);
  switch (id) {
    case MESH_TREE:
      b.cone(O, Vec3(0, 2.4f, 0), 0.28f, 0.2f, 6, Vec3(0.38f, 0.27f, 0.16f));
      b.sphere(Vec3(0, 3.4f, 0), Vec3(1.5f, 1.4f, 1.5f), 8, 6, T(0.95f, 0.95f, 0.95f));
      b.sphere(Vec3(0.7f, 3.9f, 0.3f), Vec3(0.9f, 0.8f, 0.9f), 7, 5, T(1.0f, 1.0f, 1.0f));
      break;
    case MESH_CACTUS:
      b.cone(O, Vec3(0, 3.4f, 0), 0.38f, 0.32f, 7, T(0.95f, 0.95f, 0.95f));
      b.box(Vec3(0.65f, 1.5f, 0), Vec3(0.45f, 0.17f, 0.17f), T(0.9f, 0.9f, 0.9f));
      b.cone(Vec3(0.9f, 1.5f, 0), Vec3(0.9f, 2.7f, 0), 0.2f, 0.17f, 6, T(0.95f, 0.95f, 0.95f));
      b.box(Vec3(-0.6f, 1.1f, 0), Vec3(0.4f, 0.15f, 0.15f), T(0.9f, 0.9f, 0.9f));
      b.cone(Vec3(-0.85f, 1.1f, 0), Vec3(-0.85f, 2.0f, 0), 0.18f, 0.15f, 6, T(0.95f, 0.95f, 0.95f));
      break;
    case MESH_SPIRE:
      b.cone(O, Vec3(0, 4.6f, 0), 0.9f, 0.0f, 6, T(1.0f, 1.0f, 1.0f));
      b.cone(Vec3(0.9f, 0, 0.5f), Vec3(1.0f, 2.6f, 0.4f), 0.5f, 0.0f, 5, T(0.9f, 0.9f, 0.9f));
      b.cone(Vec3(-0.7f, 0, -0.6f), Vec3(-0.9f, 3.2f, -0.5f), 0.55f, 0.0f, 5, T(0.95f, 0.95f, 0.95f));
      break;
    case MESH_MUSHROOM:
      b.cone(O, Vec3(0, 2.1f, 0), 0.3f, 0.22f, 6, Vec3(0.88f, 0.82f, 0.72f));
      b.sphere(Vec3(0, 2.3f, 0), Vec3(1.6f, 0.75f, 1.6f), 8, 5, T(1.0f, 1.0f, 1.0f));
      break;
    case MESH_SPIKE:
      b.cone(O, Vec3(0, 3.4f, 0), 0.7f, 0.0f, 5, Vec3(0.14f, 0.12f, 0.12f));
      b.cone(Vec3(0.7f, 0, 0.3f), Vec3(0.9f, 1.8f, 0.2f), 0.4f, 0.0f, 5, Vec3(0.16f, 0.13f, 0.13f));
      b.cone(Vec3(0, 2.7f, 0), Vec3(0, 3.4f, 0), 0.14f, 0.0f, 5, Vec3(2.0f, 1.2f, 0.5f));
      break;
    case MESH_BUSH:
      b.sphere(Vec3(0, 0.55f, 0), Vec3(0.9f, 0.6f, 0.9f), 7, 5, T(1.0f, 1.0f, 1.0f));
      b.sphere(Vec3(0.6f, 0.4f, 0.3f), Vec3(0.6f, 0.45f, 0.6f), 6, 4, T(0.9f, 0.9f, 0.9f));
      b.sphere(Vec3(-0.5f, 0.4f, -0.3f), Vec3(0.55f, 0.4f, 0.55f), 6, 4, T(0.95f, 0.95f, 0.95f));
      break;
    case MESH_ROCK:
      b.sphere(Vec3(0, 0.6f, 0), Vec3(1.2f, 0.8f, 1.0f), 6, 4, T(1.0f, 1.0f, 1.0f));
      b.sphere(Vec3(0.9f, 0.3f, 0.4f), Vec3(0.6f, 0.4f, 0.5f), 5, 4, T(0.85f, 0.85f, 0.85f));
      break;
    case MESH_RES_FERRITE:
      b.sphere(Vec3(0, 0.8f, 0), Vec3(1.1f, 0.95f, 1.0f), 6, 5, Vec3(0.58f, 0.50f, 0.46f));
      b.sphere(Vec3(0.9f, 0.45f, 0.5f), Vec3(0.6f, 0.5f, 0.55f), 5, 4, Vec3(0.50f, 0.43f, 0.40f));
      b.sphere(Vec3(0.2f, 1.55f, 0.4f), Vec3(0.22f, 0.2f, 0.22f), 5, 4, Vec3(0.95f, 0.5f, 0.2f));
      b.sphere(Vec3(0.95f, 0.95f, -0.1f), Vec3(0.2f, 0.18f, 0.2f), 5, 4, Vec3(0.95f, 0.5f, 0.2f));
      b.sphere(Vec3(-0.7f, 1.2f, 0.5f), Vec3(0.18f, 0.18f, 0.18f), 5, 4, Vec3(0.95f, 0.5f, 0.2f));
      break;
    case MESH_RES_CARBON:
      b.sphere(Vec3(0, 0.35f, 0), Vec3(0.5f, 0.35f, 0.5f), 6, 4, Vec3(0.08f, 0.09f, 0.08f));
      for (int i = 0; i < 6; i++) {
        float a = (float)i * kPi / 3.0f;
        b.cone(Vec3(std::cos(a) * 0.2f, 0.2f, std::sin(a) * 0.2f),
               Vec3(std::cos(a) * 1.0f, 1.6f + 0.15f * (float)(i % 2), std::sin(a) * 1.0f), 0.14f, 0.0f, 5,
               T(0.9f, 0.9f, 0.9f));
      }
      break;
    case MESH_RES_OXYGEN:
      b.cone(O, Vec3(0, 1.2f, 0), 0.12f, 0.09f, 6, Vec3(0.25f, 0.55f, 0.30f));
      b.sphere(Vec3(0, 1.8f, 0), Vec3(0.7f, 0.7f, 0.7f), 8, 6, Vec3(1.3f, 1.9f, 1.8f));
      b.cone(Vec3(0.5f, 0, 0.2f), Vec3(0.6f, 0.8f, 0.2f), 0.08f, 0.06f, 5, Vec3(0.25f, 0.55f, 0.30f));
      b.sphere(Vec3(0.6f, 1.1f, 0.2f), Vec3(0.35f, 0.35f, 0.35f), 6, 5, Vec3(1.2f, 1.8f, 1.7f));
      break;
    case MESH_RES_SODIUM:
      b.sphere(Vec3(0, 0.2f, 0), Vec3(0.9f, 0.3f, 0.9f), 6, 4, Vec3(0.55f, 0.50f, 0.45f));
      b.cone(Vec3(0, 0.1f, 0), Vec3(0.2f, 2.2f, 0.1f), 0.4f, 0.0f, 5, Vec3(1.5f, 1.1f, 0.4f));
      b.cone(Vec3(0.6f, 0.1f, 0.2f), Vec3(1.0f, 1.5f, 0.3f), 0.3f, 0.0f, 5, Vec3(1.45f, 1.05f, 0.35f));
      b.cone(Vec3(-0.5f, 0.1f, -0.3f), Vec3(-0.9f, 1.3f, -0.5f), 0.28f, 0.0f, 5, Vec3(1.4f, 1.0f, 0.35f));
      break;
    case MESH_FAUNA:
      b.sphere(Vec3(0, 0.95f, 0), Vec3(0.45f, 0.5f, 0.85f), 8, 6, T(1.0f, 1.0f, 1.0f));
      b.sphere(Vec3(0, 1.25f, -0.95f), Vec3(0.3f, 0.3f, 0.35f), 6, 5, T(0.9f, 0.9f, 0.9f));
      b.sphere(Vec3(0.12f, 1.32f, -1.22f), Vec3(0.07f, 0.07f, 0.07f), 4, 3, Vec3(0.05f, 0.05f, 0.05f));
      b.sphere(Vec3(-0.12f, 1.32f, -1.22f), Vec3(0.07f, 0.07f, 0.07f), 4, 3, Vec3(0.05f, 0.05f, 0.05f));
      for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
          b.cone(Vec3(0.25f * (float)sx, 0, 0.4f * (float)sz), Vec3(0.25f * (float)sx, 0.75f, 0.4f * (float)sz), 0.09f,
                 0.09f, 5, Vec3(0.2f, 0.18f, 0.16f));
      b.cone(Vec3(0, 0.95f, 0.7f), Vec3(0, 1.3f, 1.6f), 0.18f, 0.02f, 5, T(0.8f, 0.8f, 0.8f));
      break;
    case MESH_MONOLITH:
      b.box(Vec3(0, 0.25f, 0), Vec3(2.2f, 0.25f, 1.4f), Vec3(0.2f, 0.2f, 0.24f));
      b.box(Vec3(0, 6.25f, 0), Vec3(1.0f, 6.0f, 0.4f), Vec3(0.10f, 0.11f, 0.15f));
      b.box(Vec3(0, 6.5f, -0.41f), Vec3(0.15f, 3.5f, 0.02f), Vec3(0.9f, 1.9f, 2.0f));
      b.box(Vec3(0.5f, 4.0f, -0.41f), Vec3(0.3f, 0.1f, 0.02f), Vec3(0.9f, 1.9f, 2.0f));
      b.box(Vec3(-0.5f, 8.0f, -0.41f), Vec3(0.3f, 0.1f, 0.02f), Vec3(0.9f, 1.9f, 2.0f));
      break;
    case MESH_OUTPOST:
      b.box(Vec3(0, 0.2f, 0), Vec3(7, 0.2f, 6), Vec3(0.40f, 0.42f, 0.45f));
      b.box(Vec3(-3, 1.9f, 0), Vec3(2.6f, 1.7f, 2.6f), Vec3(0.72f, 0.74f, 0.78f));
      b.box(Vec3(-3, 3.7f, 0), Vec3(2.9f, 0.15f, 2.9f), Vec3(0.35f, 0.37f, 0.42f));
      b.box(Vec3(4, 1.5f, -2), Vec3(2, 1.3f, 2), Vec3(0.65f, 0.68f, 0.72f));
      b.box(Vec3(-3, 2.2f, -2.62f), Vec3(1.6f, 0.5f, 0.03f), Vec3(1.6f, 1.5f, 1.0f));
      b.box(Vec3(4, 3.3f, -2), Vec3(1.8f, 0.08f, 1.4f), Vec3(0.10f, 0.20f, 0.40f));
      b.cone(Vec3(0.5f, 0.4f, 2), Vec3(0.5f, 9, 2), 0.18f, 0.1f, 6, Vec3(0.60f, 0.62f, 0.66f));
      b.sphere(Vec3(0.5f, 9.2f, 2), Vec3(0.3f, 0.3f, 0.3f), 6, 4, Vec3(2.0f, 0.4f, 0.3f));
      break;
    case MESH_WRECK:
      b.cone(Vec3(0, 1.6f, -6), Vec3(0, 2.6f, 6), 2.2f, 1.5f, 8, Vec3(0.30f, 0.28f, 0.27f));
      b.box(Vec3(-4, 1.6f, 1), Vec3(3, 0.12f, 1.4f), Vec3(0.28f, 0.27f, 0.27f));
      b.box(Vec3(3.5f, 0.6f, 2), Vec3(1.2f, 0.15f, 2.5f), Vec3(0.25f, 0.24f, 0.24f));
      b.box(Vec3(-2, 0.4f, -5), Vec3(0.8f, 0.4f, 0.6f), Vec3(0.22f, 0.21f, 0.21f));
      b.sphere(Vec3(0, 1.2f, -4.5f), Vec3(2.0f, 0.5f, 1.6f), 7, 4, Vec3(0.08f, 0.07f, 0.07f));
      b.sphere(Vec3(1.0f, 0.5f, -1.0f), Vec3(0.25f, 0.25f, 0.25f), 5, 4, Vec3(2.0f, 0.9f, 0.4f));
      break;
    case MESH_BEACON:
      b.box(Vec3(0, 0.4f, 0), Vec3(1.2f, 0.4f, 1.2f), Vec3(0.30f, 0.32f, 0.36f));
      b.cone(Vec3(0, 0.8f, 0), Vec3(0, 9, 0), 0.35f, 0.2f, 7, Vec3(0.60f, 0.62f, 0.66f));
      b.sphere(Vec3(0, 9.4f, 0), Vec3(0.9f, 0.9f, 0.9f), 8, 6, Vec3(1.3f, 2.0f, 1.8f));
      break;
    case MESH_SHIP: {
      const Vec3 hull(0.78f, 0.80f, 0.85f);
      b.cone(Vec3(0, 0.25f, -4.2f), Vec3(0, 0.35f, 2.8f), 0.05f, 1.0f, 8, hull);
      b.box(Vec3(0, 0.3f, 3.0f), Vec3(0.95f, 0.5f, 0.55f), Vec3(0.35f, 0.37f, 0.42f));
      for (int s = -1; s <= 1; s += 2) {
        float x = (float)s;
        Vec3 w[8] = {Vec3(x * 0.8f, 0.10f, -0.9f), Vec3(x * 4.4f, 0.10f, 1.9f), Vec3(x * 4.4f, 0.10f, 2.5f),
                     Vec3(x * 0.8f, 0.10f, 2.3f),  Vec3(x * 0.8f, 0.28f, -0.9f), Vec3(x * 4.4f, 0.28f, 1.9f),
                     Vec3(x * 4.4f, 0.28f, 2.5f),  Vec3(x * 0.8f, 0.28f, 2.3f)};
        b.hexa(w, T(0.95f, 0.95f, 0.95f));
        b.sphere(Vec3(x * 0.5f, 0.3f, 3.6f), Vec3(0.4f, 0.4f, 0.25f), 6, 4, Vec3(2.0f, 1.5f, 1.0f));
      }
      b.sphere(Vec3(0, 0.75f, -1.3f), Vec3(0.55f, 0.4f, 1.0f), 8, 6, Vec3(0.25f, 0.55f, 0.80f));
      b.box(Vec3(0, 1.1f, 2.4f), Vec3(0.07f, 0.6f, 0.6f), T(0.9f, 0.9f, 0.9f));
      break;
    }
    case MESH_PLAYER:
      // Astronaut (feet at the origin, facing -Z). Legs are a separate mesh so they can swing.
      b.box(Vec3(0, 1.1f, 0), Vec3(0.28f, 0.35f, 0.17f), Vec3(0.86f, 0.87f, 0.91f));
      b.box(Vec3(0, 0.74f, 0), Vec3(0.25f, 0.10f, 0.15f), Vec3(0.60f, 0.62f, 0.68f));
      b.sphere(Vec3(0, 1.62f, 0), Vec3(0.21f, 0.23f, 0.22f), 8, 6, Vec3(0.88f, 0.90f, 0.94f));
      b.sphere(Vec3(0, 1.62f, -0.10f), Vec3(0.17f, 0.14f, 0.13f), 8, 5, Vec3(0.4f, 1.4f, 1.8f));
      b.box(Vec3(0, 1.15f, 0.27f), Vec3(0.22f, 0.33f, 0.10f), T(1.0f, 1.0f, 1.0f));
      b.cone(Vec3(-0.12f, 0.82f, 0.30f), Vec3(-0.12f, 0.66f, 0.30f), 0.05f, 0.08f, 6, Vec3(0.25f, 0.25f, 0.28f));
      b.cone(Vec3(0.12f, 0.82f, 0.30f), Vec3(0.12f, 0.66f, 0.30f), 0.05f, 0.08f, 6, Vec3(0.25f, 0.25f, 0.28f));
      b.box(Vec3(-0.37f, 1.08f, -0.04f), Vec3(0.08f, 0.28f, 0.08f), Vec3(0.80f, 0.82f, 0.86f));
      b.box(Vec3(0.37f, 1.08f, -0.04f), Vec3(0.08f, 0.28f, 0.08f), Vec3(0.80f, 0.82f, 0.86f));
      b.box(Vec3(0, 1.25f, -0.175f), Vec3(0.12f, 0.08f, 0.01f), T(1.0f, 1.0f, 1.0f));
      break;
    case MESH_PLAYER_LEG:
      // Single leg hanging down from a hip pivot at the origin.
      b.box(Vec3(0, -0.38f, 0), Vec3(0.10f, 0.38f, 0.11f), Vec3(0.70f, 0.72f, 0.78f));
      b.box(Vec3(0, -0.78f, -0.05f), Vec3(0.11f, 0.06f, 0.16f), Vec3(0.18f, 0.18f, 0.20f));
      break;
    case MESH_CUBE: b.box(O, Vec3(0.5f, 0.5f, 0.5f), Vec3(-1, -1, -1)); break;
    case MESH_CYLINDER: b.cone(O, Vec3(0, 1, 0), 1.0f, 1.0f, 12, Vec3(-1, -1, -1)); break;
    case MESH_SPHERE: b.smoothSphere(32, Vec3(-1, -1, -1)); break;
    default: break;
  }
}

}  // namespace sg
