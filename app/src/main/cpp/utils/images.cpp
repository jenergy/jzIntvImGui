#include "main.h"
#include "includes_specific.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

static GLuint game_image_texture;
static int game_image_width;
static int game_image_height;

static GLuint empty_game_image_texture = 0;
static int empty_game_image_width;
static int empty_game_image_height;

static GLuint background_image_texture = 0;
static int background_image_width;
static int background_image_height;

static GLuint loading_bt_image_texture[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static int loading_bt_image_width;
static int loading_bt_image_height;

static GLuint black_image_texture = 0;
static int black_image_width;
static int black_image_height;

long loading_millis = -1;

// OpenGL, direttamente da Dear ImGui https://github.com/ocornut/imgui/wiki/Image-Loading-and-Displaying-Examples
// Simple helper function to load an image into a OpenGL texture with common settings
static bool LoadTextureFromFile(const char *filename, GLuint *out_texture, int *out_width, int *out_height) {
    // Load from file
    int image_width = 0;
    int image_height = 0;
    unsigned char *image_data = stbi_load(filename, &image_width, &image_height, NULL, 4);
    if (image_data == NULL)
        return false;

    // Create a OpenGL texture identifier
    GLuint image_texture;
    glGenTextures(1, &image_texture);
    glBindTexture(GL_TEXTURE_2D, image_texture);

    // Setup filtering parameters for display
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); // This is required on WebGL for non power-of-two textures
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); // Same

    // Upload pixels into texture
#if defined(GL_UNPACK_ROW_LENGTH) && !defined(__EMSCRIPTEN__)
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
#endif
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image_width, image_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image_data);
    stbi_image_free(image_data);

    *out_texture = image_texture;
    *out_width = image_width;
    *out_height = image_height;

    return true;
}

// Loads an image file into a 32 bit RGBA SDL surface with stb_image (used for the on-screen controls,
// before with SDL2_image's IMG_Load()). Returns NULL, with the reason in SDL_GetError(), on failure.
SDL_Surface *load_surface_from_file(const char *filename) {
    int width = 0;
    int height = 0;
    unsigned char *data = stbi_load(filename, &width, &height, NULL, 4);
    if (data == NULL) {
        SDL_SetError("%s", stbi_failure_reason());
        return NULL;
    }
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    if (surface != NULL) {
        for (int y = 0; y < height; y++) {
            memcpy((Uint8 *) surface->pixels + y * surface->pitch, data + (size_t) y * width * 4, (size_t) width * 4);
        }
    }
    stbi_image_free(data);
    return surface;
}

static void load_image(struct app_config_struct_t *app_conf, GLuint *out_texture, int *width, int *height, char *file_name) {
    char buf[FILENAME_MAX];
    *out_texture = 0;
    snprintf(buf, sizeof(buf), "%s%s/%s", app_conf->resource_folder_absolute_path, "Images", file_name);
    if (!exist_file(buf)) {
        ADD_WARNING("Unable to find asset file: " << buf);
    } else {
        if (!LoadTextureFromFile(buf, out_texture, width, height)) {
            ADD_WARNING("Error loading asset file:" << buf);
        }
    }
}

void load_images(struct app_config_struct_t *app_conf) {
    load_image(app_conf, &empty_game_image_texture, &empty_game_image_width, &empty_game_image_height,
               (char *) "Interface/empty_game.png");
    load_image(app_conf, &background_image_texture, &background_image_width, &background_image_height,
               (char *) "Interface/background.png");
    load_image(app_conf, &black_image_texture, &black_image_width, &black_image_height, (char *) "Interface/black.png");
    ostringstream ss;
    for (int i = 0; i < 10; i++) {
        ss.str("");
        ss.clear();
        ss << "Interface/loading_bt_" << (i + 1) << ".png";
        load_image(app_conf, &(loading_bt_image_texture[i]), &loading_bt_image_width, &loading_bt_image_height, (char *) ss.str().c_str());
    }
}

void clear_general_textures() {
    if (empty_game_image_texture != 0) {
        glDeleteTextures(1, &empty_game_image_texture);
    }
    empty_game_image_texture = 0;

    if (background_image_texture != 0) {
        glDeleteTextures(1, &background_image_texture);
    }
    background_image_texture = 0;

    if (black_image_texture != 0) {
        glDeleteTextures(1, &black_image_texture);
    }
    black_image_texture = 0;

    for (int i = 0; i < 10; i++) {
        if (loading_bt_image_texture[i] != 0) {
            glDeleteTextures(1, &(loading_bt_image_texture[i]));
        }
        loading_bt_image_texture[i] = 0;
    }
}

void clear_roms_textures(struct roms_list_struct_t *roms_list_struct) {
    for (int i = 0; i < roms_list_struct->total_roms_num; i++) {
        rom_config_struct_t *rom_config = &(roms_list_struct->list[i]);
        if (rom_config->texture_screenshot > 0) {
            glDeleteTextures(1, &(rom_config->texture_screenshot));
        }
        rom_config->texture_screenshot = 0;

        if (rom_config->texture_box > 0) {
            glDeleteTextures(1, &(rom_config->texture_box));
        }
        rom_config->texture_box = 0;

        if (rom_config->texture_overlay > 0) {
            glDeleteTextures(1, &(rom_config->texture_overlay));
        }
        rom_config->texture_overlay = 0;

        if (rom_config->texture_overlay_right > 0) { // 3.0.5
            glDeleteTextures(1, &(rom_config->texture_overlay_right));
        }
        rom_config->texture_overlay_right = 0;
    }
}

// The texture of one image of a game, loaded from its file the first time it is drawn: 0 = not loaded yet, -1 = no
// image (no name, file not found or not readable). 'load_now' false (mobile mode, the list still moving): not loaded
// yet, with the size of the empty image. (3.0.5: out of manage_image_window, for the two overlays side by side)
static GLuint game_image(struct app_config_struct_t *app_config_struct, bool load_now, const char *sub_folder,
                         const char *image_file_name, uint32_t *txtr, int *orig_width, int *orig_height) {
    if (*txtr != 0) {
        return *txtr;
    }
    if (!load_now) {
        *orig_width = NO_GAME_IMAGE_X;
        *orig_height = NO_GAME_IMAGE_Y;
        return 0;
    }
    // 3.0.5: also an empty name (a field cleared in the Options is saved as ""): no image, without the warning "Unable
    // to load image" (before, the folder itself was opened; the images in turn now show the Overlay tab also for a game
    // with only the overlay of the right controller)
    if (!is_memory_blank(image_file_name)) {
        char complete_filename[FILENAME_MAX];
        snprintf(complete_filename, sizeof(complete_filename), "%s%s/%s", app_config_struct->resource_folder_absolute_path, sub_folder,
                 image_file_name);
        if (exist_file(complete_filename)) {
            bool res = LoadTextureFromFile(complete_filename, &game_image_texture, &game_image_width, &game_image_height);
            if (res) {
                *txtr = game_image_texture;
                *orig_width = game_image_width;
                *orig_height = game_image_height;
            } else {
                ADD_CONFIG_WARNING("Unable to load image: " << complete_filename);
                *txtr = -1;
            }
        } else {
            ADD_CONFIG_WARNING("Unable to find image: " << complete_filename);
            *txtr = -1;
        }
    } else {
        *txtr = -1;
    }
    return *txtr;
}

// The size of an image drawn as large as it fits in a box of 'size' (the empty image for a texture -1). 3.0.5: out of
// draw_game_image, to place the two overlays side by side before drawing them
static void fitted_image_size(ImVec2 size, GLuint texture, int orig_width, int orig_height, int *act_image_width,
                              int *act_image_height) {
    const bool has_image = texture != (GLuint) -1;
    const int image_width = has_image ? orig_width : NO_GAME_IMAGE_X;
    const int image_height = has_image ? orig_height : NO_GAME_IMAGE_Y;
    *act_image_height = size.y;
    *act_image_width = (*act_image_height * image_width / image_height);
    if (*act_image_width > size.x) {
        *act_image_width = size.x;
        *act_image_height = (*act_image_width * image_height / image_width);
    }
}

// Draws an image as large as it fits in a box of 'size' that starts at the cursor, in its middle (the empty image for a
// texture -1). 'alpha' < 1: the images in turn fading out or in (3.0.1)
static void draw_game_image(ImVec2 size, GLuint texture, int orig_width, int orig_height, float alpha) {
    const bool has_image = texture != (GLuint) -1;
    int act_image_width;
    int act_image_height;
    fitted_image_size(size, texture, orig_width, orig_height, &act_image_width, &act_image_height);
    ImVec2 pos = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(pos.x + (float) ((size.x - act_image_width) / 2), pos.y + (float) ((size.y - act_image_height) / 2)));

    const ImVec4 tint(1.0f, 1.0f, 1.0f, alpha);
    const ImVec4 no_bg(0.0f, 0.0f, 0.0f, 0.0f);
    if (has_image) {
        ImGui::ImageWithBg((ImTextureID) (intptr_t) texture, ImVec2(act_image_width, act_image_height), ImVec2(0, 0),
                           ImVec2(1, 1), no_bg, tint);
    } else if (empty_game_image_texture != 0) {
        ImGui::ImageWithBg((ImTextureID) (intptr_t) empty_game_image_texture, ImVec2(act_image_width, act_image_height),
                           ImVec2(0, 0), ImVec2(1, 1), no_bg, tint);
    } else {
        ImGui::Text("Image not available");
    }
}

void manage_image_window(ImVec2 size,
                         struct roms_list_struct_t *roms_list_struct,
                         struct app_config_struct_t *app_config_struct,
                         int tab_selected,
                         int rom_index_selected,
                         uint32_t mobile_last_landscape_scrollbar_pos,
                         ImguiScrollable *roms_list_scrollable,
                         long *last_millis_checked,
                         int *last_rom_index_checked,
                         float alpha) {

    // The three tabs: 0 = Screenshots, 1 = Boxes, 2 = Overlays (2026-11-15)
    rom_config_struct_t *rom = &roms_list_struct->list[rom_index_selected];

    // Whether an image not loaded yet can be loaded now: decided once per frame, the first time an image needs it (as
    // before 3.0.5, when only one image was drawn): in mobile mode we wait for the list stopped (only landscape)
    int can_load = -1;
    auto load_now = [&]() -> bool {
        if (can_load == -1) {
            bool loadImage = false;
            if (!app_config_struct->mobile_mode) {
                loadImage = true;
            } else {
                long millis = get_act_millis();
                if (*last_millis_checked == 0) {
                    *last_millis_checked = millis;
                }
                if (roms_list_scrollable->window->Scroll.y == mobile_last_landscape_scrollbar_pos &&
                    *last_rom_index_checked == rom_index_selected) {
                    if (millis - *last_millis_checked > 150 && !roms_list_scrollable->is_dragging &&
                        !roms_list_scrollable->is_auto_scrolling) {
                        loadImage = true;
                    }
                } else {
                    *last_millis_checked = millis;
                }
                *last_rom_index_checked = rom_index_selected;
            }
            can_load = loadImage ? 1 : 0;
        }
        return can_load == 1;
    };
    auto texture_of = [&](const char *sub_folder, const char *image_file_name, uint32_t *txtr, int *orig_width,
                          int *orig_height) -> GLuint {
        return *txtr != 0 ? *txtr : game_image(app_config_struct, load_now(), sub_folder, image_file_name, txtr, orig_width,
                                               orig_height);
    };

    if (tab_selected == 0) {
        const GLuint texture = texture_of("Images/Screenshots", rom->image_file_name, &rom->texture_screenshot,
                                          &rom->original_texture_screenshot_width, &rom->original_texture_screenshot_height);
        draw_game_image(size, texture, rom->original_texture_screenshot_width, rom->original_texture_screenshot_height, alpha);
    } else if (tab_selected == 1) {
        const GLuint texture = texture_of("Images/Boxes", rom->box_file_name, &rom->texture_box,
                                          &rom->original_texture_box_width, &rom->original_texture_box_height);
        draw_game_image(size, texture, rom->original_texture_box_width, rom->original_texture_box_height, alpha);
    } else {
        const GLuint texture = texture_of("Images/Overlays", rom->overlay_file_name, &rom->texture_overlay,
                                          &rom->original_texture_overlay_width, &rom->original_texture_overlay_height);
        if (is_memory_blank(rom->overlay_right_file_name)) {
            draw_game_image(size, texture, rom->original_texture_overlay_width, rom->original_texture_overlay_height, alpha);
        } else {
            // 3.0.5: the overlays of the two controllers side by side, the left one on the left, each at most in half the
            // width, close to each other with a small gap and centered together (each one in the middle of its half left
            // a wide gap between them when the height decides the size)
            const GLuint right = texture_of("Images/Overlays", rom->overlay_right_file_name, &rom->texture_overlay_right,
                                            &rom->original_texture_overlay_right_width,
                                            &rom->original_texture_overlay_right_height);
            const float gap = size.x * 0.02f;
            const ImVec2 half((size.x - gap) / 2, size.y);
            int left_width, right_width, unused_height;
            fitted_image_size(half, texture, rom->original_texture_overlay_width, rom->original_texture_overlay_height,
                              &left_width, &unused_height);
            fitted_image_size(half, right, rom->original_texture_overlay_right_width,
                              rom->original_texture_overlay_right_height, &right_width, &unused_height);
            const ImVec2 pos = ImGui::GetCursorPos();
            const float x = pos.x + (size.x - (left_width + gap + right_width)) / 2;
            ImGui::SetCursorPos(ImVec2(x, pos.y));
            draw_game_image(ImVec2(left_width, size.y), texture, rom->original_texture_overlay_width,
                            rom->original_texture_overlay_height, alpha);
            ImGui::SetCursorPos(ImVec2(x + left_width + gap, pos.y));
            draw_game_image(ImVec2(right_width, size.y), right, rom->original_texture_overlay_right_width,
                            rom->original_texture_overlay_right_height, alpha);
        }
    }
}

void draw_background(ImVec2 vec) {
    if (background_image_texture != 0) {
        const ImVec4 col_v4(0.0f, 0.0f, 1.0f, 0.7f);
        ImGui::ImageWithBg((ImTextureID) (intptr_t) background_image_texture, vec, ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0), col_v4);
    }
}

void draw_loading(ImVec2 vec) {
    ImGuiWindowFlags window_flags = 0;
    window_flags |= ImGuiWindowFlags_NoTitleBar;
    window_flags |= ImGuiWindowFlags_NoResize;
    window_flags |= ImGuiWindowFlags_NoCollapse;
    window_flags |= ImGuiWindowFlags_NoMove;
    window_flags |= ImGuiWindowFlags_NoScrollbar;
    window_flags |= ImGuiWindowFlags_NoScrollWithMouse;

    int left_gap_pixels = 0;
    int right_gap_pixels = 0;
    int top_gap_pixels = 0;
    int bottom_gap_pixels = 0;
    get_gap_pixels(&left_gap_pixels, &right_gap_pixels, &top_gap_pixels, &bottom_gap_pixels);

    ImGui::SetNextWindowPos(ImVec2{static_cast<float>(left_gap_pixels), static_cast<float>(top_gap_pixels)}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(vec, ImGuiCond_Always);
    ImGui::SetNextWindowFocus();
    ImGui::Begin("Loading", NULL, window_flags);

    ImVec2 curPos = ImGui::GetCursorPos();
    long act_millis = get_act_millis();
    int bt_index = (act_millis - loading_millis) / 100;
    while (bt_index > 9) {
        bt_index -= 10;
    }
    if (app_config_struct.mobile_mode && black_image_texture != 0) {
        const ImVec4 col_v4(0.0f, 0.0f, 1.0f, 0.7f);
        ImGui::Image((ImTextureID) (intptr_t) black_image_texture, vec);
    }

    if (loading_bt_image_texture[bt_index] != 0) {
        const ImVec4 col_v4(1.0f, 1.0f, 1.0f, 0.4f);
        curPos.y += (vec.y / 2.5);
        curPos.x += (vec.x / 4);
        vec.x /= 2;
        vec.y = vec.x / 7.05;
        ImGui::SetCursorPos(curPos);
        if (app_config_struct.mobile_mode) {
            ImGui::Image((ImTextureID) (intptr_t) loading_bt_image_texture[bt_index], vec);
        } else {
            ImGui::ImageWithBg((ImTextureID) (intptr_t) loading_bt_image_texture[bt_index], vec, ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0), col_v4);
        }
    }

    ImGui::End();
}
