#include "hud.h"

#include <cmath>
#include <cstdio>

#include "../platform/log.h"

namespace sg {

namespace {

// Classic 5x7 bitmap font, ASCII 32..126, one byte per column (bit 0 = top row).
const unsigned char kFont[95 * 5] = {
    0x00,0x00,0x00,0x00,0x00, 0x00,0x00,0x5F,0x00,0x00, 0x00,0x07,0x00,0x07,0x00, 0x14,0x7F,0x14,0x7F,0x14,
    0x24,0x2A,0x7F,0x2A,0x12, 0x23,0x13,0x08,0x64,0x62, 0x36,0x49,0x56,0x20,0x50, 0x00,0x05,0x03,0x00,0x00,
    0x00,0x1C,0x22,0x41,0x00, 0x00,0x41,0x22,0x1C,0x00, 0x14,0x08,0x3E,0x08,0x14, 0x08,0x08,0x3E,0x08,0x08,
    0x00,0x50,0x30,0x00,0x00, 0x08,0x08,0x08,0x08,0x08, 0x00,0x60,0x60,0x00,0x00, 0x20,0x10,0x08,0x04,0x02,
    0x3E,0x51,0x49,0x45,0x3E, 0x00,0x42,0x7F,0x40,0x00, 0x42,0x61,0x51,0x49,0x46, 0x21,0x41,0x45,0x4B,0x31,
    0x18,0x14,0x12,0x7F,0x10, 0x27,0x45,0x45,0x45,0x39, 0x3C,0x4A,0x49,0x49,0x30, 0x01,0x71,0x09,0x05,0x03,
    0x36,0x49,0x49,0x49,0x36, 0x06,0x49,0x49,0x29,0x1E, 0x00,0x36,0x36,0x00,0x00, 0x00,0x56,0x36,0x00,0x00,
    0x08,0x14,0x22,0x41,0x00, 0x14,0x14,0x14,0x14,0x14, 0x00,0x41,0x22,0x14,0x08, 0x02,0x01,0x51,0x09,0x06,
    0x32,0x49,0x79,0x41,0x3E, 0x7E,0x11,0x11,0x11,0x7E, 0x7F,0x49,0x49,0x49,0x36, 0x3E,0x41,0x41,0x41,0x22,
    0x7F,0x41,0x41,0x22,0x1C, 0x7F,0x49,0x49,0x49,0x41, 0x7F,0x09,0x09,0x09,0x01, 0x3E,0x41,0x49,0x49,0x7A,
    0x7F,0x08,0x08,0x08,0x7F, 0x00,0x41,0x7F,0x41,0x00, 0x20,0x40,0x41,0x3F,0x01, 0x7F,0x08,0x14,0x22,0x41,
    0x7F,0x40,0x40,0x40,0x40, 0x7F,0x02,0x0C,0x02,0x7F, 0x7F,0x04,0x08,0x10,0x7F, 0x3E,0x41,0x41,0x41,0x3E,
    0x7F,0x09,0x09,0x09,0x06, 0x3E,0x41,0x51,0x21,0x5E, 0x7F,0x09,0x19,0x29,0x46, 0x46,0x49,0x49,0x49,0x31,
    0x01,0x01,0x7F,0x01,0x01, 0x3F,0x40,0x40,0x40,0x3F, 0x1F,0x20,0x40,0x20,0x1F, 0x3F,0x40,0x38,0x40,0x3F,
    0x63,0x14,0x08,0x14,0x63, 0x07,0x08,0x70,0x08,0x07, 0x61,0x51,0x49,0x45,0x43, 0x00,0x7F,0x41,0x41,0x00,
    0x02,0x04,0x08,0x10,0x20, 0x00,0x41,0x41,0x7F,0x00, 0x04,0x02,0x01,0x02,0x04, 0x40,0x40,0x40,0x40,0x40,
    0x00,0x01,0x02,0x04,0x00, 0x20,0x54,0x54,0x54,0x78, 0x7F,0x48,0x44,0x44,0x38, 0x38,0x44,0x44,0x44,0x20,
    0x38,0x44,0x44,0x48,0x7F, 0x38,0x54,0x54,0x54,0x18, 0x08,0x7E,0x09,0x01,0x02, 0x0C,0x52,0x52,0x52,0x3E,
    0x7F,0x08,0x04,0x04,0x78, 0x00,0x44,0x7D,0x40,0x00, 0x20,0x40,0x44,0x3D,0x00, 0x7F,0x10,0x28,0x44,0x00,
    0x00,0x41,0x7F,0x40,0x00, 0x7C,0x04,0x18,0x04,0x78, 0x7C,0x08,0x04,0x04,0x78, 0x38,0x44,0x44,0x44,0x38,
    0x7C,0x14,0x14,0x14,0x08, 0x08,0x14,0x14,0x18,0x7C, 0x7C,0x08,0x04,0x04,0x08, 0x48,0x54,0x54,0x54,0x20,
    0x04,0x3F,0x44,0x40,0x20, 0x3C,0x40,0x40,0x20,0x7C, 0x1C,0x20,0x40,0x20,0x1C, 0x3C,0x40,0x30,0x40,0x3C,
    0x44,0x28,0x10,0x28,0x44, 0x0C,0x50,0x50,0x50,0x3C, 0x44,0x64,0x54,0x4C,0x44, 0x00,0x08,0x36,0x41,0x00,
    0x00,0x00,0x7F,0x00,0x00, 0x00,0x41,0x36,0x08,0x00, 0x10,0x08,0x08,0x10,0x08};

const int kAtlasW = 96, kAtlasH = 48;

const char* kHudVS = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aCol;
uniform vec2 uScreen;
out vec2 vUV;
out vec4 vCol;
void main() {
  vUV = aUV;
  vCol = aCol;
  gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

const char* kHudFS = R"(#version 300 es
precision mediump float;
uniform sampler2D uTex;
in vec2 vUV;
in vec4 vCol;
out vec4 outColor;
void main() {
  float a = texture(uTex, vUV).r;
  outColor = vec4(vCol.rgb, vCol.a * a);
}
)";

std::string fmtDist(double d) {
  char b[48];
  if (d >= 10000.0) std::snprintf(b, sizeof(b), "%.1fKM", d / 1000.0);
  else std::snprintf(b, sizeof(b), "%.0fM", d);
  return b;
}

const Vec3 kCyan(0.35f, 0.90f, 1.0f), kWhite(1, 1, 1), kPanel(0.04f, 0.07f, 0.11f);

}  // namespace

bool Hud::init() {
  GLuint v = glCreateShader(GL_VERTEX_SHADER);
  glShaderSource(v, 1, &kHudVS, nullptr);
  glCompileShader(v);
  GLuint f = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(f, 1, &kHudFS, nullptr);
  glCompileShader(f);
  GLint ok = 0;
  glGetShaderiv(v, GL_COMPILE_STATUS, &ok);
  GLint ok2 = 0;
  glGetShaderiv(f, GL_COMPILE_STATUS, &ok2);
  if (!ok || !ok2) {
    char log[1024];
    glGetShaderInfoLog(!ok ? v : f, sizeof(log), nullptr, log);
    SG_LOGE("HUD shader error: %s", log);
    return false;
  }
  prog_ = glCreateProgram();
  glAttachShader(prog_, v);
  glAttachShader(prog_, f);
  glLinkProgram(prog_);
  glDeleteShader(v);
  glDeleteShader(f);
  glGetProgramiv(prog_, GL_LINK_STATUS, &ok);
  if (!ok) {
    SG_LOGE("HUD program link failed");
    return false;
  }
  uScreen_ = glGetUniformLocation(prog_, "uScreen");
  uTex_ = glGetUniformLocation(prog_, "uTex");

  unsigned char atlas[kAtlasW * kAtlasH];
  for (int i = 0; i < kAtlasW * kAtlasH; i++) atlas[i] = 0;
  for (int idx = 0; idx < 95; idx++) {
    int cx = (idx % 16) * 6, cy = (idx / 16) * 8;
    for (int x = 0; x < 5; x++) {
      unsigned char col = kFont[idx * 5 + x];
      for (int y = 0; y < 7; y++)
        if ((col >> y) & 1) atlas[(cy + y) * kAtlasW + cx + x] = 255;
    }
  }
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 6; x++) atlas[(40 + y) * kAtlasW + 90 + x] = 255;  // solid cell (index 95)

  glGenTextures(1, &tex_);
  glBindTexture(GL_TEXTURE_2D, tex_);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kAtlasW, kAtlasH, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

  glGenVertexArrays(1, &vao_);
  glGenBuffers(1, &vbo_);
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HV), (const void*)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(HV), (const void*)8);
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(HV), (const void*)16);
  glBindVertexArray(0);
  verts_.reserve(8192);
  return true;
}

void Hud::shutdown() {
  if (tex_) glDeleteTextures(1, &tex_);
  if (vbo_) glDeleteBuffers(1, &vbo_);
  if (vao_) glDeleteVertexArrays(1, &vao_);
  if (prog_) glDeleteProgram(prog_);
  tex_ = vbo_ = vao_ = prog_ = 0;
}

void Hud::begin(int w, int h) {
  sw_ = w;
  sh_ = h;
  verts_.clear();
}

void Hud::flush() {
  if (verts_.empty()) return;
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glUseProgram(prog_);
  glUniform2f(uScreen_, (float)sw_, (float)sh_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, tex_);
  glUniform1i(uTex_, 0);
  glBindVertexArray(vao_);
  glBindBuffer(GL_ARRAY_BUFFER, vbo_);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(HV)), verts_.data(), GL_STREAM_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
  glBindVertexArray(0);
  glDisable(GL_BLEND);
  glEnable(GL_DEPTH_TEST);
  verts_.clear();
}

void Hud::rect(float x, float y, float w, float h, const Vec3& c, float a) {
  const float u = (15.0f * 6.0f + 3.0f) / (float)kAtlasW, v = (5.0f * 8.0f + 4.0f) / (float)kAtlasH;
  HV p00{x, y, u, v, c.x, c.y, c.z, a}, p10{x + w, y, u, v, c.x, c.y, c.z, a};
  HV p01{x, y + h, u, v, c.x, c.y, c.z, a}, p11{x + w, y + h, u, v, c.x, c.y, c.z, a};
  verts_.push_back(p00); verts_.push_back(p10); verts_.push_back(p11);
  verts_.push_back(p00); verts_.push_back(p11); verts_.push_back(p01);
}

void Hud::circle(float cx, float cy, float r, const Vec3& c, float a) {
  const float u = (15.0f * 6.0f + 3.0f) / (float)kAtlasW, v = (5.0f * 8.0f + 4.0f) / (float)kAtlasH;
  const int seg = 28;
  for (int i = 0; i < seg; i++) {
    float a0 = 2.0f * kPi * (float)i / (float)seg, a1 = 2.0f * kPi * (float)(i + 1) / (float)seg;
    verts_.push_back(HV{cx, cy, u, v, c.x, c.y, c.z, a});
    verts_.push_back(HV{cx + std::cos(a0) * r, cy + std::sin(a0) * r, u, v, c.x, c.y, c.z, a});
    verts_.push_back(HV{cx + std::cos(a1) * r, cy + std::sin(a1) * r, u, v, c.x, c.y, c.z, a});
  }
}

void Hud::ring(float cx, float cy, float r, float thick, const Vec3& c, float a) {
  const float u = (15.0f * 6.0f + 3.0f) / (float)kAtlasW, v = (5.0f * 8.0f + 4.0f) / (float)kAtlasH;
  const int seg = 36;
  float r0 = r - thick * 0.5f, r1 = r + thick * 0.5f;
  for (int i = 0; i < seg; i++) {
    float a0 = 2.0f * kPi * (float)i / (float)seg, a1 = 2.0f * kPi * (float)(i + 1) / (float)seg;
    HV p0{cx + std::cos(a0) * r0, cy + std::sin(a0) * r0, u, v, c.x, c.y, c.z, a};
    HV p1{cx + std::cos(a0) * r1, cy + std::sin(a0) * r1, u, v, c.x, c.y, c.z, a};
    HV p2{cx + std::cos(a1) * r1, cy + std::sin(a1) * r1, u, v, c.x, c.y, c.z, a};
    HV p3{cx + std::cos(a1) * r0, cy + std::sin(a1) * r0, u, v, c.x, c.y, c.z, a};
    verts_.push_back(p0); verts_.push_back(p1); verts_.push_back(p2);
    verts_.push_back(p0); verts_.push_back(p2); verts_.push_back(p3);
  }
}

void Hud::line(float x0, float y0, float x1, float y1, float thick, const Vec3& c, float a) {
  const float u = (15.0f * 6.0f + 3.0f) / (float)kAtlasW, v = (5.0f * 8.0f + 4.0f) / (float)kAtlasH;
  float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy);
  if (l < 1e-3f) return;
  float nx = -dy / l * thick * 0.5f, ny = dx / l * thick * 0.5f;
  HV p0{x0 + nx, y0 + ny, u, v, c.x, c.y, c.z, a}, p1{x0 - nx, y0 - ny, u, v, c.x, c.y, c.z, a};
  HV p2{x1 - nx, y1 - ny, u, v, c.x, c.y, c.z, a}, p3{x1 + nx, y1 + ny, u, v, c.x, c.y, c.z, a};
  verts_.push_back(p0); verts_.push_back(p1); verts_.push_back(p2);
  verts_.push_back(p0); verts_.push_back(p2); verts_.push_back(p3);
}

float Hud::textWidth(const std::string& s, int scale) const {
  if (s.empty()) return 0.0f;
  return (float)s.size() * 6.0f * (float)scale - (float)scale;
}

void Hud::text(const std::string& s, float x, float y, int scale, const Vec3& c, float a, int align) {
  float w = textWidth(s, scale);
  if (align == 1) x -= w * 0.5f;
  else if (align == 2) x -= w;
  x = std::floor(x + 0.5f);
  y = std::floor(y + 0.5f);
  // Drop shadow for readability over bright terrain.
  for (int pass = 0; pass < 2; pass++) {
    float ox = pass == 0 ? (float)scale : 0.0f, oy = pass == 0 ? (float)scale : 0.0f;
    Vec3 col = pass == 0 ? Vec3(0, 0, 0) : c;
    float al = pass == 0 ? a * 0.7f : a;
    float px = x;
    for (char ch : s) {
      int code = (unsigned char)ch;
      if (code >= 'a' && code <= 'z') code -= 32;  // upper-case only for legibility
      if (code < 32 || code > 126) code = '?';
      int idx = code - 32;
      int col0 = (idx % 16) * 6, row0 = (idx / 16) * 8;
      float u0 = (float)col0 / (float)kAtlasW, u1 = (float)(col0 + 5) / (float)kAtlasW;
      float v0 = (float)row0 / (float)kAtlasH, v1 = (float)(row0 + 7) / (float)kAtlasH;
      float x0 = px + ox, y0 = y + oy, x1 = x0 + 5.0f * (float)scale, y1 = y0 + 7.0f * (float)scale;
      HV p00{x0, y0, u0, v0, col.x, col.y, col.z, al}, p10{x1, y0, u1, v0, col.x, col.y, col.z, al};
      HV p01{x0, y1, u0, v1, col.x, col.y, col.z, al}, p11{x1, y1, u1, v1, col.x, col.y, col.z, al};
      verts_.push_back(p00); verts_.push_back(p10); verts_.push_back(p11);
      verts_.push_back(p00); verts_.push_back(p11); verts_.push_back(p01);
      px += 6.0f * (float)scale;
    }
  }
}

void Hud::bar(float x, float y, float w, float h, float frac, const Vec3& c, const char* label, int fs) {
  frac = saturate(frac);
  float lw = 7.0f * 6.0f * (float)fs + 6.0f;
  text(label, x, y + (h - 7.0f * (float)fs) * 0.5f, fs, kWhite, 0.9f);
  rect(x + lw, y, w, h, Vec3(0, 0, 0), 0.5f);
  Vec3 fill = frac < 0.25f ? Vec3(1.0f, 0.25f, 0.2f) : c;
  rect(x + lw + 2, y + 2, (w - 4) * frac, h - 4, fill, 0.9f);
}

void Hud::marker(Game& g, const Vec3d& world, const std::string& label, const Vec3& c, float minDist) {
  float sx, sy, d;
  if (!g.project(world, (float)sw_, (float)sh_, sx, sy, d)) return;
  if (d < minDist) return;
  if (sx < 0 || sy < 0 || sx > (float)sw_ || sy > (float)sh_) return;
  ring(sx, sy, 7.0f * ui_, 2.0f * ui_ * 0.5f + 1.0f, c, 0.95f);
  text(label + " " + fmtDist(d), sx + 12.0f * ui_, sy - 4.0f * ui_, std::max(1, fs_ - 1), c, 0.95f);
}

void Hud::layoutPanel(int w, int h) {
  float pw = std::min((float)w * 0.92f, 660.0f * ui_), ph = std::min((float)h * 0.86f, 380.0f * ui_);
  panel_ = Rect{((float)w - pw) * 0.5f, ((float)h - ph) * 0.5f, pw, ph};
  float pad = 10.0f * ui_, top = 40.0f * ui_ + 8.0f * (float)fs_;
  float gw = (pw - 5.0f * pad) / 4.0f, gh = (ph - top - 5.0f * pad - 54.0f * ui_) / 4.0f;
  for (int i = 0; i < kSlots; i++) {
    int cx = i % 4, cy = i / 4;
    slotRects_[i] = Rect{panel_.x + pad + (float)cx * (gw + pad), panel_.y + top + pad + (float)cy * (gh + pad), gw, gh};
  }
  close_ = Rect{panel_.x + pw - 46.0f * ui_, panel_.y + 6.0f * ui_, 40.0f * ui_, 32.0f * ui_};
  panelValid_ = true;
}

int Hud::inventorySlotAt(float x, float y) const {
  if (!panelValid_) return -1;
  if (x >= close_.x && x <= close_.x + close_.w && y >= close_.y && y <= close_.y + close_.h) return -2;
  for (int i = 0; i < kSlots; i++) {
    const Rect& r = slotRects_[i];
    if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return i;
  }
  return -1;
}

void Hud::render(Game& g, TouchController& tc, int w, int h, float ui) {
  ui_ = ui;
  fs_ = std::max(2, (int)(ui * 0.95f + 0.5f));
  begin(w, h);
  const float W = (float)w, H = (float)h;
  const int fs = fs_;
  const float pad = 12.0f * ui;
  const bool onFoot = g.mode == Mode::OnFoot;
  const Planet& NP = g.sys.planets[(size_t)g.nearIdx];

  // ---- status bars
  float bx = pad, by = pad, bh = 15.0f * ui, rowH = bh + 7.0f * ui, bw = 150.0f * ui;
  {
    // Speed readout above the bars: m/s or km/s, percent of light speed, and a log gauge up to c.
    const float c = kLightSpeed;
    float v = g.displaySpeed();
    bool warp = g.jumpKind != JUMP_NONE;
    char b1[64], b2[64];
    if (warp) {
      double cm = g.speedInC();
      std::snprintf(b1, sizeof(b1), "%s", g.jumpKind == JUMP_GALAXY ? "INTERGALACTIC" : "LIGHT DRIVE");
      if (cm >= 1.0e6) std::snprintf(b2, sizeof(b2), "%.2E X C", cm);
      else std::snprintf(b2, sizeof(b2), "%.0f X C", cm);
    } else {
      if (v < 1000.0f) std::snprintf(b1, sizeof(b1), "%.0f M/S", v);
      else std::snprintf(b1, sizeof(b1), "%.2f KM/S", v / 1000.0f);
      std::snprintf(b2, sizeof(b2), "%.5f%% OF C", (double)v / (double)c * 100.0);
    }
    float panelW = 7.0f * 6.0f * (float)fs + 6.0f + bw + 12.0f;
    float lineA = 10.0f * (float)(fs + 1), lineB = 10.0f * (float)fs, gh = 9.0f * ui;
    float panelH = lineA + lineB + gh + 16.0f;
    rect(bx - 6, by - 6, panelW, panelH, kPanel, 0.45f);
    Vec3 hi = warp ? Vec3(0.5f, 0.95f, 1.0f) : kWhite;
    text(b1, bx, by, fs + 1, hi, 1.0f);
    text(b2, bx, by + lineA, fs, warp ? kCyan : Vec3(0.75f, 0.85f, 0.95f), 0.95f);
    float gy = by + lineA + lineB + 4.0f, gw = panelW - 12.0f - 8.0f * (float)fs;
    rect(bx, gy, gw, gh, Vec3(0, 0, 0), 0.55f);
    float frac = warp ? 1.0f : saturate(std::log10(std::max(v, 1.0f)) / std::log10(c));
    Vec3 gc = warp ? Vec3(0.4f, 0.9f, 1.0f) : Vec3(1.0f, 0.65f, 0.25f);
    rect(bx + 1, gy + 1, (gw - 2) * frac, gh - 2, gc, 0.95f);
    for (int k = 1; k < 8; k++) rect(bx + gw * (float)k / std::log10(c), gy, 1.0f, gh * 0.45f, kWhite, 0.35f);
    text("C", bx + gw + 5.0f, gy + (gh - 7.0f * (float)fs) * 0.5f, fs, Vec3(1.0f, 0.9f, 0.4f), 1.0f);
    by += panelH + 4.0f;
  }
  rect(bx - 6, by - 6, 7.0f * 6.0f * (float)fs + 6.0f + bw + 12.0f, rowH * (onFoot ? 4 : 2) + 8.0f, kPanel, 0.45f);
  if (onFoot) {
    bar(bx, by, bw, bh, g.shield / 100.0f, Vec3(0.3f, 0.75f, 1.0f), "SHIELD", fs);
    bar(bx, by + rowH, bw, bh, g.lifeSupport / 100.0f, Vec3(0.4f, 0.95f, 0.5f), "LIFE", fs);
    bar(bx, by + rowH * 2, bw, bh, g.hazardProt / 100.0f, Vec3(1.0f, 0.85f, 0.3f), "HAZARD", fs);
    bar(bx, by + rowH * 3, bw, bh, g.energy / 100.0f, Vec3(0.75f, 0.5f, 1.0f), "ENERGY", fs);
  } else {
    bar(bx, by, bw, bh, g.sShield / 100.0f, Vec3(0.3f, 0.75f, 1.0f), "HULL", fs);
    bar(bx, by + rowH, bw, bh, std::min(1.0f, g.sSpeed / 3000.0f), Vec3(1.0f, 0.7f, 0.3f), "SPEED", fs);
    char b[96];
    float ty = by + rowH * 2 + 8.0f;
    std::snprintf(b, sizeof(b), "SPD %.0f M/S", g.sSpeed);
    text(b, bx, ty, fs, kWhite, 0.95f);
    text("ALT " + fmtDist(std::max(0.0, g.nearAlt)), bx, ty + 10.0f * (float)fs, fs, kWhite, 0.95f);
    std::string st = g.sLanded ? "LANDED" : (g.sLanding ? "LANDING" : (g.sPulse ? "PULSE DRIVE" : "FLIGHT"));
    text(st, bx, ty + 20.0f * (float)fs, fs, kCyan, 0.95f);
    bool ok = g.nearAlt >= 8000.0 && g.countOf(RES_SODIUM) >= 25;
    text(ok ? "WARP READY" : "WARP: 25 NA + 8KM CLEAR", bx, ty + 30.0f * (float)fs, std::max(1, fs - 1),
         ok ? Vec3(0.4f, 1.0f, 0.5f) : Vec3(0.8f, 0.8f, 0.8f), 0.9f);
  }

  // ---- top centre location info
  {
    std::string l1, l2;
    Vec3 c2 = kCyan;
    if (g.jumpKind != JUMP_NONE) {
      l1 = g.jumpKind == JUMP_GALAXY ? "INTERGALACTIC JUMP" : "LIGHT DRIVE ENGAGED";
      if (g.jumpKind == JUMP_STAR && g.warpTargetIdx >= 0 && g.warpTargetIdx < (int)g.neighbors.size())
        l2 = "DESTINATION: " + g.neighbors[(size_t)g.warpTargetIdx].name;
      else if (g.jumpKind == JUMP_GALAXY && g.galaxyTargetIdx >= 0 && g.galaxyTargetIdx < (int)g.galaxies.size())
        l2 = "DESTINATION: " + g.galaxies[(size_t)g.galaxyTargetIdx].info.name;
      else l2 = "TRAVELLING AT LIGHT SPEED";
    } else if (g.nearAlt < (double)NP.p.atmoHeight * 1.5 || g.nearAlt < 20000.0) {
      l1 = NP.name + " - " + biomeName(NP.p.biome) + (NP.isMoon ? " MOON" : " PLANET");
      char b[128];
      std::snprintf(b, sizeof(b), "HAZARD: %s   GRAVITY: %.1f G   ATMOSPHERE: %s", hazardName(NP.p.hazard),
                    NP.p.gravity / 9.8f, NP.p.atmoDensity > 0.1f ? "BREATHABLE" : "NONE");
      l2 = b;
      if (NP.p.hazard != Hazard::None) c2 = Vec3(1.0f, 0.75f, 0.3f);
    } else {
      l1 = g.sys.name + " SYSTEM - " + g.sys.star.cls + " STAR";
      l2 = "NEAREST: " + NP.name + "  " + fmtDist(std::max(0.0, g.nearAlt));
    }
    text(l1, W * 0.5f, pad, fs + 1, kWhite, 0.95f, 1);
    text(l2, W * 0.5f, pad + 11.0f * (float)(fs + 1), std::max(1, fs - 1), c2, 0.95f, 1);
  }

  // ---- top right: units, galaxy, real-time clock
  {
    const int sc = std::max(1, fs - 1);
    float rx = W - pad, ty = pad;
    text("UNITS " + std::to_string(g.units), rx, ty, fs, Vec3(1.0f, 0.9f, 0.4f), 0.95f, 2);
    ty += 10.0f * (float)fs;
    text(g.galaxy.name + " " + galaxyTypeName(g.galaxy.type), rx, ty, sc, Vec3(0.7f, 0.85f, 1.0f), 0.95f, 2);
    ty += 10.0f * (float)sc;
    char b[96];
    std::snprintf(b, sizeof(b), "CELL %d,%d,%d  JUMPS %d/%d", g.gx, g.gy, g.gz, g.jumpCount, g.galaxyJumps);
    text(b, rx, ty, sc, Vec3(0.7f, 0.8f, 0.9f), 0.9f, 2);
    ty += 10.0f * (float)sc;
    double secs = std::fmod(g.universeTime, 86400.0);
    int hh = (int)(secs / 3600.0), mm = (int)(std::fmod(secs, 3600.0) / 60.0), ss = (int)std::fmod(secs, 60.0);
    std::snprintf(b, sizeof(b), "UTC %02d:%02d:%02d  TIME X%ld", hh, mm, ss, (long)Game::timeScaleOf(g.timeScaleIdx));
    text(b, rx, ty, sc, g.timeScaleIdx ? Vec3(1.0f, 0.8f, 0.4f) : Vec3(0.7f, 0.8f, 0.9f), 0.9f, 2);
  }

  // ---- crosshair, mining target, interaction prompt
  const float cx = W * 0.5f, cy = H * 0.5f;
  if (onFoot) {
    float cs = 8.0f * ui;
    rect(cx - cs, cy - 1, cs * 0.7f, 2, kWhite, 0.8f);
    rect(cx + cs * 0.3f, cy - 1, cs * 0.7f, 2, kWhite, 0.8f);
    rect(cx - 1, cy - cs, 2, cs * 0.7f, kWhite, 0.8f);
    rect(cx - 1, cy + cs * 0.3f, 2, cs * 0.7f, kWhite, 0.8f);
    if (g.mineTargetValid) {
      text(g.mineTargetName, cx, cy + 22.0f * ui, fs, kCyan, 1.0f, 1);
      float tw = 120.0f * ui;
      rect(cx - tw * 0.5f, cy + 22.0f * ui + 10.0f * (float)fs, tw, 8.0f * ui, Vec3(0, 0, 0), 0.5f);
      rect(cx - tw * 0.5f + 1, cy + 22.0f * ui + 10.0f * (float)fs + 1, (tw - 2) * g.mineTargetFrac, 8.0f * ui - 2,
           kCyan, 0.9f);
    } else {
      PlanetRuntime& R = g.runtime(g.nearIdx);
      std::string prompt;
      double bd = 9.0;
      for (const Poi& poi : R.pois) {
        if (R.usedPois.count(poi.id)) continue;
        double d = length(g.toWorld(g.nearIdx, poi.pos) - g.pPos);
        if (d < bd) { bd = d; prompt = "USE: " + poi.name; }
      }
      if (prompt.empty() && g.sLanded && length(g.sPos - g.pPos) < 12.0) prompt = "USE: ENTER SHIP";
      if (!prompt.empty()) text(prompt, cx, cy + 40.0f * ui, fs + 1, Vec3(1.0f, 0.95f, 0.5f), 1.0f, 1);
    }
  }

  // ---- warp targeting (ship): reticle, aimed star and prompt
  if (!onFoot && !g.sLanded) {
    ring(cx, cy, 18.0f * ui, 2.0f, kWhite, 0.45f);
    rect(cx - 1.5f, cy - 1.5f, 3.0f, 3.0f, kWhite, 0.8f);
    if (g.warpTargetValid) {
      const NeighborStar& t = g.neighbors[(size_t)g.warpTargetIdx];
      float sx, sy, d;
      if (g.project(g.camPos + toD(t.dir) * 1.0e7, W, H, sx, sy, d)) {
        ring(sx, sy, 26.0f * ui, 3.0f, Vec3(1.0f, 0.9f, 0.4f), 0.95f);
        line(sx - 34.0f * ui, sy, sx - 20.0f * ui, sy, 2.0f, Vec3(1.0f, 0.9f, 0.4f), 0.9f);
        line(sx + 34.0f * ui, sy, sx + 20.0f * ui, sy, 2.0f, Vec3(1.0f, 0.9f, 0.4f), 0.9f);
        char b[96];
        std::snprintf(b, sizeof(b), "%s  %.1f LY", t.name.c_str(), t.distLy);
        text(b, sx, sy + 32.0f * ui, fs, Vec3(1.0f, 0.9f, 0.4f), 1.0f, 1);
      }
      text("WARP TARGET LOCKED - PRESS WARP", W * 0.5f, H * 0.72f, fs, Vec3(1.0f, 0.9f, 0.4f), 0.95f, 1);
    } else if (g.jumpKind == JUMP_NONE && !g.galaxyTargetValid) {
      text("AIM AT A STAR (WARP) OR A DISTANT GALAXY (GXY)", W * 0.5f, H * 0.72f, std::max(1, fs - 1),
           Vec3(0.75f, 0.85f, 0.95f), 0.8f, 1);
    }
    if (g.galaxyTargetValid) {
      const GalaxyView& t = g.galaxies[(size_t)g.galaxyTargetIdx];
      float sx, sy, d;
      if (g.project(g.camPos + toD(t.dir) * 1.0e7, W, H, sx, sy, d)) {
        const Vec3 gc(0.6f, 0.8f, 1.0f);
        ring(sx, sy, 34.0f * ui, 3.0f, gc, 0.95f);
        char b[128];
        std::snprintf(b, sizeof(b), "%s %s  %.1f MLY", t.info.name.c_str(), galaxyTypeName(t.info.type), t.distMly);
        text(b, sx, sy + 42.0f * ui, fs, gc, 1.0f, 1);
      }
      text("GALAXY LOCKED - PRESS GXY (50 SODIUM)", W * 0.5f, H * 0.72f + 12.0f * (float)fs, fs, Vec3(0.6f, 0.8f, 1.0f), 0.95f, 1);
    }
  }

  // ---- markers
  int markers = 0;
  for (size_t i = 0; i < g.sys.planets.size() && markers < 30 && !g.inCruise(); i++) {
    const Planet& P = g.sys.planets[i];
    double d = length(P.center - g.camPos);
    if (d < (double)P.p.radius * 2.2) continue;
    marker(g, P.center, P.name, Vec3(0.7f, 0.9f, 1.0f), 50.0f);
    markers++;
  }
  if (onFoot) {
    if (length(g.sPos - g.pPos) > 14.0) marker(g, g.sPos, "SHIP", Vec3(1.0f, 0.6f, 0.3f), 14.0f);
    if (g.nearAlt < 700.0) {
      PlanetRuntime& R = g.runtime(g.nearIdx);
      for (const Entity& e : R.nearEnts) {
        if (markers >= 40) break;
        if (!isResource(e.type) || R.mined.count(e.id)) continue;
        auto it = g.scanned.find(e.id);
        if (it == g.scanned.end() || it->second < g.time_) continue;
        int r = resourceOf(e.type);
        marker(g, g.toWorld(g.nearIdx, e.pos + toD(e.up) * 1.5), resourceName(r), resourceColor(r), 4.0f);
        markers++;
      }
      for (const Poi& poi : R.pois) {
        if (R.usedPois.count(poi.id) || !R.discoveredPois.count(poi.id)) continue;
        marker(g, g.toWorld(g.nearIdx, poi.pos + toD(poi.up) * 12.0), poi.name, Vec3(1.0f, 0.95f, 0.5f), 20.0f);
      }
    }
  } else if (g.nearAlt < 700.0) {
    PlanetRuntime& R = g.runtime(g.nearIdx);
    for (const Poi& poi : R.pois) {
      if (R.usedPois.count(poi.id) || !R.discoveredPois.count(poi.id)) continue;
      marker(g, g.toWorld(g.nearIdx, poi.pos + toD(poi.up) * 12.0), poi.name, Vec3(1.0f, 0.95f, 0.5f), 20.0f);
    }
  }

  // ---- toasts
  {
    float ty = H * 0.21f;
    for (const Toast& t : g.toasts) {
      float a = std::min(1.0f, t.ttl / 1.0f);
      float tw = textWidth(t.text, fs) + 16.0f;
      float maxW = W * 0.9f;
      int sc = tw > maxW ? std::max(1, fs - 1) : fs;
      tw = textWidth(t.text, sc) + 16.0f;
      rect(W * 0.5f - tw * 0.5f, ty - 4.0f, tw, 7.0f * (float)sc + 10.0f, kPanel, 0.55f * a);
      text(t.text, W * 0.5f, ty, sc, kWhite, a, 1);
      ty += 7.0f * (float)sc + 16.0f;
    }
  }

  // ---- intro hint (left side, clear of the character, the bars and the sticks)
  if (g.introTimer < 18.0f && onFoot) {
    float a = saturate((18.0f - g.introTimer) / 3.0f);
    int sc = std::max(1, fs - 1);
    float hy = H * 0.46f, hx = pad;
    static const char* lines[] = {"LEFT STICK: MOVE", "DRAG RIGHT SIDE: LOOK", "JUMP: TAP, HOLD = JETPACK", "MINE: HOLD ON A DEPOSIT",
                                  "SCAN: TAG RESOURCES", "CAM: 1ST / 3RD PERSON", "TIME: SPEED UP PLANET MOTION"};
    rect(hx - 6, hy - 6, 30.0f * 6.0f * (float)sc, 7.0f * (10.0f * (float)sc) + 8.0f, kPanel, 0.4f * a);
    for (int i = 0; i < 7; i++) text(lines[i], hx, hy + (float)i * 10.0f * (float)sc, sc, kWhite, a);
  }

  // ---- touch controls
  tc.setContext(g.mode == Mode::InShip, g.sLanded, g.sLanding, g.invOpen);
  {
    const Vec3 body(0.12f, 0.18f, 0.26f);
    if (tc.stickActive) {
      ring(tc.stickCx, tc.stickCy, tc.stickMax(), 3.0f, kCyan, 0.55f);
      circle(tc.stickCx + tc.stickKx, tc.stickCy + tc.stickKy, 26.0f * ui, kCyan, 0.55f);
    } else {
      ring(150.0f * ui, H - 150.0f * ui, tc.stickMax(), 2.0f, kWhite, 0.18f);
      circle(150.0f * ui, H - 150.0f * ui, 22.0f * ui, kWhite, 0.14f);
    }
    if (tc.steerActive && g.mode == Mode::InShip) {
      ring(tc.steerCx, tc.steerCy, tc.steerMax(), 3.0f, Vec3(1.0f, 0.7f, 0.3f), 0.5f);
      circle(tc.steerCx + tc.steerKx, tc.steerCy + tc.steerKy, 24.0f * ui, Vec3(1.0f, 0.7f, 0.3f), 0.5f);
    }
    static const char* timeLabels[4] = {"X1", "X60", "X600", "X3600"};
    tc.btn[BTN_TIME].label = timeLabels[g.timeScaleIdx & 3];
    tc.btn[BTN_SND].label = g.soundOn ? "SND" : "MUTE";
    for (int i = 0; i < BTN_COUNT; i++) {
      const TouchButton& b = tc.btn[i];
      if (!b.visible) continue;
      circle(b.x, b.y, b.r, b.down ? Vec3(0.3f, 0.6f, 0.8f) : body, b.down ? 0.75f : 0.5f);
      ring(b.x, b.y, b.r, 2.5f, kCyan, b.down ? 0.95f : 0.6f);
      int sc = std::max(1, std::min(fs, (int)(b.r * 1.5f / (6.0f * (float)std::max<size_t>(1, std::string(b.label).size())))));
      text(b.label, b.x, b.y - 3.5f * (float)sc, sc, kWhite, 0.95f, 1);
    }
  }

  // ---- inventory panel
  panelValid_ = false;
  tc.setPanel(0, 0, 0, 0);
  if (g.invOpen) {
    layoutPanel(w, h);
    tc.setPanel(panel_.x, panel_.y, panel_.w, panel_.h);
    rect(panel_.x, panel_.y, panel_.w, panel_.h, Vec3(0.03f, 0.05f, 0.09f), 0.93f);
    rect(panel_.x, panel_.y, panel_.w, 2.0f, kCyan, 0.8f);
    text("INVENTORY - TAP AN ITEM TO USE IT", panel_.x + 12.0f * ui, panel_.y + 14.0f * ui, fs, kCyan, 1.0f);
    rect(close_.x, close_.y, close_.w, close_.h, Vec3(0.5f, 0.15f, 0.15f), 0.9f);
    text("X", close_.x + close_.w * 0.5f, close_.y + close_.h * 0.5f - 3.5f * (float)fs, fs, kWhite, 1.0f, 1);
    for (int i = 0; i < kSlots; i++) {
      const Rect& r = slotRects_[i];
      rect(r.x, r.y, r.w, r.h, Vec3(0.10f, 0.14f, 0.20f), 0.9f);
      if (g.slots[i].type >= 0) {
        Vec3 c = resourceColor(g.slots[i].type);
        rect(r.x + 4, r.y + 4, 8.0f * ui, r.h - 8, c, 0.95f);
        int sc = std::max(1, fs - 1);
        text(resourceName(g.slots[i].type), r.x + 16.0f * ui, r.y + r.h * 0.5f - 9.0f * (float)sc, sc, kWhite, 1.0f);
        text("x" + std::to_string(g.slots[i].count), r.x + 16.0f * ui, r.y + r.h * 0.5f + 3.0f * (float)sc, sc, c, 1.0f);
      }
    }
    int sc = std::max(1, fs - 1);
    float ly = panel_.y + panel_.h - 46.0f * ui;
    text("OXYGEN: LIFE SUPPORT   SODIUM: HAZARD PROT + WARP (25)   CARBON: ENERGY   FERRITE: SHIELD REPAIR",
         panel_.x + 12.0f * ui, ly, sc, Vec3(0.8f, 0.9f, 1.0f), 0.95f);
    text("UNITS: " + std::to_string(g.units), panel_.x + 12.0f * ui, ly + 12.0f * (float)sc, sc, Vec3(1.0f, 0.9f, 0.4f), 1.0f);
  }

  // ---- warp flash overlay (drawn last so it covers everything)
  if (g.jumpKind != JUMP_NONE) {
    // Star streaks rushing outward from the centre, strongest around the jump.
    float inten = saturate(std::sin(kPi * saturate(g.jumpT / g.jumpTotal)));
    float maxR = std::sqrt(W * W + H * H) * 0.6f;
    for (int i = 0; i < 170; i++) {
      uint64_t hh = hashCombine((uint64_t)i, 1234u);
      float ang = u01(hh) * 2.0f * kPi;
      float speedK = 0.6f + 1.4f * u01(hashCombine(hh, 3u));
      float phase = u01(hashCombine(hh, 2u)) + g.jumpT * speedK;
      phase -= std::floor(phase);
      float r0 = phase * phase * maxR + 12.0f * ui;
      float len = (8.0f + 0.35f * r0) * inten;
      float ca = std::cos(ang), sa = std::sin(ang);
      Vec3 col = lerp(Vec3(0.65f, 0.8f, 1.0f), Vec3(1.0f, 0.95f, 0.85f), u01(hashCombine(hh, 4u)));
      line(cx + ca * r0, cy + sa * r0, cx + ca * (r0 + len), cy + sa * (r0 + len), (1.0f + 1.5f * phase) * ui * 0.6f, col,
           inten * (0.3f + 0.7f * phase));
    }
  }
  if (g.warpFlash > 0.0f) {
    float f = saturate(g.warpFlash);
    rect(0, 0, W, H, Vec3(0.85f, 0.92f, 1.0f), f * f * f);
  }

  flush();
}

}  // namespace sg
