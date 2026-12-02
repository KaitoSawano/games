#pragma once
// Chunked planetary terrain: a cube-sphere quadtree whose leaves are small
// height-displaced patches. Patch meshes are generated on demand on the CPU
// (time-budgeted per frame) and uploaded through the MeshUploader interface so
// this code stays independent from OpenGL and can be unit-tested on a host PC.
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../core/mathx.h"
#include "universe.h"

namespace sg {

struct Vertex {
  float px, py, pz;
  float nx, ny, nz;
  float r, g, b;
};

struct MeshData {
  std::vector<Vertex> verts;
  std::vector<uint16_t> indices;
};

struct PatchKey {
  int face, depth, ix, iy;
};

// Maps a cube face and (u, v) in [-1, 1] to a unit direction (equal-angle warp).
Vec3d cubeFaceDir(int face, double u, double v);
Vec3d patchCenterDir(const PatchKey& k);
// Builds the mesh for a patch; positions are relative to centerDir * radius.
void buildPatchMesh(const PlanetParams& p, const PatchKey& k, MeshData& out);

class MeshUploader {
 public:
  virtual ~MeshUploader() {}
  virtual uint32_t uploadPatch(const MeshData& m, int* indexCount) = 0;
  virtual void releasePatch(uint32_t handle) = 0;
};

struct PatchDraw {
  uint32_t gpu;
  int indexCount;
  Vec3d origin;  // planet-local origin of the patch mesh
  Vec3 up;
};

class TerrainLOD {
 public:
  TerrainLOD(const PlanetParams& p, MeshUploader* uploader);
  ~TerrainLOD();
  TerrainLOD(const TerrainLOD&) = delete;
  TerrainLOD& operator=(const TerrainLOD&) = delete;

  // camLocal: camera position relative to the planet centre.
  // fr: frustum in camera-relative space. budgetMs: mesh generation budget.
  void update(const Vec3d& camLocal, const Frustum& fr, double budgetMs, uint32_t frame);
  void releaseAll();

  const std::vector<PatchDraw>& visible() const { return draws_; }
  bool baseReady() const { return baseReady_; }
  size_t patchCount() const { return patches_.size(); }
  int maxDepth() const { return maxDepth_; }

 private:
  struct Patch {
    uint32_t gpu = 0;
    int indexCount = 0;
    uint32_t lastFrame = 0;
    uint32_t drawnFrame = 0xFFFFFFFFu;
    Vec3d origin;
    Vec3 up;
    int depth = 0;
  };

  static uint64_t pack(const PatchKey& k) {
    return ((uint64_t)k.face << 56) | ((uint64_t)k.depth << 48) | ((uint64_t)k.ix << 24) | (uint64_t)k.iy;
  }
  Patch* find(const PatchKey& k);
  Patch* build(const PatchKey& k, uint32_t frame);
  bool nodeCulled(const PatchKey& k, bool useFrustum) const;
  void visit(const PatchKey& k, uint32_t frame, Patch* fallback);
  void drawPatch(Patch* p, uint32_t frame);

  PlanetParams params_;
  MeshUploader* uploader_;
  int maxDepth_;
  int minDepth_;
  std::unordered_map<uint64_t, Patch> patches_;
  std::vector<std::pair<double, PatchKey>> requests_;
  std::vector<PatchDraw> draws_;
  bool baseReady_ = false;
  bool baseMissing_ = false;

  // Per-update camera context.
  Vec3d cam_;
  double camR_ = 0;
  Vec3d camDir_;
  Frustum fr_;
};

}  // namespace sg
