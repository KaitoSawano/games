// Android NativeActivity entry point: EGL setup, lifecycle, touch input and the main loop.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <time.h>

#include <memory>
#include <ctime>

#include "../game/game.h"
#include "../render/hud.h"
#include "../render/renderer.h"
#include "audio_android.h"
#include "audio_synth.h"
#include "log.h"
#include "touch.h"

#ifndef EGL_OPENGL_ES3_BIT
#define EGL_OPENGL_ES3_BIT 0x00000040
#endif

namespace {

constexpr uint64_t kUniverseSeed = 20240601ull;  // change this value to get a different universe

double nowSeconds() {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

struct Engine {
  android_app* app = nullptr;
  EGLDisplay display = EGL_NO_DISPLAY;
  EGLSurface surface = EGL_NO_SURFACE;
  EGLContext context = EGL_NO_CONTEXT;
  int width = 0, height = 0;
  bool hasWindow = false, hasFocus = false, glReady = false;
  float ui = 2.0f;
  double lastTime = 0.0;

  sg::Renderer renderer;
  sg::Hud hud;
  sg::TouchController touch;
  std::unique_ptr<sg::Game> game;
  sg::InputState input;
  sg::AudioSynth synth;
  sg::AndroidAudio audio{&synth};

  bool active() const { return hasWindow && hasFocus && glReady; }

  bool initDisplay() {
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) {
      SG_LOGE("EGL init failed");
      return false;
    }
    EGLConfig config = nullptr;
    EGLint numConfigs = 0;
    const int depthTries[2] = {24, 16};
    for (int t = 0; t < 2 && numConfigs == 0; t++) {
      const EGLint attribs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                                EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 0,
                                EGL_DEPTH_SIZE, depthTries[t], EGL_NONE};
      eglChooseConfig(display, attribs, &config, 1, &numConfigs);
    }
    if (numConfigs == 0) {
      SG_LOGE("No suitable EGL config");
      return false;
    }
    EGLint format = 0;
    eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(app->window, 0, 0, format);
    surface = eglCreateWindowSurface(display, config, app->window, nullptr);
    const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, ctxAttribs);
    if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT) {
      SG_LOGE("EGL surface/context creation failed");
      return false;
    }
    if (!eglMakeCurrent(display, surface, surface, context)) {
      SG_LOGE("eglMakeCurrent failed");
      return false;
    }
    eglSwapInterval(display, 1);
    eglQuerySurface(display, surface, EGL_WIDTH, &width);
    eglQuerySurface(display, surface, EGL_HEIGHT, &height);

    int density = app->config ? AConfiguration_getDensity(app->config) : 0;
    ui = density > 0 ? (float)density / 160.0f : 2.5f;
    if (ui < 1.0f) ui = 1.0f;
    if (ui > 4.0f) ui = 4.0f;
    touch.setScreen(width, height, ui);

    SG_LOGI("GL: %s | %s", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
    if (!renderer.init() || !hud.init()) return false;
    if (!game) {
      game.reset(new sg::Game(&renderer));
      // Planet and star positions follow the real-world clock (seconds since the Unix epoch).
      game->newGame(kUniverseSeed, (double)std::time(nullptr));
    }
    lastTime = nowSeconds();
    glReady = true;
    return true;
  }

  // Maps the game state onto the continuous audio layers and forwards queued sound events.
  void updateAudio() {
    const sg::Game& g = *game;
    sg::AudioParams& p = synth.params;
    const bool inShip = g.mode == sg::Mode::InShip;
    const bool jumping = g.jumpKind != sg::JUMP_NONE;
    const bool flying = inShip && !g.sLanded;
    const float spd = g.sSpeed;
    p.master.store(g.soundOn ? 0.85f : 0.0f);
    p.engine.store(jumping ? 0.9f : (flying ? 0.35f + 0.65f * sg::saturate(spd / 1500.0f) : 0.0f));
    p.enginePitch.store(jumping ? 1.0f : sg::saturate(spd / 4000.0f));
    p.pulse.store(g.sPulse ? 1.0f : 0.0f);
    p.wind.store(g.atmoCam * (inShip ? 0.25f + 0.75f * sg::saturate(spd / 500.0f) : 0.45f));
    p.jet.store((!inShip && g.pJetting) ? 1.0f : 0.0f);
    p.beam.store(g.beamActive ? 1.0f : 0.0f);
    p.beamPitch.store(g.mineTargetValid ? 1.0f - g.mineTargetFrac : 0.0f);
    p.space.store(sg::saturate(1.0f - g.atmoCam * 1.5f));
    p.warp.store(g.warpIntensity());
    for (int ev : game->soundEvents) synth.trigger(ev);
    game->soundEvents.clear();
  }

  void termDisplay() {
    glReady = false;
    if (display != EGL_NO_DISPLAY) {
      eglMakeCurrent(display, surface, surface, context);
      if (game) game->releaseGpu();
      hud.shutdown();
      renderer.shutdown();
      eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
      if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
      if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
      eglTerminate(display);
    }
    display = EGL_NO_DISPLAY;
    context = EGL_NO_CONTEXT;
    surface = EGL_NO_SURFACE;
  }

  void frame() {
    EGLint w = 0, h = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &w);
    eglQuerySurface(display, surface, EGL_HEIGHT, &h);
    if (w != width || h != height) {
      width = w;
      height = h;
      touch.setScreen(width, height, ui);
    }
    double t = nowSeconds();
    float dt = (float)(t - lastTime);
    lastTime = t;

    touch.fill(input);
    game->update(dt, input);
    if (input.tapped && game->invOpen) {
      int slot = hud.inventorySlotAt(input.tapX, input.tapY);
      if (slot >= 0) game->useInventorySlot(slot);
      else if (slot == -2) game->invOpen = false;
    }
    input.clearEdges();

    updateAudio();
    if (audio.needsRestart()) {
      audio.stop();
      audio.start();
    }
    game->prepareFrame((float)width / (float)(height > 0 ? height : 1));
    renderer.render(*game, width, height);
    hud.render(*game, touch, width, height, ui);

    if (!eglSwapBuffers(display, surface)) {
      EGLint err = eglGetError();
      if (err == EGL_BAD_SURFACE || err == EGL_BAD_CONTEXT || err == EGL_CONTEXT_LOST) {
        SG_LOGE("EGL surface lost (0x%x)", err);
        termDisplay();
      }
    }
  }
};

void handleCmd(android_app* app, int32_t cmd) {
  Engine* e = (Engine*)app->userData;
  switch (cmd) {
    case APP_CMD_INIT_WINDOW:
      if (app->window) {
        e->hasWindow = true;
        if (!e->initDisplay()) SG_LOGE("Display initialisation failed");
      }
      break;
    case APP_CMD_TERM_WINDOW:
      e->hasWindow = false;
      e->termDisplay();
      break;
    case APP_CMD_GAINED_FOCUS:
      e->hasFocus = true;
      e->lastTime = nowSeconds();
      e->audio.start();
      break;
    case APP_CMD_LOST_FOCUS:
      e->hasFocus = false;
      e->audio.stop();
      break;
    default:
      break;
  }
}

int32_t handleInput(android_app* app, AInputEvent* ev) {
  Engine* e = (Engine*)app->userData;
  if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
  const int32_t action = AMotionEvent_getAction(ev);
  const int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
  const int32_t index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
  const size_t count = AMotionEvent_getPointerCount(ev);
  switch (masked) {
    case AMOTION_EVENT_ACTION_DOWN:
      e->touch.onTouch(0, AMotionEvent_getPointerId(ev, 0), AMotionEvent_getX(ev, 0), AMotionEvent_getY(ev, 0));
      break;
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
      e->touch.onTouch(0, AMotionEvent_getPointerId(ev, (size_t)index), AMotionEvent_getX(ev, (size_t)index),
                       AMotionEvent_getY(ev, (size_t)index));
      break;
    case AMOTION_EVENT_ACTION_MOVE:
      for (size_t i = 0; i < count; i++)
        e->touch.onTouch(1, AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
      break;
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
      e->touch.onTouch(2, AMotionEvent_getPointerId(ev, (size_t)index), AMotionEvent_getX(ev, (size_t)index),
                       AMotionEvent_getY(ev, (size_t)index));
      break;
    case AMOTION_EVENT_ACTION_CANCEL:
      for (size_t i = 0; i < count; i++)
        e->touch.onTouch(2, AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
      break;
    default:
      break;
  }
  return 1;
}

}  // namespace

void android_main(android_app* app) {
  Engine engine;
  engine.app = app;
  app->userData = &engine;
  app->onAppCmd = handleCmd;
  app->onInputEvent = handleInput;
  ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON | AWINDOW_FLAG_FULLSCREEN, 0);

  while (true) {
    int events = 0;
    android_poll_source* source = nullptr;
    while (ALooper_pollOnce(engine.active() ? 0 : -1, nullptr, &events, (void**)&source) >= 0) {
      if (source) source->process(app, source);
      if (app->destroyRequested) {
        engine.audio.stop();
        engine.termDisplay();
        return;
      }
    }
    if (engine.active()) engine.frame();
  }
}
