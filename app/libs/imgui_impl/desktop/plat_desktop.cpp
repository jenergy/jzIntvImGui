#include "imgui.h"
#include "SDL.h"
#include "logger.h"
#include <SDL_opengl.h>
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include "main.h"

static SDL_Window *window;
static SDL_GLContext ctx;
static ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

// The window is destroyed before a game and made again after it (see clean()): where it was, its size and whether it
// was maximized, so that it comes back the same. Before, the new window was placed by the system (often centered).
// Wayland doesn't let a program place its window: there position doesn't come back (see setup_window()).
static bool window_state_saved = false;
static int saved_window_x;
static int saved_window_y;
static int saved_window_w;
static int saved_window_h;
static bool saved_window_maximized;

// Position and size of the window when it was last not maximized (see remember_normal_window()): a window maximized
// before the game is made again with them and then maximized, so that "restore" gives them back. Before, it was made
// as big as the screen and "restore" left it so.
static bool normal_window_known = false;
static int normal_window_x;
static int normal_window_y;
static int normal_window_w;
static int normal_window_h;
static int last_frame_window_w = -1;
static int last_frame_window_h = -1;

// Every frame: the window as it is when not maximized, fullscreen or minimized. Only when its size is the same as in
// the previous frame: while it becomes maximized, a frame can already have the big size without the maximized state.
static void remember_normal_window() {
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    const Uint32 not_normal = SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MINIMIZED;
    if ((SDL_GetWindowFlags(window) & not_normal) == 0 && w == last_frame_window_w && h == last_frame_window_h) {
        SDL_GetWindowPosition(window, &normal_window_x, &normal_window_y);
        normal_window_w = w;
        normal_window_h = h;
        normal_window_known = true;
    }
    last_frame_window_w = w;
    last_frame_window_h = h;
}

typedef bool(initImgui_t)(SDL_Window *, const char *);

typedef bool(processEvent_t)(SDL_Event *);

typedef void(newFrame_t)(SDL_Window *);

typedef void(shutdown_t)();

static initImgui_t *initImgui;
static processEvent_t *processEvent;
static newFrame_t *newFrame;
static shutdown_t *shutdownGui;

extern char *get_curr_folder();

// Official Dear ImGui backends (1.93): platform = SDL2, renderer = OpenGL3.
// Before: the SDL+GL3 example of Dear ImGui 1.60 (imgui_impl_sdl_gl3.cpp).
static bool init_imgui_sdl2_opengl3(SDL_Window *w, const char *glsl_version) {
    bool ok = ImGui_ImplSDL2_InitForOpenGL(w, ctx);
    // The context is OpenGL 3.3 core (see createCtx)
    return ImGui_ImplOpenGL3_Init(glsl_version != NULL ? glsl_version : "#version 330 core") && ok;
}

static bool process_event_sdl2(SDL_Event *event) {
    return ImGui_ImplSDL2_ProcessEvent(event);
}

static void new_frame_sdl2_opengl3(SDL_Window *) {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame(); // the old backend called it inside its NewFrame()
}

static void shutdown_sdl2_opengl3() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
}

SDL_GLContext get_context() {
    return ctx;
}

extern "C" void set_window(SDL_Window *w) {
    window = w;
}

SDL_Window *get_window() {
    return window;
}

static SDL_GLContext createCtx(SDL_Window *w) {
    // Prepare and create context
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 5);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 6);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 5);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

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
    initImgui = init_imgui_sdl2_opengl3;
    processEvent = process_event_sdl2;
    newFrame = new_frame_sdl2_opengl3;
    shutdownGui = shutdown_sdl2_opengl3;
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

// Linux: X11 first (through XWayland on a Wayland desktop), Wayland only if there's no X11: Wayland doesn't let a program
// place its window, so after a game the window couldn't come back where it was (SDL3 under sdl2-compat prefers
// Wayland). SDL_VIDEODRIVER in the environment still wins (e.g. SDL_VIDEODRIVER=wayland). SDL_Quit() forgets the hint:
// it is given again before every SDL_Init(): the window of the app, and the one of a game started from the command line
// (point 3 of the todo list; a game started from the list runs before the SDL_Quit() of the app).
void prefer_x11_video_driver() {
#ifdef __linux__
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "x11,wayland");
#endif
}

int setup_window(int desired_w, int desired_h, bool maximized, char *title) {
    prefer_x11_video_driver();
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER);
    const char *video_driver = SDL_GetCurrentVideoDriver();
    Log(LOG_INFO) << "Creating SDL_Window (video driver " << (video_driver != NULL ? video_driver : "none") << ")";
    // At the start of the app the ini decides; after a game, the window as it was before the game
    int x = window_state_saved ? saved_window_x : SDL_WINDOWPOS_UNDEFINED;
    int y = window_state_saved ? saved_window_y : SDL_WINDOWPOS_UNDEFINED;
    int w = window_state_saved ? saved_window_w : desired_w;
    int h = window_state_saved ? saved_window_h : desired_h;
    int maximized_flag = (window_state_saved ? saved_window_maximized : maximized) ? SDL_WINDOW_MAXIMIZED : 0;
    window = SDL_CreateWindow(title, x, y, w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | maximized_flag);
    SDL_SetWindowMinimumSize(window, 640, 480);
    last_frame_window_w = -1; // a new window: its size counts from its second frame
    last_frame_window_h = -1;
    ctx = createCtx(window);
    initImgui(window, NULL);
    return true;
}

void move_mouse(int x, int y) {
    SDL_WarpMouseInWindow(window, x, y);
}

void new_frame() {
    remember_normal_window();
    newFrame(window);
}

void get_window_size(int *w, int *h) {
    SDL_GetWindowSize(window, w, h);
}

void clean(int mode) {
    // Dear ImGui's OpenGL objects and the GL context must be released BEFORE the window is destroyed:
    // destroying the last OpenGL window lets SDL unload the OpenGL library, so after the game the OpenGL
    // function pointers (then glad's, now those of Dear ImGui's own loader) pointed to unmapped memory and
    // the backend shutdown crashed (wild jump).
    if (mode == BEFORE_EMULATION) {
        saved_window_maximized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
        if (saved_window_maximized && normal_window_known) {
            saved_window_x = normal_window_x;
            saved_window_y = normal_window_y;
            saved_window_w = normal_window_w;
            saved_window_h = normal_window_h;
        } else {
            SDL_GetWindowPosition(window, &saved_window_x, &saved_window_y);
            SDL_GetWindowSize(window, &saved_window_w, &saved_window_h);
        }
        window_state_saved = true;
        // 3.0.1: the window of the game opens on the same screen (with two screens it went to the other one)
        jzintvimgui_window_display = SDL_GetWindowDisplayIndex(window);
        Log(LOG_INFO) << "Window before the game: " << saved_window_x << "," << saved_window_y << " " << saved_window_w
                      << "x" << saved_window_h << (saved_window_maximized ? ", maximized" : "") << ", screen "
                      << jzintvimgui_window_display;
    }
    if (mode == BEFORE_EMULATION || mode == EXITING) {
        shutdownGui();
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
        processEvent(&event);
        if (event.type == SDL_QUIT) {
            *exit = true;
        } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE && !escape_pressed) {
            // 3.0.5: with a popup open, Escape answers it (before, it closed the Options under it without saving, and
            // a second Escape quit the app)
            // 3.0.6: and a combo box, a "?" or a text field of the Options before the Options themselves
            if (!back_key_on_popup() && !back_key_on_options_widget(true)) {
                *exit = !check_back_config_window();
            }
            escape_pressed = true;
        } else if (event.type == SDL_KEYUP && event.key.keysym.sym == SDLK_ESCAPE && escape_pressed) {
            escape_pressed = false;
        } else if (event.type == SDL_WINDOWEVENT) {
            // Only for a window event: before, also the other events were read as window events, and a button of a
            // game controller (8 = right stick, 9 = left shoulder, in the same place as event.window.event) set the
            // window as maximized or not, so it came back maximized after the next game.
            switch (event.window.event) {
                case SDL_WINDOWEVENT_MAXIMIZED:
                    config->window_maximized = true;
                    break;
                case SDL_WINDOWEVENT_RESTORED:
                    config->window_maximized = false;
                    break;
                default:
                    break;
            }
        }
    }
}

char *get_root_folder_for_configuration() {
    return get_curr_folder();
}

bool is_ok_permission() {
    return true;
}

bool get_mobile_mode() {
    return false;
}

bool get_default_mobile_show_controls() {
    return false;
}

bool get_default_mobile_show_configuration_controls() {
    return false;
}

bool get_force_fullscreen() {
    return false;
}

bool can_launch_external_jzintv() {
    return true;
}

char *get_forced_resolution_argument() {
    return NULL;
}

SDL_FRect get_default_jzintv_rendering_frect(bool is_portrait) {
    SDL_FRect tmp;
    tmp.x = 0;
    tmp.y = 0;
    tmp.w = 100;
    tmp.h = 100;
    return tmp;
}

int get_default_font_size() {
    return 15;
}

int get_default_scrollbar_size() {
    return 18;
}

int get_default_buttons_size() {
    return 22;
}

// SDL_OpenURL() (SDL >= 2.0.14) opens the system web browser, on Windows and on Linux. Before, Windows used
// ShellExecute() and on Linux the links of the "About" tab did nothing (point 1 of the todo list).
void openUrl(string url) {
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (SDL_OpenURL(url.c_str()) != 0) {
        Log(LOG_ERROR) << "Unable to open url " << url << ": " << SDL_GetError();
    }
#else
    Log(LOG_INFO) << "Unable to open url " << url << ": SDL older than 2.0.14";
#endif
}

void custom_show_message(string message) {
    Log(LOG_INFO) << message;
}

void on_font_change() {
    SDL_StartTextInput();
}

void init_platform(int argc, char **argv) {}
void emulation_start() {}
void emulation_end() {}
void on_render() {}
