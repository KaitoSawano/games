#pragma once
// Procedural audio: every sound is synthesised in real time (no asset files).
// Continuous layers (engine, wind, jetpack, mining beam, space ambience, warp) follow
// AudioParams written by the game thread; one-shot events are queued lock-free.
#include <atomic>
#include <cstdint>

#include "../game/sound_events.h"

namespace sg {

struct AudioParams {
  std::atomic<float> master{0.85f};
  std::atomic<float> engine{0.0f};       // ship engine loudness 0..1
  std::atomic<float> enginePitch{0.0f};  // 0..1
  std::atomic<float> pulse{0.0f};        // pulse drive whoosh
  std::atomic<float> wind{0.0f};         // atmospheric wind
  std::atomic<float> jet{0.0f};          // jetpack
  std::atomic<float> beam{0.0f};         // mining beam
  std::atomic<float> beamPitch{0.0f};
  std::atomic<float> space{0.0f};        // ambient space pad
  std::atomic<float> warp{0.0f};         // light-drive sweep
};

class AudioSynth {
 public:
  explicit AudioSynth(int sampleRate = 48000);
  // Thread-safe (single producer): queue a one-shot sound.
  void trigger(int ev);
  // Renders interleaved stereo 16-bit audio. Called from the audio thread.
  void render(int16_t* out, int frames);

  AudioParams params;

 private:
  struct Voice {
    bool active = false;
    int type = 0;
    float t = 0.0f, dur = 0.0f, phase = 0.0f, lp = 0.0f, seed = 0.0f;
  };
  static constexpr int kMaxVoices = 24;
  static constexpr int kRing = 64;

  float noise();
  float voiceSample(Voice& v);
  void spawn(int type);

  int sr_;
  float dt_;
  Voice voices_[kMaxVoices];
  int ring_[kRing];
  std::atomic<uint32_t> head_{0}, tail_{0};
  uint32_t rng_ = 0x1234567u;

  // Smoothed layer gains and oscillator/filter state.
  float gEngine_ = 0, gPitch_ = 0, gPulse_ = 0, gWind_ = 0, gJet_ = 0, gBeam_ = 0, gBeamPitch_ = 0, gSpace_ = 0, gWarp_ = 0;
  float time_ = 0;
  float ph1_ = 0, ph2_ = 0, phBeam_ = 0, phJet_ = 0, phWarp_ = 0, phPad_[4] = {0, 0, 0, 0};
  float brown_ = 0, pulseLp_ = 0, wind1_ = 0, wind2_ = 0, jetLp_ = 0, beamLp_ = 0;
};

}  // namespace sg
