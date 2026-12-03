#pragma once
// Platform-independent input snapshot produced by the touch controller and
// consumed by the game simulation once per frame.

namespace sg {

struct InputState {
  float moveX = 0.0f, moveY = 0.0f;    // left virtual stick: -1..1 (Y up = forward)
  float steerX = 0.0f, steerY = 0.0f;  // right-side steering stick (ship), -1..1
  float lookDX = 0.0f, lookDY = 0.0f;  // accumulated look drag in pixels (on foot)

  bool jumpHeld = false, mineHeld = false, runHeld = false;
  bool boostHeld = false, brakeHeld = false;

  // One-shot events (edges), cleared after each simulation step.
  bool jumpPressed = false, scanPressed = false, usePressed = false;
  bool landPressed = false, warpPressed = false, invPressed = false, camPressed = false;
  bool timePressed = false, sndPressed = false, galaxyPressed = false;
  bool tapped = false;
  float tapX = 0.0f, tapY = 0.0f;

  void clearEdges() {
    jumpPressed = scanPressed = usePressed = false;
    landPressed = warpPressed = invPressed = camPressed = false;
    timePressed = sndPressed = galaxyPressed = false;
    tapped = false;
    lookDX = lookDY = 0.0f;
  }
};

}  // namespace sg
