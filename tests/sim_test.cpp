// Headless simulation test: exercises universe generation, terrain LOD, on-foot
// movement, mining, scanning, ship flight, landing and warp without any GPU.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../app/src/main/cpp/game/game.h"
#include "../app/src/main/cpp/platform/audio_synth.h"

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
  g.newGame(20240601ull, 1.7e9);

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

  // Planetary motion follows the real-time clock: planets orbit and rotate, the player rides the ground.
  {
    int pi = g.pPlanet;
    Vec3d c0 = g.sys.planets[(size_t)pi].center;
    Vec3d w0 = g.pPos;
    double r0 = length(g.pLocal);
    Quat q0 = g.rotQ[(size_t)pi];
    for (int k = 0; k < 3; k++) {  // cycle x1 -> x3600
      in.timePressed = true;
      step(g, in, 1);
    }
    CHECK(g.timeScaleIdx == 3, "time scale cycles up to x3600");
    step(g, in, 120);
    Quat q1 = g.rotQ[(size_t)pi];
    double dq = std::fabs(q0.w * q1.w + q0.x * q1.x + q0.y * q1.y + q0.z * q1.z);
    CHECK(dq < 0.9999, "planet rotates over time");
    CHECK(length(g.sys.planets[(size_t)pi].center - c0) > 10.0, "planet moves along its orbit");
    CHECK(length(g.pPos - w0) > 5.0, "player's world position follows the rotating, orbiting ground");
    CHECK(std::fabs(length(g.pLocal) - r0) < 5.0 && g.pGrounded, "player stays attached to the ground");
    in.timePressed = true; step(g, in, 1); in.timePressed = false;
    CHECK(g.timeScaleIdx == 0, "time scale wraps back to real time");
    CHECK(g.universeTime > 1.7e9, "universe time is based on the real clock");
  }
  {
    int asteroids = 0;
    for (const Planet& pl : g.sys.planets) asteroids += pl.isAsteroid ? 1 : 0;
    CHECK(asteroids >= 2, "asteroids exist in the system");
  }

  // Scan and mine the nearest resource.
  in.scanPressed = true;
  step(g, in, 2);
  PlanetRuntime& R = g.runtime(g.nearIdx);
  CHECK(!R.nearEnts.empty(), "entities generated around the player");
  int resCount = 0;
  const Entity* target = nullptr;
  for (const Entity& e : R.nearEnts)
    if (isResource(e.type)) { resCount++; if (!target) target = &e; }
  CHECK(resCount > 0, "resource deposits exist nearby");
  if (target) {
    Entity e = *target;
    Vec3 up = e.up;
    Vec3 t1, t2;
    tangentBasis(up, t1, t2);
    g.pLocal = e.pos + toD(t1) * 6.0 + toD(up) * 0.1;
    g.pFwdL = -t1;
    g.pPitch = 0.0f;
    g.pVelL = Vec3();
    int before = g.countOf(resourceOf(e.type));
    in.mineHeld = true;
    for (int i = 0; i < 300; i++) {
      g.update(1.0f / 60.0f, in);
      g.prepareFrame(16.0f / 9.0f);
      in.clearEdges();
      Vec3d toT = g.toWorld(g.nearIdx, e.pos + toD(e.up) * (double)(e.scale * 0.9f)) - g.camPos;
      Vec3 dirT = normalize(toF(toT));
      g.pPitch = std::asin(clampf(dot(dirT, g.vecToWorld(g.nearIdx, up)), -1.0f, 1.0f));
    }
    in.mineHeld = false;
    int after = g.countOf(resourceOf(e.type));
    std::printf("mined %s: %d -> %d\n", resourceName(resourceOf(e.type)), before, after);
    CHECK(after > before, "mining beam collects resources into the inventory");
  }

  // Enter ship, launch, fly.
  g.pLocal = g.toLocal(g.pPlanet, g.sPos + toD(rotate(g.sQuat, Vec3(1, 0, 0))) * 4.0);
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
  step(g, in, 150);
  CHECK(g.speedInC() > 1.0, "speed readout exceeds the speed of light during warp");
  for (int i = 0; i < 60 * 60 && g.jumpKind != JUMP_NONE; i++) step(g, in, 1);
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

  // Intergalactic jump.
  {
    g.addItem(RES_SODIUM, 60);
    CHECK(g.galaxies.size() > 300, "hundreds of neighbouring galaxies are visible");
    // Board the ship again, take off and clear the surface.
    g.pLocal = g.toLocal(g.pPlanet, g.sPos + toD(rotate(g.sQuat, Vec3(1, 0, 0))) * 4.0);
    step(g, in, 2);
    in.usePressed = true; step(g, in, 2);
    CHECK(g.mode == Mode::InShip, "re-boarded the ship in the new system");
    in.landPressed = true; step(g, in, 2);
    in.boostHeld = true; in.moveY = 1.0f;
    for (int i = 0; i < 2400 && g.nearAlt < 9000.0; i++) step(g, in, 1);
    in.boostHeld = false; in.moveY = 0; in.brakeHeld = true; step(g, in, 150); in.brakeHeld = false;
    Vec3 f = g.galaxies[10].dir;
    Vec3 right = normalize(cross(f, Vec3(0, 1, 0)));
    g.sQuat = quatFromBasis(right, cross(right, f), -f);
    step(g, in, 2);
    CHECK(g.galaxyTargetValid, "aiming at a galaxy selects it");
    std::string oldGal = g.galaxy.name;
    int64_t ox = g.galX, oy = g.galY, oz = g.galZ;
    in.galaxyPressed = true;
    step(g, in, 60 * 40);
    CHECK(g.galaxyJumps == 1 && (g.galX != ox || g.galY != oy || g.galZ != oz), "intergalactic jump arrives in another galaxy");
    std::printf("galaxy %s -> %s (%s)\n", oldGal.c_str(), g.galaxy.name.c_str(), galaxyTypeName(g.galaxy.type));
    CHECK(g.jumpKind == JUMP_NONE && !g.cruiseSky, "light drive disengages after arrival");
  }

  // Procedural audio: finite, audible when active, silent when muted.
  {
    AudioSynth syn(48000);
    syn.params.engine.store(1.0f);
    syn.params.wind.store(0.8f);
    syn.params.space.store(1.0f);
    syn.params.beam.store(1.0f);
    for (int ev = 1; ev < SND_COUNT; ev++) syn.trigger(ev);
    std::vector<int16_t> buf(48000 * 2 * 2);
    syn.render(buf.data(), 48000 * 2);
    double sum = 0.0; int peak = 0; bool finiteOk = true;
    for (int16_t v : buf) { sum += (double)v * v; peak = std::max(peak, std::abs((int)v)); }
    double rms = std::sqrt(sum / (double)buf.size());
    std::printf("audio rms %.0f peak %d\n", rms, peak);
    CHECK(finiteOk && rms > 300.0 && peak < 32767, "audio synth produces audible, non-clipping output");
    AudioSynth quiet(48000);
    quiet.params.master.store(0.0f);
    quiet.params.engine.store(1.0f);
    quiet.trigger(SND_SCAN);
    quiet.render(buf.data(), 48000);
    int qpeak = 0;
    for (int i = 0; i < 48000 * 2; i++) qpeak = std::max(qpeak, std::abs((int)buf[(size_t)i]));
    CHECK(qpeak == 0, "muted audio is silent");
  }

  CHECK(g.units > 100, "units earned from discoveries");
  g.releaseGpu();
  CHECK(up.live == 0, "all GPU patches released");
  std::printf("\n%s (%d failures)\n", g_fail ? "SOME TESTS FAILED" : "ALL TESTS PASSED", g_fail);
  return g_fail ? 1 : 0;
}
