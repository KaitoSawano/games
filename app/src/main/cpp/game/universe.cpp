#include "universe.h"

#include <cctype>

#include "../core/noise.h"

namespace sg {

const char* biomeName(Biome b) {
  switch (b) {
    case Biome::Lush: return "Lush";
    case Biome::Desert: return "Arid";
    case Biome::Frozen: return "Frozen";
    case Biome::Toxic: return "Toxic";
    case Biome::Volcanic: return "Volcanic";
    case Biome::Barren: return "Barren";
    case Biome::Exotic: return "Exotic";
  }
  return "Unknown";
}

const char* hazardName(Hazard h) {
  switch (h) {
    case Hazard::None: return "None";
    case Hazard::Toxic: return "Toxic Atmosphere";
    case Hazard::Radiation: return "Radiation";
    case Hazard::Cold: return "Extreme Cold";
    case Hazard::Heat: return "Extreme Heat";
  }
  return "None";
}

namespace {

std::string makeName(Rng& r, int minSyl, int maxSyl) {
  static const char* syl[] = {"ka", "ro", "vi", "sa", "lum", "eth", "dor", "an", "ix", "or", "zen", "tal",
                              "mir", "vek", "ul", "ha", "bel", "tor", "ny", "qua", "fen", "gar", "shi", "mo"};
  const int count = (int)(sizeof(syl) / sizeof(syl[0]));
  int n = minSyl + (int)(r.next() * (float)(maxSyl - minSyl + 1));
  if (n > maxSyl) n = maxSyl;
  std::string s;
  for (int i = 0; i < n; i++) s += syl[(int)(r.next() * (float)count) % count];
  s[0] = (char)std::toupper((unsigned char)s[0]);
  return s;
}

Vec3 jit(Rng& r, const Vec3& c, float a) {
  return clamp01(Vec3(c.x + r.range(-a, a), c.y + r.range(-a, a), c.z + r.range(-a, a)));
}

Biome pickBiome(Rng& r) {
  float v = r.next();
  if (v < 0.20f) return Biome::Lush;
  if (v < 0.37f) return Biome::Desert;
  if (v < 0.52f) return Biome::Frozen;
  if (v < 0.64f) return Biome::Toxic;
  if (v < 0.74f) return Biome::Volcanic;
  if (v < 0.88f) return Biome::Barren;
  return Biome::Exotic;
}

void applyBiome(PlanetParams& p, Rng& r) {
  const float R = p.radius;
  p.amplitude = R * r.range(0.018f, 0.05f);
  p.atmoHeight = R * 0.9f;
  p.gravity = clampf(3.5f + R / 4200.0f * 7.5f + r.range(-1.0f, 2.0f), 3.0f, 14.0f);
  p.fogDensity = 0.0005f;
  p.hazard = Hazard::None;
  p.hazardIntensity = 0.0f;
  p.hasWater = false;
  p.terrace = 0.0f;
  p.craters = 0.0f;
  p.snow = 0.0f;
  p.hasLife = true;
  p.sunsetCol = Vec3(1.0f, 0.55f, 0.3f);
  const float hz = r.range(0.6f, 1.4f);

  switch (p.biome) {
    case Biome::Lush:
      p.hasWater = true;
      p.waterLevel = p.amplitude * r.range(-0.08f, 0.12f);
      p.atmoDensity = r.range(0.8f, 1.0f);
      p.ridgeMix = 0.35f; p.roughness = 0.30f; p.snow = 0.45f;
      p.colLow = jit(r, Vec3(0.78f, 0.72f, 0.52f), 0.05f);
      p.colMid = jit(r, Vec3(0.24f, 0.50f, 0.16f), 0.12f);
      p.colMid2 = jit(r, Vec3(0.38f, 0.56f, 0.20f), 0.10f);
      p.colHigh = jit(r, Vec3(0.46f, 0.42f, 0.38f), 0.05f);
      p.colPeak = Vec3(0.93f, 0.95f, 0.98f);
      p.waterCol = jit(r, Vec3(0.08f, 0.32f, 0.52f), 0.05f);
      p.skyHorizon = jit(r, Vec3(0.66f, 0.80f, 0.95f), 0.04f);
      p.skyZenith = jit(r, Vec3(0.20f, 0.45f, 0.86f), 0.06f);
      p.floraA = jit(r, Vec3(0.20f, 0.55f, 0.18f), 0.12f);
      p.floraB = jit(r, Vec3(0.55f, 0.75f, 0.20f), 0.12f);
      p.faunaCol = jit(r, Vec3(0.70f, 0.55f, 0.35f), 0.20f);
      break;
    case Biome::Desert:
      p.waterLevel = -p.amplitude;
      p.atmoDensity = r.range(0.6f, 0.9f);
      if (r.next() < 0.6f) p.terrace = r.range(0.4f, 0.9f);
      p.ridgeMix = 0.25f; p.roughness = 0.35f;
      if (r.next() < 0.45f) { p.hazard = Hazard::Heat; p.hazardIntensity = hz; }
      p.colLow = jit(r, Vec3(0.86f, 0.72f, 0.46f), 0.05f);
      p.colMid = jit(r, Vec3(0.80f, 0.56f, 0.30f), 0.08f);
      p.colMid2 = jit(r, Vec3(0.72f, 0.45f, 0.25f), 0.08f);
      p.colHigh = jit(r, Vec3(0.55f, 0.40f, 0.30f), 0.05f);
      p.colPeak = Vec3(0.90f, 0.85f, 0.75f);
      p.skyHorizon = jit(r, Vec3(0.92f, 0.82f, 0.65f), 0.04f);
      p.skyZenith = jit(r, Vec3(0.45f, 0.62f, 0.82f), 0.05f);
      p.sunsetCol = Vec3(1.0f, 0.5f, 0.2f);
      p.floraA = jit(r, Vec3(0.30f, 0.55f, 0.25f), 0.10f);
      p.floraB = jit(r, Vec3(0.70f, 0.50f, 0.20f), 0.10f);
      p.faunaCol = jit(r, Vec3(0.75f, 0.55f, 0.30f), 0.15f);
      break;
    case Biome::Frozen:
      p.hasWater = true;
      p.waterLevel = p.amplitude * r.range(-0.10f, 0.05f);
      p.atmoDensity = r.range(0.5f, 0.8f);
      p.ridgeMix = 0.40f; p.roughness = 0.25f; p.snow = 1.0f;
      if (r.next() < 0.75f) { p.hazard = Hazard::Cold; p.hazardIntensity = hz; }
      p.colLow = jit(r, Vec3(0.78f, 0.85f, 0.92f), 0.03f);
      p.colMid = jit(r, Vec3(0.86f, 0.91f, 0.96f), 0.03f);
      p.colMid2 = jit(r, Vec3(0.72f, 0.82f, 0.92f), 0.04f);
      p.colHigh = jit(r, Vec3(0.50f, 0.55f, 0.66f), 0.05f);
      p.colPeak = Vec3(0.97f, 0.98f, 1.0f);
      p.waterCol = jit(r, Vec3(0.55f, 0.75f, 0.90f), 0.04f);
      p.skyHorizon = jit(r, Vec3(0.78f, 0.87f, 0.96f), 0.03f);
      p.skyZenith = jit(r, Vec3(0.36f, 0.56f, 0.82f), 0.05f);
      p.sunsetCol = Vec3(0.9f, 0.6f, 0.7f);
      p.floraA = jit(r, Vec3(0.60f, 0.85f, 0.95f), 0.06f);
      p.floraB = jit(r, Vec3(0.80f, 0.90f, 1.0f), 0.04f);
      p.faunaCol = jit(r, Vec3(0.85f, 0.88f, 0.92f), 0.06f);
      break;
    case Biome::Toxic:
      p.hasWater = true;
      p.waterLevel = p.amplitude * r.range(-0.05f, 0.10f);
      p.atmoDensity = r.range(0.7f, 1.0f);
      p.fogDensity = 0.0011f;
      p.ridgeMix = 0.30f; p.roughness = 0.45f;
      p.hazard = Hazard::Toxic; p.hazardIntensity = hz;
      p.colLow = jit(r, Vec3(0.55f, 0.58f, 0.22f), 0.05f);
      p.colMid = jit(r, Vec3(0.38f, 0.58f, 0.18f), 0.08f);
      p.colMid2 = jit(r, Vec3(0.55f, 0.62f, 0.15f), 0.08f);
      p.colHigh = jit(r, Vec3(0.35f, 0.33f, 0.25f), 0.05f);
      p.colPeak = Vec3(0.75f, 0.80f, 0.50f);
      p.waterCol = jit(r, Vec3(0.35f, 0.70f, 0.15f), 0.06f);
      p.skyHorizon = jit(r, Vec3(0.78f, 0.86f, 0.42f), 0.04f);
      p.skyZenith = jit(r, Vec3(0.40f, 0.60f, 0.28f), 0.05f);
      p.sunsetCol = Vec3(0.9f, 0.8f, 0.3f);
      p.floraA = jit(r, Vec3(0.75f, 0.90f, 0.20f), 0.08f);
      p.floraB = jit(r, Vec3(0.60f, 0.30f, 0.70f), 0.10f);
      p.faunaCol = jit(r, Vec3(0.55f, 0.75f, 0.30f), 0.15f);
      break;
    case Biome::Volcanic:
      p.hasWater = true;  // lava ocean
      p.waterLevel = p.amplitude * r.range(-0.15f, 0.0f);
      p.atmoDensity = r.range(0.4f, 0.8f);
      p.fogDensity = 0.0008f;
      p.ridgeMix = 0.65f; p.roughness = 0.60f;
      p.hazard = Hazard::Heat; p.hazardIntensity = hz;
      p.hasLife = false;
      p.colLow = jit(r, Vec3(0.17f, 0.14f, 0.13f), 0.03f);
      p.colMid = jit(r, Vec3(0.24f, 0.19f, 0.17f), 0.03f);
      p.colMid2 = jit(r, Vec3(0.34f, 0.13f, 0.08f), 0.05f);
      p.colHigh = jit(r, Vec3(0.11f, 0.10f, 0.10f), 0.02f);
      p.colPeak = Vec3(0.60f, 0.22f, 0.06f);
      p.waterCol = Vec3(1.0f, 0.38f, 0.06f);
      p.skyHorizon = jit(r, Vec3(0.75f, 0.40f, 0.25f), 0.04f);
      p.skyZenith = jit(r, Vec3(0.25f, 0.10f, 0.10f), 0.03f);
      p.sunsetCol = Vec3(1.0f, 0.35f, 0.1f);
      p.floraA = Vec3(0.9f, 0.3f, 0.1f);
      p.floraB = Vec3(0.3f, 0.2f, 0.2f);
      p.faunaCol = Vec3(0.3f, 0.2f, 0.2f);
      break;
    case Biome::Barren:
      p.waterLevel = -p.amplitude;
      p.atmoDensity = 0.0f;
      p.fogDensity = 0.0f;
      p.craters = 1.0f;
      p.ridgeMix = 0.30f; p.roughness = 0.50f;
      if (r.next() < 0.4f) { p.hazard = Hazard::Radiation; p.hazardIntensity = hz; }
      p.hasLife = false;
      p.colLow = jit(r, Vec3(0.55f, 0.53f, 0.50f), 0.04f);
      p.colMid = jit(r, Vec3(0.48f, 0.46f, 0.44f), 0.04f);
      p.colMid2 = jit(r, Vec3(0.40f, 0.38f, 0.37f), 0.04f);
      p.colHigh = jit(r, Vec3(0.33f, 0.32f, 0.32f), 0.03f);
      p.colPeak = Vec3(0.70f, 0.69f, 0.68f);
      p.skyHorizon = Vec3(0.3f, 0.3f, 0.35f);
      p.skyZenith = Vec3(0.05f, 0.05f, 0.08f);
      p.floraA = Vec3(0.5f, 0.5f, 0.5f);
      p.floraB = Vec3(0.4f, 0.4f, 0.4f);
      p.faunaCol = Vec3(0.5f, 0.5f, 0.5f);
      break;
    case Biome::Exotic:
      p.hasWater = true;
      p.waterLevel = p.amplitude * r.range(-0.10f, 0.10f);
      p.atmoDensity = r.range(0.6f, 1.0f);
      if (r.next() < 0.5f) p.terrace = r.range(0.2f, 0.4f);
      p.ridgeMix = 0.45f; p.roughness = 0.40f;
      if (r.next() < 0.4f) { p.hazard = Hazard::Radiation; p.hazardIntensity = hz; }
      p.colLow = jit(r, Vec3(0.85f, 0.55f, 0.75f), 0.06f);
      p.colMid = jit(r, Vec3(0.55f, 0.30f, 0.78f), 0.08f);
      p.colMid2 = jit(r, Vec3(0.30f, 0.62f, 0.80f), 0.08f);
      p.colHigh = jit(r, Vec3(0.35f, 0.25f, 0.50f), 0.05f);
      p.colPeak = Vec3(0.95f, 0.80f, 0.95f);
      p.waterCol = jit(r, Vec3(0.75f, 0.30f, 0.70f), 0.06f);
      p.skyHorizon = jit(r, Vec3(0.95f, 0.62f, 0.82f), 0.04f);
      p.skyZenith = jit(r, Vec3(0.40f, 0.20f, 0.72f), 0.05f);
      p.sunsetCol = Vec3(1.0f, 0.5f, 0.7f);
      p.floraA = jit(r, Vec3(0.20f, 0.90f, 0.85f), 0.06f);
      p.floraB = jit(r, Vec3(0.95f, 0.40f, 0.80f), 0.06f);
      p.faunaCol = jit(r, Vec3(0.95f, 0.50f, 0.85f), 0.10f);
      break;
  }

  Vec3 avg = p.colMid * 0.45f + p.colLow * 0.15f + p.colHigh * 0.30f + p.colPeak * (0.10f * p.snow);
  if (p.hasWater) avg = lerp(avg, p.waterCol, 0.35f);
  p.avgCol = avg;
}

Planet makePlanet(Rng& r, uint64_t seed, bool moon, const std::string& name) {
  Planet pl;
  pl.name = name;
  pl.isMoon = moon;
  PlanetParams& p = pl.p;
  p.seed = seed;
  p.radius = moon ? r.range(650.0f, 1300.0f) : r.range(1500.0f, 4200.0f);
  p.biome = (moon && r.next() < 0.55f) ? Biome::Barren : pickBiome(r);
  applyBiome(p, r);
  return pl;
}

Planet makeAsteroid(Rng& r, uint64_t seed, const std::string& name) {
  Planet pl;
  pl.name = name;
  pl.isAsteroid = true;
  PlanetParams& p = pl.p;
  p.seed = seed;
  p.radius = r.range(250.0f, 700.0f);
  p.biome = Biome::Barren;
  applyBiome(p, r);
  p.hazard = Hazard::None;
  p.hazardIntensity = 0.0f;
  p.gravity = r.range(0.6f, 1.4f);
  p.amplitude = p.radius * r.range(0.06f, 0.11f);
  return pl;
}

uint64_t systemSeedOf(uint64_t universeSeed, int gx, int gy, int gz) {
  return hashCombine(hashCombine(hashCombine(universeSeed, (uint64_t)((int64_t)gx + 1000003)),
                                 (uint64_t)((int64_t)gy + 7919)),
                     (uint64_t)((int64_t)gz + 104729));
}

// Rolls the system name and star class. Shared by generateSystem() and peekStar()
// so a star seen from afar is exactly the star you arrive at.
void rollNameAndStar(Rng& r, std::string& name, Star& star) {
  name = makeName(r, 2, 3);
  float v = r.next();
  if (v < 0.45f) {
    star.cls = "Yellow (G)"; star.color = Vec3(1.0f, 0.93f, 0.72f); star.radius = r.range(10000.0f, 14000.0f);
  } else if (v < 0.70f) {
    star.cls = "Red (M)"; star.color = Vec3(1.0f, 0.60f, 0.40f); star.radius = r.range(7000.0f, 10000.0f);
  } else if (v < 0.85f) {
    star.cls = "White (F)"; star.color = Vec3(1.0f, 0.98f, 0.95f); star.radius = r.range(11000.0f, 15000.0f);
  } else {
    star.cls = "Blue (B)"; star.color = Vec3(0.72f, 0.82f, 1.0f); star.radius = r.range(14000.0f, 18000.0f);
  }
}

}  // namespace

StarPeek peekStar(uint64_t universeSeed, int gx, int gy, int gz) {
  Rng r(systemSeedOf(universeSeed, gx, gy, gz));
  StarPeek sp;
  rollNameAndStar(r, sp.name, sp.star);
  return sp;
}

Vec3 galaxyCellOffset(uint64_t universeSeed, int gx, int gy, int gz) {
  Rng r(hashCombine(systemSeedOf(universeSeed, gx, gy, gz), 0xA11CE5ull));
  return Vec3(r.next(), r.next(), r.next());
}

StarSystem generateSystem(uint64_t universeSeed, int gx, int gy, int gz) {
  StarSystem s;
  s.gx = gx; s.gy = gy; s.gz = gz;
  s.seed = systemSeedOf(universeSeed, gx, gy, gz);
  Rng r(s.seed);
  rollNameAndStar(r, s.name, s.star);
  s.nebula = jit(r, Vec3(0.35f, 0.25f, 0.55f), 0.30f);

  int planetCount = 3 + (int)(r.next() * 4.0f);
  if (planetCount > 6) planetCount = 6;
  double dist = 100000.0;
  double maxDist = dist;
  for (int i = 0; i < planetCount; i++) {
    Planet pl = makePlanet(r, hashCombine(s.seed, 100u + (uint64_t)i), false, makeName(r, 2, 3));
    pl.orbitRadius = dist;
    pl.orbitPhase = (double)r.range(0.0f, 2.0f * kPi);
    pl.incl = (double)r.range(-12000.0f, 12000.0f);
    pl.inclPhase = (double)r.range(0.0f, 2.0f * kPi);
    // Kepler-like period: 20 hours at 100 km, growing with a^1.5.
    pl.orbitPeriod = 20.0 * 3600.0 * std::pow(dist / 100000.0, 1.5);
    pl.rotPeriod = (double)r.range(3.0f, 12.0f) * 3600.0;
    pl.rotPhase = (double)r.range(0.0f, 2.0f * kPi);
    pl.axisTilt = r.range(0.05f, 0.5f);
    maxDist = dist;
    dist += (double)r.range(60000.0f, 100000.0f);
    int parentIdx = (int)s.planets.size();
    float parentR = pl.p.radius;
    std::string parentName = pl.name;
    s.planets.push_back(pl);

    int moons = 0;
    if (r.next() < 0.45f) moons = (r.next() < 0.4f) ? 2 : 1;
    for (int m = 0; m < moons; m++) {
      static const char* suffix[] = {" a", " b", " c"};
      Planet mn = makePlanet(r, hashCombine(s.seed, 500u + (uint64_t)(i * 4 + m)), true, parentName + suffix[m]);
      double md = (double)(parentR * 3.2f + r.range(6000.0f, 12000.0f)) + 7000.0 * (double)m;
      mn.parent = parentIdx;
      mn.orbitRadius = md;
      mn.orbitPhase = (double)r.range(0.0f, 2.0f * kPi);
      mn.incl = (double)r.range(-3000.0f, 3000.0f);
      mn.inclPhase = (double)r.range(0.0f, 2.0f * kPi);
      mn.orbitPeriod = 3.0 * 3600.0 * std::pow(md / 10000.0, 1.5);
      mn.rotPeriod = mn.orbitPeriod;  // tidally locked to the parent
      mn.rotPhase = mn.orbitPhase;
      mn.axisTilt = r.range(0.0f, 0.2f);
      s.planets.push_back(mn);
    }
  }

  // Asteroids: small landable rocks drifting between and beyond the planets.
  int asteroids = 2 + (int)(r.next() * 5.0f);
  for (int a = 0; a < asteroids; a++) {
    Planet ast = makeAsteroid(r, hashCombine(s.seed, 900u + (uint64_t)a),
                              "Asteroid " + makeName(r, 1, 2) + "-" + std::to_string(10 + a * 7));
    double ad = (double)r.range(110000.0f, (float)(maxDist + 40000.0));
    ast.orbitRadius = ad;
    ast.orbitPhase = (double)r.range(0.0f, 2.0f * kPi);
    ast.incl = (double)r.range(-20000.0f, 20000.0f);
    ast.inclPhase = (double)r.range(0.0f, 2.0f * kPi);
    ast.orbitPeriod = 20.0 * 3600.0 * std::pow(ad / 100000.0, 1.5);
    ast.rotPeriod = (double)r.range(1800.0f, 7200.0f);
    ast.rotPhase = (double)r.range(0.0f, 2.0f * kPi);
    ast.axisTilt = r.range(0.0f, 1.2f);
    s.planets.push_back(ast);
  }
  for (size_t i = 0; i < s.planets.size(); i++) s.planets[i].center = planetCenterAt(s, (int)i, 0.0);
  return s;
}

Vec3d planetCenterAt(const StarSystem& s, int idx, double T) {
  const Planet& p = s.planets[(size_t)idx];
  double th = p.orbitPhase + 2.0 * kPiD * (std::fmod(T, p.orbitPeriod) / p.orbitPeriod);
  Vec3d off(std::cos(th) * p.orbitRadius, p.incl * std::sin(th + p.inclPhase), std::sin(th) * p.orbitRadius);
  if (p.parent >= 0) return planetCenterAt(s, p.parent, T) + off;
  return off;
}

Quat planetRotationAt(const Planet& p, double T) {
  double ang = p.rotPhase + 2.0 * kPiD * (std::fmod(T, p.rotPeriod) / p.rotPeriod);
  Vec3 axis = normalize(Vec3(std::sin(p.axisTilt), std::cos(p.axisTilt), 0.0f));
  return quatAxisAngle(axis, (float)ang);
}

const char* galaxyTypeName(GalaxyType t) {
  switch (t) {
    case GalaxyType::Spiral: return "Spiral";
    case GalaxyType::Elliptical: return "Elliptical";
    case GalaxyType::Irregular: return "Irregular";
    case GalaxyType::Barred: return "Barred Spiral";
  }
  return "Galaxy";
}

uint64_t galaxySeedOf(uint64_t universeSeed, int64_t x, int64_t y, int64_t z) {
  return hashCombine(hashCombine(hashCombine(universeSeed ^ 0x6A1A7C0DEull, (uint64_t)x), (uint64_t)y), (uint64_t)z);
}

GalaxyInfo galaxyInfoOf(uint64_t galaxySeed) {
  Rng r(galaxySeed ^ 0xBADC0FFEEull);
  GalaxyInfo gi;
  float t = r.next();
  Vec3 base;
  if (t < 0.40f) { gi.type = GalaxyType::Spiral; base = Vec3(0.70f, 0.78f, 1.0f); }
  else if (t < 0.62f) { gi.type = GalaxyType::Barred; base = Vec3(1.0f, 0.82f, 0.62f); }
  else if (t < 0.84f) { gi.type = GalaxyType::Elliptical; base = Vec3(1.0f, 0.85f, 0.60f); }
  else { gi.type = GalaxyType::Irregular; base = Vec3(0.85f, 0.70f, 1.0f); }
  gi.tint = jit(r, base, 0.10f);
  gi.name = "NGC " + std::to_string(1000 + (int)(r.next() * 8999.0f));
  return gi;
}

float terrainHeight(const PlanetParams& p, const Vec3d& dir) {
  const float R = p.radius;
  const float px = (float)(dir.x * R), py = (float)(dir.y * R), pz = (float)(dir.z * R);
  const uint32_t s = (uint32_t)(p.seed & 0xFFFFFFFFull) ^ 0x9E3779B9u;
  const float cs = 1.0f / (R * 0.9f);
  float cont = fbm3(px * cs, py * cs, pz * cs, 3, 0.5f, s);
  float hills = fbm3(px / 260.0f, py / 260.0f, pz / 260.0f, 5, 0.45f + p.roughness * 0.15f, s + 11u);
  float mask = smoothstepf(-0.15f, 0.45f, cont);
  float rid = ridged3(px / 700.0f, py / 700.0f, pz / 700.0f, 5, s + 23u);
  float det = fbm3(px / 14.0f, py / 14.0f, pz / 14.0f, 3, 0.5f, s + 37u);
  const float A = p.amplitude;
  float h = A * (0.55f * cont + 0.30f * hills * (0.35f + 0.65f * mask) + p.ridgeMix * rid * mask * 1.1f) +
            det * (0.25f + p.roughness * 1.2f);
  if (p.terrace > 0.0f) {
    float stepH = A * 0.14f;
    float t = h / stepH;
    float fl = std::floor(t);
    float fr = smoothstepf(0.6f, 1.0f, t - fl);
    h = lerpf(h, (fl + fr) * stepH, p.terrace);
  }
  if (p.craters > 0.0f) {
    float cscale = 1.0f / (R * 0.22f);
    float d = worley3(px * cscale, py * cscale, pz * cscale, s + 91u);
    float bowl = smoothstepf(0.34f, 0.0f, d);
    float rim = smoothstepf(0.30f, 0.38f, d) * (1.0f - smoothstepf(0.38f, 0.52f, d));
    h += A * p.craters * (-0.55f * bowl + 0.22f * rim);
  }
  return h;
}

Vec3 terrainAlbedo(const PlanetParams& p, float h, float slope, const Vec3d& dir) {
  const float R = p.radius;
  const float px = (float)(dir.x * R), py = (float)(dir.y * R), pz = (float)(dir.z * R);
  const uint32_t s = (uint32_t)(p.seed >> 32) ^ 0x51ed270bu;
  float moist = perlin3(px / 180.0f, py / 180.0f, pz / 180.0f, s) * 0.5f + 0.5f;
  float var = perlin3(px / 9.0f, py / 9.0f, pz / 9.0f, s + 7u) * 0.5f;
  float base = p.hasWater ? p.waterLevel : -p.amplitude;
  float rel = (h - base) / p.amplitude;
  Vec3 grass = lerp(p.colMid, p.colMid2, saturate(moist));
  Vec3 c = lerp(p.colLow, grass, smoothstepf(0.0f, 0.18f, rel));
  float rockF = std::max(smoothstepf(0.08f, 0.25f, slope), smoothstepf(0.65f, 1.0f, rel) * 0.7f);
  c = lerp(c, p.colHigh, rockF);
  float snowF = p.snow * smoothstepf(0.55f, 0.85f, rel + std::fabs((float)dir.y) * 0.5f) *
                (1.0f - smoothstepf(0.1f, 0.3f, slope));
  c = lerp(c, p.colPeak, snowF);
  float shade = 1.0f + var * 0.28f;
  return clamp01(c * shade);
}

float terrainSlopeAt(const PlanetParams& p, const Vec3d& dir) {
  Vec3 up = toF(dir);
  Vec3 t1, t2;
  tangentBasis(up, t1, t2);
  const double e = 4.0 / (double)p.radius;
  float h0 = terrainHeight(p, dir);
  float h1 = terrainHeight(p, normalize(dir + toD(t1) * e));
  float h2 = terrainHeight(p, normalize(dir + toD(t2) * e));
  float gx = (h1 - h0) / 4.0f, gy = (h2 - h0) / 4.0f;
  float g2 = gx * gx + gy * gy;
  return 1.0f - 1.0f / std::sqrt(1.0f + g2);
}

}  // namespace sg
