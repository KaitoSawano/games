#include "world.h"

#include <cmath>

namespace sg {

const char* resourceName(int r) {
  switch (r) {
    case RES_CARBON: return "Carbon";
    case RES_FERRITE: return "Ferrite";
    case RES_OXYGEN: return "Oxygen";
    case RES_SODIUM: return "Sodium";
  }
  return "Unknown";
}

Vec3 resourceColor(int r) {
  switch (r) {
    case RES_CARBON: return Vec3(0.45f, 0.75f, 0.35f);
    case RES_FERRITE: return Vec3(0.85f, 0.55f, 0.35f);
    case RES_OXYGEN: return Vec3(0.40f, 0.90f, 0.85f);
    case RES_SODIUM: return Vec3(1.00f, 0.80f, 0.25f);
  }
  return Vec3(1, 1, 1);
}

int resourceOf(EntType t) {
  switch (t) {
    case EntType::ResCarbon: return RES_CARBON;
    case EntType::ResFerrite: return RES_FERRITE;
    case EntType::ResOxygen: return RES_OXYGEN;
    case EntType::ResSodium: return RES_SODIUM;
    default: return -1;
  }
}

const char* entityName(const Entity& e, Biome b) {
  switch (e.type) {
    case EntType::ResFerrite: return "Ferrite Boulder";
    case EntType::ResCarbon: return "Carbon Thicket";
    case EntType::ResOxygen: return "Oxygen Bloom";
    case EntType::ResSodium: return "Sodium Crystal";
    case EntType::FloraTall:
      switch (b) {
        case Biome::Desert: return "Spined Pillar";
        case Biome::Frozen: return "Ice Spire";
        case Biome::Toxic: return "Gloom Cap";
        case Biome::Volcanic: return "Obsidian Spike";
        case Biome::Exotic: return "Prism Tree";
        default: return "Broadleaf Tree";
      }
    case EntType::FloraBush: return "Scrub Bush";
    case EntType::Rock: return "Boulder";
    case EntType::Fauna: return "Wandering Fauna";
  }
  return "Object";
}

const char* poiTypeName(PoiType t) {
  switch (t) {
    case PoiType::Monolith: return "Ancient Monolith";
    case PoiType::Outpost: return "Trader Outpost";
    case PoiType::Wreck: return "Crashed Freighter";
    case PoiType::Beacon: return "Signal Beacon";
  }
  return "Landmark";
}

namespace {

uint64_t cellHash(uint64_t seed, long x, long y, long z) {
  return hashCombine(hashCombine(seed, (uint64_t)(x + 1000000L)),
                     hashCombine((uint64_t)(y + 1000000L), (uint64_t)(z + 1000000L)));
}

int floraMeshFor(Biome b, Rng& r) {
  switch (b) {
    case Biome::Desert: return MESH_CACTUS;
    case Biome::Frozen: return MESH_SPIRE;
    case Biome::Toxic: return MESH_MUSHROOM;
    case Biome::Volcanic: return MESH_SPIKE;
    case Biome::Exotic: return r.next() < 0.5f ? MESH_TREE : MESH_SPIRE;
    case Biome::Barren: return MESH_ROCK;
    default: return MESH_TREE;
  }
}

void setHeading(Entity& e, float yaw) {
  Vec3 t1, t2;
  tangentBasis(e.up, t1, t2);
  e.fwd = t1 * std::cos(yaw) + t2 * std::sin(yaw);
}

}  // namespace

void buildPois(const Planet& P, PlanetRuntime& rt) {
  rt.pois.clear();
  rt.poisBuilt = true;
  const PlanetParams& p = P.p;
  const double cell = 520.0;
  const int K = (int)std::ceil((double)p.radius / cell) + 1;
  for (int iz = -K; iz <= K; iz++)
    for (int iy = -K; iy <= K; iy++)
      for (int ix = -K; ix <= K; ix++) {
        uint64_t h = cellHash(p.seed ^ 0xB01DFACEull, ix, iy, iz);
        if (u01(h) >= 0.03f) continue;
        Vec3d c((ix + 0.5) * cell, (iy + 0.5) * cell, (iz + 0.5) * cell);
        if (std::fabs(length(c) - (double)p.radius) > cell * 0.9) continue;
        Rng r(h);
        r.next();
        Vec3d j((r.next() - 0.5) * cell * 0.8, (r.next() - 0.5) * cell * 0.8, (r.next() - 0.5) * cell * 0.8);
        Vec3d dir = normalize(c + j);
        float hg = terrainHeight(p, dir);
        if (p.hasWater && hg < p.waterLevel + 1.5f) continue;
        Poi poi;
        poi.id = h;
        float t = r.next();
        poi.type = t < 0.30f ? PoiType::Monolith : (t < 0.55f ? PoiType::Outpost : (t < 0.80f ? PoiType::Wreck : PoiType::Beacon));
        poi.pos = dir * ((double)p.radius + (double)hg);
        poi.up = toF(dir);
        Entity tmp;
        tmp.up = poi.up;
        setHeading(tmp, r.range(0.0f, 2.0f * kPi));
        poi.fwd = tmp.fwd;
        poi.name = poiTypeName(poi.type);
        rt.pois.push_back(poi);
      }
}

void refreshNearEntities(const Planet& P, PlanetRuntime& rt, const Vec3d& pl) {
  rt.nearEnts.clear();
  rt.nearCenter = pl;
  rt.nearValid = true;
  const PlanetParams& p = P.p;
  const double cell = 36.0;
  const int K = 8;
  const long cx = (long)std::floor(pl.x / cell), cy = (long)std::floor(pl.y / cell), cz = (long)std::floor(pl.z / cell);
  for (int dz = -K; dz <= K; dz++)
    for (int dy = -K; dy <= K; dy++)
      for (int dx = -K; dx <= K; dx++) {
        long ix = cx + dx, iy = cy + dy, iz = cz + dz;
        Vec3d c(((double)ix + 0.5) * cell, ((double)iy + 0.5) * cell, ((double)iz + 0.5) * cell);
        if (std::fabs(length(c) - (double)p.radius) > cell * 0.9) continue;
        uint64_t h = cellHash(p.seed, ix, iy, iz);
        float roll = u01(h);
        if (roll >= 0.545f) continue;
        if (roll >= 0.52f && !p.hasLife) continue;
        Rng r(h);
        r.next();
        Vec3d j((r.next() - 0.5) * cell * 0.9, (r.next() - 0.5) * cell * 0.9, (r.next() - 0.5) * cell * 0.9);
        Vec3d dir = normalize(c + j);
        float hg = terrainHeight(p, dir);
        if (p.hasWater && hg < p.waterLevel + 0.7f) continue;

        Entity e;
        e.id = h;
        e.pos = dir * ((double)p.radius + (double)hg);
        e.up = toF(dir);
        e.tint = Vec3(1, 1, 1);
        setHeading(e, r.range(0.0f, 2.0f * kPi));

        if (roll < 0.16f) {
          float s = r.next();
          float wF = 0.30f, wC = 0.28f, wO = 0.20f;
          if (p.biome == Biome::Barren || p.biome == Biome::Volcanic) { wF = 0.50f; wC = 0.10f; wO = 0.05f; }
          e.scale = r.range(0.9f, 1.5f);
          e.hitRadius = 1.3f;
          if (s < wF) { e.type = EntType::ResFerrite; e.mesh = MESH_RES_FERRITE; }
          else if (s < wF + wC) { e.type = EntType::ResCarbon; e.mesh = MESH_RES_CARBON; e.tint = p.floraA; }
          else if (s < wF + wC + wO) { e.type = EntType::ResOxygen; e.mesh = MESH_RES_OXYGEN; }
          else { e.type = EntType::ResSodium; e.mesh = MESH_RES_SODIUM; }
          e.amount = r.range(40.0f, 90.0f) * e.scale;
        } else if (roll < 0.52f) {
          float s = r.next();
          Vec3 flora = lerp(p.floraA, p.floraB, r.next());
          if (p.hasLife && s < 0.40f) {
            e.type = EntType::FloraTall;
            e.mesh = floraMeshFor(p.biome, r);
            e.scale = r.range(1.2f, 2.6f);
            e.tint = flora;
          } else if (p.hasLife && s < 0.80f) {
            e.type = EntType::FloraBush;
            e.mesh = MESH_BUSH;
            e.scale = r.range(0.8f, 1.6f);
            e.tint = flora;
          } else {
            e.type = EntType::Rock;
            e.mesh = MESH_ROCK;
            e.scale = r.range(0.7f, 2.2f);
            e.tint = lerp(p.colHigh, p.colLow, r.next() * 0.5f) * 1.3f;
          }
          e.hitRadius = 1.0f;
        } else {
          e.type = EntType::Fauna;
          e.mesh = MESH_FAUNA;
          e.scale = r.range(0.8f, 1.5f);
          e.tint = clamp01(p.faunaCol * r.range(0.8f, 1.2f));
          e.base = e.pos;
          tangentBasis(e.up, e.e1, e.e2);
          e.wanderR = r.range(5.0f, 11.0f);
          e.wanderSpeed = r.range(0.20f, 0.45f);
          e.phase = r.range(0.0f, 2.0f * kPi);
          e.hitRadius = 1.0f;
        }
        rt.nearEnts.push_back(e);
      }
}

void updateFauna(const Planet& P, PlanetRuntime& rt, double time) {
  const PlanetParams& p = P.p;
  for (Entity& e : rt.nearEnts) {
    if (e.type != EntType::Fauna) continue;
    float ang = e.phase + (float)time * e.wanderSpeed;
    float ca = std::cos(ang), sa = std::sin(ang);
    Vec3 off = (e.e1 * ca + e.e2 * sa) * e.wanderR;
    Vec3d d = normalize(e.base + toD(off));
    float h = terrainHeight(p, d);
    if (p.hasWater && h < p.waterLevel) h = p.waterLevel;
    e.pos = d * ((double)p.radius + (double)h);
    e.up = toF(d);
    Vec3 mv = e.e1 * (-sa) + e.e2 * ca;
    mv = mv - e.up * dot(mv, e.up);
    e.fwd = normalize(mv);
  }
}

}  // namespace sg
