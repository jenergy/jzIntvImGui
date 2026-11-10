#include <ImGuiFileDialog.h>

#if defined(WIN32) || defined(LINUX)
#include <unistd.h>

#ifdef __ANDROID__
#include <unistd.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
#include <GLES3/gl3.h>
#include <SDL.h>
#include "jni.h"
#include <android/asset_manager.h>
extern "C" {
extern JNIEnv *Android_JNI_GetEnv(void);
extern const char *SDL_AndroidGetExternalStoragePath(void);
}
extern jobject assetManager;
#else
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
// Only OpenGL 1.1 functions are called directly (textures, clear): the system OpenGL library exports them
#include <SDL_opengl.h>
#endif

#elif __SWITCH__
// Like Android: official SDL2 + OpenGL3 backends, OpenGL ES 3 (switch-mesa). Before: glfw + glad (OpenGL 4.3).
#include <unistd.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
#include <GLES3/gl3.h>
#include <SDL.h>
#include <switch.h>

#endif