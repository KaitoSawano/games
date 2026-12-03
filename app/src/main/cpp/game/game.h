#pragma once
// Core game simulation: on-foot and ship movement, survival, scanner, mining,
// inventory, light-speed travel, planetary motion and camera. No OpenGL code.
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "input.h"
#include "sound_events.h"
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

// A neighbouring star of the current galaxy. `pos` is relative to the home star (light years).
struct NeighborStar {
  int gx, gy, gz;
  Vec3 pos;
  Vec3 dir;
  float distLy;
  Vec3 color;
  float lum;
  float intensity;
  float sizePx;
  std::string name;
};

// A neighbouring galaxy. `pos` is relative to the home galaxy (million light years).
struct GalaxyView {
  int64_t gx, gy, gz;
  Vec3 pos;
  Vec3 dir;
  float distMly;
  Vec3 color;
  float intensity;
  float sizePx;
  float param;  // floor = galaxy type, fraction = orientation
  GalaxyInfo info;
};

constexpr float kLightSpeed = 299792458.0f;   // m/s
constexpr double kLyPerSecInC = 31557600.0;    // 1 light year per second expressed in multiples of c
constexpr float kCellLy = 4.0f;                // size of a star cell in light years
constexpr float kGalaxyGridMly = 2.0f;         // spacing of the galaxy grid in million light years

constexpr int kSlots = 16;
constexpr int kStack = 250;
constexpr float kShipGear = 2.0f;  // ship origin height above ground when landed

enum JumpKind { JUMP_NONE = 0, JUMP_STAR, JUMP_GALAXY };

class Game {
 public:
  explicit Game(MeshUploader* uploader);
  ~Game();

  void newGame(uint64_t seed, double epochSeconds);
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
  void pushSound(int ev) { soundEvents.push_back(ev); }
  void teleportPlayerWorld(const Vec3d& world, const Vec3& fwdWorld);

  // Planet frames: planets rotate, so surface content lives in a local rotating frame.
  Vec3d toWorld(int pi, const Vec3d& local) const;
  Vec3d toLocal(int pi, const Vec3d& world) const;
  Vec3 vecToWorld(int pi, const Vec3& v) const { return rotate(rotQ[(size_t)pi], v); }
  Vec3 vecToLocal(int pi, const Vec3& v) const { return rotate(conj(rotQ[(size_t)pi]), v); }
  double surfaceRadiusLocal(int pi, const Vec3d& localDir, bool* underwater = nullptr) const;
  double surfaceRadius(int pi, const Vec3d& worldDir, bool* underwater = nullptr) const;
  double altitudeAt(int pi, const Vec3d& worldPos, bool exact) const;
  Vec3d sunDirFor(int pi) const;
  float atmoFactor(int pi, double alt) const;
  PlanetRuntime& runtime(int i) { return *rt[(size_t)i]; }

  double speedInC() const;
  float displaySpeed() const { return mode == Mode::OnFoot ? pSpeedH : sSpeed; }
  float warpIntensity() const;
  bool inCruise() const { return jumpKind != JUMP_NONE && jumpT > 1.5f && jumpT < 1.5f + jumpTravel; }

  // ------------------------------------------------------------- public state
  uint64_t universeSeed = 0, galaxySeed = 0;
  int64_t galX = 0, galY = 0, galZ = 0;  // galaxy coordinates (64-bit: effectively unbounded)
  GalaxyInfo galaxy;
  int gx = 0, gy = 0, gz = 0;            // star cell inside the galaxy
  int jumpCount = 0, galaxyJumps = 0;
  StarSystem sys;
  std::vector<std::unique_ptr<PlanetRuntime>> rt;

  // Time: absolute seconds since the Unix epoch, optionally accelerated.
  double universeTime = 0.0;
  int timeScaleIdx = 0;
  static double timeScaleOf(int idx);
  std::vector<Quat> rotQ, rotDelta;
  std::vector<Vec3d> centerDelta;

  Mode mode = Mode::OnFoot;
  double time_ = 0.0;
  uint32_t frame_ = 0;

  // Player: physics runs in the rotating local frame of planet pPlanet; world values are mirrors.
  int pPlanet = 0;
  Vec3d pLocal;
  Vec3 pFwdL, pVelL;
  Vec3d pPos;
  Vec3 pVel, pFwd;
  float pPitch = 0.0f;
  bool pGrounded = false, inWater = false;
  float shield = 100.0f, lifeSupport = 100.0f, hazardProt = 100.0f, energy = 100.0f;
  float damageTimer = 99.0f, energyIdle = 0.0f;

  // Ship (world frame while flying; attached to a planet frame while landed)
  Vec3d sPos;
  Quat sQuat;
  Vec3 sVel;
  int sPlanet = 0;
  Vec3d sLocal;
  Quat sQuatLocal;
  bool sLanded = true, sLanding = false, sPulse = false;
  float sShield = 100.0f, sBank = 0.0f, sSpeed = 0.0f, sAlt = 0.0f, sDamageTimer = 99.0f;

  // Inventory and progression
  InvSlot slots[kSlots];
  long units = 0;
  bool invOpen = false;
  bool soundOn = true;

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

  // Light-speed travel
  std::vector<NeighborStar> neighbors;
  std::vector<GalaxyView> galaxies;
  bool warpTargetValid = false, galaxyTargetValid = false;
  int warpTargetIdx = -1, galaxyTargetIdx = -1;
  int jumpKind = JUMP_NONE;
  float jumpT = 0.0f, jumpTravel = 10.0f, jumpTotal = 13.0f, warpFlash = 0.0f;
  double jumpDist = 0.0;
  bool jumpSwapped = false;
  Vec3 jumpEnd;
  int jumpDestCell[3] = {0, 0, 0};
  int64_t jumpDestGal[3] = {0, 0, 0};

  // Sky data for the renderer
  uint32_t skyVersion = 1;
  bool cruiseSky = false;
  Vec3 homeDir;
  float homeDistLy = 0.0f, starFade = 1.0f;

  // Camera mode and character animation
  bool thirdPerson = true;
  float camBack = 0.0f;
  float walkPhase = 0.0f, pSpeedH = 0.0f, lastStepSin = 0.0f;
  bool pJetting = false;

  // Messages and sound
  std::deque<Toast> toasts;
  std::vector<int> soundEvents;
  float introTimer = 0.0f;

  // Camera and environment (valid after update()/prepareFrame())
  Vec3d camPos;
  Quat camQuat;
  Vec3 camRight, camUp, camFwd;
  float fov = 1.2f, aspect = 1.7f, tanY = 0.7f, nearP = 0.3f, farP = 2.0e6f;
  Frustum frustum;
  Vec3 fogColor, ambient, sunColor, skyUp, skyHorizon, skyZenith, skySunset;
  float fogDensity = 0.0f, daylight = 1.0f, atmoCam = 0.0f, skyAtmo = 0.0f, sunAngRadius = 0.02f;
  Vec3 sunDirCam;
  int camBody = 0;

 private:
  void loadSystem(int x, int y, int z);
  void updatePlanets(float dt);
  void spawnOnPlanet(int idx);
  void placeShipLandedLocal(int idx, const Vec3d& localDir, const Vec3& localHeading);
  void placePlayerBesideShip();
  void syncPlayerWorld();
  void respawnPlayer();
  void respawnShip();
  void updateNearestBody();
  void updateOnFoot(float dt, const InputState& in);
  void updateShip(float dt, const InputState& in);
  void updateSurvival(float dt, const InputState& in);
  void updateScan(float dt, const InputState& in);
  void updateMining(float dt, const InputState& in);
  void updateWorld(float dt);
  void updateJump(float dt);
  void updateCamera(float dt);
  void updateJumpTargets();
  void startJump(int kind);
  void performArrival();
  void placeShipAtArrival();
  void buildNeighbors();
  void buildGalaxies();
  void updateStarView(const Vec3& view);
  void updateGalaxyView(const Vec3& view);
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
  int pickupCounter_ = 0;
};

}  // namespace sg
