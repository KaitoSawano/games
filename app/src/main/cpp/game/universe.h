#pragma once
// Procedural universe: galaxy grid -> star systems -> planets/moons -> terrain field.
// Everything is a pure function of the universe seed so the world is fully
// deterministic and never has to be stored.
#include <cstdint>
#include <string>
#include <vector>

#include "../core/mathx.h"

namespace sg {

enum class Biome : uint8_t { Lush, Desert, Frozen, Toxic, Volcanic, Barren, Exotic };
enum class Hazard : uint8_t { None, Toxic, Radiation, Cold, Heat };

const char* biomeName(Biome b);
const char* hazardName(Hazard h);

struct PlanetParams {
  uint64_t seed = 0;
  float radius = 2500.0f;     // metres
  float gravity = 9.0f;       // m/s^2
  Biome biome = Biome::Lush;
  Hazard hazard = Hazard::None;
  float hazardIntensity = 0.0f;

  float amplitude = 80.0f;    // terrain height scale in metres
  bool hasWater = false;      // ocean (or lava) sphere
  float waterLevel = 0.0f;    // metres relative to nominal radius
  float atmoDensity = 0.8f;   // 0 = vacuum
  float atmoHeight = 2000.0f; // metres, visual atmosphere thickness
  float fogDensity = 0.0005f;

  float ridgeMix = 0.3f;
  float roughness = 0.3f;
  float terrace = 0.0f;
  float craters = 0.0f;
  float snow = 0.0f;
  bool hasLife = true;

  Vec3 colLow, colMid, colMid2, colHigh, colPeak;
  Vec3 waterCol, skyHorizon, skyZenith, sunsetCol;
  Vec3 floraA, floraB, faunaCol, avgCol;
};

struct Planet {
  std::string name;
  PlanetParams p;
  Vec3d center;        // position in the system frame (star at origin)
  int parent = -1;     // index of parent planet for moons
  bool isMoon = false;
};

struct Star {
  Vec3 color;
  float radius = 12000.0f;
  std::string cls;
};

struct StarSystem {
  uint64_t seed = 0;
  int gx = 0, gy = 0, gz = 0;
  std::string name;
  Star star;
  Vec3 nebula;
  std::vector<Planet> planets;
};

StarSystem generateSystem(uint64_t universeSeed, int gx, int gy, int gz);

// Cheap preview of a galaxy cell's star (name and class) without generating its planets.
struct StarPeek {
  std::string name;
  Star star;
};
StarPeek peekStar(uint64_t universeSeed, int gx, int gy, int gz);
// Jitter in [0,1)^3 that places the star inside its galaxy cell.
Vec3 galaxyCellOffset(uint64_t universeSeed, int gx, int gy, int gz);

// Height in metres relative to the nominal radius, for a unit direction.
float terrainHeight(const PlanetParams& p, const Vec3d& dir);
// Surface albedo for a terrain point (slope: 0 flat .. 1 vertical).
Vec3 terrainAlbedo(const PlanetParams& p, float h, float slope, const Vec3d& dir);
// Approximate slope measure at a direction (0 flat .. 1 vertical).
float terrainSlopeAt(const PlanetParams& p, const Vec3d& dir);

}  // namespace sg
