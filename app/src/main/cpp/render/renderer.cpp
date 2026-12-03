#include "renderer.h"

#include <cmath>

#include "../platform/log.h"
#include "meshes.h"

namespace sg {

namespace {

// ------------------------------------------------------------------ shaders

const char* kLitVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform mat4 uModel;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
out vec3 vRel;
out vec3 vNormal;
out vec3 vColor;
void main() {
  vec4 rel = uModel * vec4(aPos, 1.0);
  vRel = rel.xyz;
  vNormal = normalize(mat3(uModel) * aNormal);
  vColor = aColor;
  gl_Position = uVP * rel;
}
)";

const char* kLitFS = R"(#version 300 es
precision highp float;
uniform vec3 uSunDir;
uniform vec3 uSunColor;
uniform vec3 uAmbient;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform vec3 uTint;
uniform float uEmissive;
uniform float uAlpha;
uniform float uSpec;
in vec3 vRel;
in vec3 vNormal;
in vec3 vColor;
out vec4 outColor;
void main() {
  vec3 c = vColor;
  vec3 albedo = (c.r < 0.0) ? (-c) * uTint : c;
  vec3 glow = max(albedo - vec3(1.0), vec3(0.0));
  albedo = min(albedo, vec3(1.0));
  vec3 n = normalize(vNormal);
  float ndl = dot(n, uSunDir);
  float diff = clamp((ndl + 0.12) / 1.12, 0.0, 1.0);
  vec3 col = albedo * (uSunColor * diff + uAmbient) + glow + albedo * uEmissive;
  float dist = length(vRel);
  if (uSpec > 0.0 && ndl > 0.0) {
    vec3 v = -vRel / max(dist, 0.001);
    vec3 h = normalize(uSunDir + v);
    col += uSunColor * pow(max(dot(n, h), 0.0), 90.0) * uSpec;
  }
  float f = clamp(1.0 - exp(-dist * uFogDensity), 0.0, 1.0);
  col = mix(col, uFogColor, f);
  outColor = vec4(col, uAlpha);
}
)";

const char* kFlatVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform mat4 uModel;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
out float vY;
void main() {
  vY = aPos.y;
  gl_Position = uVP * (uModel * vec4(aPos, 1.0));
}
)";

const char* kFlatFS = R"(#version 300 es
precision highp float;
uniform vec3 uColor;
uniform float uAlpha;
uniform float uGrad;
in float vY;
out vec4 outColor;
void main() {
  float a = uAlpha * mix(1.0, 1.0 - clamp(vY, 0.0, 1.0), uGrad);
  outColor = vec4(uColor, a);
}
)";

const char* kAtmoVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform mat4 uModel;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
out vec3 vRel;
out vec3 vN;
void main() {
  vec4 rel = uModel * vec4(aPos, 1.0);
  vRel = rel.xyz;
  vN = normalize(mat3(uModel) * aNormal);
  gl_Position = uVP * rel;
}
)";

const char* kAtmoFS = R"(#version 300 es
precision highp float;
uniform vec3 uColor;
uniform float uStrength;
uniform vec3 uSunDir;
in vec3 vRel;
in vec3 vN;
out vec4 outColor;
void main() {
  vec3 n = normalize(vN);
  vec3 v = -normalize(vRel);
  float rim = pow(1.0 - max(dot(n, v), 0.0), 3.0);
  float lit = clamp(dot(n, uSunDir) * 1.2 + 0.35, 0.0, 1.0);
  outColor = vec4(uColor, rim * uStrength * lit);
}
)";

const char* kSkyVS = R"(#version 300 es
precision highp float;
out vec2 vNdc;
void main() {
  vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
  vNdc = p;
  gl_Position = vec4(p, 0.0, 1.0);
}
)";

const char* kSkyFS = R"(#version 300 es
precision highp float;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec3 uFwd;
uniform float uTanX;
uniform float uTanY;
uniform vec3 uPlanetUp;
uniform vec3 uSunDir;
uniform float uAtmo;
uniform float uDay;
uniform vec3 uHorizon;
uniform vec3 uZenith;
uniform vec3 uSunset;
uniform vec3 uSunColor;
uniform float uSunAng;
uniform vec3 uNebula;
uniform float uTime;
in vec2 vNdc;
out vec4 outColor;

float hash13(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y) * p.z);
}
float vnoise(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y);
  float b = mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x), mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y);
  return mix(a, b, f.z);
}
vec3 stars(vec3 d, float band) {
  vec3 col = vec3(0.0);
  for (int layer = 0; layer < 3; layer++) {
    float sc = (layer == 0) ? 38.0 : ((layer == 1) ? 85.0 : 170.0);
    float thr = (layer == 0) ? 0.90 : ((layer == 1) ? 0.93 : 0.95);
    thr -= band * 0.05;
    vec3 p = d * sc;
    vec3 id = floor(p);
    vec3 f = fract(p) - 0.5;
    float h = hash13(id + float(layer) * 17.0);
    if (h > thr) {
      vec3 off = vec3(hash13(id + 1.7), hash13(id + 3.1), hash13(id + 5.9)) - 0.5;
      float dd = length(f - off * 0.6);
      float mag = hash13(id + 9.0);
      float rad = (layer == 0) ? 0.20 : 0.13;
      float b = smoothstep(rad * (0.6 + mag), 0.0, dd) * (0.4 + 1.2 * mag * mag);
      float tw = 0.85 + 0.15 * sin(uTime * (2.0 + 6.0 * hash13(id + 4.0)) + h * 50.0);
      vec3 tint = mix(vec3(0.65, 0.78, 1.0), vec3(1.0, 0.82, 0.62), hash13(id + 2.0));
      col += tint * b * tw;
    }
  }
  return col;
}
void main() {
  vec3 dir = normalize(uFwd + uRight * (vNdc.x * uTanX) + uUp * (vNdc.y * uTanY));
  float band = exp(-pow(dir.y * 2.5 + 0.3 * sin(dir.x * 3.0), 2.0));
  float n1 = vnoise(dir * 3.0) * 0.6 + vnoise(dir * 7.0) * 0.4;
  vec3 space = uNebula * (0.04 + 0.28 * band * n1) + stars(dir, band) * (0.9 + 0.8 * band);

  float elev = dot(dir, uPlanetUp);
  float sunE = dot(uPlanetUp, uSunDir);
  float t = pow(clamp(elev, 0.0, 1.0), 0.45);
  vec3 sky = mix(uHorizon, uZenith, t);
  float sunDot = max(dot(dir, uSunDir), 0.0);
  float dusk = exp(-pow(sunE * 3.2, 2.0));
  sky = mix(sky, uSunset, clamp(dusk * pow(sunDot, 3.0) * 0.85 * (1.0 - t * 0.5), 0.0, 1.0));
  sky *= (0.04 + 0.96 * uDay);
  sky *= mix(1.0, 0.6, clamp(-elev * 4.0, 0.0, 1.0));

  float atmo = clamp(uAtmo, 0.0, 1.0);
  vec3 col = sky * atmo + space * (1.0 - atmo * uDay);

  float ang = acos(clamp(sunDot, 0.0, 1.0));
  float disc = smoothstep(uSunAng * 1.1, uSunAng * 0.9, ang);
  float glow = exp(-ang * 18.0) * 0.5 + exp(-ang * 4.0) * 0.15;
  col += uSunColor * (disc * 3.0 + glow * (0.4 + 0.6 * atmo));
  outColor = vec4(col, 1.0);
}
)";

const char* kPointVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform float uScale;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aColor;
layout(location = 2) in float aSize;
out vec4 vC;
void main() {
  vec4 p = uVP * vec4(aPos, 1.0);
  gl_Position = p;
  gl_PointSize = clamp(aSize * uScale / max(p.w, 1.0), 2.0, 28.0);
  vC = aColor;
}
)";

const char* kPointFS = R"(#version 300 es
precision highp float;
in vec4 vC;
out vec4 outColor;
void main() {
  vec2 c = gl_PointCoord * 2.0 - 1.0;
  float a = 1.0 - dot(c, c);
  if (a <= 0.0) discard;
  outColor = vec4(vC.rgb, vC.a * a);
}
)";

const char* kStarVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform vec2 uScreen;
layout(location = 0) in vec3 aDir;
layout(location = 1) in vec2 aCorner;
layout(location = 2) in vec4 aColSize;
layout(location = 3) in float aInt;
out vec2 vUV;
out vec3 vCol;
void main() {
  vec4 c = uVP * vec4(aDir * 100.0, 1.0);
  vec2 off = aCorner * aColSize.a * 2.0 / uScreen;
  gl_Position = vec4(c.xy + off * c.w, c.z, c.w);
  vUV = aCorner;
  vCol = aColSize.rgb * aInt;
}
)";

const char* kStarFS = R"(#version 300 es
precision highp float;
uniform float uFade;
in vec2 vUV;
in vec3 vCol;
out vec4 outColor;
void main() {
  float r2 = dot(vUV, vUV);
  float core = exp(-r2 * 45.0);
  float halo = exp(-r2 * 10.0) * 0.30;
  float spikeH = exp(-abs(vUV.y) * 70.0) * exp(-abs(vUV.x) * 5.0);
  float spikeV = exp(-abs(vUV.x) * 70.0) * exp(-abs(vUV.y) * 5.0);
  float v = core + halo + (spikeH + spikeV) * 0.55;
  vec3 col = mix(vCol, vec3(length(vCol)), clamp(core, 0.0, 1.0) * 0.6) * v * uFade;
  outColor = vec4(col, 1.0);
}
)";

const char* kCloudVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform mat4 uModel;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
out vec3 vN;
out vec3 vP;
void main() {
  vP = aPos;
  vN = normalize(mat3(uModel) * aNormal);
  gl_Position = uVP * (uModel * vec4(aPos, 1.0));
}
)";

const char* kCloudFS = R"(#version 300 es
precision highp float;
uniform vec3 uSunDir;
uniform vec3 uColor;
uniform float uCover;
uniform float uTime;
in vec3 vN;
in vec3 vP;
out vec4 outColor;
float hash13(vec3 p) {
  p = fract(p * 0.1031);
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y) * p.z);
}
float vnoise(vec3 p) {
  vec3 i = floor(p);
  vec3 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y);
  float b = mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x), mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y);
  return mix(a, b, f.z);
}
void main() {
  vec3 p = normalize(vP) * 4.0 + vec3(uTime * 0.004, 0.0, uTime * 0.002);
  float n = vnoise(p) * 0.55 + vnoise(p * 2.3) * 0.30 + vnoise(p * 5.1) * 0.15;
  float cov = smoothstep(uCover - 0.10, uCover + 0.12, n);
  float ndl = dot(normalize(vN), uSunDir);
  float lit = clamp(ndl * 0.85 + 0.30, 0.12, 1.0);
  outColor = vec4(uColor * lit, cov * 0.85);
}
)";

const char* kGalaxyVS = R"(#version 300 es
precision highp float;
uniform mat4 uVP;
uniform vec2 uScreen;
layout(location = 0) in vec3 aDir;
layout(location = 1) in vec2 aCorner;
layout(location = 2) in vec4 aColSize;
layout(location = 3) in float aParam;
out vec2 vUV;
out vec3 vCol;
out float vParam;
void main() {
  vec4 c = uVP * vec4(aDir * 100.0, 1.0);
  vec2 off = aCorner * aColSize.a * 2.0 / uScreen;
  gl_Position = vec4(c.xy + off * c.w, c.z, c.w);
  vUV = aCorner;
  vCol = aColSize.rgb;
  vParam = aParam;
}
)";

const char* kGalaxyFS = R"(#version 300 es
precision highp float;
uniform float uFade;
in vec2 vUV;
in vec3 vCol;
in float vParam;
out vec4 outColor;
void main() {
  float type = floor(vParam);
  float ang = fract(vParam) * 6.2831853;
  float cs = cos(ang), sn = sin(ang);
  vec2 p = vec2(cs * vUV.x + sn * vUV.y, -sn * vUV.x + cs * vUV.y);
  float tilt = 0.30 + 0.55 * fract(vParam * 13.7);
  p.y /= tilt;
  float r = length(p);
  float core = exp(-r * r * 28.0);
  float disk = exp(-r * 4.2);
  float th = atan(p.y, p.x);
  float arms = 0.5 + 0.5 * cos(2.0 * th - 9.0 * r);
  float v;
  if (type < 0.5) {
    v = core * 1.2 + disk * (0.20 + 0.70 * arms);
  } else if (type < 1.5) {
    v = exp(-r * r * 7.0) * 1.1;
  } else if (type < 2.5) {
    v = disk * (0.45 + 0.55 * sin(5.0 * p.x + 1.3) * sin(4.0 * p.y + 2.0)) + core * 0.5;
  } else {
    v = core * 1.2 + exp(-abs(p.y) * 12.0) * exp(-abs(p.x) * 3.2) * 0.9 + disk * (0.20 + 0.45 * arms);
  }
  v *= smoothstep(1.0, 0.7, length(vUV));
  outColor = vec4(vCol * v * uFade, 1.0);
}
)";

GLuint compileShader(GLenum type, const char* src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[2048];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    SG_LOGE("Shader compile error: %s", log);
    glDeleteShader(s);
    return 0;
  }
  return s;
}

const Vec3 kRight(1, 0, 0), kUpV(0, 1, 0), kBack(0, 0, 1);

}  // namespace

// ------------------------------------------------------------------ GL helpers

GLuint Renderer::buildProgram(const char* vs, const char* fs) {
  GLuint v = compileShader(GL_VERTEX_SHADER, vs);
  GLuint f = compileShader(GL_FRAGMENT_SHADER, fs);
  if (!v || !f) return 0;
  GLuint p = glCreateProgram();
  glAttachShader(p, v);
  glAttachShader(p, f);
  glLinkProgram(p);
  glDeleteShader(v);
  glDeleteShader(f);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[2048];
    glGetProgramInfoLog(p, sizeof(log), nullptr, log);
    SG_LOGE("Program link error: %s", log);
    glDeleteProgram(p);
    return 0;
  }
  return p;
}

Renderer::GpuMesh Renderer::makeMesh(const MeshData& m) {
  GpuMesh g;
  g.count = (int)m.indices.size();
  glGenVertexArrays(1, &g.vao);
  glGenBuffers(1, &g.vbo);
  glGenBuffers(1, &g.ibo);
  glBindVertexArray(g.vao);
  glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.verts.size() * sizeof(Vertex)), m.verts.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m.indices.size() * sizeof(uint16_t)), m.indices.data(),
               GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)12);
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (const void*)24);
  glBindVertexArray(0);
  return g;
}

void Renderer::destroyMesh(GpuMesh& m) {
  if (m.vao) glDeleteVertexArrays(1, &m.vao);
  if (m.vbo) glDeleteBuffers(1, &m.vbo);
  if (m.ibo) glDeleteBuffers(1, &m.ibo);
  m = GpuMesh();
}

uint32_t Renderer::uploadPatch(const MeshData& m, int* indexCount) {
  GpuMesh gm = makeMesh(m);
  *indexCount = gm.count;
  size_t slot;
  if (!freePatchSlots_.empty()) {
    slot = freePatchSlots_.back();
    freePatchSlots_.pop_back();
    patches_[slot] = gm;
  } else {
    patches_.push_back(gm);
    slot = patches_.size() - 1;
  }
  return (uint32_t)(slot + 1);
}

void Renderer::releasePatch(uint32_t handle) {
  if (handle == 0 || handle > patches_.size()) return;
  size_t slot = handle - 1;
  if (!patches_[slot].vao) return;
  destroyMesh(patches_[slot]);
  freePatchSlots_.push_back(slot);
}

bool Renderer::init() {
  GLuint p = buildProgram(kLitVS, kLitFS);
  if (!p) return false;
  lit_.id = p;
  lit_.vp = glGetUniformLocation(p, "uVP");
  lit_.model = glGetUniformLocation(p, "uModel");
  lit_.sunDir = glGetUniformLocation(p, "uSunDir");
  lit_.sunColor = glGetUniformLocation(p, "uSunColor");
  lit_.ambient = glGetUniformLocation(p, "uAmbient");
  lit_.fogColor = glGetUniformLocation(p, "uFogColor");
  lit_.fogDensity = glGetUniformLocation(p, "uFogDensity");
  lit_.tint = glGetUniformLocation(p, "uTint");
  lit_.emissive = glGetUniformLocation(p, "uEmissive");
  lit_.alpha = glGetUniformLocation(p, "uAlpha");
  lit_.spec = glGetUniformLocation(p, "uSpec");

  p = buildProgram(kFlatVS, kFlatFS);
  if (!p) return false;
  flat_.id = p;
  flat_.vp = glGetUniformLocation(p, "uVP");
  flat_.model = glGetUniformLocation(p, "uModel");
  flat_.color = glGetUniformLocation(p, "uColor");
  flat_.alpha = glGetUniformLocation(p, "uAlpha");
  flat_.grad = glGetUniformLocation(p, "uGrad");

  p = buildProgram(kAtmoVS, kAtmoFS);
  if (!p) return false;
  atmo_.id = p;
  atmo_.vp = glGetUniformLocation(p, "uVP");
  atmo_.model = glGetUniformLocation(p, "uModel");
  atmo_.color = glGetUniformLocation(p, "uColor");
  atmo_.strength = glGetUniformLocation(p, "uStrength");
  atmo_.sunDir = glGetUniformLocation(p, "uSunDir");

  p = buildProgram(kSkyVS, kSkyFS);
  if (!p) return false;
  sky_.id = p;
  sky_.right = glGetUniformLocation(p, "uRight");
  sky_.up = glGetUniformLocation(p, "uUp");
  sky_.fwd = glGetUniformLocation(p, "uFwd");
  sky_.tanX = glGetUniformLocation(p, "uTanX");
  sky_.tanY = glGetUniformLocation(p, "uTanY");
  sky_.planetUp = glGetUniformLocation(p, "uPlanetUp");
  sky_.sunDir = glGetUniformLocation(p, "uSunDir");
  sky_.atmo = glGetUniformLocation(p, "uAtmo");
  sky_.day = glGetUniformLocation(p, "uDay");
  sky_.horizon = glGetUniformLocation(p, "uHorizon");
  sky_.zenith = glGetUniformLocation(p, "uZenith");
  sky_.sunset = glGetUniformLocation(p, "uSunset");
  sky_.sunColor = glGetUniformLocation(p, "uSunColor");
  sky_.sunAng = glGetUniformLocation(p, "uSunAng");
  sky_.nebula = glGetUniformLocation(p, "uNebula");
  sky_.time = glGetUniformLocation(p, "uTime");

  p = buildProgram(kPointVS, kPointFS);
  if (!p) return false;
  point_.id = p;
  point_.vp = glGetUniformLocation(p, "uVP");
  point_.scale = glGetUniformLocation(p, "uScale");

  p = buildProgram(kStarVS, kStarFS);
  if (!p) return false;
  star_.id = p;
  star_.vp = glGetUniformLocation(p, "uVP");
  star_.screen = glGetUniformLocation(p, "uScreen");
  star_.fade = glGetUniformLocation(p, "uFade");

  p = buildProgram(kCloudVS, kCloudFS);
  if (!p) return false;
  cloud_.id = p;
  cloud_.vp = glGetUniformLocation(p, "uVP");
  cloud_.model = glGetUniformLocation(p, "uModel");
  cloud_.sunDir = glGetUniformLocation(p, "uSunDir");
  cloud_.color = glGetUniformLocation(p, "uColor");
  cloud_.cover = glGetUniformLocation(p, "uCover");
  cloud_.time = glGetUniformLocation(p, "uTime");

  p = buildProgram(kGalaxyVS, kGalaxyFS);
  if (!p) return false;
  galaxy_.id = p;
  galaxy_.vp = glGetUniformLocation(p, "uVP");
  galaxy_.screen = glGetUniformLocation(p, "uScreen");
  galaxy_.fade = glGetUniformLocation(p, "uFade");

  glGenVertexArrays(1, &galaxyVao_);
  glGenBuffers(1, &galaxyVbo_);
  glBindVertexArray(galaxyVao_);
  glBindBuffer(GL_ARRAY_BUFFER, galaxyVbo_);
  glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 40, (const void*)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 40, (const void*)12);
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 40, (const void*)20);
  glEnableVertexAttribArray(3);
  glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 40, (const void*)36);
  glBindVertexArray(0);

  glGenVertexArrays(1, &starVao_);
  glGenBuffers(1, &starVbo_);
  glBindVertexArray(starVao_);
  glBindBuffer(GL_ARRAY_BUFFER, starVbo_);
  glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_DYNAMIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 40, (const void*)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 40, (const void*)12);
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 40, (const void*)20);
  glEnableVertexAttribArray(3);
  glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 40, (const void*)36);
  glBindVertexArray(0);
  starVersion_ = 0;
  starCount_ = 0;
  galaxyCount_ = 0;

  for (int i = 0; i < MESH_COUNT; i++) {
    MeshData md;
    buildPrefabMesh(i, md);
    if (!md.verts.empty()) prefab_[i] = makeMesh(md);
  }
  glGenVertexArrays(1, &emptyVao_);
  glGenVertexArrays(1, &pointVao_);
  glGenBuffers(1, &pointVbo_);
  glBindVertexArray(pointVao_);
  glBindBuffer(GL_ARRAY_BUFFER, pointVbo_);
  glBufferData(GL_ARRAY_BUFFER, 1024, nullptr, GL_STREAM_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (const void*)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 32, (const void*)12);
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 32, (const void*)28);
  glBindVertexArray(0);
  ready_ = true;
  return true;
}

void Renderer::shutdown() {
  if (!ready_ && patches_.empty()) return;
  for (GpuMesh& m : patches_) destroyMesh(m);
  patches_.clear();
  freePatchSlots_.clear();
  for (int i = 0; i < MESH_COUNT; i++) destroyMesh(prefab_[i]);
  if (emptyVao_) glDeleteVertexArrays(1, &emptyVao_);
  if (pointVao_) glDeleteVertexArrays(1, &pointVao_);
  if (pointVbo_) glDeleteBuffers(1, &pointVbo_);
  if (starVao_) glDeleteVertexArrays(1, &starVao_);
  if (starVbo_) glDeleteBuffers(1, &starVbo_);
  if (galaxyVao_) glDeleteVertexArrays(1, &galaxyVao_);
  if (galaxyVbo_) glDeleteBuffers(1, &galaxyVbo_);
  galaxyVao_ = galaxyVbo_ = 0;
  starVao_ = starVbo_ = 0;
  starVersion_ = 0;
  starCount_ = 0;
  galaxyCount_ = 0;
  emptyVao_ = pointVao_ = pointVbo_ = 0;
  GLuint progs[8] = {lit_.id, flat_.id, atmo_.id, sky_.id, point_.id, star_.id, cloud_.id, galaxy_.id};
  for (GLuint pr : progs)
    if (pr) glDeleteProgram(pr);
  lit_ = LitLoc();
  flat_ = FlatLoc();
  atmo_ = AtmoLoc();
  sky_ = SkyLoc();
  point_ = PointLoc();
  star_ = StarLoc();
  cloud_ = CloudLoc();
  galaxy_ = StarLoc();
  ready_ = false;
}

void Renderer::drawMesh(const GpuMesh& m, const Mat4& model, const Vec3& tint, float emissive, float alpha,
                        float spec) {
  if (!m.vao) return;
  glUniformMatrix4fv(lit_.model, 1, GL_FALSE, model.m);
  glUniform3f(lit_.tint, tint.x, tint.y, tint.z);
  glUniform1f(lit_.emissive, emissive);
  glUniform1f(lit_.alpha, alpha);
  glUniform1f(lit_.spec, spec);
  glBindVertexArray(m.vao);
  glDrawElements(GL_TRIANGLES, m.count, GL_UNSIGNED_SHORT, nullptr);
}

void Renderer::setLitFrame(Game& g, const Mat4& vp) {
  glUniformMatrix4fv(lit_.vp, 1, GL_FALSE, vp.m);
  glUniform3f(lit_.sunColor, g.sunColor.x, g.sunColor.y, g.sunColor.z);
  glUniform3f(lit_.ambient, g.ambient.x, g.ambient.y, g.ambient.z);
  glUniform3f(lit_.fogColor, g.fogColor.x, g.fogColor.y, g.fogColor.z);
  glUniform1f(lit_.fogDensity, g.fogDensity);
}

// ------------------------------------------------------------------ passes

namespace {

void basisOf(const Quat& q, Vec3& r, Vec3& u, Vec3& b) {
  r = rotate(q, Vec3(1, 0, 0));
  u = rotate(q, Vec3(0, 1, 0));
  b = rotate(q, Vec3(0, 0, 1));
}

const float kCx[6] = {-1, 1, 1, -1, 1, -1}, kCy[6] = {-1, -1, 1, -1, 1, 1};

}  // namespace

void Renderer::buildSkyBuffers(const Game& g) {
  starVersion_ = g.skyVersion;

  starCount_ = (int)g.neighbors.size();
  std::vector<float> d;
  d.reserve((size_t)(starCount_ + 1) * 60);
  for (const NeighborStar& n : g.neighbors)
    for (int k = 0; k < 6; k++) {
      d.push_back(n.dir.x); d.push_back(n.dir.y); d.push_back(n.dir.z);
      d.push_back(kCx[k]); d.push_back(kCy[k]);
      d.push_back(n.color.x); d.push_back(n.color.y); d.push_back(n.color.z); d.push_back(n.sizePx);
      d.push_back(n.intensity);
    }
  d.resize(d.size() + 60, 0.0f);  // reserved quad for the local star glare
  glBindBuffer(GL_ARRAY_BUFFER, starVbo_);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(d.size() * sizeof(float)), d.data(), GL_DYNAMIC_DRAW);

  galaxyCount_ = (int)g.galaxies.size();
  std::vector<float> gd;
  gd.reserve((size_t)galaxyCount_ * 60 + 60);
  for (const GalaxyView& gv : g.galaxies) {
    Vec3 col = gv.color * gv.intensity;
    for (int k = 0; k < 6; k++) {
      gd.push_back(gv.dir.x); gd.push_back(gv.dir.y); gd.push_back(gv.dir.z);
      gd.push_back(kCx[k]); gd.push_back(kCy[k]);
      gd.push_back(col.x); gd.push_back(col.y); gd.push_back(col.z); gd.push_back(gv.sizePx);
      gd.push_back(gv.param);
    }
  }
  if (gd.empty()) gd.resize(60, 0.0f);
  glBindBuffer(GL_ARRAY_BUFFER, galaxyVbo_);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(gd.size() * sizeof(float)), gd.data(), GL_DYNAMIC_DRAW);
}

void Renderer::drawSky(Game& g, float aspect, int w, int h, const Mat4& skyVP) {
  glDisable(GL_DEPTH_TEST);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glUseProgram(sky_.id);
  glUniform3f(sky_.right, g.camRight.x, g.camRight.y, g.camRight.z);
  glUniform3f(sky_.up, g.camUp.x, g.camUp.y, g.camUp.z);
  glUniform3f(sky_.fwd, g.camFwd.x, g.camFwd.y, g.camFwd.z);
  glUniform1f(sky_.tanX, g.tanY * aspect);
  glUniform1f(sky_.tanY, g.tanY);
  glUniform3f(sky_.planetUp, g.skyUp.x, g.skyUp.y, g.skyUp.z);
  glUniform3f(sky_.sunDir, g.sunDirCam.x, g.sunDirCam.y, g.sunDirCam.z);
  glUniform1f(sky_.atmo, g.skyAtmo);
  glUniform1f(sky_.day, g.daylight);
  glUniform3f(sky_.horizon, g.skyHorizon.x, g.skyHorizon.y, g.skyHorizon.z);
  glUniform3f(sky_.zenith, g.skyZenith.x, g.skyZenith.y, g.skyZenith.z);
  glUniform3f(sky_.sunset, g.skySunset.x, g.skySunset.y, g.skySunset.z);
  glUniform3f(sky_.sunColor, g.sys.star.color.x, g.sys.star.color.y, g.sys.star.color.z);
  glUniform1f(sky_.sunAng, g.cruiseSky ? 0.0005f : g.sunAngRadius);
  glUniform3f(sky_.nebula, g.sys.nebula.x, g.sys.nebula.y, g.sys.nebula.z);
  glUniform1f(sky_.time, (float)std::fmod(g.time_, 3600.0));
  glBindVertexArray(emptyVao_);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  if (g.skyVersion != starVersion_) buildSkyBuffers(g);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  const float visible = saturate(1.0f - g.skyAtmo * g.daylight * 1.1f);

  // Distant galaxies (spiral, barred, elliptical, irregular smudges).
  if (galaxyCount_ > 0 && visible > 0.01f) {
    glUseProgram(galaxy_.id);
    glUniformMatrix4fv(galaxy_.vp, 1, GL_FALSE, skyVP.m);
    glUniform2f(galaxy_.screen, (float)w, (float)h);
    glUniform1f(galaxy_.fade, visible);
    glBindVertexArray(galaxyVao_);
    glDrawArrays(GL_TRIANGLES, 0, galaxyCount_ * 6);
  }

  // Real neighbouring stars (light-speed destinations) and the local star glare.
  glUseProgram(star_.id);
  glUniformMatrix4fv(star_.vp, 1, GL_FALSE, skyVP.m);
  glUniform2f(star_.screen, (float)w, (float)h);
  glBindVertexArray(starVao_);
  glBindBuffer(GL_ARRAY_BUFFER, starVbo_);
  glUniform1f(star_.fade, visible * g.starFade);
  glDrawArrays(GL_TRIANGLES, 0, starCount_ * 6);
  {
    Vec3 sdir = g.cruiseSky ? g.homeDir : g.sunDirCam;
    float size = g.cruiseSky ? 14.0f + 480.0f / (1.0f + 4.0f * g.homeDistLy)
                             : (float)h * 0.20f * (0.5f + 0.5f * (1.0f - g.skyAtmo * g.daylight));
    float inten = 0.9f * (g.cruiseSky ? g.starFade : 1.0f);
    float sun[60];
    for (int k = 0; k < 6; k++) {
      float* v = sun + k * 10;
      v[0] = sdir.x; v[1] = sdir.y; v[2] = sdir.z;
      v[3] = kCx[k]; v[4] = kCy[k];
      v[5] = g.sys.star.color.x; v[6] = g.sys.star.color.y; v[7] = g.sys.star.color.z; v[8] = size;
      v[9] = inten;
    }
    glBufferSubData(GL_ARRAY_BUFFER, (GLintptr)starCount_ * 60 * sizeof(float), sizeof(sun), sun);
    glUniform1f(star_.fade, 1.0f);
    glDrawArrays(GL_TRIANGLES, starCount_ * 6, 6);
  }
  glDisable(GL_BLEND);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
}

void Renderer::drawPlanet(Game& g, int i) {
  const Planet& P = g.sys.planets[(size_t)i];
  PlanetRuntime& R = g.runtime(i);
  const Vec3d rel = P.center - g.camPos;
  Vec3 sd = toF(g.sunDirFor(i));
  glUniform3f(lit_.sunDir, sd.x, sd.y, sd.z);
  const Vec3 white(1, 1, 1);
  auto sphereAt = [&](float radius) {
    Mat4 m = modelFromBasis(kRight, kUpV, kBack, toF(rel), radius, radius, radius);
    drawMesh(prefab_[MESH_SPHERE], m, P.p.avgCol, 0.0f, 1.0f, 0.0f);
  };
  if (R.terrainMode && R.lod) {
    // Terrain patches live in the rotating planet frame.
    const Quat& q = g.rotQ[(size_t)i];
    Vec3 br, bu, bb;
    basisOf(q, br, bu, bb);
    for (const PatchDraw& d : R.lod->visible()) {
      if (d.gpu == 0 || d.gpu > patches_.size()) continue;
      const GpuMesh& gm = patches_[d.gpu - 1];
      Mat4 m = modelFromBasis(br, bu, bb, toF(rel + rotate(q, d.origin)), 1.0f, 1.0f, 1.0f);
      drawMesh(gm, m, white, 0.0f, 1.0f, 0.0f);
    }
    if (R.showBackup) sphereAt(P.p.radius - P.p.amplitude * 1.3f);
  } else {
    sphereAt(P.p.radius);
  }
}

void Renderer::drawEntities(Game& g, int i) {
  if (i != g.nearIdx || g.nearAlt > 700.0) return;
  PlanetRuntime& R = g.runtime(i);
  if (!R.nearValid) return;
  const Quat& q = g.rotQ[(size_t)i];
  Vec3 sd = toF(g.sunDirFor(i));
  glUniform3f(lit_.sunDir, sd.x, sd.y, sd.z);
  const Vec3d camP = g.camPos;

  for (const Entity& e : R.nearEnts) {
    if (isResource(e.type) && R.mined.count(e.id)) continue;
    float maxD = 200.0f;
    if (isResource(e.type)) maxD = 260.0f;
    else if (e.type == EntType::Fauna) maxD = 160.0f;
    else if (e.type == EntType::Rock || e.type == EntType::FloraBush) maxD = 170.0f;
    Vec3 rel = toF(g.toWorld(i, e.pos) - camP);
    float d = length(rel);
    if (d > maxD) continue;
    Vec3 upW = rotate(q, e.up), fwdW = rotate(q, e.fwd);
    if (!g.frustum.sphereVisible(rel + upW * (e.scale * 2.0f), e.scale * 5.0f + 2.0f)) continue;
    Vec3 pos = rel;
    if (e.type == EntType::Fauna) pos += upW * (0.07f * std::sin((float)g.time_ * 8.0f + e.phase));
    Vec3 right = normalize(cross(fwdW, upW));
    Mat4 m = modelFromBasis(right, upW, -fwdW, pos, e.scale, e.scale, e.scale);
    float emis = 0.0f;
    if (isResource(e.type)) {
      auto it = g.scanned.find(e.id);
      if (it != g.scanned.end() && it->second > g.time_) emis = 0.30f + 0.15f * std::sin((float)g.time_ * 5.0f);
    }
    drawMesh(prefab_[e.mesh], m, e.tint, emis, 1.0f, 0.0f);
  }
  for (const Poi& poi : R.pois) {
    int mesh = poi.type == PoiType::Monolith ? MESH_MONOLITH
               : poi.type == PoiType::Outpost ? MESH_OUTPOST
               : poi.type == PoiType::Wreck   ? MESH_WRECK
                                              : MESH_BEACON;
    Vec3 rel = toF(g.toWorld(i, poi.pos) - camP);
    float d = length(rel);
    if (d > 1800.0f) continue;
    Vec3 upW = rotate(q, poi.up), fwdW = rotate(q, poi.fwd);
    if (!g.frustum.sphereVisible(rel + upW * 6.0f, 16.0f)) continue;
    Vec3 right = normalize(cross(fwdW, upW));
    Mat4 m = modelFromBasis(right, upW, -fwdW, rel, 1.0f, 1.0f, 1.0f);
    drawMesh(prefab_[mesh], m, Vec3(1, 1, 1), 0.0f, 1.0f, 0.0f);
  }
}

void Renderer::drawShip(Game& g) {
  if (g.mode == Mode::InShip && !g.thirdPerson) return;  // cockpit view: no hull in front of the camera
  float d = (float)length(g.sPos - g.camPos);
  if (d > 4000.0f) return;
  Quat q = normalize(g.sQuat * quatAxisAngle(Vec3(0, 0, -1), g.sBank));
  Vec3 r = rotate(q, Vec3(1, 0, 0)), u = rotate(q, Vec3(0, 1, 0)), b = rotate(q, Vec3(0, 0, 1));
  Vec3 sd = toF(normalize(-g.sPos));
  glUniform3f(lit_.sunDir, sd.x, sd.y, sd.z);
  Mat4 m = modelFromBasis(r, u, b, toF(g.sPos - g.camPos), 1.0f, 1.0f, 1.0f);
  drawMesh(prefab_[MESH_SHIP], m, Vec3(0.95f, 0.40f, 0.12f), g.sPulse ? 0.25f : 0.0f, 1.0f, 0.0f);
}

void Renderer::drawPlayer(Game& g) {
  if (g.mode != Mode::OnFoot || !g.thirdPerson) return;
  const Planet& P = g.sys.planets[(size_t)g.pPlanet];
  Vec3 up = toF(normalize(g.pPos - P.center));
  Vec3 fwd = normalize(g.pFwd - up * dot(g.pFwd, up));
  Vec3 right = normalize(cross(fwd, up));
  Vec3 sd = toF(g.sunDirFor(g.pPlanet));
  glUniform3f(lit_.sunDir, sd.x, sd.y, sd.z);
  Vec3 base = toF(g.pPos - g.camPos);
  const Vec3 accent(1.0f, 0.5f, 0.1f);
  const float k = 0.88f;  // astronaut model scale (about 1.85 m tall)
  drawMesh(prefab_[MESH_PLAYER], modelFromBasis(right, up, -fwd, base, k, k, k), accent, 0.0f, 1.0f, 0.0f);

  float swing = g.pGrounded ? std::sin(g.walkPhase) * 0.65f * saturate(g.pSpeedH / 5.0f) : 0.25f;
  auto limb = [&](int mesh, const Vec3& pivot, float th) {
    float c = std::cos(th), sn = std::sin(th);
    Vec3 upL = up * c - fwd * sn;
    Vec3 fwdL = fwd * c + up * sn;
    drawMesh(prefab_[mesh], modelFromBasis(right, upL, -fwdL, pivot, k, k, k), accent, 0.0f, 1.0f, 0.0f);
  };
  for (int s = -1; s <= 1; s += 2) {
    float fs = (float)s;
    limb(MESH_PLAYER_LEG, base + up * (0.90f * k) + right * (0.13f * k * fs), fs * swing);
    float armTh = -fs * swing * 0.8f;
    if (s > 0 && g.beamActive) armTh = 1.35f;  // aiming arm while mining
    limb(MESH_PLAYER_ARM, base + up * (1.52f * k) + right * (0.36f * k * fs), armTh);
  }
}

void Renderer::drawTransparent(Game& g, const Mat4& vp, int, int h) {
  const bool cruise = g.inCruise();
  glEnable(GL_BLEND);
  glDepthMask(GL_FALSE);

  // Oceans / lava seas.
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glUseProgram(lit_.id);
  for (size_t i = 0; i < g.sys.planets.size(); i++) {
    if (cruise) break;
    const Planet& P = g.sys.planets[i];
    if (!P.p.hasWater) continue;
    Vec3d rel = P.center - g.camPos;
    if (length(rel) > (double)P.p.radius * 40.0) continue;
    Vec3 sd = toF(g.sunDirFor((int)i));
    glUniform3f(lit_.sunDir, sd.x, sd.y, sd.z);
    float rad = P.p.radius + P.p.waterLevel;
    bool lava = P.p.biome == Biome::Volcanic;
    Mat4 m = modelFromBasis(kRight, kUpV, kBack, toF(rel), rad, rad, rad);
    drawMesh(prefab_[MESH_SPHERE], m, P.p.waterCol, lava ? 0.9f : 0.0f, lava ? 1.0f : 0.82f, lava ? 0.0f : 0.7f);
  }

  // Cloud layers: cull back faces from outside the shell, front faces from inside it.
  glUseProgram(cloud_.id);
  glUniformMatrix4fv(cloud_.vp, 1, GL_FALSE, vp.m);
  glUniform1f(cloud_.time, (float)std::fmod(g.time_, 3600.0));
  for (size_t i = 0; i < g.sys.planets.size(); i++) {
    if (cruise) break;
    const Planet& P = g.sys.planets[i];
    if (P.p.atmoDensity < 0.3f || P.p.biome == Biome::Barren) continue;
    Vec3d rel = P.center - g.camPos;
    double dist = length(rel);
    if (dist > (double)P.p.radius * 40.0) continue;
    float rad = P.p.radius + P.p.amplitude * 1.6f + P.p.radius * 0.012f;
    float cover = 0.52f;
    Vec3 col = lerp(Vec3(0.96f, 0.97f, 0.98f), P.p.skyHorizon, 0.2f);
    switch (P.p.biome) {
      case Biome::Desert: cover = 0.62f; break;
      case Biome::Toxic: cover = 0.42f; col = lerp(Vec3(0.8f, 0.85f, 0.5f), P.p.skyHorizon, 0.3f); break;
      case Biome::Volcanic: cover = 0.46f; col = Vec3(0.28f, 0.24f, 0.24f); break;
      case Biome::Exotic: cover = 0.50f; col = lerp(Vec3(1.0f, 0.9f, 1.0f), P.p.skyHorizon, 0.35f); break;
      default: break;
    }
    Vec3 sd = toF(g.sunDirFor((int)i));
    glUniform3f(cloud_.sunDir, sd.x, sd.y, sd.z);
    glUniform3f(cloud_.color, col.x, col.y, col.z);
    glUniform1f(cloud_.cover, cover);
    Vec3 br, bu, bb;
    basisOf(g.rotQ[i], br, bu, bb);  // clouds ride along with the planet's rotation
    Mat4 m = modelFromBasis(br, bu, bb, toF(rel), rad, rad, rad);
    glUniformMatrix4fv(cloud_.model, 1, GL_FALSE, m.m);
    glCullFace(dist < (double)rad ? GL_FRONT : GL_BACK);
    glBindVertexArray(prefab_[MESH_SPHERE].vao);
    glDrawElements(GL_TRIANGLES, prefab_[MESH_SPHERE].count, GL_UNSIGNED_SHORT, nullptr);
  }
  glCullFace(GL_BACK);

  // Atmosphere glow shells.
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
  glUseProgram(atmo_.id);
  glUniformMatrix4fv(atmo_.vp, 1, GL_FALSE, vp.m);
  for (size_t i = 0; i < g.sys.planets.size(); i++) {
    if (cruise) break;
    const Planet& P = g.sys.planets[i];
    if (P.p.atmoDensity <= 0.0f) continue;
    Vec3d rel = P.center - g.camPos;
    double dist = length(rel);
    float rad = P.p.radius + P.p.atmoHeight * 0.13f;
    if (dist < (double)rad * 1.02 || dist > (double)P.p.radius * 60.0) continue;
    Vec3 sd = toF(g.sunDirFor((int)i));
    Vec3 col = lerp(P.p.skyHorizon, P.p.skyZenith, 0.6f);
    glUniform3f(atmo_.color, col.x, col.y, col.z);
    glUniform1f(atmo_.strength, 1.3f * P.p.atmoDensity);
    glUniform3f(atmo_.sunDir, sd.x, sd.y, sd.z);
    Mat4 m = modelFromBasis(kRight, kUpV, kBack, toF(rel), rad, rad, rad);
    glUniformMatrix4fv(atmo_.model, 1, GL_FALSE, m.m);
    glBindVertexArray(prefab_[MESH_SPHERE].vao);
    glDrawElements(GL_TRIANGLES, prefab_[MESH_SPHERE].count, GL_UNSIGNED_SHORT, nullptr);
  }

  // Flat additive effects: landmark beams, scan pulse, mining beam, jetpack flames.
  glUseProgram(flat_.id);
  glUniformMatrix4fv(flat_.vp, 1, GL_FALSE, vp.m);
  auto drawFlat = [&](int mesh, const Mat4& m, const Vec3& c, float a, float grad) {
    glUniformMatrix4fv(flat_.model, 1, GL_FALSE, m.m);
    glUniform3f(flat_.color, c.x, c.y, c.z);
    glUniform1f(flat_.alpha, a);
    glUniform1f(flat_.grad, grad);
    glBindVertexArray(prefab_[mesh].vao);
    glDrawElements(GL_TRIANGLES, prefab_[mesh].count, GL_UNSIGNED_SHORT, nullptr);
  };
  glDisable(GL_CULL_FACE);
  for (size_t i = 0; i < g.sys.planets.size(); i++) {
    if (cruise) break;
    PlanetRuntime& R = g.runtime((int)i);
    if (!R.poisBuilt || !R.terrainMode) continue;
    for (const Poi& poi : R.pois) {
      if (R.usedPois.count(poi.id)) continue;
      Vec3 rel = toF(g.toWorld((int)i, poi.pos) - g.camPos);
      float d = length(rel);
      if (d > 20000.0f || d < 6.0f) continue;
      Vec3 col = poi.type == PoiType::Monolith  ? Vec3(0.3f, 0.9f, 1.0f)
                 : poi.type == PoiType::Outpost ? Vec3(1.0f, 0.8f, 0.3f)
                 : poi.type == PoiType::Wreck   ? Vec3(1.0f, 0.4f, 0.3f)
                                                : Vec3(0.4f, 1.0f, 0.6f);
      float rad = std::max(1.2f, d * 0.0018f);
      Vec3 upW = g.vecToWorld((int)i, poi.up);
      Vec3 t1, t2;
      tangentBasis(upW, t1, t2);
      Mat4 m = modelFromBasis(t1, upW, t2, rel, rad, 260.0f, rad);
      drawFlat(MESH_CYLINDER, m, col, 0.55f, 1.0f);
    }
  }
  if (g.mode == Mode::OnFoot && g.scanRingT < 1.2f) {
    float t = g.scanRingT / 1.2f;
    float rad = 300.0f * t + 1.0f;
    Mat4 m = modelFromBasis(kRight, kUpV, kBack, toF(g.pPos - g.camPos), rad, rad, rad);
    drawFlat(MESH_SPHERE, m, Vec3(0.3f, 0.9f, 1.0f), 0.10f * (1.0f - t), 0.0f);
  }
  if (g.beamActive) {
    Vec3 s = toF(g.beamStart - g.camPos), e = toF(g.beamEnd - g.camPos);
    Vec3 dv = e - s;
    float len = length(dv);
    if (len > 0.01f) {
      Vec3 u = dv / len, t1, t2;
      tangentBasis(u, t1, t2);
      float flick = 0.75f + 0.25f * std::sin((float)g.time_ * 40.0f);
      Mat4 m = modelFromBasis(t1, u, t2, s, 0.05f, len, 0.05f);
      drawFlat(MESH_CYLINDER, m, Vec3(0.5f, 1.0f, 1.0f), 0.9f * flick, 0.0f);
      Mat4 m2 = modelFromBasis(t1, u, t2, s, 0.12f, len, 0.12f);
      drawFlat(MESH_CYLINDER, m2, Vec3(0.2f, 0.7f, 1.0f), 0.25f * flick, 0.0f);
    }
  }
  if (g.mode == Mode::OnFoot && g.thirdPerson && g.pJetting) {
    const Planet& P = g.sys.planets[(size_t)g.pPlanet];
    Vec3 up = toF(normalize(g.pPos - P.center));
    Vec3 fwd = normalize(g.pFwd - up * dot(g.pFwd, up));
    Vec3 right = normalize(cross(fwd, up));
    Vec3 base = toF(g.pPos - g.camPos);
    float flick = 0.8f + 0.2f * std::sin((float)g.time_ * 55.0f);
    for (int s = -1; s <= 1; s += 2) {
      Vec3 start = base + up * 0.85f - fwd * 0.30f + right * (0.10f * (float)s);
      drawFlat(MESH_CYLINDER, modelFromBasis(right, -up, fwd, start, 0.08f, 1.3f * flick, 0.08f), Vec3(1.0f, 0.55f, 0.2f), 0.85f, 1.0f);
      drawFlat(MESH_CYLINDER, modelFromBasis(right, -up, fwd, start, 0.045f, 0.8f * flick, 0.045f), Vec3(1.0f, 0.9f, 0.6f), 0.9f, 1.0f);
    }
  }
  glEnable(GL_CULL_FACE);

  // Particles and space dust (dust is fixed in space, so it streaks past when you fly fast).
  std::vector<float> data;
  data.reserve((g.particles.size() + 350) * 8);
  for (const Particle& p : g.particles) {
    Vec3 rel = toF(p.pos - g.camPos);
    float a = saturate(p.life / p.maxLife);
    data.push_back(rel.x); data.push_back(rel.y); data.push_back(rel.z);
    data.push_back(p.col.x); data.push_back(p.col.y); data.push_back(p.col.z); data.push_back(a);
    data.push_back(p.size);
  }
  if (g.skyAtmo < 0.6f && !cruise) {
    const double cs = 60.0;
    const int K = 3;
    const long cx0 = (long)std::floor(g.camPos.x / cs), cy0 = (long)std::floor(g.camPos.y / cs),
               cz0 = (long)std::floor(g.camPos.z / cs);
    const float vis = 1.0f - g.skyAtmo / 0.6f;
    for (int dz = -K; dz <= K; dz++)
      for (int dy = -K; dy <= K; dy++)
        for (int dx = -K; dx <= K; dx++) {
          uint64_t hh = hashCombine(hashCombine((uint64_t)(cx0 + dx), (uint64_t)(cy0 + dy)), (uint64_t)(cz0 + dz));
          if (u01(hh) < 0.45f) continue;
          uint64_t hx = splitmix64(hh), hy = splitmix64(hx), hz = splitmix64(hy);
          Vec3d wp(((double)(cx0 + dx) + (double)u01(hx)) * cs, ((double)(cy0 + dy) + (double)u01(hy)) * cs,
                   ((double)(cz0 + dz) + (double)u01(hz)) * cs);
          Vec3 rel = toF(wp - g.camPos);
          float fade = saturate(1.0f - length(rel) / (float)(K * cs));
          if (fade <= 0.0f) continue;
          data.push_back(rel.x); data.push_back(rel.y); data.push_back(rel.z);
          data.push_back(0.80f); data.push_back(0.85f); data.push_back(1.0f); data.push_back(0.55f * vis * fade);
          data.push_back(2.2f);
        }
  }
  if (!data.empty()) {
    glUseProgram(point_.id);
    glUniformMatrix4fv(point_.vp, 1, GL_FALSE, vp.m);
    glUniform1f(point_.scale, (float)h * 0.5f / g.tanY);
    glBindVertexArray(pointVao_);
    glBindBuffer(GL_ARRAY_BUFFER, pointVbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(data.size() * sizeof(float)), data.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_POINTS, 0, (GLsizei)(data.size() / 8));
  }
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
}

void Renderer::render(Game& g, int w, int h) {
  if (!ready_ || w <= 0 || h <= 0) return;
  glViewport(0, 0, w, h);
  glDisable(GL_BLEND);
  glDepthMask(GL_TRUE);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  const float aspect = (float)w / (float)h;
  Mat4 view = viewFromBasis(g.camRight, g.camUp, g.camFwd);
  Mat4 proj = perspective(g.fov, aspect, g.nearP, g.farP);
  Mat4 vp = mul(proj, view);

  Mat4 skyVP = mul(perspective(g.fov, aspect, 0.1f, 1000.0f), view);
  drawSky(g, aspect, w, h, skyVP);

  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LEQUAL);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glUseProgram(lit_.id);
  setLitFrame(g, vp);
  if (!g.inCruise()) {
    for (size_t i = 0; i < g.sys.planets.size(); i++) drawPlanet(g, (int)i);
    for (size_t i = 0; i < g.sys.planets.size(); i++) drawEntities(g, (int)i);
  }
  drawShip(g);
  drawPlayer(g);
  drawTransparent(g, vp, w, h);
  glBindVertexArray(0);
}

}  // namespace sg
