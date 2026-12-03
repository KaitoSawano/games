#pragma once
// One-shot sound events emitted by the game simulation and played by the audio engine.

namespace sg {

enum SoundEvent : int {
  SND_NONE = 0,
  SND_SCAN,
  SND_PICKUP,
  SND_NOTIFY,
  SND_STEP,
  SND_ENTER_SHIP,
  SND_EXIT_SHIP,
  SND_LAUNCH,
  SND_LAND,
  SND_JUMP_CHARGE,
  SND_JUMP_FLASH,
  SND_ARRIVE,
  SND_DAMAGE,
  SND_DEPLETED,
  SND_FAIL,
  SND_COUNT
};

}  // namespace sg
