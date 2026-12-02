#pragma once
// 2D heads-up display: status bars, markers, toasts, inventory panel and the
// on-screen touch controls. Text uses an embedded 5x7 bitmap font atlas.
#include <GLES3/gl3.h>

#include <string>
#include <vector>

#include "../game/game.h"
#include "../platform/touch.h"

namespace sg {

class Hud {
 public:
  bool init();
  void shutdown();
  void render(Game& g, TouchController& tc, int w, int h, float ui);
  // Returns the inventory slot under (x, y), -2 for the close button, -1 otherwise.
  int inventorySlotAt(float x, float y) const;

 private:
  struct HV {
    float x, y, u, v, r, g, b, a;
  };
  struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
  };

  void begin(int w, int h);
  void flush();
  void rect(float x, float y, float w, float h, const Vec3& c, float a);
  void circle(float cx, float cy, float r, const Vec3& c, float a);
  void ring(float cx, float cy, float r, float thick, const Vec3& c, float a);
  void line(float x0, float y0, float x1, float y1, float thick, const Vec3& c, float a);
  void text(const std::string& s, float x, float y, int scale, const Vec3& c, float a, int align = 0);
  float textWidth(const std::string& s, int scale) const;
  void bar(float x, float y, float w, float h, float frac, const Vec3& c, const char* label, int fs);
  void marker(Game& g, const Vec3d& world, const std::string& label, const Vec3& c, float minDist);
  void layoutPanel(int w, int h);

  GLuint prog_ = 0, vao_ = 0, vbo_ = 0, tex_ = 0;
  GLint uScreen_ = -1, uTex_ = -1;
  std::vector<HV> verts_;
  int sw_ = 1, sh_ = 1;
  float ui_ = 1.0f;
  int fs_ = 2;
  Rect panel_, close_, slotRects_[kSlots];
  bool panelValid_ = false;
};

}  // namespace sg
