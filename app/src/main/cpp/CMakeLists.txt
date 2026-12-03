cmake_minimum_required(VERSION 3.22.1)
project(spacegame LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# android_native_app_glue ships with the NDK and drives the NativeActivity lifecycle.
set(GLUE_DIR ${ANDROID_NDK}/sources/android/native_app_glue)
add_library(native_app_glue STATIC ${GLUE_DIR}/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${GLUE_DIR})

# Keep the NativeActivity entry point from being stripped by the linker.
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -u ANativeActivity_onCreate")

add_library(spacegame SHARED
    game/universe.cpp
    game/terrain.cpp
    game/world.cpp
    game/game.cpp
    render/meshes.cpp
    render/renderer.cpp
    render/hud.cpp
    platform/touch.cpp
    platform/audio_synth.cpp
    platform/audio_android.cpp
    platform/main.cpp)

# Always optimise: procedural terrain generation is far too slow at -O0, even in debug APKs.
target_compile_options(spacegame PRIVATE -O2 -Wall -Wno-unused-parameter)

target_link_libraries(spacegame native_app_glue android log EGL GLESv3 aaudio)
