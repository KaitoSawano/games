#pragma once
// OpenGL ES 3.0 renderer for the 3D scene (sky, terrain, planets, entities, ship,
// transparent effects). All world geometry is drawn camera-relative so that
// positions stay precise even hundreds of kilometres from the system origin.
#include <GLES3/gl3.h>

#include <string>
#include <vector>

#include "../game/game.h"

namespace sg {

class Renderer : public MeshUploader {
 public:
  bool init();
  void shutdown();
  void render(Game& g, int w, int h);

  uint32_t uploadPatch(const MeshData& m, int* indexCount) override;
  void releasePatch(uint32_t handle) override;

 private:
  struct GpuMesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    int count = 0;
  };
  struct LitLoc {
    GLuint id = 0;
    GLint vp = -1, model = -1, sunDir = -1, sunColor = -1, ambient = -1, fogColor = -1, fogDensity = -1;
    GLint tint = -1, emissive = -1, alpha = -1, spec = -1;
  };
  struct FlatLoc {
    GLuint id = 0;
    GLint vp = -1, model = -1, color = -1, alpha = -1, grad = -1;
  };
  struct AtmoLoc {
    GLuint id = 0;
    GLint vp = -1, model = -1, color = -1, strength = -1, sunDir = -1;
  };
  struct SkyLoc {
    GLuint id = 0;
    GLint right = -1, up = -1, fwd = -1, tanX = -1, tanY = -1, planetUp = -1, sunDir = -1, atmo = -1, day = -1;
    GLint horizon = -1, zenith = -1, sunset = -1, sunColor = -1, sunAng = -1, nebula = -1, warp = -1, time = -1;
  };
  struct StarLoc {
    GLuint id = 0;
    GLint vp = -1, screen = -1, fade = -1;
  };
  struct CloudLoc {
    GLuint id = 0;
    GLint vp = -1, model = -1, sunDir = -1, color = -1, cover = -1, time = -1;
  };
  struct PointLoc {
    GLuint id = 0;
    GLint vp = -1, scale = -1;
  };

  GpuMesh makeMesh(const MeshData& m);
  void destroyMesh(GpuMesh& m);
  GLuint buildProgram(const char* vs, const char* fs);
  void drawMesh(const GpuMesh& m, const Mat4& model, const Vec3& tint, float emissive, float alpha, float spec);
  void drawSky(Game& g, float aspect, int w, int h, const Mat4& skyVP);
  void buildSkyBuffers(const Game& g);
  void drawPlayer(Game& g);
  void drawPlanet(Game& g, int i);
  void drawEntities(Game& g, int i);
  void drawShip(Game& g);
  void drawTransparent(Game& g, const Mat4& vp, int w, int h);
  void setLitFrame(Game& g, const Mat4& vp);

  LitLoc lit_;
  FlatLoc flat_;
  AtmoLoc atmo_;
  SkyLoc sky_;
  PointLoc point_;
  StarLoc star_;
  CloudLoc cloud_;
  StarLoc galaxy_;
  GLuint starVao_ = 0, starVbo_ = 0, galaxyVao_ = 0, galaxyVbo_ = 0;
  int starCount_ = 0, galaxyCount_ = 0;
  uint32_t starVersion_ = 0;
  GpuMesh prefab_[MESH_COUNT];
  std::vector<GpuMesh> patches_;
  std::vector<size_t> freePatchSlots_;
  GLuint emptyVao_ = 0;
  GLuint pointVao_ = 0, pointVbo_ = 0;
  bool ready_ = false;
};

}  // namespace sg
