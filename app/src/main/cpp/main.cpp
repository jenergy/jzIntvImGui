/*
Mit license
Copyright 2021 Daniele Moglia

 Permission is hereby granted, free of charge, to
 any person obtaining a copy of this software and
 associated documentation files (the "Software"),
 to deal in the Software without restriction,
 including without limitation the rights to use,
 copy, modify, merge, publish, distribute, sublicense,
 and/or sell copies of the Software, and to permit
 persons to whom the Software is furnished to do so,
 subject to the following conditions:

 The above copyright notice and this permission
 notice shall be included in all copies or substantial
 portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
 ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

// Thanks:
// jzIntv http://spatula-city.org/~im14u2c/intv/
// Dear ImGui https://github.com/ocornut/imgui
// CLion project thanks to https://github.com/joelcancela/ImguiDemoCLion
// Switch imgui glfw https://github.com/MstrVLT/switch_imgui_glfw
// Android imgui https://github.com/sfalexrog/Imgui_Android
// Lazyfoo native example https://lazyfoo.net/tutorials/SDL/52_hello_mobile/index.php
// LibSDl2_Image with cmake https://trenki2.github.io/blog/2017/07/04/using-sdl2-image-with-cmake/
// FileDialog c++ dll https://docs.microsoft.com/it-it/samples/microsoft/windows-classic-samples/open-dialog-box-sample/
// FileDialog c++ dll https://www.daniweb.com/programming/software-development/threads/446920/setting-a-hook-for-getopenfilename
// Nativefiledialog-extended https://github.com/btzy/nativefiledialog-extended
// Imgui File dialog https://github.com/aiekick/ImGuiFileDialog

// TODO
// Eliminare gestione override dei controlli, delle funzionalità dei controlli, delle immagini dei controlli (anche da github rimuovere il pezzo di Indy)
// Eliminare gestione delta dei controlli, ci sarà global che salva tutto, esplicito (e se non c'è, si prende il default), e distintamente, singolo gioco salvato, che salverà TUTTO lo stato del gioco, non solo il delta (tanto poi dalle options si può resettare)
// Aggiungere gestione esplicita move&shoot con boolean, da gestire poi a codice per i singoli giochi, rimuovere quindi da ini
// Gestione 'esporta config giochi' e 'importa config giochi', sia per singolo gioco che per tutti i giochi. Per mobile ogni volta che parte l'app si verifica se c'è questo file aggiuntivo, se non è stato importato si chiede se importarlo.

#include "main.h"
#include "includes_specific.h"

#define round(x) ((x)>=0?(long)((x)+0.5):(long)((x)-0.5))

// Configurazione app da file di config app
struct app_config_struct_t app_config_struct;

// Lista roms da file ini
vector<rom_config_struct_t> roms_configuration;

// Lista roms trovate
struct roms_list_struct_t roms_list_struct;

static ImFont *custom_font;

int font_size;
rom_config_struct_t *selected_rom;
extern Popup *popup;
extern long loading_millis;
ImVec2 frame_padding;
gui_util_struct_t gui_util_str;

void free_rom_config_struct(rom_config_struct_t *rom_config) {
    if (rom_config->game_name != nullptr) {
        free(rom_config->game_name);
        rom_config->game_name = nullptr;
    }
    if (rom_config->description != nullptr) {
        free(rom_config->description);
        rom_config->description = nullptr;
    }
    if (rom_config->image_file_name != nullptr) {
        free(rom_config->image_file_name);
        rom_config->image_file_name = nullptr;
    }
    if (rom_config->box_file_name != nullptr) {
        free(rom_config->box_file_name);
        rom_config->box_file_name = nullptr;
    }
    if (rom_config->overlay_file_name != nullptr) {
        free(rom_config->overlay_file_name);
        rom_config->overlay_file_name = nullptr;
    }
    if (rom_config->overlay_right_file_name != nullptr) { // 3.0.5
        free(rom_config->overlay_right_file_name);
        rom_config->overlay_right_file_name = nullptr;
    }
    if (rom_config->file_name != nullptr) {
        free(rom_config->file_name);
        rom_config->file_name = nullptr;
    }
    if (rom_config->keyboard_hack_file != nullptr) {
        free(rom_config->keyboard_hack_file);
        rom_config->keyboard_hack_file = nullptr;
    }
    if (rom_config->palette_file != nullptr) {
        free(rom_config->palette_file);
        rom_config->palette_file = nullptr;
    }
    if (rom_config->custom_commands != nullptr) {
        vector<string> &vec = *(rom_config->custom_commands);
        vec.clear();
        delete rom_config->custom_commands;
    }
    rom_config->custom_commands = nullptr;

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
    clear_controls(&(rom_config->controls[0]));
    clear_controls(&(rom_config->controls[1]));
    clear_controls(&(rom_config->controls_delta[0]));
    clear_controls(&(rom_config->controls_delta[1]));
}

char *get_curr_folder() {
    char cwd[1024];
    getcwd(cwd, sizeof(cwd));
#ifdef __SWITCH__
    // "sdmc:/switch/jzIntvImGui" -> "/switch/jzIntvImGui" (the SD card is the default device): jzintv reads ':' as
    // the separator of its path lists, and the file dialog would see "sdmc:" as a folder
    if (!strncmp(cwd, "sdmc:", 5)) {
        return normalize_path(cwd + 5, true);
    }
#endif
    return normalize_path(cwd, true);
}

char *get_default_roms_folder_relative() {
    return strdup("./resources/Roms/");
}

void clear_sdl_frect(SDL_FRect *frect) {
    frect->x = -1;
    frect->y = -1;
    frect->w = -1;
    frect->h = -1;
}

static bool compareByCrc32(const rom_config_struct_t &a, const rom_config_struct_t &b) {
    return a.crc32 < b.crc32;
}

void sort_config_by_crc_32(vector<rom_config_struct_t> *vec) {
    std::sort(vec->begin(), vec->end(), compareByCrc32);
}

#ifdef __ANDROID__
void android_stdio_log_file(const char *path); // plat_android_stdio.cpp
#endif

static void apply_default_settings() {
    int result;
    app_config_struct_t *app_conf = &app_config_struct;

    app_conf->root_folder_for_configuration = get_root_folder_for_configuration();
#ifdef __ANDROID__
    app_conf->internal_sd_path = get_internal_sd_path();
    app_conf->external_sd_path = get_external_sd_path();
    // 3.0.1: the messages of jzintv also in a file of the folder of the app (made again at every start)
    android_stdio_log_file((string(app_conf->root_folder_for_configuration) + "jzintv.log").c_str());
#endif

    app_conf->roms_folder_ini = get_default_roms_folder_relative();
    app_conf->roms_folder_absolute_path = get_absolute_path(app_conf->root_folder_for_configuration, app_conf->roms_folder_ini, true, &result);

    app_conf->resource_folder_absolute_path = get_absolute_path(app_conf->root_folder_for_configuration, "./resources", true, &result);
    if (!exist_folder(app_conf->resource_folder_absolute_path)) {
        ADD_POPUP("Resource folder not found", "Resource folder not found");
    }

#ifdef __SWITCH__
    // Joy-Cons mapped to the Intellivision controller (resources/Configs): the map of the first Switch version, all the
    // keypad on the buttons, with L+ZL / R+ZR for save / load state (per game profiles: keyboard_hack_file in the game's
    // section).
    app_conf->keyboard_hack_file = strdup("hackfile_nintendo_switch.cfg");
#else
    app_conf->keyboard_hack_file = strdup("");
#endif
    app_conf->palette_file = strdup("");

    app_conf->execBinCrc32 = hex_to_uint32((char *) "0xCBCE86F7");
    app_conf->gromBinCrc32 = hex_to_uint32((char *) "0x683A4158");
    app_conf->tutorvisionExecBinCrc32 = hex_to_uint32((char *) "0x7558A4CF");
    app_conf->tutorvisionGromBinCrc32 = hex_to_uint32((char *) "0x82736456");
    app_conf->ecsBinCrc32 = hex_to_uint32((char *) "0xEA790A06");

    app_conf->mobile_ecs_portrait_alpha = 0;
    app_conf->mobile_ecs_landscape_alpha = 128;

    app_conf->window_width = 1024;
    app_conf->window_height = 768;

    app_conf->roms_list_width_percentage = 50;
    app_conf->image_height_percentage = 45;

    app_conf->num_roms_jump = 20;
    app_conf->hide_unavailable_roms = true;
    app_conf->roms_include_subfolders = false; // 3.0.5
    app_conf->roms_subfolder_filter = strdup(""); // 3.0.6: all the games
    app_conf->images_in_turn = true;
    app_conf->sprint_files_asked = 0;
    app_conf->last_crc32 = 0;
    app_conf->official_ini_hash = 0;

    app_conf->mobile_mode = get_mobile_mode();

    app_conf->font_filename = strdup("");
    app_conf->font_size = get_default_font_size();
    app_conf->buttons_size = get_default_buttons_size();
    app_conf->scrollbar_size = get_default_scrollbar_size();
    font_size = app_conf->font_size;
    app_conf->style_index = 0;
    app_conf->jzintv_resolution_index = 1;

    app_conf->window_maximized = false;

    app_conf->mobile_portrait_top_gap_percentage = 0;
    app_conf->mobile_portrait_bottom_gap_percentage = 5;
    app_conf->mobile_landscape_left_gap_percentage = 0;
    app_conf->mobile_landscape_right_gap_percentage = 0;
    clear_sdl_frect(&app_conf->mobile_landscape_rect);
    clear_sdl_frect(&app_conf->mobile_portrait_rect);

    app_conf->consume_mouse_events_only_for_simulate_controls = false;
    app_conf->mobile_show_controls = get_default_mobile_show_controls();
    app_conf->mobile_show_configuration_controls = get_default_mobile_show_configuration_controls();
    app_conf->mobile_show_groups_button = true; // 3.0.3
    app_conf->mobile_show_disc = true;
    app_conf->mobile_show_actions = true;
    app_conf->mobile_show_keypad = true;
    app_conf->mobile_show_side_buttons = true;
    app_conf->mobile_show_turbo = false; // 3.0.6
    app_conf->mobile_default_portrait_controls_size = 4;
    app_conf->mobile_default_landscape_controls_size = 2;
    app_conf->jzintv_fullscreen = false;
    app_conf->use_external_jzintv = false;
    app_conf->mobile_use_inverted_controls = false;
    app_conf->mobile_show_overlays = true;
    app_conf->act_player = 0;

    app_conf->custom_commands = new vector<string>();

#ifdef __SWITCH__
    // Wide enough for a finger on the touch screen (value of the Switch branch)
    gui_util_str.splitter_tickness = 12.0f;
#else
    if (app_config_struct.mobile_mode) {
        gui_util_str.splitter_tickness = 40.0f;
    } else {
        gui_util_str.splitter_tickness = 3.0f;
    }
#endif
}

static void load_configuration() {
    app_config_struct_t *app_conf = &app_config_struct;
    apply_default_settings();

    snprintf(properties_file_name, sizeof(properties_file_name), "%s%s", app_conf->root_folder_for_configuration, "jzIntvImGui.ini");
    // A save stopped between removing the old ini and renaming the new one (see write_file_ini()) leaves only the
    // complete "<ini>.tmp": take it
    const string tmp_ini = string(properties_file_name) + ".tmp";
    if (!exist_file(properties_file_name) && exist_file(tmp_ini.c_str())) {
        rename(tmp_ini.c_str(), properties_file_name);
    }
    // The official ini (game database, valid on every device) is given as "jzIntvImGui.default.ini" and becomes the ini
    // only when there is none (first start): copying a new version of the app over the old one no more overwrites the
    // ini of the user. Android copies it from the APK (MainActivity).
    const string default_ini = string(app_conf->root_folder_for_configuration) + "jzIntvImGui.default.ini";
    if (!exist_file(properties_file_name) && exist_file(default_ini.c_str())) {
        copy_file(default_ini, properties_file_name);
    }
#ifdef __ANDROID__
    // In the APK (assets): SDL reads a relative name from there
    const char *default_ini_source = "jzIntvImGui.default.ini";
#else
    const char *default_ini_source = default_ini.c_str();
#endif
    if (exist_file(properties_file_name)) {
        size_t file_data_size;
        char *file_data = (char *) ImFileLoadToMemory(properties_file_name, "rb", &file_data_size, 1); // 1 = add a final 0
        try {
            if (file_data != nullptr) {
                string ini_text(file_data, file_data_size);
                IM_FREE(file_data);
                // The games added to the official ini by a new version of the app join the ini of the user
                size_t default_data_size;
                char *default_data = (char *) SDL_LoadFile(default_ini_source, &default_data_size);
                if (default_data != nullptr) {
                    add_new_games_of_default_ini(ini_text, default_data, default_data_size);
                    SDL_free(default_data);
                }
                LoadIniSettingsFromMemory(ini_text.c_str(), ini_text.size());
            } else {
                ADD_CONFIG_WARNING("Unable to read from file " << properties_file_name);
            }
        } catch (const std::stringstream &ex) {
            ADD_CONFIG_WARNING(ex.str().c_str() << " - Skipping remaining configuration values");
        }
        catch (...) {
            ADD_CONFIG_WARNING("Error parsing file " << (char *) properties_file_name << " - Skipping remaining configuration values");
        }
    } else {
        ADD_CONFIG_WARNING("Cannot find file " << (char *) properties_file_name);
    }

    free(app_conf->roms_folder_absolute_path);
    int result;
    app_conf->roms_folder_absolute_path = get_absolute_path(app_conf->root_folder_for_configuration, app_conf->roms_folder_ini, true, &result);
    if (result == -1) {
        ADD_CONFIG_WARNING("roms_folder invalid: " << app_conf->roms_folder_ini);
    }
}

static void free_roms_list(struct roms_list_struct_t *str) {
    if (str->folder != nullptr) {
        free(str->folder);
    }

    clear_roms_textures(str);

    for (int i = 0; i < str->total_roms_num; i++) {
        free_rom_config_struct(&(str->list[i]));
    }
    if (str->list.size() > 0) {
        str->list.clear();
    }
    str->total_roms_num = 0;
}

static void copy_config(rom_config_struct_t *original_config, rom_config_struct_t *act_config) {
    act_config->game_name = nullptr;
    if (original_config->game_name != nullptr) {
        act_config->game_name = strdup(original_config->game_name);
    }

    act_config->description = nullptr;
    if (original_config->description != nullptr) {
        act_config->description = strdup(original_config->description);
    }

    act_config->file_name = nullptr;
    if (original_config->file_name != nullptr) {
        act_config->file_name = strdup(original_config->file_name);
    }

    act_config->image_file_name = nullptr;
    if (original_config->image_file_name != nullptr) {
        act_config->image_file_name = strdup(original_config->image_file_name);
    }

    act_config->box_file_name = nullptr;
    if (original_config->box_file_name != nullptr) {
        act_config->box_file_name = strdup(original_config->box_file_name);
    }

    act_config->overlay_file_name = nullptr;
    if (original_config->overlay_file_name != nullptr) {
        act_config->overlay_file_name = strdup(original_config->overlay_file_name);
    }

    act_config->overlay_right_file_name = nullptr; // 3.0.5
    if (original_config->overlay_right_file_name != nullptr) {
        act_config->overlay_right_file_name = strdup(original_config->overlay_right_file_name);
    }

    if (original_config->keyboard_hack_file != nullptr) {
        act_config->keyboard_hack_file = strdup(original_config->keyboard_hack_file);
    } else {
        act_config->keyboard_hack_file = strdup("");
    }

    if (original_config->palette_file != nullptr) {
        act_config->palette_file = strdup(original_config->palette_file);
    } else {
        act_config->palette_file = strdup("");
    }

    // Tutorvision
    act_config->use_tutorvision_exec = original_config->use_tutorvision_exec;
    act_config->use_tutorvision_grom = original_config->use_tutorvision_grom;
    act_config->use_tutorvision_gram = original_config->use_tutorvision_gram;

    // Ecs
    act_config->ecs_tape_name_auto = original_config->ecs_tape_name_auto;

    // Jlp
    act_config->jlp_save_file_auto = original_config->jlp_save_file_auto;

    act_config->custom_commands = new vector<string>();
    if (original_config->custom_commands != nullptr) {
        vector<string> &source_vec = *(original_config->custom_commands);
        vector<string> &dest_vec = *(act_config->custom_commands);
        for (int i = 0; i < source_vec.size(); i++) {
            dest_vec.push_back(source_vec[i]);
        }
    }

    duplicate_controls(&original_config->controls[0], &act_config->controls[0]);
    duplicate_controls(&original_config->controls[1], &act_config->controls[1]);

    memcpy(&act_config->mobile_portrait_rect, &original_config->mobile_portrait_rect, sizeof(SDL_FRect));
    memcpy(&act_config->mobile_landscape_rect, &original_config->mobile_landscape_rect, sizeof(SDL_FRect));
    act_config->custom_layout = original_config->custom_layout;
    act_config->show_overlay = original_config->show_overlay;
    act_config->show_disc = original_config->show_disc;
    act_config->show_actions = original_config->show_actions;
    act_config->show_keypad = original_config->show_keypad;
    act_config->show_side_buttons = original_config->show_side_buttons;

    act_config->crc32 = original_config->crc32;
    act_config->double_row = original_config->double_row;
    act_config->available_status = original_config->available_status;
    act_config->original_texture_screenshot_width = original_config->original_texture_screenshot_width;
    act_config->original_texture_screenshot_height = original_config->original_texture_screenshot_height;
    act_config->original_texture_box_width = original_config->original_texture_box_width;
    act_config->original_texture_box_height = original_config->original_texture_box_height;
    act_config->original_texture_overlay_width = original_config->original_texture_overlay_width;
    act_config->original_texture_overlay_height = original_config->original_texture_overlay_height;
    act_config->original_texture_overlay_right_width = original_config->original_texture_overlay_right_width;
    act_config->original_texture_overlay_right_height = original_config->original_texture_overlay_right_height;
    act_config->texture_screenshot = original_config->texture_screenshot;
    act_config->texture_box = original_config->texture_box;
    act_config->texture_overlay = original_config->texture_overlay;
    act_config->texture_overlay_right = original_config->texture_overlay_right;
}

void reset_rom_config(rom_config_struct_t *act_rom_config, uint32_t crc32) {
    act_rom_config->description = nullptr;
    act_rom_config->file_name = nullptr;
    act_rom_config->original_texture_box_height = 0;
    act_rom_config->original_texture_box_width = 0;
    act_rom_config->original_texture_screenshot_height = 0;
    act_rom_config->original_texture_screenshot_width = 0;
    act_rom_config->crc32 = 0;
    act_rom_config->double_row = false;
    act_rom_config->available_status = 0;
    act_rom_config->image_file_name = nullptr;
    act_rom_config->texture_screenshot = 0;
    act_rom_config->texture_box = 0;
    act_rom_config->box_file_name = nullptr;
    act_rom_config->original_texture_overlay_height = 0;
    act_rom_config->original_texture_overlay_width = 0;
    act_rom_config->texture_overlay = 0;
    act_rom_config->overlay_file_name = nullptr;
    act_rom_config->original_texture_overlay_right_height = 0; // 3.0.5
    act_rom_config->original_texture_overlay_right_width = 0;
    act_rom_config->texture_overlay_right = 0;
    act_rom_config->overlay_right_file_name = nullptr;
    act_rom_config->crc32 = crc32;
    act_rom_config->game_name = nullptr;
    act_rom_config->keyboard_hack_file = nullptr;
    act_rom_config->palette_file = nullptr;
    act_rom_config->use_tutorvision_exec = false;
    act_rom_config->use_tutorvision_grom = false;
    act_rom_config->use_tutorvision_gram = false;
    act_rom_config->ecs_tape_name_auto = false;
    act_rom_config->jlp_save_file_auto = false;

    clear_sdl_frect(&act_rom_config->mobile_landscape_rect);
    clear_sdl_frect(&act_rom_config->mobile_portrait_rect);
    act_rom_config->custom_layout = CUSTOM_LAYOUT_NONE;
    act_rom_config->show_overlay = -1;
    act_rom_config->show_disc = -1;
    act_rom_config->show_actions = -1;
    act_rom_config->show_keypad = -1;
    act_rom_config->show_side_buttons = -1;

    act_rom_config->custom_commands = nullptr;
}

static bool compareByName(const rom_config_struct_t &a, const rom_config_struct_t &b) {
    string aa = a.game_name;
    std::transform(aa.begin(), aa.end(), aa.begin(), ::toupper);
    string bb = b.game_name;
    std::transform(bb.begin(), bb.end(), bb.begin(), ::toupper);
    return aa < bb;
}

// Writes the path chosen in the file dialog into the field of the "Choose" button, only if it fits as a text typed in
// the field does (dialog_reference_size - 1 chars at most). Before, strcpy() with no check: on Windows (FILENAME_MAX
// 260) a long folder and a long file name wrote past the field. A path too long leaves the field unchanged, with a
// popup (shown back in the list of the games).
void set_dialog_choice(const std::string &path) {
    if (app_config_struct.dialog_reference_size > 0 && path.size() < (size_t) app_config_struct.dialog_reference_size) {
        strcpy(app_config_struct.dialog_reference, path.c_str());
    } else {
        ADD_POPUP("Path too long", "The chosen path has " << path.size() << " characters, the maximum is "
                  << app_config_struct.dialog_reference_size - 1 << ". Not changed:\n" << path);
    }
}

static void manage_new_frame() {
    try {
        new_frame();
    } catch (const std::exception &ex) {
        char *title = strdup(ex.what());
        if (!strcmp(title, WRONG_FONT_TITLE)) {
            ADD_POPUP("Invalid font", "An invalid font has been specified:" << app_config_struct.font_filename);
            custom_font = nullptr;
            ImGuiIO &io = ImGui::GetIO();
            io.Fonts->Fonts.clear();
            io.Fonts->AddFontDefault();
            app_config_struct.custom_font_loaded = false;
            new_frame();
        }
        free(title);
    }
}

static void step_loading(int w, int h) {
    static int count = 0;
    if (!gui_util_str.show_loading) {
        count++;
        if (count % 10 == 0) {
            ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
            draw_loading(ImVec2(w, h));
            ImGui::PopStyleColor();
            render();
            manage_new_frame();
        }
    }
}

// True if the entry of a folder listing is a folder. d_type is not in MinGW-w64's dirent (Windows), and on Linux it
// can be DT_UNKNOWN on some file systems: then stat() decides.
static bool is_folder_entry(const char *folder, struct dirent *entry) {
#ifdef _DIRENT_HAVE_D_TYPE
    if (entry->d_type != DT_UNKNOWN) {
        return entry->d_type == DT_DIR;
    }
#endif
    char path[FILENAME_MAX];
    snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name);
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

// 3.0.5: the ROMs in the subfolders of the roms folder (load_roms). The list shows them all, as if they were in one folder.
// Their file_name is relative to the roms folder, with '/' on every platform ("Folder/Game.bin"): get_rom_path() and
// check_file_presence() join it to the roms folder, as for a ROM of the roms folder. Every level up to
// ROMS_SUBFOLDER_LEVELS. Links to folders: where d_type exists (Linux, Android) they are not followed; elsewhere (Windows)
// a folder that contains itself through a link stops at the last level, and the ROMs it reads again are copies in other
// folders (left out by load_roms, only in the log). Not read: the folders and files whose name starts with a dot (the
// hidden ones), and the folders whose name starts with '$' (of the system on Windows, e.g. "$RECYCLE.BIN"; a file with a
// '$' is read). Only the games: the BIOS are looked
// for only in the roms folder, as before, and a file with the content of a BIOS is not a game here either. Unlike in the
// roms folder, only the files with the extension of a ROM are read, and not the ones larger than
// ROMS_SUBFOLDER_MAX_BYTES: a subfolder may hold the images of its games, or the files of other systems with the same
// extensions (".bin" of the CD images, hundreds of MB), read byte by byte by file_crc32() at every start. A file that
// cannot be read (also a path too long for Windows) is left out with a line in the log; before, it got the CRC32
// 0xFFFFFFFF of a failed reading and went in the list as a game.
#define ROMS_SUBFOLDER_LEVELS 8
#define ROMS_SUBFOLDER_MAX_BYTES (4 * 1024 * 1024) // the largest Intellivision ROMs are a few hundred KB

// The name of a game file: the extension of a ROM, not the name of a BIOS (the same test as in load_roms)
static bool is_game_file_name(const char *name) {
    const size_t len = strlen(name);
    const char *p;
    if (has_luigi_extension(name)) {
        p = name + len - 6;
    } else {
        if (len < 4) return false;
        p = name + (len - 4);
        if ((*p) != '.') return false;
    }
    if (strcasecmp(p, ".bin") && strcasecmp(p, ".rom") && strcasecmp(p, ".int") && strcasecmp(p, ".cc3") &&
        strcasecmp(p, ".luigi") && strcasecmp(p, ".itv")) {
        return false;
    }
    return strcasecmp(name, "exec.bin") && strcasecmp(name, "grom.bin") && strcasecmp(name, "wbexec.bin") &&
           strcasecmp(name, "gromintv.bin") && strcasecmp(name, "ecs.bin");
}

// A folder of the roms folder that is not read: hidden (".", "..", ".git"...) or of the system on Windows ("$RECYCLE.BIN")
static bool is_skipped_folder_name(const char *name) {
    return name[0] == '.' || name[0] == '$';
}

// The files of the subfolders left out, counted for one line of the log
struct subfolder_skips_t {
    int too_large = 0;
    int unreadable = 0;
};

static void load_roms_of_subfolder(const string &roms_folder, const string &relative, int level,
                                   struct app_config_struct_t *app_conf, vector<rom_config_struct_t> *found_roms,
                                   int w, int h, subfolder_skips_t *skips) {
    const string path = roms_folder + "/" + relative;
    DIR *dir = opendir(path.c_str());
    if (dir == nullptr) {
        Log(LOG_INFO) << "Folder not read: " << relative;
        return;
    }
    vector<string> subfolders;
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        step_loading(w, h);
        if (entry->d_name[0] == '.') { // ".", ".." and the hidden ones
            continue;
        }
        if (is_folder_entry(path.c_str(), entry)) {
            if (!is_skipped_folder_name(entry->d_name)) {
                subfolders.push_back(relative + "/" + entry->d_name);
            }
            continue;
        }
        if (!is_game_file_name(entry->d_name)) {
            continue;
        }
        const string name = relative + "/" + entry->d_name;
        const string complete_filename = roms_folder + "/" + name; // the whole path (a char[FILENAME_MAX] cut it)
        struct stat st;
        if (stat(complete_filename.c_str(), &st) != 0) {
            Log(LOG_INFO) << "File not read: " << name;
            skips->unreadable++;
            continue;
        }
        if (st.st_size > ROMS_SUBFOLDER_MAX_BYTES) {
            skips->too_large++;
            continue;
        }
        FILE *f = fopen(complete_filename.c_str(), "rb");
        if (f == nullptr) {
            Log(LOG_INFO) << "File not read: " << name;
            skips->unreadable++;
            continue;
        }
        fclose(f);
        const uint32_t crc32 = file_crc32((char *) complete_filename.c_str());
        if (crc32 == 0 || crc32 == app_conf->execBinCrc32 || crc32 == app_conf->gromBinCrc32 ||
            crc32 == app_conf->tutorvisionExecBinCrc32 || crc32 == app_conf->tutorvisionGromBinCrc32 ||
            crc32 == app_conf->ecsBinCrc32) {
            continue;
        }
        rom_config_struct_t config;
        reset_rom_config(&config, crc32);
        config.file_name = strdup(name.c_str());
        config.available_status = ROM_AVAILABLE_STATUS_UNKNOWN;
        clear_sdl_frect(&config.mobile_landscape_rect);
        clear_sdl_frect(&config.mobile_portrait_rect);
        found_roms->push_back(config);
    }
    closedir(dir);
    for (const string &subfolder : subfolders) {
        if (level < ROMS_SUBFOLDER_LEVELS) {
            load_roms_of_subfolder(roms_folder, subfolder, level + 1, app_conf, found_roms, w, h, skips);
        } else {
            Log(LOG_INFO) << "Folder not read (more than " << ROMS_SUBFOLDER_LEVELS << " levels): " << subfolder;
        }
    }
}

// The folder of a ROM of the list, relative to the roms folder ("" = the roms folder)
static string rom_folder_of(const char *file_name) {
    const string name = file_name;
    const size_t slash = name.rfind('/');
    return slash == string::npos ? "" : name.substr(0, slash);
}

// 3.0.5: the same ROM (the same CRC32) more than once, now also in the subfolders. found_roms is sorted by CRC32 keeping the
// order of the reading (the roms folder first). Of the copies of a ROM, the list keeps (remove_duplicates keeps the first):
// the one with its .cfg next to it (a .bin without it would start with the default memory map), then the one less deep,
// then the first one read. The copies in a folder where no other copy is (e.g. a whole Sprint folder copied into a
// subfolder, a backup folder) are left out here with a line in the log; the copies in the same folder are left to
// remove_duplicates, with the popup "Multiple CRC32" as before.
static void keep_best_copy_of_every_rom(const string &roms_folder, vector<rom_config_struct_t> *found_roms) {
    size_t start = 0;
    while (start < found_roms->size()) {
        size_t end = start + 1;
        while (end < found_roms->size() && (*found_roms)[end].crc32 == (*found_roms)[start].crc32) {
            end++;
        }
        if (end - start > 1) {
            struct copy_t {
                size_t index;
                bool has_cfg;
                size_t depth;
                string folder;
            };
            vector<copy_t> copies;
            for (size_t i = start; i < end; i++) {
                const char *file_name = (*found_roms)[i].file_name;
                const string cfg = roms_folder + "/" + remove_file_extension(file_name) + ".cfg";
                copies.push_back({i, exist_file(cfg.c_str()), (size_t) std::count(file_name, file_name + strlen(file_name), '/'),
                                  rom_folder_of(file_name)});
            }
            std::stable_sort(copies.begin(), copies.end(), [](const copy_t &a, const copy_t &b) {
                if (a.has_cfg != b.has_cfg) return a.has_cfg;
                return a.depth < b.depth;
            });
            vector<rom_config_struct_t> group;
            for (const copy_t &c : copies) {
                group.push_back((*found_roms)[c.index]);
            }
            // the kept copy first; a copy without another copy in its folder goes out
            vector<rom_config_struct_t> kept;
            kept.push_back(group[0]);
            for (size_t k = 1; k < group.size(); k++) {
                bool same_folder = false;
                for (size_t j = 0; j < group.size(); j++) {
                    same_folder |= j != k && copies[j].folder == copies[k].folder;
                }
                if (same_folder) {
                    kept.push_back(group[k]);
                } else {
                    Log(LOG_INFO) << "Same ROM in another folder: '" << group[k].file_name << "' (the list keeps '"
                                  << group[0].file_name << "')";
                    free_rom_config_struct(&group[k]);
                }
            }
            found_roms->erase(found_roms->begin() + start, found_roms->begin() + end);
            found_roms->insert(found_roms->begin() + start, kept.begin(), kept.end());
            end = start + kept.size();
        }
        start = end;
    }
}

// A BIOS among the files of the roms folder, by its CRC32 (its name and status kept in "r"): true if the file is one of
// them (not a rom). 3.0.6: out of load_roms() (the same lines), also used by find_bios_again()
static bool note_bios_file(struct roms_list_struct_t *r, const struct app_config_struct_t *app_conf, const char *name, uint32_t crc32) {
    if (crc32 == app_conf->execBinCrc32) {
        r->exec_bin_crc32 = crc32;
        bool save_name = false;
        if (!strcmp(name, "exec.bin")) {
            r->execBinStatus = 1;
            save_name = true;
        } else if (r->execBinStatus != 1) {
            r->execBinStatus = 2;
            save_name = true;
        }
        if (save_name) {
            snprintf(r->exec_bin_file_name, sizeof(r->exec_bin_file_name), "%s", name);
        }
        return true;
    } else if (crc32 == app_conf->gromBinCrc32) {
        r->grom_bin_crc32 = crc32;
        bool save_name = false;
        if (!strcmp(name, "grom.bin")) {
            r->gromBinStatus = 1;
            save_name = true;
        } else if (r->gromBinStatus != 1) {
            r->gromBinStatus = 2;
            save_name = true;
        }
        if (save_name) {
            snprintf(r->grom_bin_file_name, sizeof(r->grom_bin_file_name), "%s", name);
        }
        return true;
    } else if (crc32 == app_conf->tutorvisionExecBinCrc32) {
        r->tutorvision_exec_bin_crc32 = crc32;
        bool save_name = false;
        if (!strcmp(name, "wbexec.bin")) {
            r->tutorvisionExecBinStatus = 1;
            save_name = true;
        } else if (r->tutorvisionExecBinStatus != 1) {
            r->tutorvisionExecBinStatus = 2;
            save_name = true;
        }
        if (save_name) {
            snprintf(r->tutorvision_exec_bin_file_name, sizeof(r->tutorvision_exec_bin_file_name), "%s", name);
        }
        return true;
    } else if (crc32 == app_conf->tutorvisionGromBinCrc32) {
        r->tutorvision_grom_bin_crc32 = crc32;
        bool save_name = false;
        if (!strcmp(name, "gromintv.bin")) {
            r->tutorvisionGromBinStatus = 1;
            save_name = true;
        } else if (r->tutorvisionGromBinStatus != 1) {
            r->tutorvisionGromBinStatus = 2;
            save_name = true;
        }
        if (save_name) {
            snprintf(r->tutorvision_grom_bin_file_name, sizeof(r->tutorvision_grom_bin_file_name), "%s", name);
        }
        return true;
    } else if (crc32 == app_conf->ecsBinCrc32) {
        r->ecs_bin_crc32 = crc32;
        bool save_name = false;
        if (!strcmp(name, "ecs.bin")) {
            r->ecsBinStatus = 1;
            save_name = true;
        } else if (r->ecsBinStatus != 1) {
            r->ecsBinStatus = 2;
            save_name = true;
        }
        if (save_name) {
            snprintf(r->ecs_bin_file_name, sizeof(r->ecs_bin_file_name), "%s", name);
        }
        return true;
    }

    if (!strcmp(name, "ecs.bin")) {
        r->ecsBinStatus = 3;
        r->ecs_bin_crc32 = crc32;
    } else if (!strcmp(name, "grom.bin")) {
        r->gromBinStatus = 3;
        r->grom_bin_crc32 = crc32;
    } else if (!strcmp(name, "exec.bin")) {
        r->execBinStatus = 3;
        r->exec_bin_crc32 = crc32;
    } else if (!strcmp(name, "wbexec.bin")) {
        r->tutorvisionExecBinStatus = 3;
        r->tutorvision_exec_bin_crc32 = crc32;
    } else if (!strcmp(name, "gromintv.bin")) {
        r->tutorvisionGromBinStatus = 3;
        r->tutorvision_grom_bin_crc32 = crc32;
    }
    return false;
}

// roms_config is a copy of the configuration read from the ini (roms_configuration), on purpose: to build the list this
// function writes two temporary marks into it, available_status (found / not found) and file_name (pointing to the memory
// of found_roms, freed at the end), and copy_config() takes them into the list. The copy is shallow (same char * and
// Control * as the original, nothing is freed from it) and costs a few microseconds (measured 2026-11-12: 5-52 us for
// 283 games, against ~20 ms only to read 38 ROM files).
// 3.0.6: subfolder_filter = the games of one subfolder of the first level only (app_config_struct_t::roms_subfolder_filter,
// the combo box of the list); nullptr for none (the game started from the command line is looked for among all of them)
static void load_roms(struct app_config_struct_t *app_conf, struct roms_list_struct_t *roms_list_struct_ptr, vector<rom_config_struct_t> roms_config, bool hide_unavailable,
                      const char *subfolder_filter) {

    for (int i = 0; i < app_conf->num_valid_crc32s; i++) {
        roms_config[i].available_status = ROM_AVAILABLE_STATUS_NOT_FOUND;
    }

    vector<rom_config_struct_t> found_roms;
    struct dirent *Dirent;
    DIR *dir;
    char *p;

    dir = opendir(roms_list_struct_ptr->folder);
    Log(LOG_INFO) << "Reloading roms list from " << roms_list_struct_ptr->folder;

    roms_list_struct_ptr->execBinStatus = 0;
    roms_list_struct_ptr->gromBinStatus = 0;

    roms_list_struct_ptr->tutorvisionExecBinStatus = 0;
    roms_list_struct_ptr->tutorvisionGromBinStatus = 0;
    roms_list_struct_ptr->ecsBinStatus = 0;

    if (dir != nullptr) {
        int w = 0; // set and used only when the loading screen is not shown yet
        int h = 0;
        if (!gui_util_str.show_loading) {
            if (loading_millis == -1) {
                loading_millis = get_act_millis();
            }
            get_window_size(&w, &h);
            if (app_config_struct.custom_font_loaded) {
                ImGui::PopFont();
            }
            app_config_struct.custom_font_loaded = false;
        }

        // 3.0.5: read after the roms folder (load_roms_of_subfolder), only with the option "Include subfolders" (off by
        // default: then the folders are skipped as before 3.0.5, and the list is the one of the roms folder only)
        vector<string> subfolders;
        while ((Dirent = readdir(dir)) != nullptr) {
            step_loading(w, h);
            if (is_folder_entry(roms_list_struct_ptr->folder, Dirent) && strcmp(Dirent->d_name, ".")) {
                // not "..", the hidden ones and "$RECYCLE.BIN"...
                if (app_conf->roms_include_subfolders && !is_skipped_folder_name(Dirent->d_name)) {
                    subfolders.push_back(Dirent->d_name);
                }
            } else {
                // The extension: the last 4 chars, or 6 for ".luigi" (before, always 4: the .luigi files, in the list of
                // the extensions below, never entered the ROM list)
                const size_t name_len = strlen(Dirent->d_name);
                if (has_luigi_extension(Dirent->d_name)) {
                    p = Dirent->d_name + name_len - 6;
                } else {
                    if (name_len < 4) continue;
                    p = Dirent->d_name + (name_len - 4);
                    if ((*p) != '.')continue;
                }

                char complete_filename[FILENAME_MAX];
                snprintf(complete_filename, sizeof(complete_filename), "%s/%s", roms_list_struct_ptr->folder, Dirent->d_name);
                uint32_t crc32 = file_crc32(complete_filename);

                if (note_bios_file(roms_list_struct_ptr, app_conf, Dirent->d_name, crc32)) {
                    continue;
                }

                if (((strcasecmp(p, ".bin")) &&
                     (strcasecmp(p, ".rom")) &&
                     (strcasecmp(p, ".int")) &&
                     (strcasecmp(p, ".cc3")) &&
                     (strcasecmp(p, ".luigi")) &&
                     (strcasecmp(p, ".itv"))) || (
                            (!strcasecmp(Dirent->d_name, "exec.bin")) ||
                            (!strcasecmp(Dirent->d_name, "grom.bin")) ||
                            (!strcasecmp(Dirent->d_name, "wbexec.bin")) ||
                            (!strcasecmp(Dirent->d_name, "gromintv.bin")) ||
                            (!strcasecmp(Dirent->d_name, "ecs.bin"))) || crc32 == 0)
                    continue;

                rom_config_struct_t config;
                reset_rom_config(&config, crc32);
                config.file_name = strdup(Dirent->d_name);
                config.available_status = ROM_AVAILABLE_STATUS_UNKNOWN;
                clear_sdl_frect(&config.mobile_landscape_rect);
                clear_sdl_frect(&config.mobile_portrait_rect);
                found_roms.push_back(config);
            }
        }
        closedir(dir); // was called also when opendir() failed: closedir(NULL)
        const size_t in_roms_folder = found_roms.size();
        subfolder_skips_t skips;
        for (const string &subfolder : subfolders) {
            load_roms_of_subfolder(roms_list_struct_ptr->folder, subfolder, 1, app_conf, &found_roms, w, h, &skips);
        }
        if (!subfolders.empty()) {
            Log(LOG_INFO) << "Rom files in the subfolders of the roms folder: " << (found_roms.size() - in_roms_folder)
                          << " (left out: " << skips.too_large << " larger than " << ROMS_SUBFOLDER_MAX_BYTES / (1024 * 1024)
                          << " MB, " << skips.unreadable << " not readable)";
        }
        if (!gui_util_str.show_loading) {
            if (custom_font != nullptr) {
                ImGui::PushFont(custom_font, 0.0f); // 0 = keep the current size
                app_config_struct.custom_font_loaded = true;
            }
        }
    } else {
        ADD_POPUP("Path invalid", "Roms path invalid:" << roms_list_struct_ptr->folder);
    }

    // 3.0.5: stable, so the copies of a ROM keep the order of the reading (the roms folder first, then the subfolders);
    // before std::sort (sort_config_by_crc_32), and which copy the list kept was not fixed
    std::stable_sort(found_roms.begin(), found_roms.end(), compareByCrc32);
    // 3.0.5: the files with the same content as another one (the same ROM with two names, e.g. "Game_Name.bin" and
    // "Game Name.bin" of the same package, or in two folders), noted before keep_best_copy_of_every_rom() and
    // remove_duplicates() keep only one of them: the Sprint files may be next to another one (utils/sprint_files.cpp)
    roms_list_struct_ptr->same_crc_files.clear();
    for (size_t i = 0; i < found_roms.size(); i++) {
        if ((i > 0 && found_roms[i - 1].crc32 == found_roms[i].crc32) ||
            (i + 1 < found_roms.size() && found_roms[i + 1].crc32 == found_roms[i].crc32)) {
            roms_list_struct_ptr->same_crc_files.emplace_back(found_roms[i].crc32, string(found_roms[i].file_name));
        }
    }
    std::sort(roms_list_struct_ptr->same_crc_files.begin(), roms_list_struct_ptr->same_crc_files.end());
    keep_best_copy_of_every_rom(roms_list_struct_ptr->folder, &found_roms);
    remove_duplicates(&found_roms, false);

    // Check cross infos
    int q = 0;
    int unknown = 0;
    uint32_t prev_crc32 = 0;
    string prev_name;   // was char[100]: longer ROM names overflowed it
    for (int i = 0; i < found_roms.size(); i++) {
        uint32_t crc32 = found_roms[i].crc32;
        if (app_config_struct.num_valid_crc32s > 0) {
            while (roms_config[q].crc32 < crc32) {
                if (q >= app_config_struct.num_valid_crc32s - 1) {
                    break;
                }
                q++;
            }
        }

        if (app_config_struct.num_valid_crc32s > 0 && roms_config[q].crc32 == crc32) {
            // Trovato in config file
            roms_config[q].available_status = ROM_AVAILABLE_STATUS_FOUND;
            found_roms[i].available_status = ROM_AVAILABLE_STATUS_FOUND;

            // Temporary, only in the copy (see above): copy_config() duplicates it into the list
            roms_config[q].file_name = found_roms[i].file_name;
        } else {
            // Non trovato in config file
            if (crc32 != prev_crc32) {
                // 3.0.5: without the folders of a ROM in a subfolder ("Folder/Game.bin" -> "Game.bin")
                found_roms[i].game_name = strdup(without_folders(found_roms[i].file_name).c_str());
                unknown++;
            } else {
                found_roms[i].game_name = strdup("");
            }
        }
        if (crc32 == prev_crc32) {
            ADD_WARNING("Same binary data for files '" << prev_name << "' and '" << found_roms[i].file_name << "'");
        }
        prev_crc32 = crc32;
        prev_name = found_roms[i].file_name;
    }
    // 3.0.6: two different roms not in the database with the same file name in two folders ("A/Game.bin", "B/Game.bin",
    // with "Include subfolders") had the same name, "Game.bin": two entries of the list that look the same, and the same
    // file of the flash memory of the JLP (made from the name: jlp_Game.bin.jlp), each game writing over the other one.
    // Then their names keep their folders ("A/Game.bin"), which are different. The names are compared without the case:
    // "A/Game.bin" and "B/GAME.BIN" had the same file of the JLP where the case does not count (Windows, the memory
    // cards of Android)
    auto name_key = [](const char *name) {
        string key = name;
        for (char &c : key) {
            c = (char) tolower((unsigned char) c);
        }
        return key;
    };
    std::map<string, int> unknown_names;
    for (int i = 0; i < found_roms.size(); i++) {
        if (found_roms[i].available_status != ROM_AVAILABLE_STATUS_FOUND && !is_memory_empty(found_roms[i].game_name)) {
            unknown_names[name_key(found_roms[i].game_name)]++;
        }
    }
    for (int i = 0; i < found_roms.size(); i++) {
        if (found_roms[i].available_status != ROM_AVAILABLE_STATUS_FOUND && !is_memory_empty(found_roms[i].game_name) &&
            unknown_names[name_key(found_roms[i].game_name)] > 1) {
            free(found_roms[i].game_name);
            found_roms[i].game_name = strdup(found_roms[i].file_name);
        }
    }

    // 3.0.6: the subfolders of the first level with games of the list (the entries of the combo box of the list), and
    // every game found (all_roms: the files of the Sprint are looked for next to all of them, whatever the filter shows).
    // A game of the database not found has no file: it is in no folder (shown only with all the games)
    auto first_folder = [](const char *file_name) -> string {   // "" = the roms folder itself
        const char *slash = strchr(file_name, '/');
        return slash == nullptr ? string() : string(file_name, slash - file_name);
    };
    // A game with copies in more folders (the same ROM in "Mattel" and in "Favourites": the list keeps one of them,
    // keep_best_copy_of_every_rom) is in all of them: the folders of all its copies (same_crc_files, made before)
    std::map<uint32_t, std::set<string>> copy_folders;
    for (const std::pair<uint32_t, string> &file : roms_list_struct_ptr->same_crc_files) {
        copy_folders[file.first].insert(first_folder(file.second.c_str()));
    }
    auto game_folders = [&](const rom_config_struct_t &cfg) {
        auto it = copy_folders.find(cfg.crc32);
        return it != copy_folders.end() ? it->second : std::set<string>{first_folder(cfg.file_name)};
    };
    std::set<string> folders;
    bool root_has_games = false;
    roms_list_struct_ptr->all_roms.clear();
    auto note_game = [&](const rom_config_struct_t &cfg, int status) {
        roms_list_struct_ptr->all_roms.push_back({cfg.crc32, cfg.file_name, status});
        for (const string &folder : game_folders(cfg)) {
            if (folder.empty()) {
                root_has_games = true;
            } else {
                // Only with all the games: a name with a line break would break its line of the ini, and one that
                // starts or ends with a space would lose it there (the values of the ini are trimmed) and not be found
                // at the next start
                string trimmed = folder;
                trim(trimmed);
                if (folder.find_first_of("\r\n") == string::npos && trimmed == folder) {
                    folders.insert(folder);
                }
            }
        }
    };
    for (int i = 0; i < app_config_struct.num_valid_crc32s; i++) {
        if (roms_config[i].available_status != ROM_AVAILABLE_STATUS_NOT_FOUND && roms_config[i].file_name != nullptr) {
            note_game(roms_config[i], ROM_AVAILABLE_STATUS_FOUND);
        }
    }
    for (int i = 0; i < found_roms.size(); i++) {
        if (found_roms[i].available_status == ROM_AVAILABLE_STATUS_UNKNOWN && strcmp(found_roms[i].game_name, "")) {
            note_game(found_roms[i], ROM_AVAILABLE_STATUS_UNKNOWN);
        }
    }
    roms_list_struct_ptr->subfolders.assign(folders.begin(), folders.end());
    std::sort(roms_list_struct_ptr->subfolders.begin(), roms_list_struct_ptr->subfolders.end(),
              [](const string &a, const string &b) { return strcasecmp(a.c_str(), b.c_str()) < 0; });
    roms_list_struct_ptr->root_has_games = root_has_games;
    // The filter only with "Include subfolders" and folders to choose (the combo box is shown), and only one with games:
    // a folder that is not there any more (or the roms folder without games of its own) gives all the games
    string filter = subfolder_filter != nullptr && app_conf->roms_include_subfolders && !folders.empty() ? subfolder_filter : "";
    if (filter == ROMS_FILTER_ROOT ? !root_has_games : (!filter.empty() && folders.count(filter) == 0)) {
        Log(LOG_INFO) << "Subfolder filter '" << filter << "' without games: all the games shown (the choice is kept)";
        filter.clear();
    }
    roms_list_struct_ptr->subfolder_filter = filter;
    auto shown = [&filter, &game_folders](const rom_config_struct_t &cfg) {
        if (filter.empty()) {
            return true;
        }
        if (cfg.file_name == nullptr) {
            return false;
        }
        return game_folders(cfg).count(filter == ROMS_FILTER_ROOT ? string() : filter) > 0;
    };

    // Merge infos
    roms_list_struct_ptr->list.clear();
    struct rom_config_struct_t *act_config;

    q = -1;
    for (int i = 0; i < app_config_struct.num_valid_crc32s; i++) {
        rom_config_struct_t *cfg = &(roms_config[i]);
        if ((!hide_unavailable || cfg->available_status != ROM_AVAILABLE_STATUS_NOT_FOUND) && shown(*cfg)) { // 3.0.6
            q++;
            rom_config_struct_t config;
            act_config = &config;
            reset_rom_config(act_config, 0);
            act_config->controls[0].clear();
            act_config->controls[1].clear();
            act_config->controls_delta[0].clear();
            act_config->controls_delta[1].clear();
            copy_config(cfg, act_config);
            // 3.0.4: a game of the database without a name (its "game_name =" left empty in the ini, which is read as
            // no name at all: e.g. a name of only spaces saved from the Options or imported from a Sprint .json) gets
            // the name of its file, or else its crc32. Before, the sort below made a string of a null pointer: the app
            // closed at every start, until the ini was corrected by hand
            if (is_memory_blank(act_config->game_name)) {
                free(act_config->game_name);
                char crc_name[16];
                snprintf(crc_name, sizeof(crc_name), "0x%08X", act_config->crc32);
                act_config->game_name = strdup(act_config->file_name != nullptr ?
                                               without_folders(act_config->file_name).c_str() : crc_name); // 3.0.5
            }
            roms_list_struct_ptr->list.push_back(config);
        }
        // The temporary file name of the copy points to found_roms, freed below
        cfg->file_name = nullptr;
    }

    for (int i = 0; i < found_roms.size(); i++) {
        rom_config_struct_t *cfg = &(found_roms[i]);
        if (cfg->available_status == ROM_AVAILABLE_STATUS_UNKNOWN && strcmp(cfg->game_name, "") && shown(*cfg)) { // 3.0.6
            rom_config_struct_t config;
            act_config = &config;
            reset_rom_config(act_config, 0);
            act_config->controls[0].clear();
            act_config->controls[1].clear();
            act_config->controls_delta[0].clear();
            act_config->controls_delta[1].clear();
            copy_config(cfg, act_config);
            roms_list_struct_ptr->list.push_back(config);
        }
    }

    for (int i = 0; i < found_roms.size(); i++) {
        free_rom_config_struct(&(found_roms[i]));
    }
    found_roms.clear();

    // 3.0.6: counted here (the games of the filter); before, computed ahead from the games of the database shown + unknown
    roms_list_struct_ptr->total_roms_num = (int) roms_list_struct_ptr->list.size();
    Log(LOG_INFO) << "Roms list: " << roms_list_struct_ptr->total_roms_num << " games shown (" << unknown << " not in the database), "
                  << roms_list_struct_ptr->all_roms.size() << " found, subfolder filter '" << filter << "', "
                  << roms_list_struct_ptr->subfolders.size() << " subfolders with games";

    std::sort(roms_list_struct_ptr->list.begin(), roms_list_struct_ptr->list.end(), compareByName);
    if (!app_config_struct.mobile_mode) {
        remove_custom_controls();
    }
}

ImGuiWindowFlags get_window_flags(bool no_title_bar, bool no_scroll_bar, bool noScrollWithMouse, bool no_focus) {
    ImGuiWindowFlags window_flags = 0;
    if (no_title_bar) {
        window_flags |= ImGuiWindowFlags_NoTitleBar;
    }
    window_flags |= ImGuiWindowFlags_NoResize;
    window_flags |= ImGuiWindowFlags_NoCollapse;
    window_flags |= ImGuiWindowFlags_NoMove;
    if (no_scroll_bar) {
        window_flags |= ImGuiWindowFlags_NoScrollbar;
    }
    if (noScrollWithMouse) {
        window_flags |= ImGuiWindowFlags_NoScrollWithMouse;
    }
    if (no_focus) {
        window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus;
    }
    return window_flags;
}

static void apply_custom_style() {
    ImGui::StyleColorsDark();
    ImGuiStyle *style = &ImGui::GetStyle();
    ImVec4 *colors = style->Colors;
    colors[ImGuiCol_WindowBg] = ImGui::ColorConvertU32ToFloat4(IM_COL32(9, 13, 60, 190));
    colors[ImGuiCol_FrameBg] = ImGui::ColorConvertU32ToFloat4(IM_COL32(48, 29, 11, 138));
    colors[ImGuiCol_TitleBg] = ImGui::ColorConvertU32ToFloat4(IM_COL32(105, 7, 5, 255));
}

void apply_style(int val) {
    if (val == -1) {
        val = app_config_struct.style_index;
    }
    switch (val) {
        case 0:
            apply_custom_style();
            break;
        case 1:
            ImGui::StyleColorsClassic();
            break;
        case 2:
            ImGui::StyleColorsDark();
            break;
        case 3:
            ImGui::StyleColorsLight();
            break;
        default:
            app_config_struct.style_index = 0;
            apply_custom_style();
            break;
    }
    // jzIntvImGui look: highlighted and hovered items (list of games, combos, file dialog) always use the
    // "Active" colour. Before Dear ImGui 1.93 this was a change inside Dear ImGui's Selectable().
    ImVec4 *colors = ImGui::GetStyle().Colors;
    colors[ImGuiCol_Header] = colors[ImGuiCol_HeaderActive];
    colors[ImGuiCol_HeaderHovered] = colors[ImGuiCol_HeaderActive];
}

#ifdef __ANDROID__
// Adds a place to the "Storage" group of the places pane of the file dialog, only once.
// Before (ImGuiFileDialog 0.5.6): addForcedBookmark(), a function added inside the library.
static void add_storage_place(const char *name, const char *path) {
    ImGuiFileDialog *dlg = ImGuiFileDialog::Instance();
    if (dlg->GetPlacesGroupPtr("Storage") == nullptr) {
        dlg->AddPlacesGroup("Storage", 0, false, true);
    }
    auto group = dlg->GetPlacesGroupPtr("Storage");
    if (group == nullptr) {
        return;
    }
    for (const auto &place : group->places) {
        if (place.name == name) {
            return;
        }
    }
    group->AddPlace(name, path, false);
}
#endif

// Loads the custom font of the options (if any) into custom_font. Its size comes from style.FontSizeBase.
static void load_custom_font() {
    if (strcmp(app_config_struct.font_filename, "")) {
        ImGuiIO &io = ImGui::GetIO();
        char fileName[FILENAME_MAX];
        snprintf(fileName, sizeof(fileName), "%s%s/%s", app_config_struct.resource_folder_absolute_path, "Fonts", app_config_struct.font_filename);
        if (!exist_file(fileName)) {
            ADD_POPUP("Font not found", "Unable to find font file specified in ini file: " << fileName);
        } else {
            // With ImFontFlags_NoLoadError Dear ImGui returns NULL for a font it can't load (before: an exception
            // added inside Dear ImGui 1.84).
            ImFontConfig font_cfg;
            font_cfg.Flags |= ImFontFlags_NoLoadError;
            custom_font = io.Fonts->AddFontFromFileTTF(fileName, 0.0f, &font_cfg);
            if (custom_font == nullptr) {
                app_config_struct.custom_font_loaded = false;
                ADD_POPUP("Font not valid", "Unable to load font file:" << fileName);
            }
        }
    }
}

static void add_style() {
    ImGuiStyle &style = ImGui::GetStyle();
    // Size of every font (Dear ImGui >= 1.92: dynamic fonts). Before: a change inside Dear ImGui's imgui_draw.cpp
    // gave the default font the size of the options.
    style.FontSizeBase = (float) app_config_struct.font_size;
    style.FrameBorderSize = 1;
    style.FrameRounding = 4;
    style.WindowBorderSize = 1;
    style.WindowRounding = 6;
    style.ScrollbarRounding = 4;
    style.TabRounding = 2;
    style.GrabMinSize = 40;
    style.ScrollbarSize = app_config_struct.scrollbar_size;
    style.GrabRounding = 12;
    style.ButtonTextAlign = ImVec2(0, 0.5);
    style.SelectableTextAlign = ImVec2(0, 0.5);

    load_custom_font();
    apply_style();
}

// 3.0.6: a path of the command line of an external jzIntv, that is read by a shell (system()): in quotes, or a space splits
// the path, and a parenthesis ("jlp_Frank_the_Grower_(v_1.1).jlp") is an error of the shell of Linux and the game does not
// start. The embedded jzIntv takes its arguments directly, without a shell: the path as it is
static string for_external_jzintv(const string &path) {
    if (!app_config_struct.use_external_jzintv) {
        return path;
    }
#ifdef WIN32
    return "\"" + path + "\""; // no quotes inside: a name of Windows cannot have them
#else
    string quoted = "'";
    for (const char c : path) {
        if (c == '\'') {
            quoted += "'\\''"; // the quote is closed, written and opened again
        } else {
            quoted += c;
        }
    }
    return quoted + "'";
#endif
}

static void add_jzintv_command(vector<string> *commands_list, const char* option, bool option_needs_space, std::basic_ostream<char, std::char_traits<char>> &argument, bool is_argument_path) {
    std::stringstream ss;
    ss << argument.rdbuf();
    string argument_str = ss.str();
    string final_command="";
    if (option != NULL && strcmp(option, "")) {
        final_command.append(option);
    }
    if (option_needs_space) {
        final_command.append(" ");
    }

    if (strcmp(argument_str.c_str(), "")) {
        string final_argument = argument_str.c_str();
        if (is_argument_path) {
            final_argument = for_external_jzintv(get_formatted_path(argument_str.c_str()));
        }
        final_command.append(final_argument);
    }

    std::cout << final_command.c_str() << std::endl;
    commands_list->push_back(final_command.c_str());
}

static bool check_file_presence(const char *main_message, char *fileName) {
    std::stringstream file;
    // A name in the roms folder, or a full path (a game started from the command line, point 3 of the todo list)
    file << (is_absolute_path(fileName) ? "" : app_config_struct.roms_folder_absolute_path) << fileName;
    if (!exist_file(file.str().c_str())) {
        ADD_POPUP(main_message, main_message << ":\n" << fileName << "\n\n");
        return false;
    }
    return true;
}

static char **convert_to_argv_argc(vector<string> *commands, int *argc) {
    set<string> set_of_string;
    for (int i = 0; i < commands->size(); i++) {
        set_of_string.insert((*commands)[i]);
    }

    *argc = set_of_string.size();
    char **argv = static_cast<char **>(malloc((*argc) * sizeof(char *)));
    set_of_string.clear();

    int offs = -1;
    for (int i = 0; i < commands->size(); i++) {
        if (set_of_string.find((*commands)[i]) == set_of_string.end()) {
            set_of_string.insert((*commands)[i]);
            offs++;
            char *new_command = strdup(((*commands)[i]).c_str());
            argv[offs] = new_command;
        }
    }
    return argv;
}

string get_custom_command(int rom_index, int cc_index, bool *overridden) {
    string res = "";
    bool override = false;

    vector<string> custom_cc_vec;
    string custom_cc_string;

    if (roms_list_struct.list[rom_index].custom_commands != nullptr) {
        custom_cc_vec = *(roms_list_struct.list[rom_index].custom_commands);
        custom_cc_string = custom_cc_vec.size() > cc_index ? custom_cc_vec[cc_index] : "";
    }

    vector<string> global_cc_vec;
    string global_cc_string;

    if (app_config_struct.custom_commands != nullptr) {
        global_cc_vec = *(app_config_struct.custom_commands);
        global_cc_string = global_cc_vec.size() > cc_index ? global_cc_vec[cc_index] : "";
    }

    if (!custom_cc_string.empty()) {
        if (custom_cc_string.compare(DISABLE_GLOBAL_VALUE)) {
            override = true;
            res = custom_cc_string;
        }
    } else if (!global_cc_string.empty()) {
        res = global_cc_string;
    }
    if (overridden != nullptr) {
        *overridden = override;
    }
    return res;
}

char *get_keyboard_hack_file(int index, bool *overridden) {
    char buff[FILENAME_MAX];   // was char[100]: a longer hackfile/palette path overflowed it
    buff[0] = 0;
    bool override = false;
    if (!is_memory_empty(roms_list_struct.list[index].keyboard_hack_file)) {
        if (strcmp(roms_list_struct.list[index].keyboard_hack_file, DISABLE_GLOBAL_VALUE)) {
            override = true;
            snprintf(buff, sizeof(buff), "%s", roms_list_struct.list[index].keyboard_hack_file);
        }
    } else if (!is_memory_empty(app_config_struct.keyboard_hack_file)) {
        snprintf(buff, sizeof(buff), "%s", app_config_struct.keyboard_hack_file);
    }
    if (overridden != nullptr) {
        *overridden = override;
    }
    return strdup(buff);
}

char *get_palette_file(int index, bool *overridden) {
    char buff[FILENAME_MAX];   // was char[100]: a longer hackfile/palette path overflowed it
    buff[0] = 0;
    bool override = false;
    if (!is_memory_empty(roms_list_struct.list[index].palette_file)) {
        if (strcmp(roms_list_struct.list[index].palette_file, DISABLE_GLOBAL_VALUE)) {
            override = true;
            snprintf(buff, sizeof(buff), "%s", roms_list_struct.list[index].palette_file);
        }
    } else if (!is_memory_empty(app_config_struct.palette_file)) {
        snprintf(buff, sizeof(buff), "%s", app_config_struct.palette_file);
    }
    if (overridden != nullptr) {
        *overridden = override;
    }
    return strdup(buff);
}

extern "C" void manage_screenshot_file(char *filename) {
    ostringstream message;
    if (exist_file(filename)) {
        vector<string> prefixes;

        // Only the name of the file: a game started from the command line has a full path (point 3 of the todo list)
        char *rom_file_name = get_file_name(roms_list_struct.list[gui_util_str.rom_index_selected].file_name);
        string prefix_file = remove_file_extension(rom_file_name);
        free(rom_file_name);
        prefixes.push_back(prefix_file);

        int index = find_roms_config_index(gui_util_str.rom_index_selected);
        if (index != -1) {
            // 3.0.5: a game of the database with no name (ini written by hand, or a name of blanks: the empty values are
            // not read) has only the prefix of the name of its file, above. Before, a std::string made from NULL closed
            // the app at the screenshot (the name of the list instead is the file name with its extension: "Game.bin.gif")
            const char *name = roms_configuration[index].game_name;
            if (!is_memory_blank(name)) {
                // was only ": / ? \" removed: with * " < > | the copy failed on Windows and the ROM file name was used
                prefix_file = remove_invalid_file_name_chars(name);
                prefixes.push_back(prefix_file);
            }
        }

        ostringstream final_file;
        bool copied = false;

        for (int q = prefixes.size() - 1; q >= 0; q--) {
            prefix_file = prefixes.at(q);
            ostringstream oss_complete_prefix;
            oss_complete_prefix << app_config_struct.resource_folder_absolute_path << "Images/Screenshots/" << prefix_file;
            final_file.str("");
            final_file.clear();
            final_file << oss_complete_prefix.str() << ".gif";
            int i = 0;
            while (exist_file(final_file.str().c_str())) {
                i++;
                final_file.str("");
                final_file.clear();
                final_file << oss_complete_prefix.str() << "_" << i << ".gif";
            }
            if (copy_file(filename, final_file.str())) {
                copied = true;
                break;
            }
        }
        if (copied) {
            if (remove(filename) != 0) {
                message << "Unable to delete file " << filename;
            } else {
                string ss = final_file.str();
                std::string base_filename;
#ifdef WIN32
                base_filename = ss.substr(ss.find_last_of("/\\") + 1);
#else
                base_filename = ss.substr(ss.find_last_of("/") + 1);
#endif
                message << "Created screenshot " << base_filename;
            }
        } else {
            message << "Unable to copy " << filename << " to screenshot folder";
        }
    } else {
        message << "Gif file " << filename << " not found";
    }
    custom_show_message(message.str());
}

#define JZINTV_MOUSE_COMMAND "--enable-mouse"

// 3.0.1 (on Android a bad cfg file stopped the game with no explanation): what jzintv writes on stderr while it
// reads its configuration (cfg_init, whose errors bring the game back to the list) is kept for the popup of the app.
// jzintv.c calls jzintvimgui_stderr_capture(1) before cfg_init and (0) after it. The lines still go where they went:
// Android, through its pipes to logcat and jzintv.log (plat_android_stdio.cpp); Windows and Linux, stderr goes to a pipe
// for that moment and its text is written to the real stderr at once after it (the console sees it as before; the pipe
// holds 64 KB, the errors of a configuration are a few lines). The Switch keeps nothing (no pipes in its C library).
static string captured_stderr;

#if defined(__ANDROID__)
void android_stdio_capture(bool on, std::string *captured); // plat_android_stdio.cpp
#elif !defined(__SWITCH__)
#ifdef WIN32
#include <io.h>
#include <fcntl.h>
#define capture_pipe(fds) _pipe(fds, 65536, _O_BINARY)
#define capture_dup _dup
#define capture_dup2 _dup2
#define capture_read _read
#define capture_close _close
#define capture_fileno _fileno
#else
#include <fcntl.h>
#include <unistd.h>
#define capture_pipe(fds) pipe(fds)
#define capture_dup dup
#define capture_dup2 dup2
#define capture_read read
#define capture_close close
#define capture_fileno fileno
#endif
static int capture_saved_fd = -1; // the real stderr while it goes to the pipe
static int capture_read_fd = -1;
static void stderr_capture_at_exit();
#endif

extern "C" void jzintvimgui_stderr_capture(int on) {
#if defined(__ANDROID__)
    android_stdio_capture(on != 0, &captured_stderr);
#elif !defined(__SWITCH__)
    fflush(stderr);
    if (on) {
        static bool at_exit_set = false;
        if (!at_exit_set) {
            at_exit_set = true;
            atexit(stderr_capture_at_exit);
        }
        captured_stderr.clear();
        int fds[2];
        if (capture_read_fd >= 0 || capture_pipe(fds) != 0) {
            return;
        }
#ifndef WIN32
        // never blocks: past 64 KB the rest would be lost instead of stopping jzintv
        fcntl(fds[1], F_SETFL, fcntl(fds[1], F_GETFL) | O_NONBLOCK);
#endif
        capture_saved_fd = capture_dup(capture_fileno(stderr));
        if (capture_saved_fd < 0 || capture_dup2(fds[1], capture_fileno(stderr)) < 0) {
            if (capture_saved_fd >= 0) {
                capture_close(capture_saved_fd);
                capture_saved_fd = -1;
            }
            capture_close(fds[0]);
            capture_close(fds[1]);
            return;
        }
        capture_close(fds[1]);
        capture_read_fd = fds[0];
    } else if (capture_read_fd >= 0) {
        capture_dup2(capture_saved_fd, capture_fileno(stderr)); // the pipe has no more writers: its reads end
        capture_close(capture_saved_fd);
        capture_saved_fd = -1;
        char buf[1024];
        int n;
        while ((n = capture_read(capture_read_fd, buf, sizeof(buf))) > 0) {
            captured_stderr.append(buf, n);
        }
        capture_close(capture_read_fd);
        capture_read_fd = -1;
        fwrite(captured_stderr.data(), 1, captured_stderr.size(), stderr);
        fflush(stderr);
    }
#endif
}

#if !defined(__ANDROID__) && !defined(__SWITCH__)
// 3.0.5: some errors inside cfg_init make jzintv call exit() (a window that cannot be made, a wrong option of a
// joystick such as --js0a=foo...) while the capture is on: its text stayed in the pipe and the app ended with no
// explanation (before 3.0.1 the line was on stderr). Registered with atexit at the first capture: at the exit of the
// app, a capture still on is closed, its text goes to the real stderr
static void stderr_capture_at_exit() {
    if (capture_read_fd >= 0) {
        jzintvimgui_stderr_capture(0);
    }
}
#endif

// The last lines of a text (at most max_lines lines and about max_chars characters)
static string last_lines(const string &text, int max_lines, size_t max_chars) {
    string t = text;
    t.erase(t.find_last_not_of(" \t\r\n") + 1);
    size_t start = t.size();
    int lines = 0;
    while (start > 0 && lines < max_lines && t.size() - start < max_chars) {
        const size_t nl = t.rfind('\n', start - 1);
        start = nl == string::npos ? 0 : nl + 1;
        lines++;
        if (nl == string::npos) {
            break;
        }
        start = nl;
    }
    if (start < t.size() && t[start] == '\n') {
        start++;
    }
    return t.substr(start);
}

// 3.0.1: the .cfg next to the ROM (same name) asks for the flash memory of the JLP ("jlpflash = <n>" with n > 0, in its
// [vars]): the game saves there (e.g. its high scores). Without --jlp-savegame jzintv keeps that
// memory only until the game ends.
static bool cfg_asks_for_jlp_flash(const string &rom_path) {
    const string cfg = remove_file_extension(rom_path) + ".cfg";
    FILE *f = fopen(cfg.c_str(), "r");
    if (f == nullptr) {
        return false;
    }
    bool res = false;
    char line[512];
    while (!res && fgets(line, sizeof(line), f) != nullptr) {
        string l = line;
        const size_t eq = l.find('=');
        if (eq == string::npos) {
            continue;
        }
        string key = l.substr(0, eq);
        string value = l.substr(eq + 1);
        trim(key);
        trim(value);
        std::transform(key.begin(), key.end(), key.begin(), ::tolower);
        res = key == "jlpflash" && atoi(value.c_str()) > 0;
    }
    fclose(f);
    return res;
}

bool start_emulation(int index) {
    std::cout << "\n\nEmulation requested with patameters:" << std::endl;
    custom_emulation_paused = false;
    // 3.0.4: emptied here too. jzintv empties it when it starts capturing, just before its configuration: a game that
    // stopped before that point (e.g. "-h" among the parameters) showed in its popup the messages of the previous game
    captured_stderr.clear();
    vector<string> commands;
    bool launch = true;

    bool pres = true;

    find_bios_again(index); // 3.0.6: a BIOS copied into the roms folder after the list was read
    char *execBinFileName = roms_list_struct.list[index].use_tutorvision_exec ? roms_list_struct.tutorvision_exec_bin_file_name : roms_list_struct.exec_bin_file_name;
    char *gromBinFileName = roms_list_struct.list[index].use_tutorvision_grom ? roms_list_struct.tutorvision_grom_bin_file_name : roms_list_struct.grom_bin_file_name;

    if (is_memory_empty(execBinFileName)) {
        ADD_POPUP("Bios not found", "Bios exec.bin not found or found with wrong crc32");
        pres = false;
    } else {
        pres &= check_file_presence("Bios not found", execBinFileName);
    }
    if (is_memory_empty(gromBinFileName)) {
        ADD_POPUP("Bios not found", "Bios grom.bin not found or found with wrong crc32");
        pres = false;
    } else {
        pres &= check_file_presence("Bios not found", gromBinFileName);
    }

    pres &= check_file_presence("Rom not found", roms_list_struct.list[index].file_name);
    if (!pres) {
        return false;
    }

    ADD_JZINTV_COMMAND(&commands, "jzintv", false, "", false);
    // jzintv loads a LUIGI file only with --locutus: it doesn't know the extension and looks for "<name>.luigi.bin"...
    // (B10, 2026-11-13; before, "Emulation error")
    if (has_luigi_extension(roms_list_struct.list[index].file_name)) {
        ADD_JZINTV_COMMAND(&commands, "--locutus", false, "", false);
        Log(LOG_INFO) << "LUIGI file: --locutus";
    }
    if (roms_list_struct.list[index].use_tutorvision_gram) {
        ADD_JZINTV_COMMAND(&commands, "-G2", false, "", false);
    }
    ADD_JZINTV_COMMAND(&commands, "-p", app_config_struct.use_external_jzintv, app_config_struct.roms_folder_absolute_path, true);
    ADD_JZINTV_COMMAND(&commands, "-e", app_config_struct.use_external_jzintv, app_config_struct.roms_folder_absolute_path << execBinFileName, true);
    ADD_JZINTV_COMMAND(&commands, "-g", app_config_struct.use_external_jzintv, app_config_struct.roms_folder_absolute_path << gromBinFileName, true);

    ostringstream resolutionOss;
    resolutionOss << "-z" << app_config_struct.jzintv_resolution_index;
    Log(LOG_INFO) << "Combo resolution argument: -z" << app_config_struct.jzintv_resolution_index;

    if (app_config_struct.jzintv_fullscreen) {
        ADD_JZINTV_COMMAND(&commands, "--fullscreen", false, "", false);
    }

    // The ROM: in the roms folder, or anywhere for a game started from the command line (get_rom_path())
    ADD_JZINTV_COMMAND(&commands, "", false, get_rom_path(index), true);

    bool ecs_tape_auto = roms_list_struct.list[index].ecs_tape_name_auto;
    bool jlp_save_file_auto = roms_list_struct.list[index].jlp_save_file_auto;
    uint32_t crc32 = roms_list_struct.list[index].crc32;
    string gameName = roms_list_struct.list[index].game_name;
    char *data;
    ostringstream msg;

    if (index < roms_list_struct.total_roms_num && launch) {
        bool found_mouse_command = false;
        bool found_jlp_command = false; // --jlp-savegame written by the user in the parameters (3.0.1)

        // Custom commands
        for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
            string cc = get_custom_command(index, i, nullptr);
            if (!cc.compare(JZINTV_MOUSE_COMMAND)) {
                found_mouse_command = true;
            }
            if (!cc.empty()) {
                if (startsWith(cc.c_str(), "-z")) {
                    resolutionOss.str("");
                    resolutionOss.clear();
                    resolutionOss << cc;
                    Log(LOG_INFO) << "Custom command - Actual resolution argument: " << cc;
                } else if (startsWith(cc.c_str(), "--ecs-tape")) {
                    if (!ecs_tape_auto) {
                        const vector<std::string> &vec = split(cc.c_str(), "=", true);
                        ostringstream oss_command;
                        ostringstream oss_folder;
                        oss_command << "--ecs-tape=";
                        oss_folder << app_config_struct.resource_folder_absolute_path << "Ecs/";
                        create_folder(oss_folder.str());
                        oss_command << oss_folder.str();
                        if (vec.size() < 2) {
                            ADD_POPUP("Command invalid", "Ecs tape command invalid:\n\n" << cc);
                            return false;
                        }
                        oss_command << vec[1];
                        msg << "\nEcs tape file: " << vec[1] << "\n";
                        Log(LOG_INFO) << "Ecs tape command:" << oss_command.str();
                        ADD_JZINTV_COMMAND(&commands, oss_command.str().c_str(), false, "" , false);
                    } else {
                        Log(LOG_INFO) << "Skipped custom Ecs tape command:" << cc;
                    }
                } else if (startsWith(cc.c_str(), "--jlp-savegame")) {
                    found_jlp_command = true;
                    if (!jlp_save_file_auto) {
                        const vector<std::string> &vec = split(cc.c_str(), "=", true);
                        ostringstream oss_command;
                        ostringstream oss_folder;
                        oss_command << "--jlp-savegame=";
                        oss_folder << app_config_struct.resource_folder_absolute_path << "Jlp/";
                        create_folder(oss_folder.str());
                        oss_command << oss_folder.str();
                        if (vec.size() < 2) {
                            ADD_POPUP("Command invalid", "Jlp save command invalid:\n\n" << cc);
                            return false;
                        }
                        oss_command << vec[1];
                        msg << "\nJlp save file:" << vec[1] << "\n";
                        Log(LOG_INFO) << "Jlp save command:" << oss_command.str();
                        ADD_JZINTV_COMMAND(&commands, oss_command.str().c_str(), false, "" , false);
                    } else {
                        Log(LOG_INFO) << "Skipped custom Jlp save command:" << cc;
                    }
                } else {
                    ADD_JZINTV_COMMAND(&commands, cc.c_str(), false, "" , false);
                }
            }
        }

        std::replace(gameName.begin(), gameName.end(), '\'', '_');
        std::replace(gameName.begin(), gameName.end(), ':', '_');
        std::replace(gameName.begin(), gameName.end(), ';', '_');
        std::replace(gameName.begin(), gameName.end(), ',', '_');
        std::replace(gameName.begin(), gameName.end(), '/', '_');
        std::replace(gameName.begin(), gameName.end(), '\?', '_');
        std::replace(gameName.begin(), gameName.end(), '\\', '_');
        std::replace(gameName.begin(), gameName.end(), ' ', '_');

        if (ecs_tape_auto) {
            ostringstream oss_command;
            ostringstream oss_folder;
            oss_command << "--ecs-tape=";
            oss_folder << app_config_struct.resource_folder_absolute_path << "Ecs/";
            create_folder(oss_folder.str());
            ostringstream oss_file;
            switch (crc32) {
                case 0xCE8FC699:
                    // Game Factory
                    oss_file << "ecs_tape_no.ecs";
                    break;
                case 0xEE5F1BE2:
                    // Jetsons' Ways with Words, The
                    oss_file << "ecs_tape_jwww.ecs";
                    break;
                case 0xBE4D7996:
                case 0x3207B408:
                    // Super NFL Football
                    oss_file << "ecs_tape_0w.ecs";
                    break;
                case 0xC2063C08:
                    // World Series Major League Baseball
                    oss_file << "ecs_tape_wmlb.ecs";
                    break;
                default:
                    oss_file << "ecs_tape_" << gameName.substr(0, 4) << ".ecs";
            }
            oss_command << for_external_jzintv(get_formatted_path(oss_folder.str().c_str(), true) + oss_file.str());
            msg << "\nEcs tape file: " << oss_file.str() << "\n";
            Log(LOG_INFO) << "Automatic Ecs tape command:" << oss_command.str();
            ADD_JZINTV_COMMAND(&commands, oss_command.str().c_str(), false, "" , false);
        }
        // 3.0.1: also when the box "Save JLP (automatic name)" is off, if the .cfg of the game asks for the flash of the
        // JLP and the user wrote no --jlp-savegame (before, it had to be written by hand in the parameters)
        if (!jlp_save_file_auto && !found_jlp_command && cfg_asks_for_jlp_flash(get_rom_path(index))) {
            Log(LOG_INFO) << "The .cfg of the game asks for the flash of the JLP: automatic Jlp save";
            jlp_save_file_auto = true;
        }
        if (jlp_save_file_auto) {
            ostringstream oss_command;
            ostringstream oss_folder;
            oss_command << "--jlp-savegame=";
            oss_folder << app_config_struct.resource_folder_absolute_path << "Jlp/";
            create_folder(oss_folder.str());
            ostringstream oss_file;
            oss_file << "jlp_" << gameName << ".jlp";
            oss_command << for_external_jzintv(get_formatted_path(oss_folder.str().c_str(), true) + oss_file.str());
            msg << "\nJlp save file: " << oss_file.str() << "\n";
            Log(LOG_INFO) << "Automatic Jlp save command:" << oss_command.str();
            ADD_JZINTV_COMMAND(&commands, oss_command.str().c_str(), false, "" , false);
        }
        if (msg.str().length() > 0) {
            string trimmed = msg.str().c_str();
            trim(trimmed);
            custom_show_message(trimmed);
        }

        // Save states (F2/F3, SAVE/LOAD buttons): resources/Saves/<CRC32 of the ROM>.sav on every platform (next to
        // the ROM, as jzintv does by default, the folder may not be writable, e.g. an Android SD card)
        {
            const string saves_folder = get_saves_folder();
            create_folder(saves_folder);
#ifdef WIN32
            _putenv_s("JZINTV_SAVEDIR", saves_folder.c_str());
#else
            setenv("JZINTV_SAVEDIR", saves_folder.c_str(), 1);
#endif
            Log(LOG_INFO) << "Save states folder:" << saves_folder;
        }

        char *resolution_arg = get_forced_resolution_argument();
        if (resolution_arg != nullptr) {
            Log(LOG_INFO) << "Using forced platform resolution argument: " << resolution_arg;
            resolutionOss.str("");
            resolutionOss.clear();
            resolutionOss << resolution_arg;
            free(resolution_arg);
        }

        ADD_JZINTV_COMMAND(&commands, resolutionOss.str().c_str(), false, "" , false);

        if (app_config_struct.mobile_mode && app_config_struct.mobile_show_controls && !found_mouse_command) {
            app_config_struct.consume_mouse_events_only_for_simulate_controls = true;
            ADD_JZINTV_COMMAND(&commands, JZINTV_MOUSE_COMMAND, false, "", false);
        }

        // Keyboard hack file
        data = get_keyboard_hack_file(index, nullptr);
        if (!is_memory_empty(data)) {
            char file_hack[FILENAME_MAX];
            snprintf(file_hack, sizeof(file_hack), "%sConfigs/%s", app_config_struct.resource_folder_absolute_path, data);
            if (!exist_file(file_hack)) {
                ADD_POPUP("File not found", "Cannot find specified hack file:\n\n" << file_hack << "\n\nCheck resources path or fix property file.");
                return false;
            }
            ADD_JZINTV_COMMAND(&commands, "--kbdhackfile=", false, file_hack, true);
        }
        free(data);

        // Palette file
        data = get_palette_file(index, nullptr);
        if (!is_memory_empty(data)) {
            char file_palette[FILENAME_MAX];
            snprintf(file_palette, sizeof(file_palette), "%sConfigs/%s", app_config_struct.resource_folder_absolute_path, data);
            if (!exist_file(file_palette)) {
                ADD_POPUP("File not found", "Cannot find specified palette file:\n\n" << file_palette << "\n\nCheck resources path or fix property file.");
                return false;
            }
            ADD_JZINTV_COMMAND(&commands, "--gfx-palette=", false, file_palette, true);
        }
        free(data);
    }

    if (launch) {
        std::cout << "Starting...\n" << std::endl;
        int argc;
        char **argv = convert_to_argv_argc(&commands, &argc);

        if (app_config_struct.use_external_jzintv) {
            string external_jzintv_complete_filename = app_config_struct.root_folder_for_configuration;
#ifdef WIN32
            external_jzintv_complete_filename.append("jzintv.exe");
#else
            external_jzintv_complete_filename.append("jzintv");
#endif
            if (!exist_file(external_jzintv_complete_filename.c_str())) {
                ADD_POPUP("File not found", "Cannot find external jzIntv:\n\n" << external_jzintv_complete_filename << "\n\n");
                return false;
            }
            string external_jzintv_quoted_filename = for_external_jzintv(get_formatted_path(external_jzintv_complete_filename.c_str()));
            string external_jzintv_command = external_jzintv_quoted_filename.c_str();
            for (int i=1; i < argc; i++) {
                external_jzintv_command.append(" ");
                external_jzintv_command.append(argv[i]);
            }
#ifdef WIN32
            // "cmd /c" removes the first and the last quote of the command: a pair more around it, or the quotes of the
            // paths would not match
            external_jzintv_command = "\"" + external_jzintv_command + "\"";
#endif
            system(external_jzintv_command.c_str());

        } else {
            // Title of the window of the game (seen on the desktop): the name of the game in the list (point 14)
            snprintf(jzintvimgui_window_title, sizeof(jzintvimgui_window_title), "jzIntvImGui %s - %s", VERSION, gameName.c_str());
            resume_game_starting(index);
            if (-10 == jzintv_entry_point(argc, argv)) {
                // 3.0.1: the reason written by jzintv (before: "Check console window for details", and Android has no
                // console)
                const string reason = last_lines(captured_stderr, 12, 1500);
                ostringstream text;
                text << "The game could not start.";
                if (!reason.empty()) {
                    text << "\n\njzIntv says:\n" << reason;
                }
#ifdef __ANDROID__
                text << "\n\nAll the messages of jzIntv are in the file jzintv.log, in the folder jzIntvImGui.";
#elif !defined(__SWITCH__)
                text << "\n\nAll the messages of jzIntv are in the console of the program.";
#endif
                ADD_POPUP("Emulation error", text.str());
            }
        }
        for (int i = 0; i < argc; i++) {
            free(argv[i]);
        }
        free(argv);
    }
    return true;
}

static int init_gui() {
    char title[64];
    snprintf(title, sizeof(title), "%s %s", "jzIntvImGui", VERSION);
    if (-1 ==
        setup_window(app_config_struct.window_width, app_config_struct.window_height, app_config_struct.window_maximized, title)) {
        return -1;
    }

    // Setup style
    add_style();
    load_images(&app_config_struct);
    return 0;
}

static void reset_all_millis() {
    gui_util_str.last_key_released_millis = 0;
    gui_util_str.last_rom_index_millis = 0;
    gui_util_str.last_roms_checked_millis = 0;
}

void suspend_gui() {
    clear_general_textures();
    clear_roms_textures(&roms_list_struct);
    reset_all_millis();
    reset_main_window_before_game(); // 3.0.4: the times and windows of the list too (main_window.cpp)
    gui_util_str.roms_list_scrollable.window = nullptr;
    gui_util_str.description_scrollable.window = nullptr;
    gui_util_str.options_scrollable.window = nullptr;
    gui_util_str.options_sub_scrollable.window = nullptr;
    gui_util_str.options_desc_scrollable.window = nullptr;
    clean(BEFORE_EMULATION);
}

void resume_gui() {
    clean(AFTER_EMULATION);
    init_gui();
}

// Called between two frames when the font size or the font file has changed in the options.
// Dear ImGui >= 1.92 has dynamic fonts: the size is just style.FontSizeBase and fonts can be added/removed at any
// time. Before (Dear ImGui 1.84) the window and the Dear ImGui context were destroyed and created again
// (suspend_gui() + resume_gui()), and sometimes a restart was needed to really see the new font.
void refresh_for_font_change() {
    if (custom_font != nullptr) {
        ImGui::GetIO().Fonts->RemoveFont(custom_font);
    }
    custom_font = nullptr;
    app_config_struct.custom_font_loaded = false;
    font_size = app_config_struct.font_size;
    gui_util_str.reference_window_width = gui_util_str.act_window_width;
    gui_util_str.reference_window_height = gui_util_str.act_window_height;
    app_config_struct.window_width = gui_util_str.act_window_width;
    app_config_struct.window_height = gui_util_str.act_window_height;
    Log(LOG_INFO) << "Font data changed, setting reference size: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
    // Dear ImGui 1.93 writes the current font size back into style.FontSizeBase, so a new value set between two
    // frames is lost: _NextFrameFontSizeBase is applied by the next NewFrame() (same as the "FontSizeBase" slider
    // of Dear ImGui's demo; their comment: "Temporary hack until we finish remaining work").
    ImGui::GetStyle().FontSizeBase = (float) app_config_struct.font_size;
    ImGui::GetStyle()._NextFrameFontSizeBase = (float) app_config_struct.font_size;
    load_custom_font();
}

void Push_buttons_size(bool original) {
    ImGuiStyle &style = ImGui::GetStyle();
    ImGuiContext &g = *GImGui;
    ImVec2 old_fp = style.FramePadding;
    style.FramePadding.y = ((original ? app_config_struct.buttons_size : gui_util_str.backup.app_flags.buttons_size) - g.FontSize) / 2;
    frame_padding = old_fp;
}

void Pop_buttons_size() {
    ImGuiStyle &style = ImGui::GetStyle();
    style.FramePadding = frame_padding;
}

void free_popup() {
    if (popup != nullptr) {
        delete popup;
    }
    popup = nullptr;
}

int find_roms_config_index(int index) {
    uint32_t crc32 = roms_list_struct.list[index].crc32;
    for (int i = 0; i < app_config_struct.num_valid_crc32s; i++) {
        uint32_t act_crc32 = roms_configuration[i].crc32;
        if (crc32 == act_crc32) {
            return i;
        }
    }
    return -1;
}

// 3.0.6: a BIOS the game "index" needs (exec.bin and grom.bin, or those of the Tutorvision) that was not in the roms folder
// when the list was read is looked for again there (only the roms folder, as load_roms(); the list is not read again).
// Before, a BIOS copied into the roms folder with the app already open was found only at the next start or reading of the
// list ("Bios not found"). False if nothing was missing
#define BIOS_MAX_BYTES (64 * 1024) // the largest BIOS, ecs.bin, is 24 KB
bool find_bios_again(int index) {
    const rom_config_struct_t &rom = roms_list_struct.list[index];
    const char *exec_name = rom.use_tutorvision_exec ? roms_list_struct.tutorvision_exec_bin_file_name : roms_list_struct.exec_bin_file_name;
    const char *grom_name = rom.use_tutorvision_grom ? roms_list_struct.tutorvision_grom_bin_file_name : roms_list_struct.grom_bin_file_name;
    const int exec_status = rom.use_tutorvision_exec ? roms_list_struct.tutorvisionExecBinStatus : roms_list_struct.execBinStatus;
    const int grom_status = rom.use_tutorvision_grom ? roms_list_struct.tutorvisionGromBinStatus : roms_list_struct.gromBinStatus;
    if (!is_memory_empty(exec_name) && !is_memory_empty(grom_name) && exec_status != 0 && grom_status != 0) {
        return false;
    }
    if (roms_list_struct.folder == nullptr) {
        return false;
    }
    DIR *dir = opendir(roms_list_struct.folder);
    if (dir == nullptr) {
        return false;
    }
    // As at the start of load_roms() (and the names too: a name of the roms folder of before stays otherwise)
    roms_list_struct.execBinStatus = 0;
    roms_list_struct.gromBinStatus = 0;
    roms_list_struct.tutorvisionExecBinStatus = 0;
    roms_list_struct.tutorvisionGromBinStatus = 0;
    roms_list_struct.ecsBinStatus = 0;
    roms_list_struct.exec_bin_file_name[0] = '\0';
    roms_list_struct.grom_bin_file_name[0] = '\0';
    roms_list_struct.tutorvision_exec_bin_file_name[0] = '\0';
    roms_list_struct.tutorvision_grom_bin_file_name[0] = '\0';
    roms_list_struct.ecs_bin_file_name[0] = '\0';
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        const size_t name_len = strlen(entry->d_name);
        // The BIOS have an extension of 4 chars, as in load_roms()
        if (name_len < 4 || entry->d_name[name_len - 4] != '.' || is_folder_entry(roms_list_struct.folder, entry)) {
            continue;
        }
        char complete_filename[FILENAME_MAX];
        snprintf(complete_filename, sizeof(complete_filename), "%s/%s", roms_list_struct.folder, entry->d_name);
        // Not the larger files (a game of another system, a video...): read byte by byte at every start of a game while
        // a BIOS is missing, with the program waiting (no loading screen here)
        struct stat st;
        if (stat(complete_filename, &st) != 0 || st.st_size > BIOS_MAX_BYTES) {
            continue;
        }
        note_bios_file(&roms_list_struct, &app_config_struct, entry->d_name, file_crc32(complete_filename));
    }
    closedir(dir);
    Log(LOG_INFO) << "BIOS looked for again in " << roms_list_struct.folder << ": exec.bin '" << roms_list_struct.exec_bin_file_name
                  << "', grom.bin '" << roms_list_struct.grom_bin_file_name << "'";
    return true;
}

void update_roms_list() {
    bool hide_unavailable = app_config_struct.hide_unavailable_roms;
    free_roms_list(&roms_list_struct);
    roms_list_struct.folder = strdup(app_config_struct.roms_folder_absolute_path);
    // 3.0.6: a filter without games (a folder not there now, "Include subfolders" off) shows all the games
    // (roms_list_struct.subfolder_filter), but the choice is kept: the roms folder may be out of reach only for a while (a
    // card not mounted yet, Android before its permission), and the games come back with the folder
    load_roms(&app_config_struct, &roms_list_struct, roms_configuration, hide_unavailable, app_config_struct.roms_subfolder_filter);
}

static int check_last_key_released(int key) {
    int res = key;
    long millis = get_act_millis();
    if (gui_util_str.last_key_released == key) {
        if (millis - gui_util_str.last_key_released_millis < 20) {
            res = 0;
        }
    }
    gui_util_str.last_key_released = key;
    gui_util_str.last_key_released_millis = millis;

    return res;
}

int get_key_pressed() {
    // return values:
    // 0:None
    // 1:right
    // 2:left
    // 3:down
    // 4:up
    // 5:select
    // 6:change_image
    // 7:scroll_page_down
    // 8:scroll_page_up
    // 9:search_by_letter
    // 10:options
    // 11:previous tab (3.0.1)
    ImGuiIO &io = ImGui::GetIO();
    // Game controllers too, on every platform (the SDL2 backend gives every controller to Dear ImGui, point 12 of
    // the todo list): D-pad or left stick = arrows (Switch todo S2), A = Enter, R = Tab and L = Shift+Tab (the next and
    // the previous tab: Screenshots/Boxes, Switch todo S1; before 3.0.1 L was the next tab too). "A" is the button that
    // activates in Dear ImGui: Nintendo A on the Switch (see
    // ConfigNavSwapGamepadButtons in plat_switch.cpp), Xbox A / PlayStation Cross elsewhere.
    ImGuiKey gamepad_activate = io.ConfigNavSwapGamepadButtons ? ImGuiKey_GamepadFaceRight : ImGuiKey_GamepadFaceDown;
    // Enter / A launch the game when RELEASED, only if they were also PRESSED in the list: A that activates a button
    // of the "Options" window (Save, Cancel) closes it when pressed, and its release launched the selected game too
    static bool select_pressed_in_list = false;
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(gamepad_activate, false)) {
        select_pressed_in_list = !gui_util_str.show_config_window;
    }
    // Shift+Tab (3.0.1): Shift as it was when Tab went down. The tab changes when Tab comes up, and a Shift lifted
    // together with it may already be up in that frame (the input queue of Dear ImGui gives one change of a key per frame)
    static bool tab_with_shift = false;
    if (ImGui::IsKeyPressed(ImGuiKey_Tab, false)) {
        tab_with_shift = io.KeyShift;
    }
    if (!gui_util_str.show_config_window && (ImGui::IsKeyPressed(ImGuiKey_RightArrow) ||
                                             ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight) ||
                                             ImGui::IsKeyPressed(ImGuiKey_GamepadLStickRight))) {
        return 1;
    } else if (!gui_util_str.show_config_window && (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadLStickLeft))) {
        return 2;
    } else if (!gui_util_str.show_config_window && (ImGui::IsKeyPressed(ImGuiKey_DownArrow) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown))) {
        return 3;
    } else if (!gui_util_str.show_config_window && (ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) ||
                                                    ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp))) {
        return 4;
    } else if (!gui_util_str.show_config_window && select_pressed_in_list &&
               (ImGui::IsKeyReleased(ImGuiKey_Enter) || ImGui::IsKeyReleased(gamepad_activate))) {
        select_pressed_in_list = false;
        return check_last_key_released(5);
    } else if ((ImGui::IsKeyReleased(ImGuiKey_Tab) && tab_with_shift) || ImGui::IsKeyReleased(ImGuiKey_GamepadL1)) {
        return check_last_key_released(TAB_BACK_KEY_INDEX);
    } else if (ImGui::IsKeyReleased(ImGuiKey_Tab) || ImGui::IsKeyReleased(ImGuiKey_GamepadR1)) {
        return check_last_key_released(TAB_KEY_INDEX);
    } else if (!gui_util_str.show_config_window && (ImGui::IsKeyReleased(ImGuiKey_GamepadStart)
#ifdef __ANDROID__
                                                    || ImGui::IsKeyReleased(ImGuiKey_Menu)
#endif
                                                    )) {
        // Start (+ on the Switch) opens the "Options" window; on Android the Menu key too (3.0.1: a TV remote seen as
        // a keyboard, see plat_android.cpp; before, its Menu key did nothing)
        return check_last_key_released(OPTIONS_KEY_INDEX);
    } else if (!gui_util_str.show_config_window && ImGui::IsKeyReleased(ImGuiKey_GamepadFaceUp)) {
        // 3.0.6: the top button of a game controller (Xbox Y, Nintendo X, PlayStation triangle): the next entry of the
        // combo box of the subfolders of the list, round. Not the left one too: it is the "menu" of the navigation of Dear
        // ImGui (held, the list of its windows)
        return check_last_key_released(FILTER_NEXT_KEY_INDEX);
    } else if (!gui_util_str.show_config_window && ImGui::IsKeyPressed(ImGuiKey_PageDown)) {
        return 7;
    } else if (!gui_util_str.show_config_window && ImGui::IsKeyPressed(ImGuiKey_PageUp)) {
        return 8;
    } else if (!gui_util_str.show_config_window && io.InputQueueCharacters.Size > 0) {
        return 9;
    }
#ifdef __SWITCH__
    else if (!gui_util_str.show_config_window && get_switch_key_char() != 0) {
        return 9; // the key of a letter or digit of a USB keyboard (no text on the Switch, see get_switch_key_char)
    }
#endif
    return 0;
}

static void get_size() {
    get_window_size(&(gui_util_str.act_window_width), &(gui_util_str.act_window_height));
    gui_util_str.portrait = gui_util_str.act_window_width < gui_util_str.act_window_height;
    if (app_config_struct.mobile_mode) {
        // If we have navigation bar, two different window size are found, we need the larger
        if (gui_util_str.portrait) {
            if (gui_util_str.act_window_height != gui_util_str.mobile_major_size ||
                gui_util_str.act_window_width != gui_util_str.mobile_minor_size) {
                if (gui_util_str.mobile_major_size > 0) {
                    Log(LOG_INFO) << "Forcing computation from " << gui_util_str.act_window_width << "x" << gui_util_str.act_window_height << " to " << gui_util_str.mobile_minor_size << "x" << gui_util_str.mobile_major_size;
                }
            }
            if (gui_util_str.act_window_height > gui_util_str.mobile_major_size) {
                gui_util_str.mobile_major_size = gui_util_str.act_window_height;
            }
            if (gui_util_str.act_window_width > gui_util_str.mobile_minor_size) {
                gui_util_str.mobile_minor_size = gui_util_str.act_window_width;
            }
            gui_util_str.act_window_width = gui_util_str.mobile_minor_size;
            gui_util_str.act_window_height = gui_util_str.mobile_major_size;
        } else {
            if (gui_util_str.act_window_width != gui_util_str.mobile_major_size ||
                gui_util_str.act_window_height != gui_util_str.mobile_minor_size) {
                if (gui_util_str.mobile_major_size > 0) {
                    Log(LOG_INFO) << "Forcing computation from " << gui_util_str.act_window_width << "x" << gui_util_str.act_window_height << " to " << gui_util_str.mobile_major_size << "x" << gui_util_str.mobile_minor_size;
                }
            }
            if (gui_util_str.act_window_width > gui_util_str.mobile_major_size) {
                gui_util_str.mobile_major_size = gui_util_str.act_window_width;
            }
            if (gui_util_str.act_window_height > gui_util_str.mobile_minor_size) {
                gui_util_str.mobile_minor_size = gui_util_str.act_window_height;
            }
            gui_util_str.act_window_height = gui_util_str.mobile_minor_size;
            gui_util_str.act_window_width = gui_util_str.mobile_major_size;
        }
    }
}

void get_gap_pixels(int *l, int *r, int *t, int *b) {
    int left_gap_pixels = 0;
    int right_gap_pixels = 0;
    int top_gap_pixels = 0;
    int bottom_gap_pixels = 0;
    if (app_config_struct.mobile_mode) {
        // The app draws on the whole screen (point 9 of the todo list): the GUI stays out of the band of the camera hole
        // (added to the gap of the options, as when Android left that band out) and of the rounded corners, on the sides it
        // already moves away from (top and bottom in portrait, left and right in landscape). Index: left, top, right, bottom
        int hole[4] = {0, 0, 0, 0};
        int corner[4] = {0, 0, 0, 0};
#ifdef __ANDROID__
        get_screen_edges(hole, corner);
#endif
        if (gui_util_str.portrait) {
            top_gap_pixels = max(get_pixel_percentage(gui_util_str.act_window_height, app_config_struct.mobile_portrait_top_gap_percentage) + hole[1], corner[1]);
            bottom_gap_pixels = max(get_pixel_percentage(gui_util_str.act_window_height, app_config_struct.mobile_portrait_bottom_gap_percentage) + hole[3], corner[3]);
            gui_util_str.left_gap_pixels = 0;
        } else {
            left_gap_pixels = max(get_pixel_percentage(gui_util_str.act_window_width, app_config_struct.mobile_landscape_left_gap_percentage) + hole[0], corner[0]);
            right_gap_pixels = max(get_pixel_percentage(gui_util_str.act_window_width, app_config_struct.mobile_landscape_right_gap_percentage) + hole[2], corner[2]);
            gui_util_str.left_gap_pixels = left_gap_pixels;
        }
    }
    *l = left_gap_pixels;
    *r = right_gap_pixels;
    *t = top_gap_pixels;
    *b = bottom_gap_pixels;
}

extern long start_millis;
static int start_gui() {
    if (-1 == init_gui()) {
        return -1;
    }

    /////////////////////////////////////////////////////////
    ///////////// Start jzintvGui ///////////////////////////
    /////////////////////////////////////////////////////////
    // Zeroes and an empty list. Was memset(): undefined on a struct with a std::vector (it worked only while the vector
    // was empty, made of null pointers)
    roms_list_struct = roms_list_struct_t{};

    // Main loop
    while (true) {
        bool refresh_for_text = false;
        bool exit;
        check_for_special_event(&exit, &app_config_struct);
        if (exit) {
            save_config_file();
            break;
        }
        get_size();
        if (gui_util_str.reference_window_width == -1) {
            // Very first iteration
            gui_util_str.reference_window_width = gui_util_str.act_window_width;
            gui_util_str.reference_window_height = gui_util_str.act_window_height;
            Log(LOG_INFO) << "Initial reference size: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
        }
        manage_new_frame();
        if (custom_font != nullptr) {
            ImGui::PushFont(custom_font, 0.0f); // 0 = keep the current size
            app_config_struct.custom_font_loaded = true;
        }

        if (!gui_util_str.show_config_window) {
            check_for_update_list();
            manage_key_pressed_main(popup != nullptr);
            draw_main_window();
        } else {
            manage_key_pressed_config();
            // 3.0.3: the Options closed just now by a button (Back, Start, B, the Menu key: manage_key_pressed_config):
            // the main window at once, without its keys (the same button would be read again there: Start would open the
            // Options again). Before, the backup data of the Options were made again here at once and their flag
            // cleared: the next opening, maybe on another game, showed the data of this one, and "Save & Close" wrote
            // them into it
            if (gui_util_str.show_config_window && gui_util_str.reset_backup_data) {
                reset_backup_data();
                gui_util_str.reset_backup_data = false;
            }
            if (!gui_util_str.show_config_window) {
                check_for_update_list();
                draw_main_window();
            } else if (app_config_struct.dialog_reference == nullptr) {
                // 3.0.1: a popup made in the Options shows at once, over them (a modal stays above the other windows).
                // Before the Options as in the main window: drawn after them, its OK button didn't get the touch
                manage_popup_over_options();
                show_configuration_window(&refresh_for_text);
            }
            else {
#ifdef __ANDROID__
                if (!is_memory_empty(app_config_struct.internal_sd_path)) {
                    add_storage_place("Internal SD", app_config_struct.internal_sd_path);
                }
                if (!is_memory_empty(app_config_struct.external_sd_path)) {
                   add_storage_place("External SD", app_config_struct.external_sd_path);
                }
#endif
                int left_gap_pixels = 0;
                int right_gap_pixels = 0;
                int top_gap_pixels = 0;
                int bottom_gap_pixels = 0;
                get_gap_pixels(&left_gap_pixels, &right_gap_pixels, &top_gap_pixels, &bottom_gap_pixels);

                ImVec2 window_pos;
                window_pos.x = left_gap_pixels;
                window_pos.y = top_gap_pixels;
                ImGui::SetNextWindowPos(window_pos);

                ImVec2 window_size_vec_full;
                window_size_vec_full.x = gui_util_str.act_window_width - left_gap_pixels - right_gap_pixels;
                window_size_vec_full.y = gui_util_str.act_window_height - top_gap_pixels - bottom_gap_pixels;
                ImGui::SetNextWindowSize(window_size_vec_full, ImGuiCond_Always);
                Push_buttons_size(true);
                ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));
                if (ImGuiFileDialog::Instance()->Display("ChooseDlgKey", ImGuiWindowFlags_NoResize)) {
                    // action if OK
                    if (ImGuiFileDialog::Instance()->IsOk()) {
                        std::string filePathName = ImGuiFileDialog::Instance()->GetFilePathName();
                        // ImGuiFileDialog >= 0.6: when choosing a folder GetFilePathName() is always empty; the
                        // folder is GetCurrentPath() (the current folder, or the folder selected in the list)
                        if (filePathName.empty()) {
                            filePathName = ImGuiFileDialog::Instance()->GetCurrentPath();
                        }
                        set_dialog_choice(filePathName);
                    }
                    // close
                    ImGuiFileDialog::Instance()->Close();
                    app_config_struct.dialog_reference = nullptr;
                }
                ImGui::PopStyleColor();
                Pop_buttons_size();
            }
        }
        /////// Demo Window ////////////////////////
        if (gui_util_str.show_demo_window) {
            ImGui::SetNextWindowPos(ImVec2(650, 20),
                                    ImGuiCond_FirstUseEver); // Normally user code doesn't need/want to call this because positions are saved in .ini file anyway. Here we just want to make the demo initial state a bit more friendly!
            ImGui::ShowDemoWindow(&gui_util_str.show_demo_window);
        } else {
            if (gui_util_str.flip_demo_window) {
                gui_util_str.show_demo_window = true;
                gui_util_str.flip_demo_window = false;
            }
        }

        if (app_config_struct.custom_font_loaded) {
            ImGui::PopFont();
        }

        if (!app_config_struct.ending_game) {
            // Rendering
            render();
            on_render();
        }

        app_config_struct.ending_game = false;

        if (refresh_for_text) {
            refresh_for_font_change();
            SDL_StopTextInput();
            start_millis = 0;
            on_font_change();
        }
        refresh_for_text = false;
    }

    // Cleanup. The OpenGL textures must be deleted while the GL context still exists (clean() destroys it):
    // before, free_all() deleted them after clean(EXITING) and crashed when closing the app.
    // clear_*_textures() zero the texture ids, so the later calls in free_all() do nothing.
    clear_general_textures();
    clear_roms_textures(&roms_list_struct);
    clean(EXITING);
    return 0;
}

void set_tab_index(int index) {
    ImGuiContext &g = *GImGui;
    ImGuiTabBar *tab_bar = g.CurrentTabBar;
    ImGuiTabItem *tab_selected = &tab_bar->Tabs[index];
    tab_bar->SelectedTabId = tab_selected->ID;
}

int get_tab_index() {
    ImGuiContext &g = *GImGui;
    ImGuiTabBar *tab_bar = g.CurrentTabBar;
    for (int i = 0; i < tab_bar->Tabs.size(); i++) {
        ImGuiTabItem *act_tab = &tab_bar->Tabs[i];
        if (tab_bar->SelectedTabId == act_tab->ID) {
            return i;
        }
    }
    return 0;
}

void free_all() {
    free_roms_list(&roms_list_struct);
    free_popup();
    free(app_config_struct.roms_folder_ini);
    free(app_config_struct.roms_subfolder_filter); // 3.0.6
    free(app_config_struct.root_folder_for_configuration);
    free(app_config_struct.resource_folder_absolute_path);
    free(app_config_struct.roms_folder_absolute_path);
    free(app_config_struct.font_filename);
    free(app_config_struct.keyboard_hack_file);
    free(app_config_struct.palette_file);
    if (app_config_struct.internal_sd_path != nullptr) {
        free(app_config_struct.internal_sd_path);
    }
    if (app_config_struct.external_sd_path != nullptr) {
        free(app_config_struct.external_sd_path);
    }

    free_message(INFOS_INDEX);
    free_message(WARNINGS_INDEX);
    free_message(ERRORS_INDEX);
    free_message(CONFIG_WARNINGS_INDEX);

    if (app_config_struct.custom_commands != nullptr) {
        vector<string> &vec = *(app_config_struct.custom_commands);
        vec.clear();
        delete app_config_struct.custom_commands;
    }
    app_config_struct.custom_commands = nullptr;

    for (int i = 0; i < app_config_struct.num_valid_crc32s; i++) {
        free_rom_config_struct(&roms_configuration[i]);
    }
    if (roms_configuration.size() > 0) {
        roms_configuration.clear();
    }

    clear_general_textures();
    clear_all_default_game_controls();
//    check_textures_freed();
    clear_events();
}

#ifndef __ANDROID__
// Errors of a game started from the command line: on the standard error and in a message box (there is no window of the
// app, and on Windows maybe no console)
static void command_line_error(const string &title, const string &text) {
    std::cerr << title << ": " << text << std::endl;
#ifdef __SWITCH__
    // No message box of SDL on the Switch: the error dialog of the system (error applet of libnx, waits for the user)
    ErrorSystemConfig error;
    if (R_SUCCEEDED(errorSystemCreate(&error, title.c_str(), (title + "\n\n" + text).c_str()))) {
        errorSystemShow(&error);
    }
#else
    // On Linux (SDL3 under sdl2-compat) LeakSanitizer sees a few hundred bytes of the message box never freed inside SDL3,
    // as long as the text: not freed by SDL_Quit() either (tried); once, just before the app ends
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), nullptr);
#endif
}

// The full path of an existing file (malloc), or NULL
static char *full_path_of_file(const char *path) {
#ifdef WIN32
    char *full_path = _fullpath(nullptr, path, 0);
#else
    char *full_path = realpath(path, nullptr);
#endif
    struct stat file_info;
    if (full_path != nullptr && (stat(full_path, &file_info) != 0 || !S_ISREG(file_info.st_mode))) {
        free(full_path);
        full_path = nullptr;
    }
    return full_path;
}

// "jzIntvImGui "<ROM file>"" (point 3 of the todo list, Linux, Windows and the Switch, where a forwarder in the HOME menu
// passes the ROM): the game starts at once, as with jzintv, and the app ends with it, without the list of the games. As
// jzintv does with its ROM path, the file is looked for as written (full path, or relative to the current folder), then
// in the roms folder of the ini ("jzIntvImGui "Frank_The_Grower.bin"").
// The ROM can be anywhere (a .cfg next to a .bin is read as usual): its settings are the ones of the database for the same
// CRC32, as for the game in the list, else the global ones; the BIOS files are the ones of the roms folder, as for every
// game. The ini is read and never written. Returns the exit code: 0, or 1 when the game could not start (or ended with an
// emulation error).
static int start_game_from_command_line(const char *arg) {
    char *full_path = full_path_of_file(arg);
    if (full_path == nullptr && !is_absolute_path(arg)) {
        full_path = full_path_of_file((string(app_config_struct.roms_folder_absolute_path) + arg).c_str());
    }
    if (full_path == nullptr) {
        command_line_error("Rom not found", string("Cannot find the game:\n") + arg + "\n\n(not even in the roms folder " +
                                            app_config_struct.roms_folder_absolute_path + ")");
        return 1;
    }
    const uint32_t crc32 = file_crc32(full_path);
    if (crc32 == 0) {
        command_line_error("Rom not valid", string("Cannot read the game:\n") + full_path);
        free(full_path);
        return 1;
    }

    // The list of the games as the GUI makes it, with the games of the database not in the roms folder too; nothing is
    // drawn (show_loading: no loading screen, there is no window)
    gui_util_str.show_loading = true;
    roms_list_struct = roms_list_struct_t{};
    roms_list_struct.folder = strdup(app_config_struct.roms_folder_absolute_path);
    const bool popup_before_list = popup != nullptr;
    load_roms(&app_config_struct, &roms_list_struct, roms_configuration, false, nullptr); // 3.0.6: no filter of the subfolders
    // 3.0.5: the warning "Multiple CRC32" of the list (two copies of a rom in the same folder) goes to the log: a game that
    // ran ended with it as an error (message box, error applet of the Switch, exit code 1). Only when the list made the
    // popup (no other message is added after it there): a popup made before keeps everything, also with that title (the
    // warning of two sections with the same CRC32 in the ini, load_configuration), because the errors added to it ("Path
    // invalid"...) explain the error of the game (an exec.bin not found because the app was started from another folder)
    if (!popup_before_list && popup != nullptr && strcmp(popup->title, "Multiple CRC32") == 0) {
        for (const string &message : popup->messages) {
            Log(LOG_INFO) << "Warning not shown (game from the command line): " << popup->title << ": " << message;
        }
        free_popup();
    }

    int index = -1;
    for (int i = 0; i < (int) roms_list_struct.list.size(); i++) {
        if (roms_list_struct.list[i].crc32 == crc32) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        // Not in the database nor in the roms folder: the global settings, the name of the file as name (as in the list)
        rom_config_struct_t config;
        reset_rom_config(&config, crc32);
        config.controls[0].clear();
        config.controls[1].clear();
        config.controls_delta[0].clear();
        config.controls_delta[1].clear();
        config.game_name = get_file_name(full_path);
        config.available_status = ROM_AVAILABLE_STATUS_UNKNOWN;
        roms_list_struct.list.push_back(config);
        roms_list_struct.total_roms_num++;
        index = (int) roms_list_struct.list.size() - 1;
    }
    // The file given, wherever it is (NULL before for a game of the database not in the roms folder)
    free(roms_list_struct.list[index].file_name);
    roms_list_struct.list[index].file_name = full_path;
    gui_util_str.rom_index_selected = index;
    selected_rom = &(roms_list_struct.list[index]);
    Log(LOG_INFO) << "Game from the command line: " << full_path << " (" << roms_list_struct.list[index].game_name << ")";

    // As a game started from the list (main_window.cpp, START_GAME_EVENT), without the window of the app
#ifndef __SWITCH__
    prefer_x11_video_driver();
#endif
    window_x = 0;
    window_y = 0;
    init_jzintv_screen_references();
    const bool started = start_emulation(index);
    resume_game_ended();
    reset_mappings();
    if (popup != nullptr) {
        string text;
        for (const string &message : popup->messages) {
            text.append(message).append("\n");
        }
        command_line_error(popup->title, text);
        free_popup();
        return 1;
    }
    return started ? 0 : 1;
}
#endif

int main(int argc, char **argv) {
    init_platform(argc, argv);
    init_controls();
    init_events();
    load_configuration();
    if (app_config_struct.mobile_mode) {
        normalize_default_controls();
    }
    normalize_events();

#ifndef __ANDROID__
    // A game from the command line (point 3 of the todo list): no list, the app ends with the game. On the Switch the
    // arguments come from the forwarder of the HOME menu (or from nxlink, written after the .nro file: libnx already takes
    // away the argument that nxlink adds for the logs)
    if (argc > 1) {
        int res;
        if (argc == 2 && argv[1][0] != '-') {
            res = start_game_from_command_line(argv[1]);
        } else {
            const bool help = argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"));
#define COMMAND_LINE_USAGE "Usage: jzIntvImGui [\"ROM file\"]\n"                                                             \
                           "  without arguments: the list of the games\n"                                                \
                           "  with a ROM file: that game at once, with its settings of the list (the app ends with the game);\n" \
                           "  the file as written (full path, or relative to the current folder), else in the roms folder,\n"    \
                           "  e.g. jzIntvImGui \"Frank_The_Grower.bin\""
#ifdef __SWITCH__
            // Nobody reads the standard output there
            command_line_error("Wrong arguments", COMMAND_LINE_USAGE);
#else
            std::cout << COMMAND_LINE_USAGE << std::endl;
#endif
            res = help ? 0 : 1;
        }
        free_all();
#ifdef __SWITCH__
        socketExit(); // as clean(EXITING) when the GUI closes (init_platform: the sockets of nxlink)
#endif
        return res;
    }
#endif

    // Start all
    start_gui();
    free_all();
    return 0;
}

int get_pixel_percentage(int whole, double perc) {
    float whole_float = (float) whole;
    float perc_float = (float) perc;
    float res_float = (whole_float / (float) 100) * (perc_float);
    return (int) round(res_float);
}
