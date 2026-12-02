#pragma once
// Core game simulation: on-foot and ship movement, survival, scanner, mining,
// inventory, warp travel and camera. Contains no OpenGL code.
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "input.h"
#include "universe.h"
#include "world.h"

namespace sg {

enum class Mode { OnFoot, InShip };

struct Toast {
  std::string text;
  float ttl;
};

struct Particle {
  Vec3d pos;
  Vec3 vel;
  float life, maxLife;
  Vec3 col;
  float size;
};

struct InvSlot {
  int type = -1;
  int count = 0;
};

// A neighbouring star of the galaxy as seen from the current system. These are the
// real, reachable systems: the bright stars in the sky are warp destinations.
struct NeighborStar {
  int gx, gy, gz;
  Vec3 dir;
  float distLy;
  Vec3 color;
  float intensity;
  float sizePx;
  std::string name;
};

constexpr float kLightSpeed = 299792458.0f;  // m/s

constexpr int kSlots = 16;
constexpr int kStack = 250;
constexpr float kShipGear = 2.0f;  // ship origin height above ground when landed

class Game {
 public:
  explicit Game(MeshUploader* uploader);
  ~Game();

  void newGame(uint64_t seed);
  void update(float dt, const InputState& in);
  // Updates streaming terrain and lighting for the current camera. Call after update().
  void prepareFrame(float aspect);
  // Frees GPU-side terrain (must be called while the GL context is current).
  void releaseGpu();

  bool project(const Vec3d& world, float screenW, float screenH, float& sx, float& sy, float& dist) const;
  void useInventorySlot(int slot);
  int countOf(int type) const;
  int addItem(int type, int n);
  bool removeItem(int type, int n);
  void addToast(const std::string& s);

  // Planet helpers
  double surfaceRadius(int planetIdx, const Vec3d& dir, bool* underwater = nullptr) const;
  double altitudeAt(int planetIdx, const Vec3d& worldPos, bool exact) const;
  Vec3d sunDirFor(int planetIdx) const;
  float atmoFactor(int planetIdx, double alt) const;
  PlanetRuntime& runtime(int i) { return *rt[(size_t)i]; }

  // ------------------------------------------------------------- public state
  uint64_t universeSeed = 0;
  int gx = 0, gy = 0, gz = 0, jumpCount = 0;
  StarSystem sys;
  std::vector<std::unique_ptr<PlanetRuntime>> rt;

  Mode mode = Mode::OnFoot;
  double time_ = 0.0;
  uint32_t frame_ = 0;

  // Player (on foot)
  Vec3d pPos;
  Vec3 pVel, pFwd;
  float pPitch = 0.0f;
  bool pGrounded = false, inWater = false;
  float shield = 100.0f, lifeSupport = 100.0f, hazardProt = 100.0f, energy = 100.0f;
  float damageTimer = 99.0f, energyIdle = 0.0f;

  // Ship
  Vec3d sPos;
  Quat sQuat;
  Vec3 sVel;
  bool sLanded = true, sLanding = false, sPulse = false;
  float sShield = 100.0f, sBank = 0.0f, sSpeed = 0.0f, sAlt = 0.0f, sDamageTimer = 99.0f;

  // Inventory and progression
  InvSlot slots[kSlots];
  long units = 0;
  bool invOpen = false;

  // Nearest body
  int nearIdx = 0;
  double nearAlt = 0.0;
  float atmoNear = 0.0f;

  // Scanner / mining
  float scanCooldown = 0.0f, scanRingT = 99.0f;
  std::unordered_map<uint64_t, double> scanned;
  std::unordered_set<uint64_t> discovered;
  bool beamActive = false, mineTargetValid = false;
  Vec3d beamStart, beamEnd;
  std::string mineTargetName;
  float mineTargetFrac = 0.0f;
  float mineAccum = 0.0f;
  std::vector<Particle> particles;

  // Warp
  float warpT = 0.0f, warpFlash = 0.0f;
  bool warpSwapped = false;
  std::vector<NeighborStar> neighbors;
  bool warpTargetValid = false;
  int warpTargetIdx = -1;
  int warpDest[3] = {0, 0, 0};

  // Camera mode and character animation
  bool thirdPerson = true;
  float camBack = 0.0f;
  float walkPhase = 0.0f, pSpeedH = 0.0f;
  bool pJetting = false;
  float displaySpeed() const { return mode == Mode::OnFoot ? pSpeedH : sSpeed; }
  // Speed expressed as a multiple of the speed of light (also > 1 during warp).
  float speedInC() const;

  // Messages
  std::deque<Toast> toasts;
  float introTimer = 0.0f;

  // Camera and environment (valid after update()/prepareFrame())
  Vec3d camPos;
  Quat camQuat;
  Vec3 camRight, camUp, camFwd;
  float fov = 1.2f, aspect = 1.7f, tanY = 0.7f, nearP = 0.3f, farP = 2.0e6f;
  Frustum frustum;
  Vec3 fogColor, ambient, sunColor, skyUp, skyHorizon, skyZenith, skySunset;
  float fogDensity = 0.0f, daylight = 1.0f, atmoCam = 0.0f, sunAngRadius = 0.02f;
  Vec3 sunDirCam;
  int camBody = 0;

 private:
  void loadSystem(int x, int y, int z);
  void spawnOnPlanet(int idx);
  void placeShipLanded(int idx, const Vec3d& dir, const Vec3& heading);
  void placePlayerBesideShip();
  void respawnPlayer();
  void respawnShip();
  void updateNearestBody();
  void updateOnFoot(float dt, const InputState& in);
  void updateShip(float dt, const InputState& in);
  void updateSurvival(float dt, const InputState& in);
  void updateScan(float dt, const InputState& in);
  void updateMining(float dt, const InputState& in);
  void updateWorld(float dt);
  void updateWarp(float dt);
  void updateCamera(float dt);
  void performJump();
  void buildNeighbors();
  void updateWarpTarget();
  void interact();
  void usePoi(Poi& poi, PlanetRuntime& R);
  void discoverPoi(Poi& poi, PlanetRuntime& R);
  void damagePlayer(float d);
  void damageShip(float d);
  void spawnSparks(const Vec3d& at, const Vec3& col, int n);
  void startModeBlend();
  void levelShipRoll(const Vec3& planetUp, float maxAng);
  void alignShipUp(const Vec3& planetUp, float maxAng);

  MeshUploader* uploader_;
  Vec3d blendFromPos_;
  Quat blendFromQuat_;
  float blendT_ = 1.0f;
  uint64_t rngCounter_ = 0;
};

}  // namespace sg
