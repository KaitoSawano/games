#pragma once
// Multi-touch controller: floating move stick (left), drag-look / steering stick
// (right side) and context-sensitive action buttons. Produces an InputState.
#include "../game/input.h"

namespace sg {

enum ButtonId { BTN_A = 0, BTN_B, BTN_C, BTN_D, BTN_E, BTN_INV, BTN_CAM, BTN_TIME, BTN_SND, BTN_GXY, BTN_COUNT };

struct TouchButton {
  float x = 0, y = 0, r = 0;
  const char* label = "";
  bool down = false;
  bool pressedEdge = false;
  bool visible = true;
};

class TouchController {
 public:
  TouchController();
  void setScreen(int w, int h, float uiScale);
  // action: 0 = down, 1 = move, 2 = up/cancel
  void onTouch(int action, int pointerId, float x, float y);
  // Updates button labels for the current game context.
  void setContext(bool inShip, bool landed, bool landing, bool invOpen);
  void setPanel(float x, float y, float w, float h);
  // Adds the current controller state to `out` (edges are accumulated).
  void fill(InputState& out);

  TouchButton btn[BTN_COUNT];
  bool stickActive = false;
  float stickCx = 0, stickCy = 0, stickKx = 0, stickKy = 0;
  bool steerActive = false;
  float steerCx = 0, steerCy = 0, steerKx = 0, steerKy = 0;
  int screenW = 1280, screenH = 720;
  float ui = 1.0f;
  float stickMax() const { return 80.0f * ui; }
  float steerMax() const { return 110.0f * ui; }

 private:
  enum Role { ROLE_NONE = 0, ROLE_MOVE, ROLE_LOOK, ROLE_BTN, ROLE_PANEL };
  struct Ptr {
    bool used = false;
    int id = -1;
    int role = ROLE_NONE;
    int button = -1;
    float x = 0, y = 0, lastX = 0, lastY = 0;
  };
  static constexpr int kMaxPtr = 12;
  Ptr ptrs_[kMaxPtr];
  bool inShip_ = false, landed_ = true, invOpen_ = false;
  float panelX_ = 0, panelY_ = 0, panelW_ = 0, panelH_ = 0;
  float lookDX_ = 0, lookDY_ = 0;
  bool tapped_ = false;
  float tapX_ = 0, tapY_ = 0;

  void layout();
  Ptr* findPtr(int id);
  static float dead(float v);
};

}  // namespace sg
