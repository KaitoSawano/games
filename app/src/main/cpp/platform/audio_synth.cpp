#include "audio_synth.h"

#include <algorithm>
#include <cmath>

namespace sg {

namespace {
const float kTwoPi = 6.28318530718f;
inline float clampf1(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float expSweep(float f0, float f1, float u) { return f0 * std::pow(f1 / f0, clampf1(u, 0.0f, 1.0f)); }
}  // namespace

AudioSynth::AudioSynth(int sampleRate) : dt_(1.0f / (float)sampleRate) {
  for (int i = 0; i < kRing; i++) ring_[i] = 0;
}

void AudioSynth::trigger(int ev) {
  uint32_t h = head_.load(std::memory_order_relaxed);
  uint32_t t = tail_.load(std::memory_order_acquire);
  if (h - t >= (uint32_t)kRing) return;  // queue full: drop
  ring_[h % kRing] = ev;
  head_.store(h + 1, std::memory_order_release);
}

float AudioSynth::noise() {
  rng_ ^= rng_ << 13;
  rng_ ^= rng_ >> 17;
  rng_ ^= rng_ << 5;
  return (float)(int32_t)rng_ * (1.0f / 2147483648.0f);
}

void AudioSynth::spawn(int type) {
  Voice* slot = nullptr;
  for (Voice& v : voices_)
    if (!v.active) { slot = &v; break; }
  if (!slot) {  // steal the oldest voice
    slot = &voices_[0];
    for (Voice& v : voices_)
      if (v.t > slot->t) slot = &v;
  }
  *slot = Voice();
  slot->active = true;
  slot->type = type;
  slot->seed = noise();
  switch (type) {
    case SND_SCAN: slot->dur = 0.9f; break;
    case SND_PICKUP: slot->dur = 0.22f; break;
    case SND_NOTIFY: slot->dur = 0.55f; break;
    case SND_STEP: slot->dur = 0.14f; break;
    case SND_ENTER_SHIP: slot->dur = 0.9f; break;
    case SND_EXIT_SHIP: slot->dur = 0.9f; break;
    case SND_LAUNCH: slot->dur = 2.2f; break;
    case SND_LAND: slot->dur = 0.9f; break;
    case SND_JUMP_CHARGE: slot->dur = 1.6f; break;
    case SND_JUMP_FLASH: slot->dur = 1.4f; break;
    case SND_ARRIVE: slot->dur = 1.8f; break;
    case SND_DAMAGE: slot->dur = 0.35f; break;
    case SND_DEPLETED: slot->dur = 0.3f; break;
    case SND_FAIL: slot->dur = 0.5f; break;
    default: slot->active = false; break;
  }
}

float AudioSynth::voiceSample(Voice& v) {
  const float t = v.t, d = v.dur, u = t / d;
  float out = 0.0f;
  switch (v.type) {
    case SND_SCAN: {
      float f = expSweep(380.0f, 1500.0f, u);
      v.phase += kTwoPi * f * dt_;
      float env = (1.0f - u) * (1.0f - u);
      float echo = (t > 0.18f) ? std::sin(v.phase * 0.997f) * (1.0f - u) * 0.35f : 0.0f;
      out = (std::sin(v.phase) * env + echo) * 0.22f;
      break;
    }
    case SND_PICKUP: {
      float f = t < 0.07f ? 880.0f : 1320.0f;
      v.phase += kTwoPi * f * dt_;
      out = std::sin(v.phase) * std::exp(-14.0f * (t < 0.07f ? t : t - 0.07f)) * 0.2f;
      break;
    }
    case SND_NOTIFY: {
      v.phase += kTwoPi * 660.0f * dt_;
      float p2 = v.phase * 1.5f;
      out = (std::sin(v.phase) * 0.5f + std::sin(p2) * 0.3f) * std::exp(-6.0f * t) * 0.14f;
      break;
    }
    case SND_STEP: {
      float n = noise();
      float k = 0.10f + 0.08f * std::fabs(v.seed);
      v.lp += k * (n - v.lp);
      out = v.lp * std::exp(-32.0f * t) * 0.9f;
      break;
    }
    case SND_ENTER_SHIP:
    case SND_EXIT_SHIP: {
      float f = expSweep(110.0f, 45.0f, std::min(1.0f, t * 4.0f));
      v.phase += kTwoPi * f * dt_;
      float thunk = std::sin(v.phase) * std::exp(-9.0f * t) * 0.5f;
      float click = noise() * std::exp(-80.0f * t) * 0.3f;
      float hissEnv = t > 0.15f ? std::sin(kTwoPi * 0.5f * (t - 0.15f) / (d - 0.15f)) : 0.0f;
      float n = noise();
      v.lp += 0.5f * (n - v.lp);
      float hiss = (n - v.lp) * (hissEnv > 0 ? hissEnv : 0.0f) * 0.12f;
      out = thunk + click + hiss;
      break;
    }
    case SND_LAUNCH: {
      float f = expSweep(40.0f, 110.0f, u);
      v.phase += kTwoPi * f * dt_;
      float n = noise();
      v.lp += 0.04f * (n - v.lp);
      float env = std::sin(3.14159265f * u);
      out = (std::sin(v.phase) * 0.35f + v.lp * 2.2f) * env * 0.55f;
      break;
    }
    case SND_LAND: {
      float f = expSweep(70.0f, 35.0f, std::min(1.0f, t * 3.0f));
      v.phase += kTwoPi * f * dt_;
      float n = noise();
      v.lp += 0.08f * (n - v.lp);
      out = std::sin(v.phase) * std::exp(-6.0f * t) * 0.6f + v.lp * std::exp(-10.0f * t) * 0.5f;
      break;
    }
    case SND_JUMP_CHARGE: {
      float f = expSweep(90.0f, 1000.0f, u * u);
      v.phase += kTwoPi * f * dt_;
      float n = noise();
      v.lp += 0.2f * (n - v.lp);
      out = (std::sin(v.phase) * 0.28f + std::sin(v.phase * 2.01f) * 0.1f + (n - v.lp) * 0.08f) * (0.2f + 0.8f * u);
      break;
    }
    case SND_JUMP_FLASH: {
      float f = expSweep(60.0f, 28.0f, std::min(1.0f, t * 1.5f));
      v.phase += kTwoPi * f * dt_;
      float n = noise();
      v.lp += 0.15f * (n - v.lp);
      out = std::sin(v.phase) * std::exp(-2.6f * t) * 0.75f + v.lp * std::exp(-4.5f * t) * 0.9f;
      break;
    }
    case SND_ARRIVE: {
      float f = expSweep(900.0f, 120.0f, u);
      v.phase += kTwoPi * f * dt_;
      out = (std::sin(v.phase) * 0.3f + std::sin(v.phase * 0.5f) * 0.2f) * std::exp(-2.0f * t);
      break;
    }
    case SND_DAMAGE: {
      float f = expSweep(140.0f, 85.0f, u);
      v.phase += kTwoPi * f * dt_;
      float saw = 2.0f * (v.phase / kTwoPi - std::floor(v.phase / kTwoPi)) - 1.0f;
      out = (saw * 0.25f + noise() * 0.15f) * std::exp(-8.0f * t);
      break;
    }
    case SND_DEPLETED: {
      float f = expSweep(220.0f, 110.0f, u);
      v.phase += kTwoPi * f * dt_;
      out = std::sin(v.phase) * std::exp(-9.0f * t) * 0.3f;
      break;
    }
    case SND_FAIL: {
      v.phase += kTwoPi * 180.0f * dt_;
      float gate = (t < 0.18f || (t > 0.26f && t < 0.44f)) ? 1.0f : 0.0f;
      float sq = std::sin(v.phase) > 0.0f ? 1.0f : -1.0f;
      out = sq * gate * 0.12f;
      break;
    }
    default: break;
  }
  v.t += dt_;
  if (v.t >= v.dur) v.active = false;
  return out;
}

void AudioSynth::render(int16_t* out, int frames) {
  // Drain queued one-shot events.
  uint32_t t = tail_.load(std::memory_order_relaxed);
  uint32_t h = head_.load(std::memory_order_acquire);
  while (t != h) {
    spawn(ring_[t % kRing]);
    t++;
  }
  tail_.store(t, std::memory_order_release);

  const float tEngine = params.engine.load(std::memory_order_relaxed);
  const float tPitch = params.enginePitch.load(std::memory_order_relaxed);
  const float tPulse = params.pulse.load(std::memory_order_relaxed);
  const float tWind = params.wind.load(std::memory_order_relaxed);
  const float tJet = params.jet.load(std::memory_order_relaxed);
  const float tBeam = params.beam.load(std::memory_order_relaxed);
  const float tBeamP = params.beamPitch.load(std::memory_order_relaxed);
  const float tSpace = params.space.load(std::memory_order_relaxed);
  const float tWarp = params.warp.load(std::memory_order_relaxed);
  const float master = params.master.load(std::memory_order_relaxed);
  const float k = 1.0f - std::exp(-dt_ * 8.0f);  // layer gain smoothing (about 125 ms)

  static const float padHz[4] = {55.0f, 82.41f, 110.0f, 164.81f};

  for (int i = 0; i < frames; i++) {
    gEngine_ += (tEngine - gEngine_) * k;
    gPitch_ += (tPitch - gPitch_) * k;
    gPulse_ += (tPulse - gPulse_) * k;
    gWind_ += (tWind - gWind_) * k;
    gJet_ += (tJet - gJet_) * k;
    gBeam_ += (tBeam - gBeam_) * k;
    gBeamPitch_ += (tBeamP - gBeamPitch_) * k;
    gSpace_ += (tSpace - gSpace_) * k;
    gWarp_ += (tWarp - gWarp_) * k;
    time_ += dt_;
    if (time_ > 4096.0f) time_ -= 4096.0f;

    float mix = 0.0f;
    float n = noise();

    if (gEngine_ > 0.001f) {  // ship engine: low drone + brown noise rumble
      float f = 38.0f + 90.0f * gPitch_;
      ph1_ += kTwoPi * f * dt_;
      ph2_ += kTwoPi * f * 2.003f * dt_;
      if (ph1_ > kTwoPi) ph1_ -= kTwoPi;
      if (ph2_ > kTwoPi) ph2_ -= kTwoPi;
      brown_ += 0.02f * (n - brown_);
      mix += (std::sin(ph1_) * 0.5f + std::sin(ph2_) * 0.2f + brown_ * 1.8f) * gEngine_ * 0.32f;
    }
    if (gPulse_ > 0.001f) {  // pulse drive whoosh
      pulseLp_ += 0.05f * (n - pulseLp_);
      mix += (n - pulseLp_) * gPulse_ * 0.22f * (0.7f + 0.3f * std::sin(kTwoPi * 3.0f * time_));
    }
    if (gWind_ > 0.001f) {  // wind: band-limited noise with slow gusts
      wind1_ += 0.08f * (n - wind1_);
      wind2_ += 0.01f * (wind1_ - wind2_);
      float gust = 0.6f + 0.4f * std::sin(kTwoPi * 0.17f * time_ + 1.3f * std::sin(kTwoPi * 0.05f * time_));
      mix += (wind1_ - wind2_) * gWind_ * gust * 1.1f;
    }
    if (gJet_ > 0.001f) {  // jetpack
      jetLp_ += 0.35f * (n - jetLp_);
      phJet_ += kTwoPi * 140.0f * dt_;
      if (phJet_ > kTwoPi) phJet_ -= kTwoPi;
      mix += (jetLp_ * 0.5f + std::sin(phJet_) * 0.05f) * gJet_;
    }
    if (gBeam_ > 0.001f) {  // mining beam: buzzing saw with vibrato, pitch rises as the target depletes
      float f = 160.0f + 220.0f * gBeamPitch_ + 6.0f * std::sin(kTwoPi * 7.0f * time_);
      phBeam_ += kTwoPi * f * dt_;
      if (phBeam_ > kTwoPi) phBeam_ -= kTwoPi;
      float saw = 2.0f * (phBeam_ / kTwoPi) - 1.0f;
      beamLp_ += 0.25f * (saw - beamLp_);
      mix += (beamLp_ * 0.09f + n * 0.015f) * gBeam_;
    }
    if (gSpace_ > 0.001f) {  // space ambience: slow detuned pad
      float pad = 0.0f;
      for (int p = 0; p < 4; p++) {
        phPad_[p] += kTwoPi * padHz[p] * (1.0f + 0.002f * (float)p) * dt_;
        if (phPad_[p] > kTwoPi) phPad_[p] -= kTwoPi;
        float lfo = 0.5f + 0.5f * std::sin(kTwoPi * (0.05f + 0.013f * (float)p) * time_ + (float)p);
        pad += std::sin(phPad_[p]) * lfo;
      }
      mix += pad * gSpace_ * 0.045f;
    }
    if (gWarp_ > 0.001f) {  // light drive: rising sweep plus rushing noise
      float f = 60.0f + 1400.0f * gWarp_ * gWarp_;
      phWarp_ += kTwoPi * f * dt_;
      if (phWarp_ > kTwoPi) phWarp_ -= kTwoPi;
      mix += (std::sin(phWarp_) * 0.18f + n * 0.12f) * gWarp_;
    }

    for (Voice& v : voices_)
      if (v.active) mix += voiceSample(v);

    mix *= master;
    float y = mix / (1.0f + std::fabs(mix));  // soft clip
    int16_t s = (int16_t)(clampf1(y * 1.15f, -1.0f, 1.0f) * 30000.0f);
    out[i * 2] = s;
    out[i * 2 + 1] = s;
  }
}

}  // namespace sg
