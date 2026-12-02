#include "terrain.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace sg {

Vec3d cubeFaceDir(int face, double u, double v) {
  const double a = std::tan(u * kPiD * 0.25);
  const double b = std::tan(v * kPiD * 0.25);
  Vec3d d;
  switch (face) {
    case 0: d = Vec3d(1.0, b, -a); break;
    case 1: d = Vec3d(-1.0, b, a); break;
    case 2: d = Vec3d(a, 1.0, -b); break;
    case 3: d = Vec3d(a, -1.0, b); break;
    case 4: d = Vec3d(a, b, 1.0); break;
    default: d = Vec3d(-a, b, -1.0); break;
  }
  return normalize(d);
}

Vec3d patchCenterDir(const PatchKey& k) {
  const double inv = 1.0 / (double)(1 << k.depth);
  const double u = -1.0 + (2.0 * k.ix + 1.0) * inv;
  const double v = -1.0 + (2.0 * k.iy + 1.0) * inv;
  return cubeFaceDir(k.face, u, v);
}

void buildPatchMesh(const PlanetParams& p, const PatchKey& k, MeshData& out) {
  constexpr int N = 16;       // quads per patch edge
  constexpr int G = N + 3;    // sample grid with a one-sample border for normals
  constexpr int V = N + 1;    // vertices per edge
  const double R = p.radius;
  const double inv = 1.0 / (double)(1 << k.depth);
  const double u0 = -1.0 + 2.0 * k.ix * inv, u1 = u0 + 2.0 * inv;
  const double v0 = -1.0 + 2.0 * k.iy * inv, v1 = v0 + 2.0 * inv;
  const Vec3d cdir = cubeFaceDir(k.face, 0.5 * (u0 + u1), 0.5 * (v0 + v1));
  const Vec3d origin = cdir * R;

  Vec3d pos[G * G];
  Vec3d dirs[G * G];
  float hts[G * G];
  for (int j = 0; j < G; j++) {
    for (int i = 0; i < G; i++) {
      double u = u0 + (u1 - u0) * ((double)(i - 1) / (double)N);
      double v = v0 + (v1 - v0) * ((double)(j - 1) / (double)N);
      Vec3d d = cubeFaceDir(k.face, u, v);
      float h = terrainHeight(p, d);
      dirs[j * G + i] = d;
      hts[j * G + i] = h;
      pos[j * G + i] = d * (R + (double)h);
    }
  }

  out.verts.clear();
  out.indices.clear();
  out.verts.reserve(V * V + 4 * V);
  out.indices.reserve(N * N * 6 + 4 * N * 12);

  for (int gj = 0; gj < V; gj++) {
    for (int gi = 0; gi < V; gi++) {
      const int i = gi + 1, j = gj + 1;
      Vec3d pl = pos[j * G + i - 1], pr = pos[j * G + i + 1];
      Vec3d pd = pos[(j - 1) * G + i], pu = pos[(j + 1) * G + i];
      Vec3d d = dirs[j * G + i];
      Vec3d nn = normalize(cross(pr - pl, pu - pd));
      if (dot(nn, d) < 0.0) nn = -nn;
      float slope = 1.0f - (float)dot(nn, d);
      Vec3 col = terrainAlbedo(p, hts[j * G + i], slope, d);
      Vec3d rel = pos[j * G + i] - origin;
      Vertex vt;
      vt.px = (float)rel.x; vt.py = (float)rel.y; vt.pz = (float)rel.z;
      vt.nx = (float)nn.x; vt.ny = (float)nn.y; vt.nz = (float)nn.z;
      vt.r = col.x; vt.g = col.y; vt.b = col.z;
      out.verts.push_back(vt);
    }
  }

  // Decide the winding once so all triangles face outwards.
  Vec3d p00 = pos[1 * G + 1], p10 = pos[1 * G + 2], p01 = pos[2 * G + 1];
  const bool flip = dot(cross(p10 - p00, p01 - p00), cdir) < 0.0;
  auto tri = [&](int a, int b, int c) {
    out.indices.push_back((uint16_t)a);
    out.indices.push_back((uint16_t)b);
    out.indices.push_back((uint16_t)c);
  };
  for (int gj = 0; gj < N; gj++) {
    for (int gi = 0; gi < N; gi++) {
      int a = gj * V + gi, b = a + 1, c = a + V, d = c + 1;
      if (!flip) { tri(a, b, c); tri(b, d, c); }
      else { tri(a, c, b); tri(b, c, d); }
    }
  }

  // Skirts hide cracks between neighbouring patches of different LOD levels.
  const double sd = R * (kPiD * 0.5) * inv * 0.06 + 0.5;
  for (int edge = 0; edge < 4; edge++) {
    int e[V], s[V];
    for (int t = 0; t < V; t++) {
      int gi = 0, gj = 0;
      if (edge == 0) { gi = t; gj = 0; }
      else if (edge == 1) { gi = t; gj = N; }
      else if (edge == 2) { gi = 0; gj = t; }
      else { gi = N; gj = t; }
      e[t] = gj * V + gi;
      Vertex sv = out.verts[(size_t)e[t]];
      Vec3d d = dirs[(gj + 1) * G + (gi + 1)];
      sv.px -= (float)(d.x * sd);
      sv.py -= (float)(d.y * sd);
      sv.pz -= (float)(d.z * sd);
      s[t] = (int)out.verts.size();
      out.verts.push_back(sv);
    }
    for (int t = 0; t < N; t++) {
      int a = e[t], b = e[t + 1], c = s[t], d = s[t + 1];
      tri(a, b, c); tri(b, d, c);
      tri(a, c, b); tri(b, c, d);
    }
  }
}

// ------------------------------------------------------------------ TerrainLOD

TerrainLOD::TerrainLOD(const PlanetParams& p, MeshUploader* uploader)
    : params_(p), uploader_(uploader) {
  double target = (double)p.radius * (kPiD * 0.5) / 20.0;
  int d = (int)std::ceil(std::log2(std::max(target, 1.0)));
  maxDepth_ = std::max(3, std::min(10, d));
  minDepth_ = 2;
}

TerrainLOD::~TerrainLOD() { releaseAll(); }

void TerrainLOD::releaseAll() {
  for (auto& kv : patches_) uploader_->releasePatch(kv.second.gpu);
  patches_.clear();
  draws_.clear();
  requests_.clear();
  baseReady_ = false;
}

TerrainLOD::Patch* TerrainLOD::find(const PatchKey& k) {
  auto it = patches_.find(pack(k));
  return it == patches_.end() ? nullptr : &it->second;
}

TerrainLOD::Patch* TerrainLOD::build(const PatchKey& k, uint32_t frame) {
  MeshData md;
  buildPatchMesh(params_, k, md);
  Patch p;
  int idx = 0;
  p.gpu = uploader_->uploadPatch(md, &idx);
  p.indexCount = idx;
  p.lastFrame = frame;
  Vec3d cdir = patchCenterDir(k);
  p.origin = cdir * (double)params_.radius;
  p.up = toF(cdir);
  p.depth = k.depth;
  auto res = patches_.emplace(pack(k), p);
  return &res.first->second;
}

bool TerrainLOD::nodeCulled(const PatchKey& k, bool useFrustum) const {
  const double R = params_.radius, amp = params_.amplitude;
  const Vec3d cdir = patchCenterDir(k);
  const double span = (kPiD * 0.5) / (double)(1 << k.depth);
  const double ang = std::acos(clampd(dot(cdir, camDir_), -1.0, 1.0));
  const double Ro = std::max(R - 1.5 * amp, 0.2 * R);
  const double hor = camR_ > Ro ? std::acos(Ro / camR_) : kPiD;
  const double hor2 = std::acos(clampd(Ro / (R + amp), -1.0, 1.0));
  if (ang - span * 0.75 > hor + hor2) return true;
  if (useFrustum) {
    Vec3 rel = toF(cdir * R - cam_);
    float rad = (float)(R * span * 0.75 + amp * 1.3);
    if (!fr_.sphereVisible(rel, rad)) return true;
  }
  return false;
}

void TerrainLOD::drawPatch(Patch* p, uint32_t frame) {
  if (!p || p->drawnFrame == frame) return;
  p->drawnFrame = frame;
  PatchDraw d;
  d.gpu = p->gpu;
  d.indexCount = p->indexCount;
  d.origin = p->origin;
  d.up = p->up;
  draws_.push_back(d);
}

void TerrainLOD::visit(const PatchKey& k, uint32_t frame, Patch* fallback) {
  const bool base = k.depth <= minDepth_;
  if (nodeCulled(k, !base)) return;
  const double R = params_.radius;
  const Vec3d cdir = patchCenterDir(k);
  const Vec3d origin = cdir * R;
  const double size = R * (kPiD * 0.5) / (double)(1 << k.depth);

  Patch* self = find(k);
  if (self) self->lastFrame = frame;
  double dist = length(origin - cam_) - size * 0.35;
  if (dist < 0.0) dist = 0.0;

  const bool wantSplit = k.depth < maxDepth_ && (k.depth < minDepth_ || dist < size * 1.9);
  if (wantSplit) {
    PatchKey ch[4];
    for (int q = 0; q < 4; q++) ch[q] = PatchKey{k.face, k.depth + 1, k.ix * 2 + (q & 1), k.iy * 2 + (q >> 1)};
    if (k.depth < minDepth_) {
      // Levels above the base level are never drawn themselves.
      for (int q = 0; q < 4; q++) visit(ch[q], frame, fallback);
      return;
    }
    bool allReady = true;
    for (int q = 0; q < 4; q++) {
      if (nodeCulled(ch[q], true)) continue;
      Patch* c = find(ch[q]);
      if (!c) {
        allReady = false;
        Vec3d co = patchCenterDir(ch[q]) * R;
        requests_.push_back(std::make_pair(length(co - cam_), ch[q]));
      } else {
        c->lastFrame = frame;
      }
    }
    if (allReady) {
      for (int q = 0; q < 4; q++) visit(ch[q], frame, self ? self : fallback);
      return;
    }
  }

  if (!self) {
    if (base) baseMissing_ = true;
    requests_.push_back(std::make_pair(base ? (-1.0e9 + dist) : dist, k));
    drawPatch(fallback, frame);
    return;
  }
  drawPatch(self, frame);
}

void TerrainLOD::update(const Vec3d& camLocal, const Frustum& fr, double budgetMs, uint32_t frame) {
  cam_ = camLocal;
  camR_ = length(camLocal);
  camDir_ = camR_ > 1e-6 ? camLocal / camR_ : Vec3d(0, 1, 0);
  fr_ = fr;
  draws_.clear();
  requests_.clear();
  baseMissing_ = false;

  for (int face = 0; face < 6; face++) visit(PatchKey{face, 0, 0, 0}, frame, nullptr);
  baseReady_ = !baseMissing_;

  std::sort(requests_.begin(), requests_.end(),
            [](const std::pair<double, PatchKey>& a, const std::pair<double, PatchKey>& b) {
              return a.first < b.first;
            });
  const auto t0 = std::chrono::steady_clock::now();
  int built = 0;
  for (size_t i = 0; i < requests_.size(); i++) {
    if (find(requests_[i].second)) continue;
    build(requests_[i].second, frame);
    built++;
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (built >= 12 || ms > budgetMs) break;
  }

  // Evict patches that have not been touched for a while.
  if ((frame & 15u) == 0u) {
    const uint32_t maxAge = patches_.size() > 1500 ? 60u : 300u;
    for (auto it = patches_.begin(); it != patches_.end();) {
      if (it->second.depth > minDepth_ && frame - it->second.lastFrame > maxAge) {
        uploader_->releasePatch(it->second.gpu);
        it = patches_.erase(it);
      } else {
        ++it;
      }
    }
  }
}

}  // namespace sg
