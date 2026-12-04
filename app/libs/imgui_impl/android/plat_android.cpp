#include "imgui.h"
#include "SDL.h"
#include "logger.h"
#include <GLES3/gl3.h>
#include "main.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include "jni.h"
#include <unistd.h>
#include <atomic>

// Official Dear ImGui backends (1.93), like on the desktop: platform = SDL2, renderer = OpenGL3 with an
// OpenGL ES 3.0 context. Before: the ES2/ES3 backends of github.com/sfalexrog/Imgui_Android (2019).

static SDL_Window *window;
static SDL_GLContext ctx;
static ImVec4 clear_color = ImVec4(0.0f, 0.0f, 0.0f, 1.00f);
static bool is_ok_perm = false;

SDL_GLContext get_context() {
    return ctx;
}

extern "C" void set_window(SDL_Window * w) {
    window = w;
}

SDL_Window *get_window() {
    return window;
}

bool external_keyboard = false;

static SDL_GLContext createCtx(SDL_Window *w) {
    // OpenGL ES 3.0 (Android 4.3+, every Fire TV Stick from the 4K on). 8 bits per color: before, SDL 2.0.12 was
    // changed to force an RGBA_8888 surface (with the default attributes SDL could choose RGB_565).
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);

    ctx = SDL_GL_CreateContext(w);

    if (!ctx) {
        Log(LOG_ERROR) << "Could not create context! SDL reports error: " << SDL_GetError();
        return ctx;
    }
    ImGui::CreateContext();
    int major, minor, mask;
    int r, g, b, a, depth;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &mask);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    SDL_GL_GetAttribute(SDL_GL_RED_SIZE, &r);
    SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE, &g);
    SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE, &b);
    SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE, &a);
    SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depth);

    const char *mask_desc;

    if (mask & SDL_GL_CONTEXT_PROFILE_CORE) {
        mask_desc = "core";
    } else if (mask & SDL_GL_CONTEXT_PROFILE_COMPATIBILITY) {
        mask_desc = "compatibility";
    } else if (mask & SDL_GL_CONTEXT_PROFILE_ES) {
        mask_desc = "es";
    } else {
        mask_desc = "?";
    }

    Log(LOG_INFO) << "Got context: " << major << "." << minor << mask_desc
                  << ", R" << r << "G" << g << "B" << b << "A" << a << ", depth bits: " << depth;

    SDL_GL_MakeCurrent(w, ctx);
    Log(LOG_INFO) << "Finished initialization";
    return ctx;
}

void render() {
    glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(window);
}

int setup_window(int desired_w, int desired_h, bool maximized, char *title) {
    // 3.0.3: the game controllers in the GUI too, as on the Switch. Before, only jzintv started them (plat_sdl.c): until
    // a game had been played, SDL gave the buttons of a controller to the GUI as keys (D-pad = arrows, Start = Menu,
    // Back = Escape; a TV remote is a controller for SDL), so L/R, the right stick and A did nothing there, and Dear
    // ImGui never heard of a controller connected later (SDL_CONTROLLERDEVICEADDED)
    // The accelerometer is not a joystick (as jzintv says in plat_sdl.c, which no longer starts the joysticks itself:
    // they are started here, and stay for the game). Without this, SDL added it as a joystick: tilting the device moved
    // the disc, and a game controller connected later became JS2, with no default buttons. Again at every start of the
    // GUI: SDL_Quit() clears the hints
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
    Log(LOG_INFO) << "Creating SDL_Window";
    int maximized_flag = maximized ? SDL_WINDOW_MAXIMIZED : 0;
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, desired_w,
                              desired_h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | maximized_flag);
    ctx = createCtx(window);
    // 3.0.3: the navigation of Dear ImGui with a controller, as on the Switch (plat_switch.cpp): the D-pad moves in the
    // Options and in the popups, A activates, B cancels. No swap of the buttons here: A is the bottom button
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    // 3.0.4: holding the left button of the four (X of a game controller) no longer opens the list of the windows of
    // Dear ImGui (its Ctrl+Tab), of no use here
    GImGui->ConfigNavWindowingWithGamepad = false;
    ImGui_ImplSDL2_InitForOpenGL(window, ctx);
    // Every connected controller moves in the GUI, not only the first one (point 12 of the todo list)
    ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_AutoAll);
    ImGui_ImplOpenGL3_Init("#version 300 es");
    return true;
}

void move_mouse(int x, int y) {
    SDL_WarpMouseInWindow(window, x, y);
}

void new_frame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame(); // the old backends called it inside their NewFrame()
}

void get_window_size(int *w, int *h) {
    SDL_GetWindowSize(window, w, h);
}

void clean(int mode) {
    // Same order as on the desktop: Dear ImGui and the GL context are released BEFORE the window is destroyed.
    // Before, they were released only after the game, when their window did not exist anymore.
    if (mode == BEFORE_EMULATION || mode == EXITING) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        SDL_GL_DeleteContext(ctx);
        ctx = NULL;
        SDL_DestroyWindow(window);
        window = NULL;
    }
    if (mode == AFTER_EMULATION || mode == EXITING) {
        SDL_Quit();
    }
}

bool escape_pressed = false;
void check_for_special_event(bool *exit, app_config_struct_t *config) {
    *exit = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL2_ProcessEvent(&event);
        // 3.0.1: the Menu key of Android (a TV remote that reaches the program as a keyboard sends SDLK_MENU) is not known
        // to the SDL2 backend of Dear ImGui (its ImGuiKey_Menu is SDLK_APPLICATION only): given to it here, so that it
        // opens and closes the Options as Start of a game controller does (main.cpp, configuration_window.cpp)
        if ((event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) && event.key.keysym.sym == SDLK_MENU && !event.key.repeat) {
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Menu, event.type == SDL_KEYDOWN);
        }
        // 3.0.1: a finger lifted leaves nothing under the "mouse". SDL keeps the last point touched as the position of
        // the mouse, so the item under it stayed hovered after the touch (a tab touched and the finger lifted on another
        // one: two tabs coloured, the chosen one and the hovered one). The position goes out of the screen right after the
        // release: with the trickling of the input queue of Dear ImGui (ConfigInputTrickleEventQueue) it is applied in the
        // frame after the release, so the frame of the release still sees the point (a game chosen at the release)
        if (event.type == SDL_MOUSEBUTTONUP && event.button.which == SDL_TOUCH_MOUSEID) {
            ImGui::GetIO().AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        }
        // 3.0.5: the repetitions of a Back key held down (event.key.repeat) are ignored: after a popup closed by the first
        // press, the next one closed the Options under it without saving (or quit the app)
        if (event.type == SDL_QUIT || (event.type == SDL_KEYDOWN && ((event.key.keysym.sym == SDLK_AC_BACK && !event.key.repeat) || (event.key.keysym.sym == SDLK_ESCAPE && !escape_pressed )))) {
            // 3.0.5: with a popup open, the Back key (and Escape) closes it (before, it closed the Options under it
            // without saving, and a second Back quit the app); SDL_QUIT as before
            // 3.0.6: and a combo box, a "?" or a text field of the Options before the Options themselves
            if (event.type == SDL_QUIT || (!back_key_on_popup() && !back_key_on_options_widget(event.key.keysym.sym == SDLK_ESCAPE))) {
                *exit = !check_back_config_window();
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                escape_pressed = true;
            }
        } else if (event.type == SDL_KEYUP && event.key.keysym.sym == SDLK_ESCAPE && escape_pressed) {
            escape_pressed = false;
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN && (event.cbutton.button == SDL_CONTROLLER_BUTTON_B ||
                                                              event.cbutton.button == SDL_CONTROLLER_BUTTON_BACK)) {
            // 3.0.3: B (and Back / Select, which before 3.0.3 came as the Escape key) of a game controller does what the
            // Back key of Android does (the Back key of a TV remote seen as a game controller is BACK for SDL): it closes the file dialog or the
            // Options without saving, or else quits the app. Not while a popup
            // (a combo box, a question...) or a text field takes it: there it is the "cancel" of Dear ImGui. The state
            // is the one before this button (Dear ImGui gets it in the next frame), as on the Switch (plat_switch.cpp)
            int popups_allowed = config->dialog_reference != NULL ? 1 : 0;
            if (GImGui->OpenPopupStack.Size <= popups_allowed && GImGui->ActiveId == 0) {
                *exit = !check_back_config_window();
                Log(LOG_INFO) << (event.cbutton.button == SDL_CONTROLLER_BUTTON_B ? "B" : "Back") << " of a game controller: "
                              << (*exit ? "quitting" : "Options (or file dialog) closed");
            }
        }
    }
}

JavaVM *javaVM = NULL;
jclass activityClass;
jobject activityObj;

// The Java methods of MainActivity return a String. These release it (before: GetStringUTFChars() without
// ReleaseStringUTFChars() at every call, so every string was lost).
static char *copy_and_release_java_string(JNIEnv *env, jstring s) {
    if (s == NULL) {
        return strdup("");
    }
    const char *chars = env->GetStringUTFChars(s, NULL);
    char *res = strdup(chars != NULL ? chars : "");
    if (chars != NULL) {
        env->ReleaseStringUTFChars(s, chars);
    }
    env->DeleteLocalRef(s);
    return res;
}

static void release_java_string(JNIEnv *env, jstring s) {
    if (s != NULL) {
        env->DeleteLocalRef(s);
    }
}

extern "C" JNIEXPORT jstring

JNICALL Java_com_jzintvimgui_MainActivity_initApplicationNative(JNIEnv *env, jobject obj) {
    env->GetJavaVM(&javaVM);
    jclass cls = env->GetObjectClass(obj);
    activityClass = (jclass) env->NewGlobalRef(cls);
    activityObj = env->NewGlobalRef(obj);
    return NULL;
}

extern "C" JNIEXPORT jstring

JNICALL Java_com_jzintvimgui_MainActivity_setOkPermission(JNIEnv *env, jobject obj) {
    is_ok_perm = true;
    return NULL;
}

extern bool wait_for_click_to_reopen_keyb;
extern "C" JNIEXPORT jstring
JNICALL Java_com_jzintvimgui_MainActivity_setClosedSoftKeyboard(JNIEnv *env, jobject obj) {
    wait_for_click_to_reopen_keyb = true;
    return NULL;
}

// Edges of the screen in the window, side by side (left, top, right, bottom; point 9 of the todo list): safe insets of
// the camera hole and largest radius of the rounded corners. Written by the UI thread of Java
// (MainActivity.handleScreenEdgesHook()), read by the GUI to stay out of them (get_gap_pixels())
static std::atomic<int> screen_hole[4] = {{0}, {0}, {0}, {0}};
static std::atomic<int> screen_corner[4] = {{0}, {0}, {0}, {0}};
// Where the hole is along the top edge: from x to x (-1 if there is none there)
static std::atomic<int> screen_hole_top_span[2] = {{-1}, {-1}};
// One more at every change, after the new values: whoever uses them remembers the version it used and reads them again
// only when it changes (a read of one number at every frame, as for the size of the window)
static std::atomic<int> screen_edges_version{0};

extern "C" JNIEXPORT jstring
JNICALL Java_com_jzintvimgui_MainActivity_setScreenEdges(JNIEnv *env, jobject obj, jint hole_left, jint hole_top, jint hole_right,
                                                        jint hole_bottom, jint corner_left, jint corner_top, jint corner_right,
                                                        jint corner_bottom, jint hole_top_from, jint hole_top_to) {
    const int hole[4] = {hole_left, hole_top, hole_right, hole_bottom};
    const int corner[4] = {corner_left, corner_top, corner_right, corner_bottom};
    const int span[2] = {hole_top_from, hole_top_to};
    bool changed = false;
    for (int i = 0; i < 4; i++) {
        changed |= screen_hole[i] != hole[i] || screen_corner[i] != corner[i];
        screen_hole[i] = hole[i];
        screen_corner[i] = corner[i];
    }
    for (int i = 0; i < 2; i++) {
        changed |= screen_hole_top_span[i] != span[i];
        screen_hole_top_span[i] = span[i];
    }
    if (changed) {
        screen_edges_version++;
        Log(LOG_INFO) << "Screen edges (left, top, right, bottom): camera hole " << hole[0] << ", " << hole[1] << ", " << hole[2]
                      << ", " << hole[3] << " (on the top edge from " << span[0] << " to " << span[1] << ") ; rounded corners "
                      << corner[0] << ", " << corner[1] << ", " << corner[2] << ", " << corner[3];
    }
    return NULL;
}

int get_screen_edges_version() {
    return screen_edges_version;
}

void get_screen_edges(int hole[4], int corner[4]) {
    for (int i = 0; i < 4; i++) {
        hole[i] = screen_hole[i];
        corner[i] = screen_corner[i];
    }
}

void get_hole_top_span(int span[2]) {
    span[0] = screen_hole_top_span[0];
    span[1] = screen_hole_top_span[1];
}

extern "C" JNIEXPORT jstring

JNICALL Java_com_jzintvimgui_MainActivity_sendQuit(JNIEnv *env, jobject obj) {
    SDL_Event event = {};
    event.type = SDL_KEYDOWN;
    event.key.state = SDL_PRESSED;
    event.key.keysym.sym = SDLK_AC_BACK;
    SDL_PushEvent(&event);
    return NULL;
}

char *get_root_folder_for_configuration() {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "getRootFolderForConfiguration", "()Ljava/lang/String;");
    jstring s = (jstring) env->CallObjectMethod(activityObj, method);
    return copy_and_release_java_string(env, s);
}

char *get_internal_sd_path() {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "getInternalSdPath", "()Ljava/lang/String;");
    jstring s = (jstring) env->CallObjectMethod(activityObj, method);
    return copy_and_release_java_string(env, s);
}

char *get_external_sd_path() {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "getExternalSdPath", "()Ljava/lang/String;");
    jstring s = (jstring) env->CallObjectMethod(activityObj, method);
    return copy_and_release_java_string(env, s);
}

bool is_ok_permission() {
    return is_ok_perm;
}

bool get_mobile_mode() {
    return true;
}

bool get_default_mobile_show_controls() {
    return true;
}

bool get_default_mobile_show_configuration_controls() {
    return true;
}

bool get_force_fullscreen() {
    return true;
}

bool can_launch_external_jzintv() {
    return false;
}

char* get_forced_resolution_argument() {
    return strdup("-z3");
}

extern "C" JNIEXPORT jstring
JNICALL Java_com_jzintvimgui_MainActivity_enableTextInputForPhysicalKeyboard(JNIEnv *env) {
    external_keyboard = true;
    SDL_StartTextInput();
    return NULL;
}

extern "C" JNIEXPORT jstring
JNICALL Java_com_jzintvimgui_MainActivity_disableTextInputForPhysicalKeyboard(JNIEnv *env) {
    external_keyboard = false;
    SDL_StopTextInput();
    return NULL;
}

void redirect_stdio_to_log(); // plat_android_stdio.cpp

void init_platform(int argc, char **argv) {
    redirect_stdio_to_log(); // jzintv's messages (stdout, stderr) in logcat, tag "jzintv"
    while (!is_ok_permission()) {
        sleep(1);
    }
    if (argc > 1) {
        Log(LOG_INFO) << "Arrivato:" << argv[1];
        if (chdir(argv[1])) {
            Log(LOG_ERROR) << "Could not change directory properly!";
        }
    }
}

SDL_FRect get_default_jzintv_rendering_frect(bool is_portrait) {
    SDL_FRect tmp;
    float ratio = 1.20;
    float real_win_x;
    float real_win_y;
    if (!is_portrait) {
        // Landscape
        tmp.h = 100;
        tmp.y = 0;
        if (window_x > 0) {
            real_win_x = window_x > window_y ? window_x : window_y;
            real_win_y = window_x > window_y ? window_y : window_x;
            float real_pixel = ((float) real_win_y) * ratio;
            tmp.w = (((float) 100) * real_pixel) / (float) real_win_x;
            tmp.x = (100 - tmp.w) / 2;
        } else {
            tmp.w = -1;
            tmp.x = -1;
        }
    } else {
        // Portrait
        tmp.w = 100;
        tmp.x = 0;
        tmp.y = 5;
        if (window_x > 0) {
            real_win_x = window_x > window_y ? window_y : window_x;
            real_win_y = window_x > window_y ? window_x : window_y;
            float real_pixel = ((float) real_win_x) / ratio;
            tmp.h = (((float) 100) * real_pixel) / (float) real_win_y;
        } else {
            tmp.h = -1;
        }
    }
    return tmp;
}

int get_default_font_size() {
    return 55;
}

int get_default_scrollbar_size() {
    return 85;
}

int get_default_buttons_size() {
    return 90;
}

void openUrl(string url) {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "openUrl", "(Ljava/lang/String;)Ljava/lang/String;");
    jstring jStringParam = env->NewStringUTF( url.c_str() );
    jstring s = (jstring) env->CallObjectMethod(activityObj, method, jStringParam);
    release_java_string(env, s);
    env->DeleteLocalRef(jStringParam);
}

void custom_show_message(string message) {
    Log(LOG_INFO) << message;
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "showToast", "(Ljava/lang/String;)Ljava/lang/String;");
    jstring jStringParam = env->NewStringUTF( message.c_str() );
    jstring s = (jstring) env->CallObjectMethod(activityObj, method, jStringParam);
    release_java_string(env, s);
    env->DeleteLocalRef(jStringParam);
}

void emulation_start() {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "emulationStart", "()Ljava/lang/String;");
    jstring s = (jstring) env->CallObjectMethod(activityObj, method);
    release_java_string(env, s);
}

void emulation_end() {
    JNIEnv *env;
    javaVM->AttachCurrentThread(&env, NULL);
    jmethodID method = env->GetMethodID(activityClass, "emulationEnd", "()Ljava/lang/String;");
    jstring s = (jstring) env->CallObjectMethod(activityObj, method);
    release_java_string(env, s);
}

void on_render() {
    // Before: release of BACKSPACE/RETURN/DELETE forced every frame (the old backend lost their key up)
}

void on_font_change() {
   if (external_keyboard) {
       SDL_StartTextInput();
   }
}