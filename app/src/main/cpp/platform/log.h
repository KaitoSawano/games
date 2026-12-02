#pragma once
// Minimal logging that maps to logcat on Android and stderr elsewhere.
#ifdef __ANDROID__
#include <android/log.h>
#define SG_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "Starfarer", __VA_ARGS__)
#define SG_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "Starfarer", __VA_ARGS__)
#else
#include <cstdio>
#define SG_LOGI(...) (std::fprintf(stderr, "[I] " __VA_ARGS__), std::fprintf(stderr, "\n"))
#define SG_LOGE(...) (std::fprintf(stderr, "[E] " __VA_ARGS__), std::fprintf(stderr, "\n"))
#endif
