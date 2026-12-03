#include "touch.h"

#include <algorithm>
#include <cmath>

namespace sg {

TouchController::TouchController() { layout(); }

void TouchController::setScreen(int w, int h, float uiScale) {
  screenW = w;
  screenH = h;
  ui = uiScale;
  layout();
}

void TouchController::layout() {
  const float W = (float)screenW, H = (float)screenH;
  btn[BTN_A].x = W - 125.0f * ui; btn[BTN_A].y = H - 135.0f * ui; btn[BTN_A].r = 58.0f * ui;
  btn[BTN_B].x = W - 265.0f * ui; btn[BTN_B].y = H - 85.0f * ui;  btn[BTN_B].r = 46.0f * ui;
  btn[BTN_C].x = W - 80.0f * ui;  btn[BTN_C].y = H - 275.0f * ui; btn[BTN_C].r = 40.0f * ui;
  btn[BTN_D].x = W - 235.0f * ui; btn[BTN_D].y = H - 215.0f * ui; btn[BTN_D].r = 44.0f * ui;
  btn[BTN_E].x = W - 355.0f * ui; btn[BTN_E].y = H - 150.0f * ui; btn[BTN_E].r = 38.0f * ui;
  // Top row (below the info text): INV, CAM, TIME, SND.
  const float topY = 92.0f * ui;
  btn[BTN_INV].x = W - 48.0f * ui;  btn[BTN_INV].y = topY; btn[BTN_INV].r = 30.0f * ui;
  btn[BTN_INV].label = "INV";
  btn[BTN_CAM].x = W - 120.0f * ui; btn[BTN_CAM].y = topY; btn[BTN_CAM].r = 30.0f * ui;
  btn[BTN_CAM].label = "CAM";
  btn[BTN_TIME].x = W - 192.0f * ui; btn[BTN_TIME].y = topY; btn[BTN_TIME].r = 30.0f * ui;
  btn[BTN_TIME].label = "TIME";
  btn[BTN_SND].x = W - 264.0f * ui; btn[BTN_SND].y = topY; btn[BTN_SND].r = 30.0f * ui;
  btn[BTN_SND].label = "SND";
  btn[BTN_GXY].x = W - 345.0f * ui; btn[BTN_GXY].y = H - 275.0f * ui; btn[BTN_GXY].r = 34.0f * ui;
  btn[BTN_GXY].label = "GXY";
}

void TouchController::setContext(bool inShip, bool landed, bool landing, bool invOpen) {
  inShip_ = inShip;
  landed_ = landed;
  invOpen_ = invOpen;
  btn[BTN_GXY].visible = inShip && !landed;
  if (!btn[BTN_GXY].visible) btn[BTN_GXY].down = false;
  if (!inShip) {
    btn[BTN_A].label = "JUMP";
    btn[BTN_B].label = "MINE";
    btn[BTN_C].label = "SCAN";
    btn[BTN_D].label = "USE";
    btn[BTN_E].label = "RUN";
  } else {
    btn[BTN_A].label = "BOOST";
    btn[BTN_B].label = "BRAKE";
    btn[BTN_C].label = "SCAN";
    btn[BTN_D].label = landed ? "LAUNCH" : (landing ? "ABORT" : "LAND");
    btn[BTN_E].label = landed ? "EXIT" : "WARP";
  }
}

void TouchController::setPanel(float x, float y, float w, float h) {
  panelX_ = x; panelY_ = y; panelW_ = w; panelH_ = h;
}

TouchController::Ptr* TouchController::findPtr(int id) {
  for (Ptr& p : ptrs_)
    if (p.used && p.id == id) return &p;
  return nullptr;
}

float TouchController::dead(float v) {
  const float dz = 0.12f;
  float a = std::fabs(v);
  if (a < dz) return 0.0f;
  float s = (a - dz) / (1.0f - dz);
  return v < 0 ? -s : s;
}

void TouchController::onTouch(int action, int id, float x, float y) {
  if (action == 0) {
    Ptr* slot = nullptr;
    for (Ptr& p : ptrs_)
      if (!p.used) { slot = &p; break; }
    if (!slot) return;
    *slot = Ptr();
    slot->used = true;
    slot->id = id;
    slot->x = slot->lastX = x;
    slot->y = slot->lastY = y;

    if (invOpen_ && panelW_ > 0 && x >= panelX_ && x <= panelX_ + panelW_ && y >= panelY_ && y <= panelY_ + panelH_) {
      slot->role = ROLE_PANEL;
      tapped_ = true;
      tapX_ = x;
      tapY_ = y;
      return;
    }
    for (int i = 0; i < BTN_COUNT; i++) {
      if (!btn[i].visible) continue;
      float dx = x - btn[i].x, dy = y - btn[i].y, rr = btn[i].r * 1.2f;
      if (dx * dx + dy * dy <= rr * rr) {
        slot->role = ROLE_BTN;
        slot->button = i;
        btn[i].down = true;
        btn[i].pressedEdge = true;
        return;
      }
    }
    if (x < 0.42f * (float)screenW && y > 0.2f * (float)screenH && !stickActive) {
      slot->role = ROLE_MOVE;
      stickActive = true;
      stickCx = x; stickCy = y; stickKx = stickKy = 0.0f;
      return;
    }
    slot->role = ROLE_LOOK;
    if (!steerActive) {
      steerActive = true;
      steerCx = x; steerCy = y; steerKx = steerKy = 0.0f;
    }
    return;
  }

  Ptr* p = findPtr(id);
  if (!p) return;
  if (action == 1) {
    if (p->role == ROLE_MOVE) {
      float m = stickMax();
      stickKx = std::max(-m, std::min(m, x - stickCx));
      stickKy = std::max(-m, std::min(m, y - stickCy));
    } else if (p->role == ROLE_LOOK) {
      lookDX_ += x - p->lastX;
      lookDY_ += y - p->lastY;
      float m = steerMax();
      steerKx = std::max(-m, std::min(m, x - steerCx));
      steerKy = std::max(-m, std::min(m, y - steerCy));
    }
    p->lastX = x;
    p->lastY = y;
    p->x = x;
    p->y = y;
  } else {
    if (p->role == ROLE_BTN && p->button >= 0) btn[p->button].down = false;
    if (p->role == ROLE_MOVE) { stickActive = false; stickKx = stickKy = 0.0f; }
    if (p->role == ROLE_LOOK) { steerActive = false; steerKx = steerKy = 0.0f; }
    p->used = false;
    p->role = ROLE_NONE;
  }
}

void TouchController::fill(InputState& out) {
  out.moveX = stickActive ? dead(stickKx / stickMax()) : 0.0f;
  out.moveY = stickActive ? dead(-stickKy / stickMax()) : 0.0f;
  out.steerX = steerActive ? dead(steerKx / steerMax()) : 0.0f;
  out.steerY = steerActive ? dead(-steerKy / steerMax()) : 0.0f;
  out.lookDX += lookDX_;
  out.lookDY += lookDY_;
  lookDX_ = lookDY_ = 0.0f;

  out.jumpHeld = out.mineHeld = out.runHeld = out.boostHeld = out.brakeHeld = false;
  if (!inShip_) {
    out.jumpHeld = btn[BTN_A].down;
    out.mineHeld = btn[BTN_B].down;
    out.runHeld = btn[BTN_E].down;
  } else {
    out.boostHeld = btn[BTN_A].down;
    out.brakeHeld = btn[BTN_B].down;
  }
  if (btn[BTN_A].pressedEdge && !inShip_) out.jumpPressed = true;
  if (btn[BTN_C].pressedEdge) out.scanPressed = true;
  if (btn[BTN_D].pressedEdge) {
    if (inShip_) out.landPressed = true;
    else out.usePressed = true;
  }
  if (btn[BTN_E].pressedEdge && inShip_) {
    if (landed_) out.usePressed = true;
    else out.warpPressed = true;
  }
  if (btn[BTN_INV].pressedEdge) out.invPressed = true;
  if (btn[BTN_CAM].pressedEdge) out.camPressed = true;
  if (btn[BTN_TIME].pressedEdge) out.timePressed = true;
  if (btn[BTN_SND].pressedEdge) out.sndPressed = true;
  if (btn[BTN_GXY].pressedEdge) out.galaxyPressed = true;
  for (int i = 0; i < BTN_COUNT; i++) btn[i].pressedEdge = false;
  if (tapped_) {
    out.tapped = true;
    out.tapX = tapX_;
    out.tapY = tapY_;
    tapped_ = false;
  }
}

}  // namespace sg
