#pragma once
// Surface content of planets: minable resources, flora, fauna and landmarks (POIs).
// Content is generated lazily around the player from a 3D lattice hash so that
// nothing needs to be stored and everything is deterministic per planet seed.
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "terrain.h"
#include "universe.h"

namespace sg {

enum MeshId : int {
  MESH_TREE = 0, MESH_CACTUS, MESH_SPIRE, MESH_MUSHROOM, MESH_SPIKE, MESH_BUSH, MESH_ROCK,
  MESH_RES_FERRITE, MESH_RES_CARBON, MESH_RES_OXYGEN, MESH_RES_SODIUM, MESH_FAUNA,
  MESH_MONOLITH, MESH_OUTPOST, MESH_WRECK, MESH_BEACON, MESH_SHIP,
  MESH_CUBE, MESH_CYLINDER, MESH_SPHERE, MESH_PLAYER, MESH_PLAYER_LEG, MESH_PLAYER_ARM, MESH_COUNT
};

enum ResType : int { RES_CARBON = 0, RES_FERRITE = 1, RES_OXYGEN = 2, RES_SODIUM = 3, RES_COUNT = 4 };
const char* resourceName(int r);
Vec3 resourceColor(int r);

enum class EntType : uint8_t {
  ResFerrite, ResCarbon, ResOxygen, ResSodium, FloraTall, FloraBush, Rock, Fauna
};
enum class PoiType : uint8_t { Monolith, Outpost, Wreck, Beacon };

inline bool isResource(EntType t) { return t <= EntType::ResSodium; }
int resourceOf(EntType t);

struct Entity {
  uint64_t id = 0;
  EntType type = EntType::Rock;
  int mesh = MESH_ROCK;
  Vec3d pos;          // planet-local position on the surface
  Vec3 up;            // surface normal direction (radial)
  Vec3 fwd;           // heading
  float scale = 1.0f;
  Vec3 tint;
  float hitRadius = 1.0f;
  float amount = 0.0f;  // resource units contained
  // Fauna wandering state
  Vec3d base;
  Vec3 e1, e2;
  float wanderR = 0, wanderSpeed = 0, phase = 0;
};

struct Poi {
  uint64_t id = 0;
  PoiType type = PoiType::Monolith;
  Vec3d pos;
  Vec3 up, fwd;
  std::string name;
};

struct PlanetRuntime {
  std::unique_ptr<TerrainLOD> lod;
  bool terrainMode = false;
  float unwantedTime = 0.0f;
  bool showBackup = false;  // draw the low-res sphere behind terrain while patches stream in

  std::vector<Entity> nearEnts;
  Vec3d nearCenter;
  bool nearValid = false;

  std::vector<Poi> pois;
  bool poisBuilt = false;

  std::unordered_set<uint64_t> mined;
  std::unordered_set<uint64_t> usedPois;
  std::unordered_set<uint64_t> discoveredPois;
  std::unordered_map<uint64_t, float> remaining;
  bool surveyed = false;
};

const char* entityName(const Entity& e, Biome b);
const char* poiTypeName(PoiType t);

void buildPois(const Planet& P, PlanetRuntime& rt);
void refreshNearEntities(const Planet& P, PlanetRuntime& rt, const Vec3d& playerLocal);
void updateFauna(const Planet& P, PlanetRuntime& rt, double time);

}  // namespace sg
