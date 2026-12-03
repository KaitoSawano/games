#include "game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sg {

namespace {
const Vec3 kWorldY(0.0f, 1.0f, 0.0f);
const double kTimeScales[4] = {1.0, 60.0, 600.0, 3600.0};
}  // namespace

double Game::timeScaleOf(int idx) { return kTimeScales[idx & 3]; }

Game::Game(MeshUploader* uploader) : uploader_(uploader) {}
Game::~Game() { rt.clear(); }

void Game::releaseGpu() {
  for (auto& r : rt) {
    r->lod.reset();
    r->terrainMode = false;
    r->showBackup = false;
  }
}

void Game::addToast(const std::string& s) {
  toasts.push_back(Toast{s, 4.5f});
  if (toasts.size() > 5) toasts.pop_front();
  pushSound(SND_NOTIFY);
}

// ------------------------------------------------------------------ inventory

int Game::countOf(int type) const {
  int n = 0;
  for (const InvSlot& s : slots)
    if (s.type == type) n += s.count;
  return n;
}

int Game::addItem(int type, int n) {
  int added = 0;
  for (InvSlot& s : slots) {
    if (n <= 0) break;
    if (s.type == type && s.count < kStack) {
      int t = std::min(n, kStack - s.count);
      s.count += t; n -= t; added += t;
    }
  }
  for (InvSlot& s : slots) {
    if (n <= 0) break;
    if (s.type < 0) {
      int t = std::min(n, kStack);
      s.type = type; s.count = t; n -= t; added += t;
    }
  }
  return added;
}

bool Game::removeItem(int type, int n) {
  if (countOf(type) < n) return false;
  for (InvSlot& s : slots) {
    if (n <= 0) break;
    if (s.type == type) {
      int t = std::min(n, s.count);
      s.count -= t; n -= t;
      if (s.count == 0) s.type = -1;
    }
  }
  return true;
}

void Game::useInventorySlot(int slot) {
  if (slot < 0 || slot >= kSlots || slots[slot].type < 0) return;
  int type = slots[slot].type;
  switch (type) {
    case RES_OXYGEN:
      if (lifeSupport > 97.0f) { addToast("Life support is already full"); return; }
      removeItem(type, 1); lifeSupport = std::min(100.0f, lifeSupport + 20.0f);
      addToast("Life support recharged"); break;
    case RES_SODIUM:
      if (hazardProt > 97.0f) { addToast("Hazard protection is already full"); return; }
      removeItem(type, 1); hazardProt = std::min(100.0f, hazardProt + 25.0f);
      addToast("Hazard protection recharged"); break;
    case RES_CARBON:
      if (energy > 97.0f) { addToast("Energy is already full"); return; }
      removeItem(type, 1); energy = std::min(100.0f, energy + 40.0f);
      addToast("Jetpack and mining beam recharged"); break;
    case RES_FERRITE:
      if (mode == Mode::OnFoot) {
        if (shield > 97.0f) { addToast("Suit shield is already full"); return; }
        removeItem(type, 1); shield = std::min(100.0f, shield + 30.0f);
        addToast("Suit shield repaired");
      } else {
        if (sShield > 97.0f) { addToast("Ship shield is already full"); return; }
        removeItem(type, 1); sShield = std::min(100.0f, sShield + 30.0f);
        addToast("Ship shield repaired");
      }
      break;
    default: break;
  }
}

// ------------------------------------------------------------------ planet frames

Vec3d Game::toWorld(int pi, const Vec3d& local) const {
  return sys.planets[(size_t)pi].center + rotate(rotQ[(size_t)pi], local);
}

Vec3d Game::toLocal(int pi, const Vec3d& world) const {
  return rotate(conj(rotQ[(size_t)pi]), world - sys.planets[(size_t)pi].center);
}

double Game::surfaceRadiusLocal(int pi, const Vec3d& localDir, bool* underwater) const {
  const PlanetParams& p = sys.planets[(size_t)pi].p;
  float h = terrainHeight(p, localDir);
  bool w = p.hasWater && h < p.waterLevel - 0.4f;
  if (p.hasWater && h < p.waterLevel) h = p.waterLevel;
  if (underwater) *underwater = w;
  return (double)p.radius + (double)h;
}

double Game::surfaceRadius(int pi, const Vec3d& worldDir, bool* underwater) const {
  return surfaceRadiusLocal(pi, rotate(conj(rotQ[(size_t)pi]), worldDir), underwater);
}

double Game::altitudeAt(int pi, const Vec3d& wp, bool exact) const {
  const Planet& P = sys.planets[(size_t)pi];
  Vec3d l = wp - P.center;
  double d = length(l);
  if (!exact || d > (double)P.p.radius + (double)P.p.amplitude * 2.0 + 6000.0) return d - (double)P.p.radius;
  return d - surfaceRadius(pi, l / d);
}

Vec3d Game::sunDirFor(int pi) const { return normalize(-sys.planets[(size_t)pi].center); }

float Game::atmoFactor(int pi, double alt) const {
  const PlanetParams& p = sys.planets[(size_t)pi].p;
  if (p.atmoDensity <= 0.0f) return 0.0f;
  float t = saturate(1.0f - (float)(alt / (double)p.atmoHeight));
  return p.atmoDensity * std::pow(t, 1.3f);
}

void Game::updatePlanets(float dt) {
  universeTime += (double)dt * timeScaleOf(timeScaleIdx);
  for (size_t i = 0; i < sys.planets.size(); i++) {
    Vec3d nc = planetCenterAt(sys, (int)i, universeTime);
    centerDelta[i] = nc - sys.planets[i].center;
    sys.planets[i].center = nc;
    Quat nq = planetRotationAt(sys.planets[i], universeTime);
    rotDelta[i] = normalize(nq * conj(rotQ[i]));
    rotQ[i] = nq;
  }
}

void Game::loadSystem(int x, int y, int z) {
  rt.clear();
  gx = x; gy = y; gz = z;
  galaxySeed = galaxySeedOf(universeSeed, galX, galY, galZ);
  galaxy = galaxyInfoOf(galaxySeed);
  sys = generateSystem(galaxySeed, x, y, z);
  sys.nebula = clamp01(lerp(sys.nebula, galaxy.tint * 0.9f, 0.45f));
  const size_t n = sys.planets.size();
  for (size_t i = 0; i < n; i++) rt.push_back(std::unique_ptr<PlanetRuntime>(new PlanetRuntime()));
  rotQ.assign(n, Quat());
  rotDelta.assign(n, Quat());
  centerDelta.assign(n, Vec3d());
  for (size_t i = 0; i < n; i++) {
    sys.planets[i].center = planetCenterAt(sys, (int)i, universeTime);
    rotQ[i] = planetRotationAt(sys.planets[i], universeTime);
  }
  scanned.clear();
  particles.clear();
  nearIdx = 0;
  pPlanet = 0;
  sPlanet = 0;
  cruiseSky = false;
  starFade = 1.0f;
  buildNeighbors();
  buildGalaxies();
  warpTargetValid = galaxyTargetValid = false;
  warpTargetIdx = galaxyTargetIdx = -1;
}

// ------------------------------------------------------------------ galaxy catalogues

namespace {
void starShade(float lum, float dist, float& intensity, float& size) {
  float I = lum * 16.0f / (dist * dist);
  intensity = clampf(0.25f + 0.75f * std::sqrt(I), 0.2f, 1.6f);
  size = 12.0f + 80.0f * clampf(I, 0.0f, 1.5f);
}
}  // namespace

void Game::buildNeighbors() {
  neighbors.clear();
  const Vec3 me = galaxyCellOffset(galaxySeed, gx, gy, gz);
  for (int dz = -5; dz <= 5; dz++)
    for (int dy = -5; dy <= 5; dy++)
      for (int dx = -5; dx <= 5; dx++) {
        if (dx == 0 && dy == 0 && dz == 0) continue;
        int x = gx + dx, y = gy + dy, z = gz + dz;
        Vec3 off = galaxyCellOffset(galaxySeed, x, y, z);
        Vec3 rel = (Vec3((float)dx, (float)dy, (float)dz) + (off - me)) * kCellLy;
        float dist = length(rel);
        if (dist < 0.5f) continue;
        StarPeek sp = peekStar(galaxySeed, x, y, z);
        NeighborStar n;
        n.gx = x; n.gy = y; n.gz = z;
        n.pos = rel;
        n.dir = rel / dist;
        n.distLy = dist;
        n.color = sp.star.color;
        switch (sp.star.cls[0]) {
          case 'B': n.lum = 6.0f; break;
          case 'W': n.lum = 2.2f; break;
          case 'R': n.lum = 0.35f; break;
          default: n.lum = 1.0f; break;
        }
        starShade(n.lum, dist, n.intensity, n.sizePx);
        n.name = sp.name;
        neighbors.push_back(n);
      }
  homeDir = Vec3(0, 1, 0);
  homeDistLy = 0.0f;
  skyVersion++;
}

void Game::buildGalaxies() {
  galaxies.clear();
  uint64_t homeSeed = galaxySeedOf(universeSeed, galX, galY, galZ);
  const Vec3 homeOff = galaxyCellOffset(homeSeed, 0, 0, 0);
  for (int dz = -3; dz <= 3; dz++)
    for (int dy = -3; dy <= 3; dy++)
      for (int dx = -3; dx <= 3; dx++) {
        if (dx == 0 && dy == 0 && dz == 0) continue;
        GalaxyView g;
        g.gx = galX + dx; g.gy = galY + dy; g.gz = galZ + dz;
        uint64_t gs = galaxySeedOf(universeSeed, g.gx, g.gy, g.gz);
        g.info = galaxyInfoOf(gs);
        Vec3 off = galaxyCellOffset(gs, 0, 0, 0);
        Vec3 rel = (Vec3((float)dx, (float)dy, (float)dz) + (off - homeOff)) * kGalaxyGridMly;
        float dist = length(rel);
        if (dist < 0.3f) continue;
        g.pos = rel;
        g.dir = rel / dist;
        g.distMly = dist;
        g.color = g.info.tint;
        g.param = (float)(int)g.info.type + 0.05f + 0.9f * u01(gs >> 7);
        g.sizePx = clampf(300.0f / dist, 24.0f, 260.0f);
        g.intensity = clampf(2.2f / (dist + 0.5f), 0.15f, 1.3f);
        galaxies.push_back(g);
      }
  skyVersion++;
}

void Game::updateStarView(const Vec3& view) {
  for (NeighborStar& n : neighbors) {
    Vec3 d = n.pos - view;
    float dist = std::max(length(d), 0.02f);
    n.dir = d / dist;
    n.distLy = dist;
    starShade(n.lum, dist, n.intensity, n.sizePx);
  }
  homeDistLy = length(view);
  homeDir = homeDistLy > 1e-4f ? normalize(-view) : Vec3(0, 1, 0);
  skyVersion++;
}

void Game::updateGalaxyView(const Vec3& view) {
  for (GalaxyView& g : galaxies) {
    Vec3 d = g.pos - view;
    float dist = std::max(length(d), 0.05f);
    g.dir = d / dist;
    g.distMly = dist;
    g.sizePx = clampf(300.0f / dist, 24.0f, 260.0f);
    g.intensity = clampf(2.2f / (dist + 0.5f), 0.15f, 1.3f);
  }
  skyVersion++;
}

// ------------------------------------------------------------------ starting a game

void Game::newGame(uint64_t seed, double epochSeconds) {
  universeSeed = seed;
  universeTime = epochSeconds;
  timeScaleIdx = 0;
  galX = galY = galZ = 0;
  jumpCount = galaxyJumps = 0;
  jumpKind = JUMP_NONE;

  int start = -1;
  for (int n = 0; n < 48 && start < 0; n++) {
    loadSystem(n % 4, (n / 4) % 4, (n / 16) % 3);
    for (size_t i = 0; i < sys.planets.size(); i++) {
      const PlanetParams& p = sys.planets[i].p;
      if (!sys.planets[i].isMoon && !sys.planets[i].isAsteroid && p.hazard == Hazard::None && p.hasLife &&
          p.atmoDensity > 0.5f && (p.biome == Biome::Lush || p.biome == Biome::Exotic || p.biome == Biome::Desert)) {
        start = (int)i;
        break;
      }
    }
  }
  shield = lifeSupport = hazardProt = energy = 100.0f;
  sShield = 100.0f;
  for (InvSlot& s : slots) s = InvSlot();
  units = 100;
  addItem(RES_CARBON, 20);
  addItem(RES_SODIUM, 40);
  addItem(RES_OXYGEN, 10);
  toasts.clear();
  soundEvents.clear();
  discovered.clear();
  introTimer = 0.0f;
  mode = Mode::OnFoot;
  thirdPerson = true;

  if (start < 0) {
    start = 0;
    PlanetParams& p = sys.planets[0].p;
    p.hazard = Hazard::None;
    p.hazardIntensity = 0.0f;
    p.atmoDensity = std::max(p.atmoDensity, 0.7f);
  }
  spawnOnPlanet(start);
  updateNearestBody();
  blendT_ = 1.0f;
  updateCamera(0.0f);
  addToast("Welcome, Starfarer. Scan the area, mine resources and find your way to the stars.");
}

void Game::placeShipLandedLocal(int idx, const Vec3d& dir, const Vec3& heading) {
  double gr = surfaceRadiusLocal(idx, dir);
  Vec3 up = toF(dir);
  Vec3 fwd = heading - up * dot(heading, up);
  if (length(fwd) < 1e-3f) {
    Vec3 t1, t2;
    tangentBasis(up, t1, t2);
    fwd = t1;
  }
  fwd = normalize(fwd);
  Vec3 right = normalize(cross(fwd, up));
  sPlanet = idx;
  sLocal = dir * (gr + (double)kShipGear);
  sQuatLocal = quatFromBasis(right, up, -fwd);
  sLanded = true;
  sLanding = false;
  sPulse = false;
  sVel = Vec3();
  sPos = toWorld(idx, sLocal);
  sQuat = normalize(rotQ[(size_t)idx] * sQuatLocal);
}

void Game::syncPlayerWorld() {
  pPos = toWorld(pPlanet, pLocal);
  pFwd = vecToWorld(pPlanet, pFwdL);
  pVel = vecToWorld(pPlanet, pVelL);
}

void Game::placePlayerBesideShip() {
  const int pi = sPlanet;
  Vec3 right = rotate(sQuatLocal, Vec3(1, 0, 0));
  Vec3 sf = rotate(sQuatLocal, Vec3(0, 0, -1));
  Vec3d d = normalize(sLocal + toD(right) * 7.0);
  pPlanet = pi;
  pLocal = d * surfaceRadiusLocal(pi, d);
  Vec3 up = toF(d);
  pFwdL = sf - up * dot(sf, up);
  if (length(pFwdL) < 1e-3f) { Vec3 t1, t2; tangentBasis(up, t1, t2); pFwdL = t1; }
  pFwdL = normalize(pFwdL);
  pPitch = 0.0f;
  pVelL = Vec3();
  pGrounded = true;
  nearIdx = pi;
  syncPlayerWorld();
}

void Game::teleportPlayerWorld(const Vec3d& world, const Vec3& fwdWorld) {
  pLocal = toLocal(pPlanet, world);
  pFwdL = vecToLocal(pPlanet, fwdWorld);
  pVelL = Vec3();
  syncPlayerWorld();
}

void Game::spawnOnPlanet(int idx) {
  nearIdx = idx;
  const Planet& P = sys.planets[(size_t)idx];
  Vec3d sunDir = sunDirFor(idx);
  Vec3d dir = rotate(conj(rotQ[(size_t)idx]), sunDir);  // fallback: sub-solar point
  for (int attempt = 0; attempt < 600; attempt++) {
    Rng r(hashCombine(sys.seed, 7000u + (uint64_t)attempt));
    float z = r.range(-1.0f, 1.0f), a = r.range(0.0f, 2.0f * kPi);
    float s = std::sqrt(std::max(0.0f, 1.0f - z * z));
    Vec3d dl((double)(s * std::cos(a)), (double)z, (double)(s * std::sin(a)));
    if (dot(rotate(rotQ[(size_t)idx], dl), sunDir) < 0.5) continue;
    float hh = terrainHeight(P.p, dl);
    if (P.p.hasWater && hh < P.p.waterLevel + 3.0f) continue;
    if (terrainSlopeAt(P.p, dl) > 0.12f) continue;
    dir = dl;
    break;
  }
  Vec3 heading = toF(cross(dir, Vec3d(0, 1, 0)));
  placeShipLandedLocal(idx, dir, heading);
  mode = Mode::OnFoot;
  placePlayerBesideShip();
}

void Game::respawnPlayer() {
  shield = lifeSupport = hazardProt = energy = 100.0f;
  damageTimer = 99.0f;
  long loss = units / 10;
  units -= loss;
  placePlayerBesideShip();
  addToast("You died. Revived at your ship (-" + std::to_string(loss) + " Units).");
}

void Game::respawnShip() {
  sShield = 100.0f;
  shield = lifeSupport = hazardProt = energy = 100.0f;
  long loss = units / 10;
  units -= loss;
  startModeBlend();
  spawnOnPlanet(nearIdx);
  addToast("Hull breach! Emergency recall to the surface (-" + std::to_string(loss) + " Units).");
}

void Game::damagePlayer(float d) {
  if (d > 0.4f && damageTimer > 0.5f) pushSound(SND_DAMAGE);
  shield -= d;
  damageTimer = 0.0f;
}

void Game::damageShip(float d) {
  if (d > 0.4f && sDamageTimer > 0.5f) pushSound(SND_DAMAGE);
  sShield -= d;
  sDamageTimer = 0.0f;
  if (sShield <= 0.0f) respawnShip();
}

void Game::startModeBlend() {
  blendFromPos_ = camPos;
  blendFromQuat_ = camQuat;
  blendT_ = 0.0f;
}

void Game::updateNearestBody() {
  if (mode == Mode::OnFoot) {
    nearIdx = pPlanet;
    nearAlt = altitudeAt(nearIdx, pPos, true);
  } else {
    double best = 1e30;
    int bi = 0;
    for (size_t i = 0; i < sys.planets.size(); i++) {
      double alt = length(sPos - sys.planets[i].center) - (double)sys.planets[i].p.radius;
      if (alt < best) { best = alt; bi = (int)i; }
    }
    nearIdx = bi;
    nearAlt = best < 6000.0 ? altitudeAt(bi, sPos, true) : best;
  }
  atmoNear = atmoFactor(nearIdx, nearAlt);
}

// ------------------------------------------------------------------ main update

void Game::update(float dt, const InputState& in) {
  dt = clampf(dt, 0.0f, 0.05f);
  time_ += dt;
  frame_++;
  introTimer += dt;
  if (in.invPressed) invOpen = !invOpen;
  if (in.camPressed) {
    thirdPerson = !thirdPerson;
    startModeBlend();
    addToast(thirdPerson ? "Camera: third person" : (mode == Mode::OnFoot ? "Camera: first person" : "Camera: cockpit view"));
  }
  if (in.timePressed) {
    timeScaleIdx = (timeScaleIdx + 1) & 3;
    addToast("Time scale: x" + std::to_string((long)timeScaleOf(timeScaleIdx)) +
             (timeScaleIdx == 0 ? " (real time)" : ""));
  }
  if (in.sndPressed) {
    soundOn = !soundOn;
    addToast(soundOn ? "Sound on" : "Sound muted");
  }
  for (Toast& t : toasts) t.ttl -= dt;
  while (!toasts.empty() && toasts.front().ttl <= 0.0f) toasts.pop_front();

  updatePlanets(dt);
  if (mode == Mode::OnFoot) syncPlayerWorld();
  if (sLanded) {
    sPos = toWorld(sPlanet, sLocal);
    sQuat = normalize(rotQ[(size_t)sPlanet] * sQuatLocal);
    sVel = Vec3();
  }

  updateJump(dt);
  if (jumpKind == JUMP_NONE) {
    if (in.usePressed) interact();
    if (mode == Mode::OnFoot) updateOnFoot(dt, in);
    else updateShip(dt, in);
  }
  updateNearestBody();
  updateSurvival(dt, in);
  updateScan(dt, in);
  updateMining(dt, in);
  updateWorld(dt);
  updateCamera(dt);
}

void Game::updateOnFoot(float dt, const InputState& in) {
  const int pi = pPlanet;
  const Planet& P = sys.planets[(size_t)pi];
  double r = length(pLocal);
  Vec3 up = toF(pLocal / r);

  pFwdL = pFwdL - up * dot(pFwdL, up);
  if (length(pFwdL) < 1e-4f) { Vec3 t1, t2; tangentBasis(up, t1, t2); pFwdL = t1; }
  pFwdL = normalize(pFwdL);
  pFwdL = rotateAround(pFwdL, up, -in.lookDX * 0.0045f);
  pPitch = clampf(pPitch - in.lookDY * 0.0040f, -1.4f, 1.4f);

  Vec3 right = normalize(cross(pFwdL, up));
  float speed = in.runHeld ? 12.0f : 5.5f;
  if (inWater) speed *= 0.55f;
  Vec3 wish = pFwdL * in.moveY + right * in.moveX;
  float wl = length(wish);
  if (wl > 1.0f) wish = wish / wl;

  float vUp = dot(pVelL, up);
  Vec3 vTan = pVelL - up * vUp;
  Vec3 dv = wish * speed - vTan;
  float maxd = (pGrounded ? 45.0f : 7.0f) * dt;
  float dl = length(dv);
  if (dl > maxd) dv = dv * (maxd / dl);
  vTan = vTan + dv;

  const float g = P.p.gravity;
  bool jetting = false;
  if (in.jumpPressed && pGrounded) {
    vUp = 6.5f;
    pGrounded = false;
  } else if (in.jumpHeld && !pGrounded && energy > 0.5f) {
    jetting = true;
    vUp = std::min(vUp + (g + 11.0f) * dt, 11.0f);
    energy = std::max(0.0f, energy - 26.0f * dt);
    energyIdle = 0.0f;
  } else {
    vUp -= g * dt;
  }
  vUp = std::max(vUp, -80.0f);

  Vec3 newVel = vTan + up * vUp;
  pLocal += toD(newVel) * (double)dt;

  double nr = length(pLocal);
  Vec3d nd = pLocal / nr;
  bool water = false;
  double gr = surfaceRadiusLocal(pi, nd, &water);
  inWater = water;
  Vec3 nup = toF(nd);
  float radialV = dot(newVel, nup);
  if (nr <= gr) {
    if (-radialV > 20.0f) damagePlayer((-radialV - 20.0f) * 4.0f);
    pLocal = nd * gr;
    if (radialV < 0.0f) newVel = newVel - nup * radialV;
    pGrounded = true;
  } else if (nr - gr < 0.35 && radialV <= 0.2f) {
    pLocal = nd * gr;
    if (radialV < 0.0f) newVel = newVel - nup * radialV;
    pGrounded = true;
  } else {
    pGrounded = false;
  }
  pVelL = newVel;
  pJetting = jetting;
  pSpeedH = length(vTan);
  if (pGrounded) {
    walkPhase += pSpeedH * dt * 1.1f;
    float s = std::sin(walkPhase);
    if (pSpeedH > 1.0f && s * lastStepSin < 0.0f) pushSound(SND_STEP);
    lastStepSin = s;
  }
  syncPlayerWorld();
}

void Game::levelShipRoll(const Vec3& planetUp, float maxAng) {
  Vec3 fwd = rotate(sQuat, Vec3(0, 0, -1));
  Vec3 up = rotate(sQuat, Vec3(0, 1, 0));
  Vec3 right = rotate(sQuat, Vec3(1, 0, 0));
  Vec3 dr = cross(fwd, planetUp);
  if (length(dr) < 0.25f) return;
  dr = normalize(dr);
  float ang = std::atan2(-dot(dr, up), dot(dr, right));
  float step = clampf(ang, -maxAng, maxAng);
  sQuat = normalize(quatAxisAngle(fwd, step) * sQuat);
}

void Game::alignShipUp(const Vec3& planetUp, float maxAng) {
  Vec3 su = rotate(sQuat, Vec3(0, 1, 0));
  Vec3 axis = cross(su, planetUp);
  float s = length(axis), c = dot(su, planetUp);
  float ang = std::atan2(s, c);
  if (s < 1e-5f || ang < 1e-4f) return;
  float step = std::min(ang, maxAng);
  sQuat = normalize(quatAxisAngle(axis / s, step) * sQuat);
}

void Game::updateJumpTargets() {
  warpTargetValid = galaxyTargetValid = false;
  warpTargetIdx = galaxyTargetIdx = -1;
  if (mode != Mode::InShip || sLanded || jumpKind != JUMP_NONE) return;
  Vec3 fwd = rotate(sQuat, Vec3(0, 0, -1));
  float best = 0.9962f;  // 5 degree aiming cone for stars
  for (size_t i = 0; i < neighbors.size(); i++) {
    float d = dot(fwd, neighbors[i].dir);
    if (d > best) { best = d; warpTargetIdx = (int)i; }
  }
  warpTargetValid = warpTargetIdx >= 0;
  best = 0.9986f;  // 3 degree cone for galaxies (selected independently of stars)
  for (size_t i = 0; i < galaxies.size(); i++) {
    float d = dot(fwd, galaxies[i].dir);
    if (d > best) { best = d; galaxyTargetIdx = (int)i; }
  }
  galaxyTargetValid = galaxyTargetIdx >= 0;
}

void Game::updateShip(float dt, const InputState& in) {
  const int pi = nearIdx;
  const Planet& P = sys.planets[(size_t)pi];

  if (sLanded) {
    sVel = Vec3();
    sSpeed = 0.0f;
    sPulse = false;
    sBank = 0.0f;
    sAlt = (float)nearAlt;
    if (in.landPressed) {
      Vec3 pUp = toF(normalize(sPos - P.center));
      sLanded = false;
      sVel = pUp * 18.0f;
      pushSound(SND_LAUNCH);
      addToast("Launch! Thrusters engaged.");
    }
    return;
  }

  // Carry the ship along with the planet it is close to (orbital motion, then rotation in the atmosphere).
  {
    double d0 = length(sPos - P.center) - (double)P.p.radius;
    if (d0 < (double)P.p.radius * 4.0) sPos += centerDelta[(size_t)pi];
    if (d0 < (double)P.p.atmoHeight) {
      sPos = P.center + rotate(rotDelta[(size_t)pi], sPos - P.center);
      sQuat = normalize(rotDelta[(size_t)pi] * sQuat);
      sVel = rotate(rotDelta[(size_t)pi], sVel);
    }
  }

  Vec3d local = sPos - P.center;
  double r = length(local);
  Vec3d dirD = local / r;
  Vec3 pUp = toF(dirD);
  bool near = r < (double)P.p.radius + (double)P.p.amplitude * 2.0 + 6000.0;
  double gr = near ? surfaceRadius(pi, dirD) : (double)P.p.radius;
  float alt = (float)(r - gr);
  float atmo = atmoFactor(pi, (double)alt);
  sAlt = alt;

  Vec3 fwd = rotate(sQuat, Vec3(0, 0, -1));
  Vec3 right = rotate(sQuat, Vec3(1, 0, 0));

  updateJumpTargets();
  if (in.landPressed) {
    if (sLanding) { sLanding = false; addToast("Landing cancelled"); }
    else if (alt < 150.0f && length(sVel) < 150.0f && near) { sLanding = true; addToast("Landing sequence engaged"); }
    else addToast("Descend below 150 m and slow down to land");
  }
  if (in.warpPressed) {
    if (!warpTargetValid) { addToast("Aim the ship at a star to select a light-speed destination"); pushSound(SND_FAIL); }
    else if (nearAlt < 8000.0) { addToast("Light drive needs a clear path: fly 8 km from any surface"); pushSound(SND_FAIL); }
    else if (countOf(RES_SODIUM) < 10) { addToast("Light drive needs 10 Sodium"); pushSound(SND_FAIL); }
    else {
      removeItem(RES_SODIUM, 10);
      startJump(JUMP_STAR);
      return;
    }
  }
  if (in.galaxyPressed) {
    if (!galaxyTargetValid) { addToast("Aim at a distant galaxy (faint glow) for an intergalactic jump"); pushSound(SND_FAIL); }
    else if (nearAlt < 8000.0) { addToast("Intergalactic drive needs a clear path: fly 8 km from any surface"); pushSound(SND_FAIL); }
    else if (countOf(RES_SODIUM) < 50) { addToast("Intergalactic drive needs 50 Sodium"); pushSound(SND_FAIL); }
    else {
      removeItem(RES_SODIUM, 50);
      startJump(JUMP_GALAXY);
      return;
    }
  }

  float yawRate = in.steerX * 1.15f, pitchRate = in.steerY * 1.0f;
  Quat dq = quatAxisAngle(Vec3(0, 1, 0), -yawRate * dt) * quatAxisAngle(Vec3(1, 0, 0), pitchRate * dt);
  sQuat = normalize(sQuat * dq);
  sBank += (-in.steerX * 0.6f - sBank) * (1.0f - std::exp(-5.0f * dt));
  if (atmo > 0.02f && !sLanding) levelShipRoll(pUp, 1.5f * atmo * dt);

  fwd = rotate(sQuat, Vec3(0, 0, -1));
  right = rotate(sQuat, Vec3(1, 0, 0));

  const float cruise = clampf(120.0f + alt * 0.4f, 120.0f, 1200.0f);
  const float pulseCap = clampf(150.0f + alt * 0.5f, 150.0f, 28000.0f);
  Vec3 target;
  float k;
  const bool boost = in.boostHeld;
  if (sLanding && (std::fabs(in.moveY) > 0.5f || boost)) {
    sLanding = false;
    addToast("Landing aborted");
  }
  if (sLanding) {
    alignShipUp(pUp, 1.2f * dt);
    float descend = clampf(alt * 0.6f, 2.0f, 15.0f);
    target = pUp * (-descend);
    k = 2.5f;
  } else if (in.brakeHeld && !boost) {
    target = Vec3();
    k = 3.5f;
  } else if (boost) {
    target = fwd * pulseCap;
    k = 1.3f;
  } else {
    float fy = in.moveY;
    target = fwd * (fy >= 0.0f ? fy * cruise : fy * cruise * 0.4f) + right * (in.moveX * cruise * 0.45f);
    k = 1.8f;
  }
  sVel = sVel + (target - sVel) * (1.0f - std::exp(-k * dt));
  sSpeed = length(sVel);
  sPulse = boost && sSpeed > cruise * 1.5f;
  sPos += toD(sVel) * (double)dt;

  // Ground collision.
  Vec3d nl = sPos - P.center;
  double nr = length(nl);
  Vec3d nd = nl / nr;
  bool nearNow = nr < (double)P.p.radius + (double)P.p.amplitude * 2.0 + 6000.0;
  double ngr = nearNow ? surfaceRadius(pi, nd) : (double)P.p.radius;
  double minR = ngr + (double)kShipGear;
  if (nr < minR) {
    Vec3 nUp = toF(nd);
    float vr = dot(sVel, nUp);
    if (vr < 0.0f) {
      if (-vr > 40.0f) damageShip((-vr - 40.0f) * 0.6f);
      sVel = sVel - nUp * vr;
    }
    sPos = P.center + nd * minR;
    nr = minR;
  }
  if (sLanding && nr - ngr < (double)kShipGear + 0.6) {
    sLanded = true;
    sLanding = false;
    sVel = Vec3();
    sPlanet = pi;
    sLocal = toLocal(pi, sPos);
    sQuatLocal = normalize(conj(rotQ[(size_t)pi]) * sQuat);
    pushSound(SND_LAND);
    addToast("Landed. Use EXIT to leave the ship.");
  }

  // Keep out of the star.
  double ds = length(sPos);
  double minS = (double)sys.star.radius * 1.5;
  if (ds < minS) {
    sPos = normalize(sPos) * minS;
    sVel = Vec3();
    damageShip(10.0f * dt + 0.5f);
    addToast("Stellar heat! Turn away from the star.");
  }
}

void Game::interact() {
  if (mode == Mode::OnFoot) {
    PlanetRuntime& R = *rt[(size_t)pPlanet];
    Poi* best = nullptr;
    double bd = 9.0;
    for (Poi& poi : R.pois) {
      if (R.usedPois.count(poi.id)) continue;
      double d = length(toWorld(pPlanet, poi.pos) - pPos);
      if (d < bd) { bd = d; best = &poi; }
    }
    if (best) { usePoi(*best, R); return; }
    if (sLanded && length(sPos - pPos) < 12.0) {
      mode = Mode::InShip;
      startModeBlend();
      pushSound(SND_ENTER_SHIP);
      addToast("Boarded ship. Press LAUNCH to take off.");
      return;
    }
    addToast("Nothing to interact with here");
  } else {
    if (sLanded) {
      mode = Mode::OnFoot;
      placePlayerBesideShip();
      startModeBlend();
      pushSound(SND_EXIT_SHIP);
      addToast("You stepped out of the ship");
    } else {
      addToast("Land the ship before exiting");
    }
  }
}

void Game::discoverPoi(Poi& poi, PlanetRuntime& R) {
  if (R.discoveredPois.insert(poi.id).second) {
    units += 120;
    addToast("Discovered: " + poi.name + " (+120 Units)");
  }
}

void Game::usePoi(Poi& poi, PlanetRuntime& R) {
  static const char* lore[8] = {
      "The stones remember a sky older than the stars you know.",
      "Signal fragment: 'We built the beacons so that no traveller walks alone.'",
      "Carved runes describe a ship that never landed.",
      "A hum answers your touch; the monolith maps the nearest star lanes.",
      "Glyphs read: 'Take only what you need. The planet counts everything.'",
      "Inscription: 'The first explorers followed the sodium glow.'",
      "The monolith shows a vision of oceans that no longer exist.",
      "A recorded voice: 'If you hear this, the gate is still open.'"};
  R.usedPois.insert(poi.id);
  R.discoveredPois.insert(poi.id);
  switch (poi.type) {
    case PoiType::Monolith:
      units += 400;
      addToast(std::string(lore[poi.id % 8]) + " (+400 Units)");
      break;
    case PoiType::Outpost:
      addItem(RES_OXYGEN, 40);
      addItem(RES_SODIUM, 40);
      hazardProt = 100.0f;
      lifeSupport = 100.0f;
      addToast("Outpost resupply: suit restored, +40 Oxygen, +40 Sodium");
      break;
    case PoiType::Wreck: {
      int f = 60 + (int)(poi.id % 60);
      addItem(RES_FERRITE, f);
      addItem(RES_CARBON, 30);
      units += 150;
      addToast("Salvaged wreck: +" + std::to_string(f) + " Ferrite, +30 Carbon, +150 Units");
      break;
    }
    case PoiType::Beacon:
      for (Poi& o : R.pois) R.discoveredPois.insert(o.id);
      units += 100;
      addToast("Beacon decoded: all landmarks on this planet revealed (+100 Units)");
      break;
  }
}

// ------------------------------------------------------------------ survival

void Game::updateSurvival(float dt, const InputState&) {
  if (mode != Mode::OnFoot) {
    sDamageTimer += dt;
    if (sDamageTimer > 6.0f && sShield < 100.0f) sShield = std::min(100.0f, sShield + 1.5f * dt);
    shield = std::min(100.0f, shield + 4.0f * dt);
    energy = std::min(100.0f, energy + 20.0f * dt);
    lifeSupport = std::min(100.0f, lifeSupport + 3.0f * dt);
    hazardProt = std::min(100.0f, hazardProt + 3.0f * dt);
    return;
  }
  const PlanetParams& p = sys.planets[(size_t)nearIdx].p;
  damageTimer += dt;
  float ls = 0.35f;
  if (p.atmoDensity < 0.1f) ls = 0.9f;
  if (inWater) ls += 2.5f;
  if (p.hazard == Hazard::Toxic) ls += 0.4f * p.hazardIntensity;
  lifeSupport -= ls * dt;
  if (lifeSupport <= 0.0f) {
    lifeSupport = 0.0f;
    damagePlayer(6.0f * dt);
  }
  bool hazardOk = true;
  if (p.hazard != Hazard::None) {
    hazardProt -= 0.9f * p.hazardIntensity * dt;
    if (hazardProt <= 0.0f) {
      hazardProt = 0.0f;
      hazardOk = false;
      damagePlayer(3.5f * p.hazardIntensity * dt);
    }
  }
  if (damageTimer > 5.0f && lifeSupport > 0.0f && hazardOk) shield = std::min(100.0f, shield + 2.0f * dt);
  energyIdle += dt;
  if (energyIdle > 0.4f) energy = std::min(100.0f, energy + 14.0f * dt);
  if (shield <= 0.0f) respawnPlayer();
}

// ------------------------------------------------------------------ scanner / mining

void Game::updateScan(float dt, const InputState& in) {
  scanCooldown = std::max(0.0f, scanCooldown - dt);
  scanRingT += dt;
  if (!in.scanPressed || jumpKind != JUMP_NONE) return;
  if (mode == Mode::OnFoot) {
    if (scanCooldown > 0.0f) return;
    scanCooldown = 1.5f;
    scanRingT = 0.0f;
    pushSound(SND_SCAN);
    PlanetRuntime& R = *rt[(size_t)nearIdx];
    const Planet& P = sys.planets[(size_t)nearIdx];
    int found = 0, newDisc = 0;
    for (const Entity& e : R.nearEnts) {
      double d = length(toWorld(nearIdx, e.pos) - pPos);
      if (d > 300.0) continue;
      if (isResource(e.type)) {
        if (!R.mined.count(e.id)) { scanned[e.id] = time_ + 45.0; found++; }
      } else if (e.type == EntType::FloraTall || e.type == EntType::Fauna) {
        uint64_t key = hashCombine(sys.seed + (uint64_t)nearIdx, (uint64_t)e.mesh * 31u + (uint64_t)e.type);
        if (discovered.insert(key).second) {
          units += 60;
          newDisc++;
          addToast(std::string("Discovered: ") + entityName(e, P.p.biome) + " (+60 Units)");
        }
      }
    }
    for (Poi& poi : R.pois)
      if (length(toWorld(nearIdx, poi.pos) - pPos) < 4000.0) discoverPoi(poi, R);
    addToast("Scan complete: " + std::to_string(found) + " resources tagged" +
             (newDisc ? ", " + std::to_string(newDisc) + " new discoveries" : std::string()));
  } else {
    pushSound(SND_SCAN);
    int fresh = 0;
    for (size_t i = 0; i < sys.planets.size(); i++) {
      uint64_t key = hashCombine(sys.seed, 9000u + (uint64_t)i);
      if (discovered.insert(key).second) { units += 250; fresh++; }
    }
    addToast(fresh ? "System survey: " + std::to_string(fresh) + " new bodies catalogued (+" +
                         std::to_string(fresh * 250) + " Units)"
                   : std::string("System survey: all bodies already catalogued"));
  }
}

void Game::spawnSparks(const Vec3d& at, const Vec3& col, int n) {
  rngCounter_++;
  Rng r(hashCombine(rngCounter_, 77u));
  for (int i = 0; i < n; i++) {
    Particle p;
    p.pos = at;
    Vec3 d = normalize(Vec3(r.range(-1, 1), r.range(-0.2f, 1.2f), r.range(-1, 1)));
    p.vel = d * r.range(3.0f, 8.0f);
    p.maxLife = p.life = r.range(0.4f, 0.9f);
    p.col = col;
    p.size = r.range(2.0f, 4.0f);
    if (particles.size() < 400) particles.push_back(p);
  }
}

void Game::updateMining(float dt, const InputState& in) {
  beamActive = false;
  mineTargetValid = false;
  if (mode != Mode::OnFoot || jumpKind != JUMP_NONE) return;
  if (!in.mineHeld || energy < 0.2f || invOpen) return;
  PlanetRuntime& R = *rt[(size_t)nearIdx];
  const Planet& P = sys.planets[(size_t)nearIdx];
  const Vec3d fwdD = toD(camFwd);
  int best = -1;
  const double minT = (double)camBack + 0.5;
  double bestT = 30.0 + (double)camBack;
  for (size_t i = 0; i < R.nearEnts.size(); i++) {
    const Entity& e = R.nearEnts[i];
    if (!isResource(e.type) || R.mined.count(e.id)) continue;
    Vec3d c = toWorld(nearIdx, e.pos + toD(e.up) * (double)(e.scale * 0.9f));
    Vec3d oc = c - camPos;
    double t = dot(oc, fwdD);
    if (t < minT || t > bestT) continue;
    double d2 = dot(oc, oc) - t * t;
    double rr = (double)(e.hitRadius * e.scale);
    if (d2 < rr * rr) { best = (int)i; bestT = t; }
  }
  energy = std::max(0.0f, energy - 9.0f * dt);
  energyIdle = 0.0f;
  beamActive = true;
  if (thirdPerson) {
    Vec3 pu = toF(normalize(pPos - P.center));
    Vec3 pr = normalize(cross(pFwd, pu));
    beamStart = pPos + toD(pu * 1.2f + pr * 0.3f + pFwd * 0.5f);
  } else {
    beamStart = camPos + toD(camRight) * 0.28 - toD(camUp) * 0.22 + fwdD * 0.6;
  }
  beamEnd = best >= 0 ? camPos + fwdD * bestT : camPos + fwdD * ((double)camBack + 18.0);
  if (best < 0) return;

  const Entity& e = R.nearEnts[(size_t)best];
  const int res = resourceOf(e.type);
  auto it = R.remaining.find(e.id);
  float remaining = (it == R.remaining.end()) ? e.amount : it->second;
  mineTargetValid = true;
  mineTargetName = entityName(e, P.p.biome);
  mineTargetFrac = saturate(remaining / std::max(e.amount, 1.0f));

  bool canAdd = false;
  for (const InvSlot& s : slots)
    if (s.type < 0 || (s.type == res && s.count < kStack)) { canAdd = true; break; }
  if (!canAdd) {
    if ((frame_ & 63u) == 0u) addToast("Inventory full! Use items from the INV panel.");
    return;
  }
  float take = std::min(16.0f * dt, remaining);
  mineAccum += take;
  remaining -= take;
  while (mineAccum >= 1.0f) {
    if (addItem(res, 1) == 0) break;
    mineAccum -= 1.0f;
    if (++pickupCounter_ % 8 == 0) pushSound(SND_PICKUP);
  }
  spawnSparks(beamEnd, resourceColor(res), 2);
  if (remaining <= 0.01f) {
    R.mined.insert(e.id);
    R.remaining.erase(e.id);
    spawnSparks(beamEnd, resourceColor(res), 24);
    pushSound(SND_DEPLETED);
    addToast(std::string(resourceName(res)) + " source depleted");
  } else {
    R.remaining[e.id] = remaining;
  }
}

// ------------------------------------------------------------------ world

void Game::updateWorld(float dt) {
  for (size_t i = 0; i < particles.size();) {
    Particle& p = particles[i];
    p.life -= dt;
    if (p.life <= 0.0f) {
      particles[i] = particles.back();
      particles.pop_back();
      continue;
    }
    p.pos += toD(p.vel) * (double)dt;
    p.vel = p.vel * (1.0f - 1.5f * dt);
    i++;
  }
  PlanetRuntime& R = *rt[(size_t)nearIdx];
  const Planet& P = sys.planets[(size_t)nearIdx];
  if (nearAlt < 700.0) {
    if (!R.poisBuilt) buildPois(P, R);
    Vec3d ap = (mode == Mode::OnFoot) ? pPos : sPos;
    Vec3d local = toLocal(nearIdx, ap);
    if (!R.nearValid || length(local - R.nearCenter) > 22.0) refreshNearEntities(P, R, local);
    updateFauna(P, R, time_);
    for (Poi& poi : R.pois)
      if (length(toWorld(nearIdx, poi.pos) - ap) < 1500.0) discoverPoi(poi, R);
  } else if (R.nearValid) {
    R.nearEnts.clear();
    R.nearValid = false;
  }
}

// ------------------------------------------------------------------ light-speed travel

float Game::warpIntensity() const {
  if (jumpKind == JUMP_NONE) return 0.0f;
  return saturate(std::sin(kPi * saturate(jumpT / jumpTotal)));
}

double Game::speedInC() const {
  if (jumpKind != JUMP_NONE) {
    double ramp = 0.0;
    if (jumpT < 1.5f) ramp = (double)(jumpT / 1.5f) * (double)(jumpT / 1.5f);
    else if (jumpT > 1.5f + jumpTravel) ramp = std::max(0.0, 1.0 - (double)(jumpT - 1.5f - jumpTravel) / 1.5);
    double tc = clampd((double)(jumpT - 1.5f) / (double)jumpTravel, 0.0, 1.0);
    double dsdt = 6.0 * tc * (1.0 - tc) / (double)jumpTravel;
    double unitsPerSec = jumpDist * dsdt;
    double c = unitsPerSec * kLyPerSecInC * (jumpKind == JUMP_GALAXY ? 1.0e6 : 1.0);
    return std::max(ramp, c);
  }
  return (double)displaySpeed() / (double)kLightSpeed;
}

void Game::startJump(int kind) {
  jumpKind = kind;
  jumpT = 0.0f;
  jumpSwapped = false;
  if (kind == JUMP_STAR) {
    const NeighborStar& t = neighbors[(size_t)warpTargetIdx];
    jumpEnd = t.pos;
    jumpDist = t.distLy;
    jumpTravel = 8.0f + 2.0f * std::sqrt(t.distLy);
    jumpDestCell[0] = t.gx; jumpDestCell[1] = t.gy; jumpDestCell[2] = t.gz;
    addToast("Light drive locked: " + t.name + " (" + std::to_string((int)(t.distLy + 0.5f)) + " ly)");
  } else {
    const GalaxyView& g = galaxies[(size_t)galaxyTargetIdx];
    jumpEnd = g.pos;
    jumpDist = g.distMly;
    jumpTravel = 14.0f + 3.0f * std::sqrt(g.distMly);
    jumpDestGal[0] = g.gx; jumpDestGal[1] = g.gy; jumpDestGal[2] = g.gz;
    addToast("Intergalactic jump locked: " + g.info.name + " (" + std::to_string((int)(g.distMly + 0.5f)) + " million ly)");
  }
  jumpTotal = jumpTravel + 3.0f;
  sVel = Vec3();
  sLanding = false;
  pushSound(SND_JUMP_CHARGE);
}

void Game::placeShipAtArrival() {
  const Planet& P0 = sys.planets[0];
  Vec3d toStar = normalize(-P0.center);
  sPos = P0.center + toStar * ((double)P0.p.radius * 9.0 + 8000.0);
  Vec3 fwd = toF(-toStar);
  Vec3 right = cross(fwd, kWorldY);
  if (length(right) < 1e-3f) right = Vec3(1, 0, 0);
  right = normalize(right);
  Vec3 up = cross(right, fwd);
  sQuat = quatFromBasis(right, up, -fwd);
  sVel = Vec3();
  sLanded = false;
  sLanding = false;
  nearIdx = 0;
  blendT_ = 1.0f;
}

void Game::performArrival() {
  if (jumpKind == JUMP_STAR) {
    jumpCount++;
    loadSystem(jumpDestCell[0], jumpDestCell[1], jumpDestCell[2]);
    placeShipAtArrival();
    addToast("Arrived in the " + sys.name + " system (" + sys.star.cls + " star, " +
             std::to_string(sys.planets.size()) + " bodies)");
  } else {
    galaxyJumps++;
    galX = jumpDestGal[0]; galY = jumpDestGal[1]; galZ = jumpDestGal[2];
    uint64_t h = hashCombine(universeSeed ^ 0xA5A5ull, galaxySeedOf(universeSeed, galX, galY, galZ));
    int cx = (int)(h % 9u) - 4, cy = (int)((h >> 8) % 9u) - 4, cz = (int)((h >> 16) % 9u) - 4;
    loadSystem(cx, cy, cz);
    placeShipAtArrival();
    addToast("Welcome to " + galaxy.name + ", a " + galaxyTypeName(galaxy.type) + " galaxy. System: " + sys.name);
  }
  cruiseSky = false;
  starFade = 1.0f;
  jumpSwapped = true;
  pushSound(SND_ARRIVE);
}

void Game::updateJump(float dt) {
  if (jumpKind == JUMP_NONE) { warpFlash = 0.0f; return; }
  jumpT += dt;
  sVel = Vec3();
  const float tArrive = 1.5f + jumpTravel;
  if (jumpT > 1.5f && jumpT < tArrive) {
    float tc = saturate((jumpT - 1.5f) / jumpTravel);
    float s = tc * tc * (3.0f - 2.0f * tc);
    Vec3 view = jumpEnd * s;
    cruiseSky = true;
    if (jumpKind == JUMP_STAR) {
      updateStarView(view);
    } else {
      updateGalaxyView(view);
      starFade = 1.0f - saturate((jumpT - 1.5f) / 2.5f);
    }
  }
  if (!jumpSwapped && jumpT >= tArrive) performArrival();
  float f1 = 1.0f - smoothstepf(0.0f, 0.8f, std::fabs(jumpT - 1.5f));
  float f2 = 1.0f - smoothstepf(0.0f, 0.8f, std::fabs(jumpT - tArrive));
  warpFlash = std::max(f1, f2);
  if (std::fabs(jumpT - 1.5f) < dt) pushSound(SND_JUMP_FLASH);
  if (jumpT >= jumpTotal) {
    jumpKind = JUMP_NONE;
    warpFlash = 0.0f;
    cruiseSky = false;
    starFade = 1.0f;
    skyVersion++;
  }
}

// ------------------------------------------------------------------ camera

void Game::updateCamera(float dt) {
  Vec3d tp;
  Quat tq;
  if (mode == Mode::OnFoot) {
    const Planet& P = sys.planets[(size_t)pPlanet];
    Vec3 up = toF(normalize(pPos - P.center));
    Vec3 fwd = pFwd - up * dot(pFwd, up);
    fwd = normalize(fwd);
    Vec3 right = normalize(cross(fwd, up));
    Vec3 f = fwd * std::cos(pPitch) + up * std::sin(pPitch);
    Vec3 u = cross(right, f);
    tq = quatFromBasis(right, u, -f);
    if (thirdPerson) {
      camBack = 4.0f;
      tp = pPos + toD(up * 1.55f + right * 0.55f - f * camBack);
    } else {
      camBack = 0.0f;
      tp = pPos + toD(up) * 1.75;
    }
  } else {
    camBack = 0.0f;
    if (thirdPerson) {
      Vec3 fwd = rotate(sQuat, Vec3(0, 0, -1));
      Vec3 up = rotate(sQuat, Vec3(0, 1, 0));
      tp = sPos + toD(fwd * -13.5f + up * 4.2f);
      tq = normalize(sQuat * quatAxisAngle(Vec3(1, 0, 0), -0.12f));
    } else {
      tp = sPos + toD(rotate(sQuat, Vec3(0, 1.0f, -1.1f)));
      tq = sQuat;
    }
  }
  if (nearAlt < 600.0) {
    const Planet& P = sys.planets[(size_t)nearIdx];
    Vec3d l = tp - P.center;
    double r = length(l);
    Vec3d d = l / r;
    double gr = surfaceRadius(nearIdx, d);
    if (r < gr + 1.2) tp = P.center + d * (gr + 1.2);
  }
  if (blendT_ < 1.0f) {
    blendT_ = std::min(1.0f, blendT_ + dt / 0.9f);
    float t = smoothstepf(0.0f, 1.0f, blendT_);
    camPos = lerp(blendFromPos_, tp, (double)t);
    camQuat = nlerp(blendFromQuat_, tq, t);
  } else {
    camPos = tp;
    camQuat = tq;
  }
  camRight = rotate(camQuat, Vec3(1, 0, 0));
  camUp = rotate(camQuat, Vec3(0, 1, 0));
  camFwd = rotate(camQuat, Vec3(0, 0, -1));
  float baseFov = (mode == Mode::OnFoot) ? 1.25f : 1.15f;
  float targetFov = baseFov;
  if (mode == Mode::InShip) targetFov += saturate(sSpeed / 20000.0f) * 0.35f;
  if (jumpKind != JUMP_NONE) targetFov += 0.5f * warpIntensity();
  fov += (targetFov - fov) * (1.0f - std::exp(-4.0f * dt));
  if (dt == 0.0f) fov = targetFov;
}

bool Game::project(const Vec3d& world, float W, float H, float& sx, float& sy, float& dist) const {
  Vec3 rel = toF(world - camPos);
  float xc = dot(rel, camRight), yc = dot(rel, camUp), zc = dot(rel, camFwd);
  if (zc < 0.5f) return false;
  dist = length(rel);
  float nx = xc / (zc * tanY * aspect), ny = yc / (zc * tanY);
  sx = (nx * 0.5f + 0.5f) * W;
  sy = (0.5f - ny * 0.5f) * H;
  return true;
}

// ------------------------------------------------------------------ per-frame environment

void Game::prepareFrame(float asp) {
  aspect = asp;
  tanY = std::tan(fov * 0.5f);
  frustum = makeFrustum(camRight, camUp, camFwd, fov, aspect);

  double bestAlt = 1e30, nearestSurf = 1e30;
  int bi = 0;
  for (size_t i = 0; i < sys.planets.size(); i++) {
    const Planet& P = sys.planets[i];
    double alt = length(camPos - P.center) - (double)P.p.radius;
    if (alt < bestAlt) { bestAlt = alt; bi = (int)i; }
    nearestSurf = std::min(nearestSurf, alt - (double)P.p.amplitude);
  }
  camBody = bi;
  const Planet& B = sys.planets[(size_t)bi];
  atmoCam = atmoFactor(bi, bestAlt);
  // Thin atmospheres still fully cover the sky; only height above the planet fades it out.
  skyAtmo = saturate(atmoCam * 1.6f);
  Vec3d lc = camPos - B.center;
  skyUp = toF(normalize(lc));
  Vec3 toStar = toF(normalize(-B.center));
  float sunElev = dot(skyUp, toStar);
  daylight = smoothstepf(-0.12f, 0.22f, sunElev);
  float dusk = std::exp(-std::pow(sunElev * 3.2f, 2.0f));
  skyHorizon = B.p.skyHorizon;
  skyZenith = B.p.skyZenith;
  skySunset = B.p.sunsetCol;
  Vec3 horizon = (skyHorizon * (1.0f - dusk * 0.6f) + skySunset * (dusk * 0.6f)) * (0.04f + 0.96f * daylight);
  fogColor = horizon;
  fogDensity = B.p.fogDensity * atmoCam;
  Vec3 dayAmb = skyHorizon * 0.38f + Vec3(0.04f, 0.04f, 0.04f);
  ambient = lerp(Vec3(0.035f, 0.04f, 0.06f), dayAmb, saturate(atmoCam * daylight));
  Vec3 starCol = sys.star.color * 1.15f;
  Vec3 lowSun = lerp(skySunset, sys.star.color, smoothstepf(0.0f, 0.35f, sunElev)) * 1.1f;
  sunColor = lerp(starCol, lowSun, saturate(atmoCam));
  sunDirCam = toF(normalize(-camPos));
  sunAngRadius = clampf(sys.star.radius / (float)std::max(length(camPos), 1.0), 0.012f, 0.09f);

  nearP = clampf((float)nearestSurf * 0.05f, 0.25f, 2000.0f);
  if (mode == Mode::InShip) nearP = std::min(nearP, thirdPerson ? 3.0f : 0.5f);
  farP = 2.0e6f;

  for (size_t i = 0; i < sys.planets.size(); i++) {
    const Planet& P = sys.planets[i];
    PlanetRuntime& R = *rt[i];
    double dist = length(camPos - P.center);
    bool want = dist < (double)P.p.radius * 16.0 + 8000.0;
    if (want) {
      R.unwantedTime = 0.0f;
      if (!R.lod) R.lod.reset(new TerrainLOD(P.p, uploader_));
      // The terrain lives in the rotating planet frame: express the camera and frustum there.
      Quat qi = conj(rotQ[i]);
      Frustum fl = frustum;
      for (int k = 0; k < 4; k++) fl.n[k] = rotate(qi, frustum.n[k]);
      fl.fwd = rotate(qi, frustum.fwd);
      R.lod->update(toLocal((int)i, camPos), fl, 3.0, frame_);
      if (R.lod->baseReady()) R.terrainMode = true;
      R.showBackup = R.terrainMode && !R.lod->baseReady();
    } else {
      R.unwantedTime += 1.0f / 60.0f;
      if (R.lod && R.unwantedTime > 4.0f) {
        R.lod.reset();
        R.terrainMode = false;
        R.showBackup = false;
      }
    }
  }
}

}  // namespace sg
