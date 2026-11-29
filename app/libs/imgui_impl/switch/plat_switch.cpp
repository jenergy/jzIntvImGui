#include "imgui.h"
#include "SDL.h"
#include "logger.h"
#include <GLES3/gl3.h>
#include "main.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include <switch.h>
#include <unistd.h>

// Official Dear ImGui backends (1.93), like on Android: platform = SDL2 (devkitPro's switch-sdl2), renderer =
// OpenGL3 with an OpenGL ES 3.0 context (switch-mesa: EGL + GLESv2). Before: glfw for the GUI (backend from
// github.com/MstrVLT/switch_imgui_glfw, OpenGL 4.3 core loaded with glad) while jzintv used SDL2: now the GUI
// and jzintv use the same library, and the Joy-Cons are SDL game controllers like on the other platforms.

static SDL_Window *window;
static SDL_GLContext ctx;
static ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);

extern char *get_curr_folder();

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
    int r, g, b, a;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &mask);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &major);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &minor);
    SDL_GL_GetAttribute(SDL_GL_RED_SIZE, &r);
    SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE, &g);
    SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE, &b);
    SDL_GL_GetAttribute(SDL_GL_ALPHA_SIZE, &a);
    Log(LOG_INFO) << "Got context: " << major << "." << minor << ((mask & SDL_GL_CONTEXT_PROFILE_ES) ? "es" : "?")
                  << ", R" << r << "G" << g << "B" << b << "A" << a;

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
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER);
    // Touch screen (handheld): switch-sdl2 sends only finger events (its touch init sets a hint, SDL_switchtouch.o),
    // and Dear ImGui's SDL2 backend reads only mouse events: the touch did nothing in the GUI (2026-11-11).
    // SDL then turns the touches into mouse events of the "touch mouse" (Dear ImGui: ImGuiMouseSource_TouchScreen).
    SDL_SetHintWithPriority(SDL_HINT_TOUCH_MOUSE_EVENTS, "1", SDL_HINT_OVERRIDE);
    Log(LOG_INFO) << "Creating SDL_Window";
    // The Switch has only the full screen: SDL gives the window the size of the screen (1280x720 handheld,
    // 1920x1080 docked)
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, desired_w,
                              desired_h, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    ctx = createCtx(window);
    ImGuiIO &io = ImGui::GetIO();
    // Navigation with the Joy-Cons, as before (old glfw backend). SDL maps the Switch buttons by POSITION
    // (SDL "A" = the bottom button = Nintendo B): swapped, Nintendo A (right) activates and Nintendo B (bottom)
    // cancels, as in the Switch system menus.
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.ConfigNavSwapGamepadButtons = true;
    // 3.0.4: holding the left button of the four (Y) no longer opens the list of the windows of Dear ImGui (its
    // Ctrl+Tab), of no use here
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
    ImGui::NewFrame();
}

void get_window_size(int *w, int *h) {
    SDL_GetWindowSize(window, w, h);
}

void clean(int mode) {
    // Same order as on the desktop: Dear ImGui and the GL context are released BEFORE the window is destroyed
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
    if (mode == EXITING) {
        socketExit();
    }
}

void check_for_special_event(bool *exit, app_config_struct_t *config) {
    *exit = false;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL2_ProcessEvent(&event);
        if (event.type == SDL_QUIT) {
            *exit = true;
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.button == SDL_CONTROLLER_BUTTON_A) {
            // Nintendo B (SDL "A", see setup_window): closes the file dialog, or else the "Options" window, like
            // Escape on the desktop, but never quits the app (todo S4). Not while another popup (combo box...) is
            // open: there B closes only that popup (Dear ImGui's "cancel"). The file dialog is a modal popup itself.
            int popups_allowed = config->dialog_reference != NULL ? 1 : 0;
            if (GImGui->OpenPopupStack.Size <= popups_allowed) {
                check_back_config_window();
            }
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN && (event.cbutton.button == SDL_CONTROLLER_BUTTON_START ||
                                                               event.cbutton.button == SDL_CONTROLLER_BUTTON_BACK)) {
            // + and - together: quits the app, back to the Homebrew Menu (in a game the same combo quits the game,
            // see hackfile_nintendo_switch.cfg). + alone opens the "Options" window when released (get_key_pressed).
            SDL_GameController *pad = SDL_GameControllerFromInstanceID(event.cbutton.which);
            SDL_GameControllerButton other = event.cbutton.button == SDL_CONTROLLER_BUTTON_START
                                             ? SDL_CONTROLLER_BUTTON_BACK : SDL_CONTROLLER_BUTTON_START;
            if (pad != NULL && SDL_GameControllerGetButton(pad, other)) {
                Log(LOG_INFO) << "+ and - pressed: quitting";
                *exit = true;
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

char *get_forced_resolution_argument() {
    return strdup("-z960x708,16bpp");
}

bool get_force_fullscreen() {
    return true;
}

bool can_launch_external_jzintv() {
    return false;
}

SDL_FRect get_default_jzintv_rendering_frect(bool is_portrait) {
    SDL_FRect tmp;
    float ratio = 1.30;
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
    return 26;
}

int get_default_scrollbar_size() {
    return 48;
}

int get_default_buttons_size() {
    return 48;
}

void custom_show_message(string message) {
    Log(LOG_INFO) << message;
}

void on_font_change() {
    // Not SDL_StartTextInput(): on the Switch it opens the system keyboard
}

// Text fields of the "Options" window (todo S6): the system keyboard of libnx (library applet, waits for the user)
// opened with the text of the field, which is replaced on OK; Cancel leaves it as it was. Before: SDL's inline keyboard
// (SDL_StartTextInput), that always started empty and sent the text as typed at the end of the field (the old text
// could not be seen nor deleted, spaces in front, two confirmations needed).
bool switch_edit_text(char *buffer, size_t size, const char *title, bool multiline) {
    SwkbdConfig kbd;
    if (size < 2 || R_FAILED(swkbdCreate(&kbd, 0))) {
        return false;
    }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetInitialText(&kbd, buffer);
    swkbdConfigSetStringLenMax(&kbd, size - 1);
    if (title != NULL && title[0] != 0) {
        swkbdConfigSetHeaderText(&kbd, title);
    }
    if (multiline) {
        swkbdConfigSetTextDrawType(&kbd, SwkbdTextDrawType_Box);
    }
    vector<char> out(size + 1, 0);
    Result rc = swkbdShow(&kbd, out.data(), out.size());
    swkbdClose(&kbd);
    if (R_FAILED(rc)) {
        Log(LOG_INFO) << "System keyboard closed without OK (" << rc << ")";
        return false;
    }
    // At most size - 1 bytes, without cutting a UTF-8 character
    size_t len = strlen(out.data());
    if (len > size - 1) {
        len = size - 1;
        while (len > 0 && (out[len] & 0xC0) == 0x80) {
            len--;
        }
    }
    memcpy(buffer, out.data(), len);
    buffer[len] = 0;
    return true;
}

// newlib for the Switch declares realpath() but does not have it; ImGuiFileDialog uses it to normalize the
// folder it opens. Paths without the "sdmc:" device, like the ones of the app (see get_curr_folder()): the
// file dialog splits them on '/', and "sdmc:" would become a folder.
extern "C" char *realpath(const char *path, char *resolved_path) {
    if (path == NULL) {
        errno = EINVAL;
        return NULL;
    }
    string full;
    if (!strncmp(path, "sdmc:", 5)) {
        path += 5;
    }
    if (path[0] != '/') {
        char *cwd = get_curr_folder();
        full = cwd;
        free(cwd);
        full += "/";
    }
    full += path;
    vector<string> parts;
    size_t start = 0;
    while (start <= full.size()) {
        size_t end = full.find('/', start);
        if (end == string::npos) {
            end = full.size();
        }
        string part = full.substr(start, end - start);
        if (part == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        start = end + 1;
    }
    string res;
    for (const string &part : parts) {
        res += "/" + part;
    }
    if (res.empty()) {
        res = "/";
    }
    struct stat st;
    if (stat(res.c_str(), &st) != 0) {
        return NULL;
    }
    if (resolved_path == NULL) {
        return strdup(res.c_str());
    }
    if (res.size() >= PATH_MAX) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    strcpy(resolved_path, res.c_str());
    return resolved_path;
}

void init_platform(int argc, char **argv) {
    // Logs on the PC with nxlink ("nxlink -s jzIntvImGui.nro"): without nxlink, stdout stays as it is
    socketInitializeDefault();
    nxlinkStdio();
    // HOME button: libnx's default focus handling mode (SuspendHomeSleep) suspends the app without telling it; back
    // in the game, the game goes on from where it was (2026-11-10: no automatic pause; tried: with
    // SuspendHomeSleepNotify SDL sends a focus lost, the game paused but could not be resumed)
}
void emulation_start() {}
void emulation_end() {}
void on_render() {}
