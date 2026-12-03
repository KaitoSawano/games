#pragma once
// AAudio output stream that pulls samples from the procedural AudioSynth.
#include <aaudio/AAudio.h>

#include <atomic>

#include "audio_synth.h"

namespace sg {

class AndroidAudio {
 public:
  explicit AndroidAudio(AudioSynth* synth) : synth_(synth) {}
  ~AndroidAudio() { stop(); }
  bool start();
  void stop();
  // True when the device was disconnected (e.g. headphones unplugged) and the stream must be reopened.
  bool needsRestart() const { return disconnected_.load(); }

 private:
  static aaudio_data_callback_result_t dataCallback(AAudioStream* stream, void* user, void* data, int32_t frames);
  static void errorCallback(AAudioStream* stream, void* user, aaudio_result_t error);

  AudioSynth* synth_;
  AAudioStream* stream_ = nullptr;
  std::atomic<bool> disconnected_{false};
};

}  // namespace sg
