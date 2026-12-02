// Headless simulation test: exercises universe generation, terrain LOD, on-foot
// movement, mining, scanning, ship flight, landing and warp without any GPU.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../app/src/main/cpp/game/game.h"

using namespace sg;

namespace {
int g_fail = 0;
#define CHECK(cond, msg)                                    \
  do {                                                      \
    if (!(cond)) { std::printf("FAIL: %s\n", msg); g_fail++; } \
    else std::printf("ok:   %s\n", msg);                    \
  } while (0)

struct NullUploader : MeshUploader {
  uint32_t next = 1;
  int live = 0;
  uint32_t uploadPatch(const MeshData& m, int* indexCount) override {
    *indexCount = (int)m.indices.size();
    live++;
    return next++;
  }
  void releasePatch(uint32_t) override { live--; }
};

bool finite3(const Vec3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void step(Game& g, InputState& in, int frames, bool prepare = true) {
  for (int i = 0; i < frames; i++) {
    g.update(1.0f / 60.0f, in);
    if (prepare) g.prepareFrame(16.0f / 9.0f);
    in.clearEdges();
  }
}
}  // namespace

int main() {
  NullUploader up;
  Game g(&up);
  g.newGame(20240601ull);

  std::printf("System %s (%s), %zu bodies, start planet %s [%s]\n", g.sys.name.c_str(), g.sys.star.cls.c_str(),
              g.sys.planets.size(), g.sys.planets[(size_t)g.nearIdx].name.c_str(),
              biomeName(g.sys.planets[(size_t)g.nearIdx].p.biome));
  CHECK(g.sys.planets.size() >= 3, "system has several planets");
  CHECK(g.mode == Mode::OnFoot && g.sLanded, "start on foot next to landed ship");

  InputState in;
  step(g, in, 240);
  // Camera toggle: third person by default, first person after toggling.
  CHECK(g.thirdPerson && g.camBack > 1.0f, "third-person camera is active by default");
  in.camPressed = true;
  step(g, in, 60);
  CHECK(!g.thirdPerson && g.camBack == 0.0f, "camera toggles to first person");
  in.camPressed = true;
  step(g, in, 60);
  {
    const Planet& P = g.sys.planets[(size_t)g.nearIdx];
    Vec3d l = g.pPos - P.center;
    double gr = g.surfaceRadius(g.nearIdx, normalize(l));
    CHECK(std::fabs(length(l) - gr) < 0.5 && g.pGrounded, "player rests on the terrain surface");
    auto* lod = g.runtime(g.nearIdx).lod.get();
    CHECK(lod && lod->visible().size() > 10, "terrain LOD produces visible patches around the player");
    CHECK(g.runtime(g.nearIdx).terrainMode, "planet switched to terrain mode");
  }

  // Walk and jetpack.
  in.moveY = 1.0f; in.runHeld = true;
  auto t0 = std::chrono::steady_clock::now();
  step(g, in, 600);
  double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  std::printf("600 walking frames (incl. terrain streaming) took %.1f ms host time\n", ms);
  CHECK(finite3(g.pPos) && finite3(g.camPos), "positions finite after running");
  in.moveY = 0; in.runHeld = false;
  in.jumpPressed = true; in.jumpHeld = true;
  double r0 = length(g.pPos - g.sys.planets[(size_t)g.nearIdx].center);
  step(g, in, 90);
  double r1 = length(g.pPos - g.sys.planets[(size_t)g.nearIdx].center);
  CHECK(r1 > r0 + 3.0, "jetpack lifts the player");
  in.jumpHeld = false;
  step(g, in, 400);
  CHECK(g.pGrounded, "player falls back and lands");

  // Scan and mine the nearest resource.
  in.scanPressed = true;
  step(g, in, 2);
  PlanetRuntime& R = g.runtime(g.nearIdx);
  const Planet& P = g.sys.planets[(size_t)g.nearIdx];
  CHECK(!R.nearEnts.empty(), "entities generated around the player");
  int resCount = 0;
  const Entity* target = nullptr;
  for (const Entity& e : R.nearEnts)
    if (isResource(e.type)) { resCount++; if (!target) target = &e; }
  CHECK(resCount > 0, "resource deposits exist nearby");
  if (target) {
    Entity e = *target;
    Vec3d at = P.center + e.pos;
    Vec3 up = e.up;
    Vec3 t1, t2;
    tangentBasis(up, t1, t2);
    g.pPos = at + toD(t1) * 6.0 + toD(up) * 0.1;
    g.pFwd = -t1;
    g.pPitch = 0.0f;
    g.pVel = Vec3();
    int before = g.countOf(resourceOf(e.type));
    in.mineHeld = true;
    // Aim at the deposit centre: pitch slightly up towards its centre height.
    for (int i = 0; i < 300; i++) {
      g.update(1.0f / 60.0f, in);
      g.prepareFrame(16.0f / 9.0f);
      in.clearEdges();
      Vec3d toT = (P.center + e.pos + toD(e.up) * (double)(e.scale * 0.9f)) - g.camPos;
      Vec3 dirT = normalize(toF(toT));
      g.pPitch = std::asin(clampf(dot(dirT, up), -1.0f, 1.0f));
    }
    in.mineHeld = false;
    int after = g.countOf(resourceOf(e.type));
    std::printf("mined %s: %d -> %d\n", resourceName(resourceOf(e.type)), before, after);
    CHECK(after > before, "mining beam collects resources into the inventory");
  }

  // Enter ship, launch, fly.
  g.pPos = g.sPos + toD(rotate(g.sQuat, Vec3(1, 0, 0))) * 4.0;
  g.update(1.0f / 60.0f, in);
  in.usePressed = true;
  step(g, in, 2);
  CHECK(g.mode == Mode::InShip, "boarded the ship");
  in.landPressed = true;
  step(g, in, 2);
  CHECK(!g.sLanded, "ship launched");
  in.moveY = 1.0f; in.steerY = 0.6f;
  step(g, in, 120);
  in.steerY = 0.0f;
  step(g, in, 240);
  CHECK(finite3(g.sPos) && g.sAlt > 100.0f, "ship climbs away from the surface");
  in.boostHeld = true;
  step(g, in, 600);
  std::printf("ship alt %.0f m, speed %.0f m/s\n", g.sAlt, g.sSpeed);
  CHECK(g.sSpeed > 1000.0f, "pulse drive accelerates beyond cruise speed");
  in.boostHeld = false; in.moveY = 0; in.brakeHeld = true;
  step(g, in, 300);
  in.brakeHeld = false;

  // Warp.
  g.addItem(RES_SODIUM, 30);
  in.boostHeld = true; in.moveY = 1.0f;
  for (int i = 0; i < 1200 && g.nearAlt < 9000.0; i++) step(g, in, 1);
  in.boostHeld = false; in.moveY = 0;
  in.brakeHeld = true; step(g, in, 120); in.brakeHeld = false;
  CHECK(g.nearAlt > 8000.0, "ship is clear of all surfaces for warp");
  std::string oldName = g.sys.name;
  CHECK(g.neighbors.size() > 1000, "over a thousand real neighbouring stars are catalogued");
  {
    Vec3 f = g.neighbors[0].dir;
    Vec3 right = normalize(cross(f, Vec3(0, 1, 0)));
    Vec3 up = cross(right, f);
    g.sQuat = quatFromBasis(right, up, -f);
    step(g, in, 2);
    CHECK(g.warpTargetValid, "aiming at a star selects it as the warp target");
  }
  std::string expect = g.neighbors[(size_t)g.warpTargetIdx].name;
  in.warpPressed = true;
  step(g, in, 40);
  CHECK(g.speedInC() > 1.0f, "speed readout exceeds the speed of light during warp");
  step(g, in, 4 * 60);
  CHECK(g.sys.name == expect && g.jumpCount == 1, "warp arrives at the star that was aimed at");
  std::printf("new system: %s (%zu bodies)\n", g.sys.name.c_str(), g.sys.planets.size());

  // Dive to a planet of the new system and land.
  {
    int tgt = 0;
    const Planet& T = g.sys.planets[(size_t)tgt];
    Vec3d to = T.center - g.sPos;
    Vec3 f = normalize(toF(to));
    Vec3 right = normalize(cross(f, Vec3(0, 1, 0)));
    Vec3 up = cross(right, f);
    g.sQuat = quatFromBasis(right, up, -f);
    in.boostHeld = true; in.moveY = 1.0f;
    for (int i = 0; i < 3000 && g.nearAlt > 400.0; i++) {
      // Keep nose on the planet while diving.
      Vec3 ff = normalize(toF(T.center - g.sPos));
      Vec3 rr = normalize(cross(ff, Vec3(0, 1, 0)));
      g.sQuat = quatFromBasis(rr, cross(rr, ff), -ff);
      step(g, in, 1);
    }
    in.boostHeld = false; in.moveY = 0; in.brakeHeld = true;
    step(g, in, 240);
    in.brakeHeld = false;
    std::printf("approach: alt %.0f m, speed %.0f m/s\n", g.nearAlt, g.sSpeed);
    CHECK(finite3(g.sPos) && g.nearAlt > -1.0, "controlled approach without tunnelling through the ground");
    // Descend gently by pointing down and flying slowly.
    Vec3 pUp = toF(normalize(g.sPos - T.center));
    for (int i = 0; i < 60 * 60 && g.sAlt > 120.0f; i++) {
      Vec3 ff = -pUp;
      Vec3 rr = normalize(cross(ff, Vec3(1, 0, 0)));
      g.sQuat = quatFromBasis(rr, cross(rr, ff), -ff);
      in.moveY = 0.3f;
      step(g, in, 1);
      pUp = toF(normalize(g.sPos - T.center));
    }
    in.moveY = 0;
    in.brakeHeld = true; step(g, in, 180); in.brakeHeld = false;
    in.landPressed = true;
    step(g, in, 2);
    step(g, in, 60 * 40);
    std::printf("landing: landed=%d alt=%.1f shield=%.0f\n", (int)g.sLanded, g.sAlt, g.sShield);
    CHECK(g.sLanded, "automatic landing sequence completes");
    in.usePressed = true;
    step(g, in, 2);
    CHECK(g.mode == Mode::OnFoot, "exited the ship onto the new planet");
  }

  CHECK(g.units > 100, "units earned from discoveries");
  g.releaseGpu();
  CHECK(up.live == 0, "all GPU patches released");
  std::printf("\n%s (%d failures)\n", g_fail ? "SOME TESTS FAILED" : "ALL TESTS PASSED", g_fail);
  return g_fail ? 1 : 0;
}
