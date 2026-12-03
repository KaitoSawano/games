#include "audio_android.h"

#include "log.h"

namespace sg {

aaudio_data_callback_result_t AndroidAudio::dataCallback(AAudioStream*, void* user, void* data, int32_t frames) {
  AndroidAudio* self = static_cast<AndroidAudio*>(user);
  self->synth_->render(static_cast<int16_t*>(data), frames);
  return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AndroidAudio::errorCallback(AAudioStream*, void* user, aaudio_result_t) {
  // Closing a stream inside its own error callback is not allowed; flag it for the main thread.
  static_cast<AndroidAudio*>(user)->disconnected_.store(true);
}

bool AndroidAudio::start() {
  if (stream_) return true;
  disconnected_.store(false);
  AAudioStreamBuilder* builder = nullptr;
  if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK || !builder) {
    SG_LOGE("AAudio: cannot create stream builder");
    return false;
  }
  AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
  AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
  AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
  AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
  AAudioStreamBuilder_setChannelCount(builder, 2);
  AAudioStreamBuilder_setSampleRate(builder, 48000);
  AAudioStreamBuilder_setDataCallback(builder, &AndroidAudio::dataCallback, this);
  AAudioStreamBuilder_setErrorCallback(builder, &AndroidAudio::errorCallback, this);
  aaudio_result_t res = AAudioStreamBuilder_openStream(builder, &stream_);
  AAudioStreamBuilder_delete(builder);
  if (res != AAUDIO_OK) {
    SG_LOGE("AAudio: open failed (%d)", (int)res);
    stream_ = nullptr;
    return false;
  }
  res = AAudioStream_requestStart(stream_);
  if (res != AAUDIO_OK) {
    SG_LOGE("AAudio: start failed (%d)", (int)res);
    AAudioStream_close(stream_);
    stream_ = nullptr;
    return false;
  }
  return true;
}

void AndroidAudio::stop() {
  if (!stream_) return;
  AAudioStream_requestStop(stream_);
  AAudioStream_close(stream_);
  stream_ = nullptr;
}

}  // namespace sg
