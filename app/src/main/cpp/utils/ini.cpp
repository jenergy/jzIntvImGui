#include "main.h"

char properties_file_name[FILENAME_MAX];

static string format_string(string res) {
    trim(res);
    if (!res.empty()) {
        res.append("\n");
    }
    return res;
}

// char*
static bool condition_char_pointer(void **val) {
    char **casted = (char **) (*val);
    char *string_val = *casted;
    return !is_memory_empty(string_val);
}

static string print_char_pointer(const char *key, void **val) {
    string key_ = key;
    char **casted = (char **) (*val);
    char *val_ = *casted;
    ostringstream s;
    s << key_ << " = " << val_;
    return s.str();
}

static string print_char_pointer_replace_new_line(const char *key, void **val) {
    string key_ = key;
    char **casted = (char **) (*val);
    char *val_ = *casted;
    ostringstream s;
    s << key_ << " = " << val_;
    string res = s.str();
    char *str_tmp = strdup(s.str().c_str());
    const vector<std::string> &vec = split(str_tmp, "\n", true);
    free(str_tmp);
    string final_res;
    for (int i = 0; i < vec.size(); i++) {
        final_res.append(vec[i]);
        if (i < vec.size() - 1) {
            final_res.append("\\n");
        }
    }

    return final_res;
}

// uint64_t
static bool condition_uint64(void **val) {
    uint64_t *casted = reinterpret_cast<uint64_t *>((uint64_t **) (*val));
    uint64_t val_ = reinterpret_cast<uint64_t>(*casted);
    return val_ > 0;
}

static string print_uint64_hex(const char *key, void **val) {
    string key_ = key;
    uint64_t *casted = reinterpret_cast<uint64_t *>((uint64_t **) (*val));
    uint64_t val_ = reinterpret_cast<uint64_t>(*casted);
    ostringstream s;
    s << key_ << " = 0x" << std::hex << std::uppercase << val_;
    return s.str();
}

static string print_uint64(const char *key, void **val) {
    string key_ = key;
    uint64_t *casted = reinterpret_cast<uint64_t *>((uint64_t **) (*val));
    uint64_t val_ = reinterpret_cast<uint64_t>(*casted);
    ostringstream s;
    s << key_ << " = " << val_;
    return s.str();
}

// bool
static bool condition_bool(void **val) {
    return true;
}

static string print_bool(const char *key, void **val) {
    string key_ = key;
    // The field is a bool (1 byte): read it as a bool. Before it was read as an int (4 bytes from a
    // misaligned address, also covering the next fields), which only worked on little-endian CPUs.
    int bool_val = *(static_cast<bool *>(*val)) ? 1 : 0;
    ostringstream s;
    s << key_ << " = " << bool_val;
    return s.str();
}

// int64_t
static bool condition_int64(void **val) {
    int64_t *casted = reinterpret_cast<int64_t *>((int64_t **) (*val));
    int64_t val_ = reinterpret_cast<int64_t>(*casted);
    return val_ >= 0;
}

static string print_int64(const char *key, void **val) {
    string key_ = key;
    int64_t *casted = reinterpret_cast<int64_t *>((int64_t **) (*val));
    int64_t val_ = reinterpret_cast<int64_t>(*casted);
    ostringstream s;
    s << key_ << " = " << val_;
    return s.str();
}

// double
static bool condition_double(void **val) {
    double *casted = reinterpret_cast<double *>((double **) (*val));
    double val_ = (*casted);
    return val_ >= 0;
}

static string print_double(const char *key, void **val) {
    string key_ = key;
    double *casted = reinterpret_cast<double *>((double **) (*val));
    double val_ = (*casted);
    ostringstream s;
    s << key_ << " = " << val_;
    return s.str();
}

// SDL_FRect
static bool condition_sdl_frect(void **val) {
    return true;
}

static string print_sdl_frect(const char *key, void **val) {
    string res;
    string key_ = key;
    SDL_FRect *casted = reinterpret_cast<SDL_FRect *>((SDL_FRect **) (*val));
    SDL_FRect val_ = (*casted);
    float *f = reinterpret_cast<float *>(&val_);
    const char *params[] = {"_x_", "_y_", "_w_", "_h_"};
    int siz = sizeof(params) / sizeof(char *);
    for (int i = 0; i < siz; i++) {
        ostringstream s;
        char *act_key = replaceWord(key, "_s_", params[i]);
        float _val = *(f + i);
        if (_val != -1) {
            s << act_key << " = " << *(f + i) << "\n";
            res.append(s.str());
        }
        free(act_key);
    }
    trim(res);
    res.append("\n");
    return res;
}

// string
static bool condition_string(void **val) {
    string *casted = reinterpret_cast<string *>((string **) (*val));
    string val_ = (*casted);
    trim(val_);
    return !val_.empty();
}

static string print_string(const char *key, void **val) {
    string key_ = key;
    string *casted = reinterpret_cast<string *>((string **) (*val));
    string val_ = (*casted);
    trim(val_);
    ostringstream s;
    s << key_ << " = " << val_;
    return s.str();
}

// vector*
static bool condition_vector_pointer(void **val) {
    vector<void *> **casted = (vector<void *> **) (*val);
    vector<void *> *vec = *casted;
    int size = vec->size();
    return size > 0;
}

static bool condition_vector_control_pointer(void **val) {
    vector<Control *> *casted2 = reinterpret_cast<vector<Control *> * >((vector<Control *> **) (*val));
    vector<Control *> lef = casted2[0];
    vector<Control *> right = casted2[1];
    return lef.size() > 0 || right.size() > 0;
}

// rom_config_struct_t.custom_layout: "mobile_custom_layout = 1" only for an own layout in the new format (an old one is
// saved as before, without the key, until the first game start converts it)
static bool condition_custom_layout(void **val) {
    return *(static_cast<int *>(*val)) == CUSTOM_LAYOUT_OWN;
}

static string print_custom_layout(const char *key, void **val) {
    ostringstream s;
    s << key << " = 1";
    return s.str();
}

// rom_config_struct_t.show_overlay: "mobile_show_overlay = 0/1" only when the game does not follow the global option
// (3.0.3: also show_disc, show_actions, show_keypad, show_side_buttons)
static bool condition_show_overlay(void **val) {
    return *(static_cast<int *>(*val)) != -1;
}

static string print_show_overlay(const char *key, void **val) {
    ostringstream s;
    s << key << " = " << *(static_cast<int *>(*val));
    return s.str();
}

static string save_controls_section(vector<Control *> *controls_ptr, bool override);

static string print_vector_control_pointer(const char *key, void **val) {
    string key_ = key;
    vector<Control *> *casted2 = reinterpret_cast<vector<Control *> * >((vector<Control *> **) (*val));
    return save_controls_section(reinterpret_cast<vector<struct Control *> *>(casted2), true);
}

static string print_vector_string_pointer(const char *key, void **val) {
    string key_ = key;
    vector<string> **casted = (vector<string> **) (*val);
    vector<string> *vec_ptr = *casted;
    vector<string> vec = *vec_ptr;
    string res;
    for (int i = 0; i < vec.size(); i++) {
        if (!(vec[i].empty())) {
            // before, sprintf() into a char[10] (gcc: may overflow for a big int; the index is 1-10)
            res.append(key).append("_").append(std::to_string(i + 1)).append(" = ").append(vec[i]).append("\n");
        }
    }
    return res;
}

static bool (*get_condition_func_default(int type))(void **) {
    switch (type) {
        case CHAR_POINTER_T:
            return condition_char_pointer;
        case UINT_64_T:
            return condition_uint64;
        case BOOL_T:
            return condition_bool;
        case INT_64_T:
            return condition_int64;
        case DOUBLE_T:
            return condition_double;
        case SDL_FRECT_T:
            return condition_sdl_frect;
        case STRING_T:
            return condition_string;
        case VECTOR_POINTER_T:
            return condition_vector_pointer;
    }
    return NULL;
}

static string (*get_print_func_default(int type))(const char *, void **) {
    switch (type) {
        case CHAR_POINTER_T:
            return print_char_pointer;
        case UINT_64_T:
            return print_uint64;
        case BOOL_T:
            return print_bool;
        case INT_64_T:
            return print_int64;
        case DOUBLE_T:
            return print_double;
        case SDL_FRECT_T:
            return print_sdl_frect;
        case STRING_T:
            return print_string;
        // VECTOR_POINTER_T: no default, every entry gives its own (before, print_vector_pointer(), never used, wrote
        // "to implement")
    }
    return NULL;
}

// Address of the member saved by a table entry. Before, save_section() walked the structure byte by byte adding the
// size of every type (get_size_of_member), re-aligned it to 4 after the bools by printing the pointer with "%d", and
// needed "DUMMY" entries and dummy members to keep the count right: adding or moving a member saved wrong fields.
#define INI_FIELD(T, member) [](void *obj) -> void * { return &(static_cast<T *>(obj)->member); }
#define GENERAL(member) INI_FIELD(app_config_struct_t, member)
#define GAME(member) INI_FIELD(rom_config_struct_t, member)
#define CONTROL(member) INI_FIELD(Control, member)

static ini_option_t ini_options_general[] =
        {
                {EXEC_BIN_CRC_32_OPTION,                        UINT_64_T,        GENERAL(execBinCrc32),                           NULL, print_uint64_hex},
                {GROM_BIN_CRC_32_OPTION,                        UINT_64_T,        GENERAL(gromBinCrc32),                           NULL, print_uint64_hex},
                {TUTORVISION_EXEC_BIN_CRC_32_OPTION,            UINT_64_T,        GENERAL(tutorvisionExecBinCrc32),                NULL, print_uint64_hex},
                {TUTORVISION_GROM_BIN_CRC_32_OPTION,            UINT_64_T,        GENERAL(tutorvisionGromBinCrc32),                NULL, print_uint64_hex},
                {ECS_BIN_CRC_32_OPTION,                         UINT_64_T,        GENERAL(ecsBinCrc32),                            NULL, print_uint64_hex},
                {WINDOW_WIDTH_OPTION,                           UINT_64_T,        GENERAL(window_width),                           NULL, NULL},
                {WINDOW_HEIGHT_OPTION,                          UINT_64_T,        GENERAL(window_height),                          NULL, NULL},
                {BUTTONS_SIZE_OPTION,                           UINT_64_T,        GENERAL(buttons_size),                           NULL, NULL},
                {SCROLLBAR_SIZE_OPTION,                         UINT_64_T,        GENERAL(scrollbar_size),                         NULL, NULL},
                {LAST_CRC_32_OPTION,                            UINT_64_T,        GENERAL(last_crc32),                             NULL, print_uint64_hex},
                {OFFICIAL_INI_HASH_OPTION,                      UINT_64_T,        GENERAL(official_ini_hash),                      NULL, print_uint64_hex},
                {NUM_ROMS_JUMP_OPTION,                          UINT_64_T,        GENERAL(num_roms_jump),                          NULL, NULL},
                {FONT_SIZE_OPTION,                              UINT_64_T,        GENERAL(font_size),                              NULL, NULL},
                {STYLE_INDEX_OPTION,                            UINT_64_T,        GENERAL(style_index),                            NULL, NULL},
                {JZINTV_RESOLUTION_INDEX_OPTION,                UINT_64_T,        GENERAL(jzintv_resolution_index),                NULL, NULL},
                {MOBILE_DEFAULT_PORTRAIT_CONTROLS_SIZE_OPTION,  UINT_64_T,        GENERAL(mobile_default_portrait_controls_size),  NULL, NULL},
                {MOBILE_DEFAULT_LANDSCAPE_CONTROLS_SIZE_OPTION, UINT_64_T,        GENERAL(mobile_default_landscape_controls_size), NULL, NULL},
                {MOBILE_ECS_PORTRAIT_ALPHA_OPTION,              UINT_64_T,        GENERAL(mobile_ecs_portrait_alpha),              NULL, NULL},
                {MOBILE_ECS_LANDSCAPE_ALPHA_OPTION,             UINT_64_T,        GENERAL(mobile_ecs_landscape_alpha),             NULL, NULL},
                {HIDE_UNAVAILABLE_ROMS_OPTION,                  BOOL_T,           GENERAL(hide_unavailable_roms),                  NULL, NULL},
                {ROMS_INCLUDE_SUBFOLDERS_OPTION,                BOOL_T,           GENERAL(roms_include_subfolders),                NULL, NULL},
                {IMAGES_IN_TURN_OPTION,                         BOOL_T,           GENERAL(images_in_turn),                         NULL, NULL},
                {SPRINT_FILES_ASKED_OPTION,                     UINT_64_T,        GENERAL(sprint_files_asked),                     NULL, print_uint64_hex},
                {WINDOW_MAXIMIZED_OPTION,                       BOOL_T,           GENERAL(window_maximized),                       NULL, NULL},
                {JZINTV_FULLSCREEN_OPTION,                      BOOL_T,           GENERAL(jzintv_fullscreen),                      NULL, NULL},
                {MOBILE_SHOW_CONTROLS_OPTION,                   BOOL_T,           GENERAL(mobile_show_controls),                   NULL, NULL},
                {MOBILE_SHOW_CONFIGURATION_CONTROLS_OPTION,     BOOL_T,           GENERAL(mobile_show_configuration_controls),     NULL, NULL},
                {MOBILE_SHOW_GROUPS_BUTTON_OPTION,              BOOL_T,           GENERAL(mobile_show_groups_button),              NULL, NULL},
                {MOBILE_SHOW_DISC_OPTION,                       BOOL_T,           GENERAL(mobile_show_disc),                       NULL, NULL},
                {MOBILE_SHOW_ACTIONS_OPTION,                    BOOL_T,           GENERAL(mobile_show_actions),                    NULL, NULL},
                {MOBILE_SHOW_KEYPAD_OPTION,                     BOOL_T,           GENERAL(mobile_show_keypad),                     NULL, NULL},
                {MOBILE_SHOW_SIDE_BUTTONS_OPTION,               BOOL_T,           GENERAL(mobile_show_side_buttons),               NULL, NULL},
                {MOBILE_SHOW_TURBO_OPTION,                      BOOL_T,           GENERAL(mobile_show_turbo),                      NULL, NULL},
                {MOBILE_USE_INVERTED_CONTROLS_OPTION,           BOOL_T,           GENERAL(mobile_use_inverted_controls),           NULL, NULL},
                {MOBILE_SHOW_OVERLAYS_OPTION,                   BOOL_T,           GENERAL(mobile_show_overlays),                   NULL, NULL},
                {USE_EXTERNAL_JZINTV_OPTION,                    BOOL_T,           GENERAL(use_external_jzintv),                    NULL, NULL},
                {ROMS_LIST_WIDTH_PERCENTAGE_OPTION,             DOUBLE_T,         GENERAL(roms_list_width_percentage),             NULL, NULL},
                {IMAGE_HEIGHT_PERCENTAGE_OPTION,                DOUBLE_T,         GENERAL(image_height_percentage),                NULL, NULL},
                {MOBILE_PORTRAIT_TOP_GAP_PERCENTAGE_OPTION,     DOUBLE_T,         GENERAL(mobile_portrait_top_gap_percentage),     NULL, NULL},
                {MOBILE_PORTRAIT_BOTTOM_GAP_PERCENTAGE_OPTION,  DOUBLE_T,         GENERAL(mobile_portrait_bottom_gap_percentage),  NULL, NULL},
                {MOBILE_LANDSCAPE_LEFT_GAP_PERCENTAGE_OPTION,   DOUBLE_T,         GENERAL(mobile_landscape_left_gap_percentage),   NULL, NULL},
                {MOBILE_LANDSCAPE_RIGHT_GAP_PERCENTAGE_OPTION,  DOUBLE_T,         GENERAL(mobile_landscape_right_gap_percentage),  NULL, NULL},
                {CUSTOM_COMMAND_OPTION,                         VECTOR_POINTER_T, GENERAL(custom_commands),                        NULL, print_vector_string_pointer},
                {ROMS_FOLDER_OPTION,                            CHAR_POINTER_T,   GENERAL(roms_folder_ini),                        NULL, NULL},
                {ROMS_SUBFOLDER_FILTER_OPTION,                  CHAR_POINTER_T,   GENERAL(roms_subfolder_filter),                  NULL, NULL},
                {KEYBOARD_HACK_FILE_OPTION,                     CHAR_POINTER_T,   GENERAL(keyboard_hack_file),                     NULL, NULL},
                {PALETTE_FILE_OPTION,                           CHAR_POINTER_T,   GENERAL(palette_file),                           NULL, NULL},
                {FONT_FILENAME_OPTION,                          CHAR_POINTER_T,   GENERAL(font_filename),                          NULL, NULL},
                {MOBILE_SCREEN_PORTRAIT_S_PERC_OPTION,          SDL_FRECT_T,      GENERAL(mobile_portrait_rect),                   NULL, NULL},
                {MOBILE_SCREEN_LANDSCAPE_S_PERC_OPTION,         SDL_FRECT_T,      GENERAL(mobile_landscape_rect),                  NULL, NULL},
        };

static ini_option_t ini_options_controls[] =
        {
                {CONTROL_PORTRAIT_S_PERC_OPTION,                SDL_FRECT_T,      CONTROL(portrait_frect),                         NULL, NULL},
                {CONTROL_LANDSCAPE_S_PERC_OPTION,               SDL_FRECT_T,      CONTROL(landscape_frect),                        NULL, NULL},
                {CONTROL_VISIBLE_OPTION,                        INT_64_T,         CONTROL(is_visible),                             NULL, NULL},
                {CONTROL_ALPHA_PORTRAIT_OPTION,                 INT_64_T,         CONTROL(alpha_portrait),                         NULL, NULL},
                {CONTROL_ALPHA_LANDSCAPE_OPTION,                INT_64_T,         CONTROL(alpha_landscape),                        NULL, NULL},
                {CONTROL_FILE_NAME_RELEASED_OPTION,             STRING_T,         CONTROL(file_name_released),                     NULL, NULL},
                {CONTROL_FILE_NAME_PRESSED_OPTION,              STRING_T,         CONTROL(file_name_pressed),                      NULL, NULL},
                {CONTROL_OVERRIDE_EVENT_OPTION,                 STRING_T,         CONTROL(override_event),                         NULL, NULL},
        };

static ini_option_t ini_options_games[] =
        {
                {GAME_NAME_OPTION,                              CHAR_POINTER_T,   GAME(game_name),                                 NULL, NULL},
                {DESCRIPTION_OPTION,                            CHAR_POINTER_T,   GAME(description),                               NULL, print_char_pointer_replace_new_line},
                {IMAGE_FILE_NAME_OPTION,                        CHAR_POINTER_T,   GAME(image_file_name),                           NULL, NULL},
                {BOX_FILE_NAME_OPTION,                          CHAR_POINTER_T,   GAME(box_file_name),                             NULL, NULL},
                {OVERLAY_FILE_NAME_OPTION,                      CHAR_POINTER_T,   GAME(overlay_file_name),                         NULL, NULL},
                {OVERLAY_RIGHT_FILE_NAME_OPTION,                CHAR_POINTER_T,   GAME(overlay_right_file_name),                   NULL, NULL},
                {KEYBOARD_HACK_FILE_OPTION,                     CHAR_POINTER_T,   GAME(keyboard_hack_file),                        NULL, NULL},
                {PALETTE_FILE_OPTION,                           CHAR_POINTER_T,   GAME(palette_file),                              NULL, NULL},
                {USE_TUTORVISION_EXEC_OPTION,                   BOOL_T,           GAME(use_tutorvision_exec),                      NULL, NULL},
                {USE_TUTORVISION_GROM_OPTION,                   BOOL_T,           GAME(use_tutorvision_grom),                      NULL, NULL},
                {USE_TUTORVISION_GRAM_OPTION,                   BOOL_T,           GAME(use_tutorvision_gram),                      NULL, NULL},
                {ECS_TAPE_NAME_AUTO_OPTION,                     BOOL_T,           GAME(ecs_tape_name_auto),                        NULL, NULL},
                {JLP_SAVE_FILE_AUTO_OPTION,                     BOOL_T,           GAME(jlp_save_file_auto),                        NULL, NULL},
                {CUSTOM_COMMAND_OPTION,                         VECTOR_POINTER_T, GAME(custom_commands),                           NULL, print_vector_string_pointer},
                {MOBILE_CUSTOM_LAYOUT_OPTION,                   INT_64_T,         GAME(custom_layout),                             condition_custom_layout, print_custom_layout},
                {MOBILE_SHOW_OVERLAY_OPTION,                    INT_64_T,         GAME(show_overlay),                              condition_show_overlay, print_show_overlay},
                {MOBILE_SHOW_DISC_OPTION,                       INT_64_T,         GAME(show_disc),                                 condition_show_overlay, print_show_overlay},
                {MOBILE_SHOW_ACTIONS_OPTION,                    INT_64_T,         GAME(show_actions),                              condition_show_overlay, print_show_overlay},
                {MOBILE_SHOW_KEYPAD_OPTION,                     INT_64_T,         GAME(show_keypad),                               condition_show_overlay, print_show_overlay},
                {MOBILE_SHOW_SIDE_BUTTONS_OPTION,               INT_64_T,         GAME(show_side_buttons),                         condition_show_overlay, print_show_overlay},
                {MOBILE_SCREEN_PORTRAIT_S_PERC_OPTION,          SDL_FRECT_T,      GAME(mobile_portrait_rect),                      NULL, NULL},
                {MOBILE_SCREEN_LANDSCAPE_S_PERC_OPTION,         SDL_FRECT_T,      GAME(mobile_landscape_rect),                     NULL, NULL},
                {GAME_CONTROLS_OPTION,                          VECTOR_POINTER_T, GAME(controls_delta),                            condition_vector_control_pointer, print_vector_control_pointer},
        };

static void save_section(void *obj, int size, ini_option_t *options, ostringstream &resul, string *suffix) {
    for (int i = 0; i < size; i++) {
        ini_option_t opt = options[i];
        void *p = opt.field(obj);
        bool (*condition_func)(void **) = opt.condition_func;
        if (condition_func == NULL) {
            condition_func = get_condition_func_default(opt.type);
        }
        if (condition_func(&p)) {
            string (*print_func)(const char *, void **) = opt.print_func;
            if (print_func == NULL) {
                print_func = get_print_func_default(opt.type);
            }

            string real_key = opt.key;

            if (suffix != NULL && (!(*suffix).empty())) {
                real_key.append(*suffix);
            }
            bool is_for_mobile = real_key.rfind("mobile", 0) == 0;
            if (!is_for_mobile || app_config_struct.mobile_mode) {
                string res = print_func(real_key.c_str(), &p);
                resul << format_string(res);
            }
        }
    }
}

static string save_general_section() {
    ostringstream resul;
    resul << "[General]\n";
    void *p = &app_config_struct;

    int size = sizeof(ini_options_general) / sizeof(ini_option_t);
    save_section(p, size, ini_options_general, resul, NULL);
    return format_string(resul.str());
}

static string save_controls_section(vector<Control *> *controlz, bool override) {
    ostringstream resul_main;
    if (!override) {
        resul_main << "[Controls]";
    }
    for (int hand_index = 0; hand_index < 2; hand_index++) {
        vector<Control *> *container = &(controlz[hand_index]);
        for (int k = 0; k < container->size(); k++) {
            void *p = container->at(k);

            string control_key = ((Control *) p)->original_event;
            control_key = control_key.append((hand_index == 0 ? "__L" : "__R"));

            if (!override) {
                resul_main << "\n[" << control_key << "]\n";
            }
            int size = sizeof(ini_options_controls) / sizeof(ini_option_t);
            string key_suffix = "_";
            key_suffix.append(control_key);
            ostringstream resul2;
            save_section(p, size, ini_options_controls, resul2, override ? &key_suffix : NULL);
            resul2 << "\n";

            string genen = resul2.str();
            resul_main << format_string(genen);
        }
    }
    return format_string(resul_main.str());
}

static string save_games_section() {
    ostringstream resul;
    resul << "[Games]\n";
    for (int k = 0; k < app_config_struct.num_valid_crc32s; k++) {
        rom_config_struct_t &roms_config = roms_configuration[k];
        if (k > 0) {
            resul << "\n";
        }
        resul << "[0x" << std::hex << std::uppercase << roms_config.crc32 << "]\n";
        void *p = &(roms_configuration[k]);
        int size = sizeof(ini_options_games) / sizeof(ini_option_t);
        save_section(p, size, ini_options_games, resul, NULL);
    }
    return format_string(resul.str());
}

static void write_file_ini(std::string ini_content);

void save_config_file() {
    string cnt = "";
//    if (app_config_struct.mobile_mode) {
        normalize_screen_to_delta();
        vector<Control *> new_delta_default_controls[2];
        normalize_controls_to_delta(new_delta_default_controls, LEFT_HAND_INDEX);
        normalize_controls_to_delta(new_delta_default_controls, RIGHT_HAND_INDEX);
        cnt = save_controls_section(new_delta_default_controls, false);
        clear_controls(&new_delta_default_controls[LEFT_HAND_INDEX]);
        clear_controls(&new_delta_default_controls[RIGHT_HAND_INDEX]);

        // This will force the call to init_jzintv_rendering_rect to reconstruct_from_delta
        init_jzintv_screen_references();
//    }
    string gen = save_general_section();
    string games = save_games_section();
    string ini_cont = gen.append("\n").append(cnt).append("\n").append(games);
    write_file_ini(ini_cont);
}

static bool is_section_ini(char *line) {
    if (line == NULL) {
        THROW_BY_STREAM("Empty line");
    }
    std::string s(line);
    trim(s);
    return s[0] == '[' && s[strlen(s.c_str()) - 1] == ']';
}

static void get_section_from_ini(char *line, char *buf) {
    if (line == NULL) {
        THROW_BY_STREAM("Empty line");
    }
    char *p = findWord(line, "[");
    if (p != NULL) {
        char *q = findWord(p, "]");
        if (q != NULL) {
            int siz = q - p - 1;
            if (siz > 0) {
                char *tmp = static_cast<char *>(malloc((siz + 1) * sizeof(char)));
                memcpy(tmp, p + 1, siz);
                tmp[siz] = 0;
                std::string s(tmp);
                trim(s);
                if (strlen(s.c_str()) == 0) {
                    buf[0] = 0;
                } else {
                    strcpy(buf, s.c_str());
                }
                free(tmp);
            } else {
                THROW_BY_STREAM("Parenthesis error!");
            }
        }
    } else {
        THROW_BY_STREAM("Wrong section!");
    }
}

static void get_key_from_ini(char *line, char *buf) {
    if (line == NULL) {
        THROW_BY_STREAM("Empty line");
    }
    char *p = findWord(line, "=");
    if (p != NULL) {
        int siz = p - line;
        char *tmp = static_cast<char *>(malloc((siz + 1) * sizeof(char)));
        memcpy(tmp, line, siz);
        tmp[siz] = 0;
        std::string s(tmp);
        trim(s);
        if (strlen(s.c_str()) == 0) {
            buf[0] = 0;
        } else {
            strcpy(buf, s.c_str());
        }
        free(tmp);
    } else {
        THROW_BY_STREAM("Wrong key!");
    }
}

static void get_value_from_ini(char *line, char *buf) {
    if (line == NULL) {
        THROW_BY_STREAM("Empty line");
    }
    char *p = findWord(line, "=");
    if (p != NULL) {
        int siz = strlen(line) - (p - line) - 1;
        char *tmp = static_cast<char *>(malloc((siz + 1) * sizeof(char)));
        memcpy(tmp, p + 1, siz);
        tmp[siz] = 0;
        std::string s(tmp);
        trim(s);
        if (strlen(s.c_str()) == 0) {
            buf[0] = 0;
        } else {
            strcpy(buf, s.c_str());
        }
        free(tmp);
    } else {
        THROW_BY_STREAM("Wrong value!");
    }
}

// The key is "custom_command_<n>", n from 1 to MAX_CUSTOM_COMMANDS. Before, the digits were copied into a buffer of 5
// chars with no check ("custom_command_12345" overflowed it, "custom_command" copied a negative size) and n = 0 gave
// the index -1 (written before the start of the vector).
static int get_custom_command_index(char *key) {
    string number = key + strlen(CUSTOM_COMMAND_OPTION); // key starts with CUSTOM_COMMAND_OPTION
    uint32_t n = 0;
    bool error = number.length() < 2 || number[0] != '_';
    if (!error) {
        try {
            n = string_to_int(&number[1]);
        }
        catch (...) {
            error = true;
        }
    }
    if (error || n < 1 || n > MAX_CUSTOM_COMMANDS) {
        THROW_BY_STREAM("Error, custom command index must be between 1 and " << MAX_CUSTOM_COMMANDS << ": " << key);
    }
    return (int) n - 1;
}

static void add_custom_command(vector<string> *cc_vec_ptr, char *key, char *command) {
    int index = get_custom_command_index(key);
    vector<string> &cc_vec = *cc_vec_ptr;
    while (cc_vec.size() < index + 1) {
        cc_vec.push_back("");
    }
    if (strlen(command) > FILENAME_MAX) {
        command[FILENAME_MAX] = 0;
    }
    cc_vec[index] = command;
}

static bool set_general_value(char *key, char *value, struct app_config_struct_t *app_conf) {
    bool res = true;
    if (!strcmp(key, ROMS_SUBFOLDER_FILTER_OPTION)) {
        // 3.0.6: checked against the folders of the list when it is made (load_roms): a folder that is not there any
        // more gives all the games
        free(app_conf->roms_subfolder_filter);
        app_conf->roms_subfolder_filter = strdup(value);
        if (strlen(app_conf->roms_subfolder_filter) > FILENAME_MAX) {
            app_conf->roms_subfolder_filter[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, ROMS_FOLDER_OPTION)) {
        free(app_conf->roms_folder_ini);
        app_conf->roms_folder_ini = strdup(value);
        if (strlen(app_conf->roms_folder_ini) > FILENAME_MAX) {
            app_conf->roms_folder_ini[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, KEYBOARD_HACK_FILE_OPTION)) {
        free(app_conf->keyboard_hack_file);
        app_conf->keyboard_hack_file = normalize_path(value, false);
        if (strlen(app_conf->keyboard_hack_file) > FILENAME_MAX) {
            app_conf->keyboard_hack_file[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, PALETTE_FILE_OPTION)) {
        free(app_conf->palette_file);
        app_conf->palette_file = normalize_path(value, false);
        if (strlen(app_conf->palette_file) > FILENAME_MAX) {
            app_conf->palette_file[FILENAME_MAX] = 0;
        }
    } else if (startsWith(key, CUSTOM_COMMAND_OPTION)) {
        add_custom_command(app_conf->custom_commands, key, value);
    } else if (!strcmp(key, EXEC_BIN_CRC_32_OPTION)) {
        app_conf->execBinCrc32 = hex_to_uint32(value);
    } else if (!strcmp(key, GROM_BIN_CRC_32_OPTION)) {
        app_conf->gromBinCrc32 = hex_to_uint32(value);
    } else if (!strcmp(key, TUTORVISION_EXEC_BIN_CRC_32_OPTION)) {
        app_conf->tutorvisionExecBinCrc32 = hex_to_uint32(value);
    } else if (!strcmp(key, TUTORVISION_GROM_BIN_CRC_32_OPTION)) {
        app_conf->tutorvisionGromBinCrc32 = hex_to_uint32(value);
    } else if (!strcmp(key, ECS_BIN_CRC_32_OPTION)) {
        app_conf->ecsBinCrc32 = hex_to_uint32(value);
    } else if (!strcmp(key, WINDOW_WIDTH_OPTION)) {
        app_conf->window_width = string_to_int(value);
    } else if (!strcmp(key, WINDOW_HEIGHT_OPTION)) {
        app_conf->window_height = string_to_int(value);
    } else if (!strcmp(key, BUTTONS_SIZE_OPTION)) {
        app_conf->buttons_size = string_to_int(value);
    } else if (!strcmp(key, SCROLLBAR_SIZE_OPTION)) {
        app_conf->scrollbar_size = string_to_int(value);
    } else if (!strcmp(key, ROMS_LIST_WIDTH_PERCENTAGE_OPTION)) {
        app_conf->roms_list_width_percentage = string_to_float(value);
    } else if (!strcmp(key, IMAGE_HEIGHT_PERCENTAGE_OPTION)) {
        app_conf->image_height_percentage = string_to_float(value);
    } else if (!strcmp(key, NUM_ROMS_JUMP_OPTION)) {
        app_conf->num_roms_jump = string_to_int(value);
    } else if (!strcmp(key, HIDE_UNAVAILABLE_ROMS_OPTION)) {
        app_conf->hide_unavailable_roms = string_to_bool(value);
    } else if (!strcmp(key, ROMS_INCLUDE_SUBFOLDERS_OPTION)) {
        app_conf->roms_include_subfolders = string_to_bool(value);
    } else if (!strcmp(key, IMAGES_IN_TURN_OPTION)) {
        app_conf->images_in_turn = string_to_bool(value);
    } else if (!strcmp(key, SPRINT_FILES_ASKED_OPTION)) {
        // 3.0.3: a number in hexadecimal; the 0 or 1 of 3.0.1 and 3.0.2 (a question answered, but for what?) = 0
        app_conf->sprint_files_asked = strncasecmp(value, "0x", 2) == 0 ? hex_to_uint32(value) : 0;
    } else if (!strcmp(key, LAST_CRC_32_OPTION)) {
        app_conf->last_crc32 = hex_to_uint32(value);
    } else if (!strcmp(key, OFFICIAL_INI_HASH_OPTION)) {
        app_conf->official_ini_hash = hex_to_uint32(value);
    } else if (!strcmp(key, FONT_FILENAME_OPTION)) {
        free(app_conf->font_filename);
        app_conf->font_filename = normalize_path(value, false);
    } else if (!strcmp(key, FONT_SIZE_OPTION)) {
        app_conf->font_size = string_to_int(value);
        font_size = app_conf->font_size;
    } else if (!strcmp(key, STYLE_INDEX_OPTION)) {
        app_conf->style_index = string_to_int(value);
    } else if (!strcmp(key, JZINTV_RESOLUTION_INDEX_OPTION)) {
        app_conf->jzintv_resolution_index = string_to_int(value);
    } else if (!strcmp(key, WINDOW_MAXIMIZED_OPTION)) {
        app_conf->window_maximized = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_PORTRAIT_TOP_GAP_PERCENTAGE_OPTION)) {
        app_conf->mobile_portrait_top_gap_percentage = string_to_float(value);
    } else if (!strcmp(key, MOBILE_PORTRAIT_BOTTOM_GAP_PERCENTAGE_OPTION)) {
        app_conf->mobile_portrait_bottom_gap_percentage = string_to_float(value);
    } else if (!strcmp(key, MOBILE_LANDSCAPE_LEFT_GAP_PERCENTAGE_OPTION)) {
        app_conf->mobile_landscape_left_gap_percentage = string_to_float(value);
    } else if (!strcmp(key, MOBILE_LANDSCAPE_RIGHT_GAP_PERCENTAGE_OPTION)) {
        app_conf->mobile_landscape_right_gap_percentage = string_to_float(value);
    } else if (!strcmp(key, MOBILE_ECS_LANDSCAPE_ALPHA_OPTION)) {
        app_conf->mobile_ecs_landscape_alpha = string_to_int(value);
    } else if (!strcmp(key, MOBILE_ECS_PORTRAIT_ALPHA_OPTION)) {
        app_conf->mobile_ecs_portrait_alpha = string_to_int(value);
    } else if (!strcmp(key, MOBILE_SHOW_CONTROLS_OPTION)) {
        app_conf->mobile_show_controls = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_OVERLAYS_OPTION)) {
        app_conf->mobile_show_overlays = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_X_PERC_OPTION)) {
        app_conf->mobile_landscape_rect.x = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_Y_PERC_OPTION)) {
        app_conf->mobile_landscape_rect.y = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_W_PERC_OPTION)) {
        app_conf->mobile_landscape_rect.w = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_H_PERC_OPTION)) {
        app_conf->mobile_landscape_rect.h = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_X_PERC_OPTION)) {
        app_conf->mobile_portrait_rect.x = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_Y_PERC_OPTION)) {
        app_conf->mobile_portrait_rect.y = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_W_PERC_OPTION)) {
        app_conf->mobile_portrait_rect.w = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_H_PERC_OPTION)) {
        app_conf->mobile_portrait_rect.h = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SHOW_CONFIGURATION_CONTROLS_OPTION)) {
        app_conf->mobile_show_configuration_controls = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_GROUPS_BUTTON_OPTION)) {
        app_conf->mobile_show_groups_button = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_DISC_OPTION)) {
        app_conf->mobile_show_disc = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_ACTIONS_OPTION)) {
        app_conf->mobile_show_actions = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_KEYPAD_OPTION)) {
        app_conf->mobile_show_keypad = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_SIDE_BUTTONS_OPTION)) {
        app_conf->mobile_show_side_buttons = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_SHOW_TURBO_OPTION)) {
        app_conf->mobile_show_turbo = string_to_bool(value);
    } else if (!strcmp(key, JZINTV_FULLSCREEN_OPTION)) {
        app_conf->jzintv_fullscreen = string_to_bool(value);
    } else if (!strcmp(key, USE_EXTERNAL_JZINTV_OPTION)) {
        app_conf->use_external_jzintv = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_USE_INVERTED_CONTROLS_OPTION)) {
        app_conf->mobile_use_inverted_controls = string_to_bool(value);
    } else if (!strcmp(key, MOBILE_DEFAULT_PORTRAIT_CONTROLS_SIZE_OPTION)) {
        app_conf->mobile_default_portrait_controls_size = string_to_int(value);
    } else if (!strcmp(key, MOBILE_DEFAULT_LANDSCAPE_CONTROLS_SIZE_OPTION)) {
        app_conf->mobile_default_landscape_controls_size = string_to_int(value);
    } else {
        res = false;
    }
    return res;
}

static bool set_game_value(char *key, char *value, struct rom_config_struct_t *act_rom_config) {
    bool res = true;
    if (!strcmp(key, GAME_NAME_OPTION)) {
        free(act_rom_config->game_name);
        act_rom_config->game_name = strdup(value);
        if (strlen(act_rom_config->game_name) > FILENAME_MAX) {
            act_rom_config->game_name[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, DESCRIPTION_OPTION)) {
        char *tmp = replaceWord(value, "\\n", "\n");
        free(act_rom_config->description); // a key repeated in the same game: the last one wins (before, the old value leaked)
        act_rom_config->description = tmp;
        if (strlen(act_rom_config->description) > DESCRIPTION_MAX_LENGTH) {
            act_rom_config->description[DESCRIPTION_MAX_LENGTH] = 0;
        }
    } else if (!strcmp(key, USE_TUTORVISION_EXEC_OPTION)) {
        act_rom_config->use_tutorvision_exec = string_to_bool(value);
    } else if (!strcmp(key, USE_TUTORVISION_GROM_OPTION)) {
        act_rom_config->use_tutorvision_grom = string_to_bool(value);
    } else if (!strcmp(key, USE_TUTORVISION_GRAM_OPTION)) {
        act_rom_config->use_tutorvision_gram = string_to_bool(value);
    } else if (!strcmp(key, ECS_TAPE_NAME_AUTO_OPTION)) {
        act_rom_config->ecs_tape_name_auto = string_to_bool(value);
    } else if (!strcmp(key, JLP_SAVE_FILE_AUTO_OPTION)) {
        act_rom_config->jlp_save_file_auto = string_to_bool(value);
    } else if (!strcmp(key, IMAGE_FILE_NAME_OPTION)) {
        free(act_rom_config->image_file_name);
        act_rom_config->image_file_name = strdup(value);
        if (strlen(act_rom_config->image_file_name) > FILENAME_MAX) {
            act_rom_config->image_file_name[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, BOX_FILE_NAME_OPTION)) {
        free(act_rom_config->box_file_name);
        act_rom_config->box_file_name = strdup(value);
        if (strlen(act_rom_config->box_file_name) > FILENAME_MAX) {
            act_rom_config->box_file_name[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, OVERLAY_FILE_NAME_OPTION)) {
        free(act_rom_config->overlay_file_name);
        act_rom_config->overlay_file_name = strdup(value);
        if (strlen(act_rom_config->overlay_file_name) > FILENAME_MAX) {
            act_rom_config->overlay_file_name[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, OVERLAY_RIGHT_FILE_NAME_OPTION)) { // 3.0.5
        free(act_rom_config->overlay_right_file_name);
        act_rom_config->overlay_right_file_name = strdup(value);
        if (strlen(act_rom_config->overlay_right_file_name) > FILENAME_MAX) {
            act_rom_config->overlay_right_file_name[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, KEYBOARD_HACK_FILE_OPTION)) {
        free(act_rom_config->keyboard_hack_file);
        act_rom_config->keyboard_hack_file = strdup(value);
        if (strlen(act_rom_config->keyboard_hack_file) > FILENAME_MAX) {
            act_rom_config->keyboard_hack_file[FILENAME_MAX] = 0;
        }
    } else if (!strcmp(key, PALETTE_FILE_OPTION)) {
        free(act_rom_config->palette_file);
        act_rom_config->palette_file = strdup(value);
        if (strlen(act_rom_config->palette_file) > FILENAME_MAX) {
            act_rom_config->palette_file[FILENAME_MAX] = 0;
        }
    } else if (startsWith(key, CUSTOM_COMMAND_OPTION)) {
        if (act_rom_config->custom_commands == NULL) {
            act_rom_config->custom_commands = new vector<string>();
        }
        add_custom_command(act_rom_config->custom_commands, key, value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_X_PERC_OPTION)) {
        act_rom_config->mobile_landscape_rect.x = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_Y_PERC_OPTION)) {
        act_rom_config->mobile_landscape_rect.y = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_W_PERC_OPTION)) {
        act_rom_config->mobile_landscape_rect.w = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_LANDSCAPE_H_PERC_OPTION)) {
        act_rom_config->mobile_landscape_rect.h = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_X_PERC_OPTION)) {
        act_rom_config->mobile_portrait_rect.x = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_Y_PERC_OPTION)) {
        act_rom_config->mobile_portrait_rect.y = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_W_PERC_OPTION)) {
        act_rom_config->mobile_portrait_rect.w = string_to_float(value);
    } else if (!strcmp(key, MOBILE_SCREEN_PORTRAIT_H_PERC_OPTION)) {
        act_rom_config->mobile_portrait_rect.h = string_to_float(value);
    } else if (!strcmp(key, MOBILE_CUSTOM_LAYOUT_OPTION)) {
        if (string_to_bool(value)) {
            act_rom_config->custom_layout = CUSTOM_LAYOUT_OWN;
        }
    } else if (!strcmp(key, MOBILE_SHOW_OVERLAY_OPTION)) {
        act_rom_config->show_overlay = string_to_bool(value) ? 1 : 0;
    } else if (!strcmp(key, MOBILE_SHOW_DISC_OPTION)) { // 3.0.3: the groups of on-screen controls of a game
        act_rom_config->show_disc = string_to_bool(value) ? 1 : 0;
    } else if (!strcmp(key, MOBILE_SHOW_ACTIONS_OPTION)) {
        act_rom_config->show_actions = string_to_bool(value) ? 1 : 0;
    } else if (!strcmp(key, MOBILE_SHOW_KEYPAD_OPTION)) {
        act_rom_config->show_keypad = string_to_bool(value) ? 1 : 0;
    } else if (!strcmp(key, MOBILE_SHOW_SIDE_BUTTONS_OPTION)) {
        act_rom_config->show_side_buttons = string_to_bool(value) ? 1 : 0;
    } else {
        res = false;
    }
    // A screen rectangle without "mobile_custom_layout" is an own layout of an old ini
    if (res && startsWith(key, "mobile_screen_")) {
        mark_old_custom_layout(act_rom_config);
    }
    return res;
}

bool set_control_value(char *key, char *value, Control *act_control) {
    bool res = true;
    if (!strcmp(key, CONTROL_PORTRAIT_X_PERC_OPTION)) {
        act_control->portrait_frect.x = string_to_float(value);
    } else if (!strcmp(key, CONTROL_PORTRAIT_Y_PERC_OPTION)) {
        act_control->portrait_frect.y = string_to_float(value);
    } else if (!strcmp(key, CONTROL_PORTRAIT_W_PERC_OPTION)) {
        act_control->portrait_frect.w = string_to_float(value);
    } else if (!strcmp(key, CONTROL_PORTRAIT_H_PERC_OPTION)) {
        act_control->portrait_frect.h = string_to_float(value);
    } else if (!strcmp(key, CONTROL_LANDSCAPE_X_PERC_OPTION)) {
        act_control->landscape_frect.x = string_to_float(value);
    } else if (!strcmp(key, CONTROL_LANDSCAPE_Y_PERC_OPTION)) {
        act_control->landscape_frect.y = string_to_float(value);
    } else if (!strcmp(key, CONTROL_LANDSCAPE_W_PERC_OPTION)) {
        act_control->landscape_frect.w = string_to_float(value);
    } else if (!strcmp(key, CONTROL_LANDSCAPE_H_PERC_OPTION)) {
        act_control->landscape_frect.h = string_to_float(value);
    } else if (!strcmp(key, CONTROL_VISIBLE_OPTION)) {
        act_control->is_visible = string_to_int(value);
        if (act_control->is_visible != 1 && act_control->is_visible != 0 && act_control->is_visible != -1) {
            THROW_BY_STREAM("Error converting visible value:" << act_control->is_visible << " Forcing to -1");
            act_control->is_visible = -1;
        }
    } else if (!strcmp(key, CONTROL_ALPHA_PORTRAIT_OPTION)) {
        act_control->alpha_portrait = string_to_int(value);
    } else if (!strcmp(key, CONTROL_ALPHA_LANDSCAPE_OPTION)) {
        act_control->alpha_landscape = string_to_int(value);
    } else if (!strcmp(key, CONTROL_FILE_NAME_PRESSED_OPTION)) {
        act_control->file_name_pressed = value;
    } else if (!strcmp(key, CONTROL_FILE_NAME_RELEASED_OPTION)) {
        act_control->file_name_released = value;
    } else if (!strcmp(key, CONTROL_OVERRIDE_EVENT_OPTION)) {
        if (strlen(value) > 10) {
            return false;
        }
        act_control->override_event = value;
        add_event_to_monitor(value);
    } else {
        res = false;
    }
    return res;
}

rom_config_struct_t *add_new_game_by_crc32(uint32_t crc32) {
    rom_config_struct_t x;
    reset_rom_config(&x, crc32);
    roms_configuration.push_back(x);
    app_config_struct.num_total_crc32s++;
    rom_config_struct_t *res = &(roms_configuration[roms_configuration.size() - 1]);
    res->custom_commands = new vector<string>;
    return res;
}

static void fix_mobile_config() {
    if (!app_config_struct.mobile_mode) {
        app_config_struct.mobile_show_controls = false;
        app_config_struct.mobile_show_configuration_controls = false;
        app_config_struct.mobile_landscape_left_gap_percentage = 0;
        app_config_struct.mobile_landscape_right_gap_percentage = 0;
        app_config_struct.mobile_portrait_bottom_gap_percentage = 0;
        app_config_struct.mobile_portrait_top_gap_percentage = 0;
        app_config_struct.mobile_ecs_portrait_alpha = 0;
        app_config_struct.mobile_ecs_landscape_alpha = 0;
        app_config_struct.mobile_landscape_rect.x = -1;
        app_config_struct.mobile_landscape_rect.y = -1;
        app_config_struct.mobile_landscape_rect.w = -1;
        app_config_struct.mobile_landscape_rect.h = -1;
        app_config_struct.mobile_portrait_rect.x = -1;
        app_config_struct.mobile_portrait_rect.y = -1;
        app_config_struct.mobile_portrait_rect.w = -1;
        app_config_struct.mobile_portrait_rect.h = -1;
    } else {
        if (app_config_struct.font_size < 30) {
            app_config_struct.font_size = 30;
        }
        if (app_config_struct.scrollbar_size < 40) {
            app_config_struct.scrollbar_size = 40;
        }

        if (app_config_struct.buttons_size < 30) {
            app_config_struct.buttons_size = 30;
        }

        // These sizes and the alphas below are unsigned: a negative value is refused when the ini is read (string_to_int).
        // Before, "|| value < 0" too (always false)
        if (app_config_struct.mobile_default_portrait_controls_size > 4) {
            app_config_struct.mobile_default_portrait_controls_size = 4;
        }
        if (app_config_struct.mobile_default_landscape_controls_size > 4) {
            app_config_struct.mobile_default_landscape_controls_size = 2;
        }
    }
}

static void fix_incompatible_options() {
    if (app_config_struct.mobile_show_configuration_controls && !app_config_struct.mobile_show_controls) {
        app_config_struct.mobile_show_configuration_controls = false;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flags 'show controls' and 'show configuration controls'");
    }
    if (app_config_struct.roms_list_width_percentage > 80 || app_config_struct.roms_list_width_percentage < 20) {
        app_config_struct.roms_list_width_percentage = 20;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'roms_list_width_percentage'");
    }

    if (app_config_struct.image_height_percentage > 80 || app_config_struct.image_height_percentage < 20) {
        app_config_struct.image_height_percentage = 20;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'image_height_percentage'");
    }

    if (app_config_struct.mobile_portrait_top_gap_percentage > 30 || app_config_struct.mobile_portrait_top_gap_percentage < 0) {
        app_config_struct.mobile_portrait_top_gap_percentage = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_portrait_top_gap_perc' (must be < 30)");
    }

    if (app_config_struct.mobile_portrait_bottom_gap_percentage > 30 || app_config_struct.mobile_portrait_bottom_gap_percentage < 0) {
        app_config_struct.mobile_portrait_bottom_gap_percentage = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_portrait_bottom_gap_perc' (must be < 30)");
    }

    if (app_config_struct.mobile_landscape_left_gap_percentage > 30 || app_config_struct.mobile_landscape_left_gap_percentage < 0) {
        app_config_struct.mobile_landscape_left_gap_percentage = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_landscape_left_gap_perc' (must be < 30)");
    }

    if (app_config_struct.mobile_landscape_right_gap_percentage > 30 || app_config_struct.mobile_landscape_right_gap_percentage < 0) {
        app_config_struct.mobile_landscape_right_gap_percentage = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_landscape_right_gap_perc' (must be < 30)");
    }

    if (app_config_struct.mobile_ecs_portrait_alpha > 255) {
        app_config_struct.mobile_ecs_portrait_alpha = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_ecs_portrait_alpha' (must be < 255)");
    }

    if (app_config_struct.mobile_ecs_landscape_alpha > 255) {
        app_config_struct.mobile_ecs_landscape_alpha = 0;
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'mobile_ecs_landscape_alpha' (must be < 255)");
    }

    int max_size = app_config_struct.mobile_mode ? 90 : 48;
    int min_font_size = app_config_struct.mobile_mode ? 30 : 15;
    int min_scrollbar_size = app_config_struct.mobile_mode ? 40 : 15;
    int min_buttons_size = app_config_struct.mobile_mode ? 30 : 15;

    if (app_config_struct.font_size > max_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'font_size' (must be <= " << max_size << ")");
        app_config_struct.font_size = max_size;
    }
    if (app_config_struct.scrollbar_size > max_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'scrollbar_size' (must be <= " << max_size << ")");
        app_config_struct.scrollbar_size = max_size;
    }
    if (app_config_struct.buttons_size > max_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'buttons_size' (must be <= " << max_size << ")");
        app_config_struct.buttons_size = max_size;
    }

    if (app_config_struct.font_size < min_font_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'font_size' (must be >= " << min_font_size << ")");
        app_config_struct.font_size = min_font_size;
    }

    if (app_config_struct.scrollbar_size < min_scrollbar_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'scrollbar_size' (must be >= " << min_scrollbar_size << ")");
        app_config_struct.scrollbar_size = min_scrollbar_size;
    }

    if (app_config_struct.buttons_size < min_buttons_size) {
        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'buttons_size' (must be >= " << min_buttons_size << ")");
        app_config_struct.buttons_size = min_buttons_size;
    }

    if (!app_config_struct.jzintv_fullscreen && get_force_fullscreen()) {
//        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'jzintv_fullscreen' ");
        app_config_struct.jzintv_fullscreen = true;
    }

    if (app_config_struct.use_external_jzintv && !can_launch_external_jzintv()) {
//        ADD_POPUP("Wrong configuration", "Fixed wrong configuration for flag 'jzintv_fullscreen' ");
        app_config_struct.use_external_jzintv = false;
    }
}

bool shown_message_config_duplicate = false;
bool shown_message_file_duplicate = false;

int remove_duplicates(vector<rom_config_struct_t> *vec, bool is_for_config) {
    vector<rom_config_struct_t>::iterator it = vec->begin();
    std::set<uint32_t> st;
    string previous_ref;
    uint32_t previous_crc32 = 0;
    ostringstream oss;
    oss << (is_for_config ? "\n\nMultiple configuration for the same crc32:\n" : "\n\nMultiple files for the same crc32:\n");
    bool found = false;
    while (it != vec->end()) {
        bool ident = false;
        rom_config_struct_t *act = &(*it);
        if (previous_crc32 != 0 && act->crc32 == previous_crc32) {
            ident = true;
            found = true;
            if (is_for_config) {
                oss << "\n'" << (act->game_name == NULL ? "<empty game name>" : act->game_name) << "' duplicate of '" << previous_ref << "' (crc32:0x" << std::hex << act->crc32 << ")\n";
            } else {
                oss << "\n'" << act->file_name << "' duplicate of '" << previous_ref << "' (crc32:0x" << std::hex << act->crc32 << ")\n";
            }
        }
        previous_crc32 = act->crc32;
        previous_ref = (is_for_config ? (act->game_name == NULL ? "<empty game name>" : act->game_name) : (act->file_name == NULL ? "<empty file name>" : act->file_name));
        if (ident) {
            free_rom_config_struct(act);
            it = vec->erase(it);
        } else {
            ++it;
        }
    }

    if (found) {
        string trimmed = oss.str().c_str();
        trim(trimmed);
        bool show_popup = (is_for_config ? !shown_message_config_duplicate : !shown_message_file_duplicate);
        if (show_popup) {
            ADD_POPUP("Multiple CRC32", trimmed);
        }
        if (is_for_config) {
            shown_message_config_duplicate = true;
        } else {
            shown_message_file_duplicate = true;
        }
    }
    return vec->size();
}

// A game section of an ini text: its CRC32 and where it is, from its "[0x...]" line to the next section line
typedef struct ini_game_section_t {
    uint32_t crc32;
    size_t start;
    size_t end;
} ini_game_section_t;

// The game sections of an ini text, with the rules of LoadIniSettingsFromMemory(): a sub-section belongs to the main
// section above it ([General], [Controls] or [Games]). *last_main_section gets the last main section ("" if none).
static vector<ini_game_section_t> get_game_sections(const string &text, string *last_main_section) {
    vector<ini_game_section_t> res;
    last_main_section->clear();
    size_t line_start = 0;
    while (line_start < text.size()) {
        size_t line_end = text.find_first_of("\r\n", line_start);
        if (line_end == string::npos) {
            line_end = text.size();
        }
        string line = text.substr(line_start, line_end - line_start);
        trim(line);
        if (!line.empty() && line[0] == '[' && line[line.size() - 1] == ']') {
            if (!res.empty() && res.back().end == string::npos) {
                res.back().end = line_start;
            }
            string section = line.substr(1, line.find(']') - 1);
            trim(section);
            if (section == GENERAL_SECTION || section == GAMES_SECTION || section == CONTROLS_SECTION) {
                *last_main_section = section;
            } else if (*last_main_section == GAMES_SECTION) {
                try {
                    vector<char> crc32(section.begin(), section.end());
                    crc32.push_back(0);
                    res.push_back({hex_to_uint32(crc32.data()), line_start, string::npos});
                } catch (...) {
                    // not a game: LoadIniSettingsFromMemory() skips it too
                }
            }
        }
        line_start = line_end + 1;
    }
    if (!res.empty() && res.back().end == string::npos) {
        res.back().end = text.size();
    }
    return res;
}

// The line "key = value" of 'key' between 'from' and 'to' of 'text': where it is (*line_pos, *line_len without the line
// end) and its value (trimmed). false if there is none.
static bool find_key_line(const string &text, size_t from, size_t to, const string &key, size_t *line_pos, size_t *line_len,
                          string *value) {
    size_t line_start = from;
    while (line_start < to) {
        size_t line_end = text.find_first_of("\r\n", line_start);
        if (line_end == string::npos || line_end > to) {
            line_end = to;
        }
        const size_t eq = text.find('=', line_start);
        if (eq != string::npos && eq < line_end) {
            string k = text.substr(line_start, eq - line_start);
            trim(k);
            if (k == key) {
                string v = text.substr(eq + 1, line_end - eq - 1);
                trim(v);
                *line_pos = line_start;
                *line_len = line_end - line_start;
                *value = v;
                return true;
            }
        }
        line_start = line_end + 1;
    }
    return false;
}

// The body of [General] in 'text': from the line after "[General]" to the next section line. false if there is none.
static bool find_general_body(const string &text, size_t *body_start, size_t *body_end) {
    bool in_general = false;
    size_t line_start = 0;
    while (line_start < text.size()) {
        size_t line_end = text.find_first_of("\r\n", line_start);
        if (line_end == string::npos) {
            line_end = text.size();
        }
        string line = text.substr(line_start, line_end - line_start);
        trim(line);
        if (!line.empty() && line[0] == '[' && line[line.size() - 1] == ']') {
            if (in_general) {
                *body_end = line_start;
                return true;
            }
            string section = line.substr(1, line.size() - 2);
            trim(section);
            if (section == GENERAL_SECTION) {
                in_general = true;
                *body_start = line_end + (text.compare(line_end, 2, "\r\n") == 0 ? 2 : 1);
                if (*body_start > text.size()) {
                    *body_start = text.size();
                }
            }
        }
        line_start = line_end + 1;
    }
    if (in_general) {
        *body_end = text.size();
    }
    return in_general;
}

// FNV-1a: tells one official ini from another
static uint32_t official_ini_hash(const string &text) {
    uint32_t h = 2166136261u;
    for (unsigned char c: text) {
        h = (h ^ c) * 16777619u;
    }
    return h;
}

// 3.0.1: the images and the description of a game are filled from the official ini when they are empty (or missing) in
// the ini of the user: an ini kept from an older version ("Maintain" on Android, or a PC update) had the games of then
// with the images of then, and the new ones never arrived. Only the empty fields: what the user wrote stays.
// 3.0.5: also the overlay of the right controller, only when the overlay of the left one is the official one (see
// fill_empty_game_fields)
static const char *const FILLED_GAME_KEYS[] = {IMAGE_FILE_NAME_OPTION, BOX_FILE_NAME_OPTION, OVERLAY_FILE_NAME_OPTION,
                                               OVERLAY_RIGHT_FILE_NAME_OPTION, DESCRIPTION_OPTION};

static int fill_empty_game_fields(string &ini_text, const string &default_text) {
    string main_section;
    std::map<uint32_t, ini_game_section_t> defaults;
    for (const ini_game_section_t &game: get_game_sections(default_text, &main_section)) {
        defaults[game.crc32] = game;
    }
    const string eol = ini_text.find("\r\n") != string::npos ? "\r\n" : "\n";
    vector<ini_game_section_t> games = get_game_sections(ini_text, &main_section);
    int filled = 0;
    // from the last game: the positions of the games above it stay valid
    for (auto it = games.rbegin(); it != games.rend(); ++it) {
        std::map<uint32_t, ini_game_section_t>::const_iterator d = defaults.find(it->crc32);
        if (d == defaults.end()) {
            continue;
        }
        string section = ini_text.substr(it->start, it->end - it->start);
        bool changed = false;
        for (const char *key: FILLED_GAME_KEYS) {
            size_t pos, len;
            string default_value, value;
            if (!find_key_line(default_text, d->second.start, d->second.end, key, &pos, &len, &default_value) || default_value.empty()) {
                continue;
            }
            if (strcmp(key, OVERLAY_RIGHT_FILE_NAME_OPTION) == 0) {
                // 3.0.5: the overlay of the right controller only next to the official overlay of the left one (also just
                // filled above): an overlay of the user (maybe the two controllers in one image) keeps its game as it was,
                // without the official right one beside it and on the keys of player 2
                string user_left, default_left;
                find_key_line(section, 0, section.size(), OVERLAY_FILE_NAME_OPTION, &pos, &len, &user_left);
                find_key_line(default_text, d->second.start, d->second.end, OVERLAY_FILE_NAME_OPTION, &pos, &len, &default_left);
                if (user_left != default_left) {
                    continue;
                }
            }
            const string line = string(key) + " = " + default_value;
            if (find_key_line(section, 0, section.size(), key, &pos, &len, &value)) {
                if (!value.empty()) {
                    continue;
                }
                section.replace(pos, len, line);
            } else {
                const size_t last = section.find_last_not_of(" \t\r\n");
                section.insert(last == string::npos ? 0 : last + 1, eol + line);
            }
            changed = true;
            filled++;
        }
        if (changed) {
            ini_text.replace(it->start, it->end - it->start, section);
        }
    }
    return filled;
}

// Once for every official ini (OFFICIAL_INI_HASH_OPTION in [General]): fills the empty fields of the games, then marks
// the official ini as applied. The next starts with the same official ini touch nothing, so a field the user cleared
// stays clear. Returns true if ini_text changed.
static bool apply_official_ini_once(string &ini_text, const string &default_text) {
    const uint32_t hash = official_ini_hash(default_text);
    size_t body_start, body_end, pos, len;
    string value;
    bool same = false;
    if (find_general_body(ini_text, &body_start, &body_end) &&
        find_key_line(ini_text, body_start, body_end, OFFICIAL_INI_HASH_OPTION, &pos, &len, &value)) {
        try {
            vector<char> v(value.begin(), value.end());
            v.push_back(0);
            same = hex_to_uint32(v.data()) == hash;
        } catch (...) {
            same = false;
        }
    }
    if (same) {
        return false;
    }
    const int filled = fill_empty_game_fields(ini_text, default_text);
    ostringstream line;
    line << OFFICIAL_INI_HASH_OPTION << " = 0x" << std::hex << std::uppercase << hash;
    const string eol = ini_text.find("\r\n") != string::npos ? "\r\n" : "\n";
    if (!find_general_body(ini_text, &body_start, &body_end)) {
        ini_text.insert(0, "[" GENERAL_SECTION "]" + eol + line.str() + eol);
    } else if (find_key_line(ini_text, body_start, body_end, OFFICIAL_INI_HASH_OPTION, &pos, &len, &value)) {
        ini_text.replace(pos, len, line.str());
    } else {
        size_t last = ini_text.find_last_not_of(" \t\r\n", body_end == 0 ? 0 : body_end - 1);
        last = (last == string::npos || last < body_start) ? body_start : last + 1;
        if (last == body_start) {
            ini_text.insert(last, line.str() + eol);
        } else {
            ini_text.insert(last, eol + line.str());
        }
    }
    Log(LOG_INFO) << "Official ini applied once: " << filled << " empty fields of the games filled from it";
    return true;
}

// A new version of the app brings the games added to its database: the game sections of the official ini (default_data,
// "jzIntvImGui.default.ini") whose CRC32 is not in the ini of the user (ini_text) are added at its end, and the ini is
// saved. [General], [Controls] and the games already in the ini of the user stay as they are (before, the ini of the
// user was never touched and the new games never arrived), except their empty images and description, filled once for
// every official ini (3.0.1, apply_official_ini_once). Returns the number of games added.
int add_new_games_of_default_ini(string &ini_text, const char *default_data, size_t default_size) {
    string default_text(default_data, default_size);
    const bool applied = apply_official_ini_once(ini_text, default_text);
    string last_main_section;
    std::set<uint32_t> crc32s;
    for (const ini_game_section_t &game: get_game_sections(ini_text, &last_main_section)) {
        crc32s.insert(game.crc32);
    }
    string default_last_main_section;
    string added;
    int num_added = 0;
    for (const ini_game_section_t &game: get_game_sections(default_text, &default_last_main_section)) {
        if (!crc32s.insert(game.crc32).second) {
            continue; // already in the ini of the user
        }
        string section = default_text.substr(game.start, game.end - game.start);
        trim(section);
        // a blank line between two games, as save_games_section() writes them
        added.append(num_added > 0 ? "\n\n" : "").append(section);
        num_added++;
    }
    if (num_added == 0) {
        if (applied) {
            write_file_ini(ini_text);
        }
        return 0;
    }
    // only the end: the rest of the ini of the user stays byte for byte
    ini_text.erase(ini_text.find_last_not_of(" \t\r\n") + 1);
    if (!ini_text.empty()) {
        ini_text.append("\n\n");
    }
    // A sub-section belongs to the main section above it: after [Controls] (an ini not written by the app) the games
    // need their main section again
    if (last_main_section != GAMES_SECTION) {
        ini_text.append("[" GAMES_SECTION "]\n");
    }
    ini_text.append(added).append("\n");
    Log(LOG_INFO) << "Added " << num_added << " games of the official ini to " << properties_file_name;
    write_file_ini(ini_text);
    return num_added;
}

void LoadIniSettingsFromMemory(const char *ini_data, size_t ini_size) {
    struct app_config_struct_t *app_conf = &app_config_struct;
    char *actual_section = NULL;

    if (ini_size == 0) {
        ini_size = strlen(ini_data);
    }
    // ini_data (from ImFileLoadToMemory) is NOT null-terminated: copy exactly ini_size bytes.
    // Before, 'string buffer = ini_data' read past the end of the buffer until it met a 0.
    // All the bytes are copied, also after a 0 inside the file (damaged ini): before, strdup() stopped at the first 0
    // and the lines after it were read and written past the end of the copy.
    char *buf = (char *) malloc(ini_size + 1);
    memcpy(buf, ini_data, ini_size);
    buf[ini_size] = 0;
    char *const buf_end = buf + ini_size;

    uint32_t act_crc_32 = -1;
    // section, key and value are pieces of one line: with the size of the whole ini they always fit (before, buffers of
    // 100, 100 and 5000 chars on the stack, overflowed by a longer line)
    vector<char> section_buffer(ini_size + 1), key_buffer(ini_size + 1), value_buffer(ini_size + 1);
    char *section = section_buffer.data();
    char *key = key_buffer.data();
    char *value = value_buffer.data();
    char *line_end = NULL;
    struct rom_config_struct_t *act_rom_config = NULL;
    Control *act_control = NULL;
    app_conf->num_total_crc32s = 0;
    bool skip_section = false;
    try {
        for (char *line = buf; line < buf_end; line = line_end + 1) {
            try {
                // Skip new lines markers, then find end of the line
                while (*line == '\n' || *line == '\r') {
                    line++;
                }
                line_end = line;
                while (line_end < buf_end && *line_end != '\n' && *line_end != '\r') {
                    line_end++;
                }
                line_end[0] = 0;
                if (line[0] == ';') {
                    continue;
                }
                int len = strlen_trim(line);
                if (len == 0) {
                    continue;
                }
                // Parse starts here
                if (is_section_ini(line)) {
                    skip_section = false;
                    // Switch to new section (General, game, controls..)
                    get_section_from_ini(line, section);
                    bool is_empty_section = strlen(section) == 0;
                    if (is_empty_section) {
                        THROW_BY_STREAM("Empty section in property file");
                    }
                    if (!strcmp(section, GENERAL_SECTION) || !strcmp(section, GAMES_SECTION) ||
                        !strcmp(section, CONTROLS_SECTION)) {
                        // Main Sections
                        if (actual_section != NULL) {
                            free(actual_section);
                        }
                        actual_section = strdup(section);
                        // the keys of a game or of a control must follow its own section
                        act_rom_config = NULL;
                        act_control = NULL;
                    } else if (actual_section == NULL) {
                        THROW_BY_STREAM("Section before [" GENERAL_SECTION "], [" CONTROLS_SECTION "] and [" GAMES_SECTION "]");
                    } else {
                        // Sub Section of actual section
                        if (!strcmp(actual_section, GAMES_SECTION)) {
                            // As for the controls, the keys of a wrong game section are skipped (before, they went to
                            // the previous game)
                            skip_section = true;
                            act_crc_32 = hex_to_uint32(section);
                            act_rom_config = add_new_game_by_crc32(act_crc_32);
                            skip_section = false;
                        } else if (!strcmp(actual_section, CONTROLS_SECTION)) {
                            skip_section = true;
                            act_control = add_new_delta_default_control_by_undecoded_event(section);
                            skip_section = false;
                        }
                    }
                } else if (!skip_section) {
                    // Data definition for actual section
                    get_key_from_ini(line, key);
                    get_value_from_ini(line, value);
                    bool is_empty_key = strlen(key) == 0;
                    if (is_empty_key) {
                        THROW_BY_STREAM("Empty key in property file");
                    }
                    bool is_empty_value = strlen(value) == 0;
                    if (is_empty_value) {
                        THROW_BY_STREAM("Empty value in property file");
                    }
                    if (actual_section == NULL) {
                        THROW_BY_STREAM("Key before [" GENERAL_SECTION "], [" CONTROLS_SECTION "] and [" GAMES_SECTION "]");
                    }
                    if (!strcmp(actual_section, GENERAL_SECTION)) {
                        if (!set_general_value(key, value, app_conf)) {
                            THROW_BY_STREAM("Invalid key");
                        }
                    } else if (!strcmp(actual_section, GAMES_SECTION)) {
                        if (act_rom_config == NULL) {
                            THROW_BY_STREAM("Key outside a game section");
                        }
                        bool is_game_key = set_game_value(key, value, act_rom_config);
                        if (!is_game_key) {
                            // Override dei controls per i singoli giochi
                            if (!manage_override_control_for_game(key, value, act_rom_config)) {
                                THROW_BY_STREAM("Invalid key or value");
                            }
                        }
                    } else if (!strcmp(actual_section, CONTROLS_SECTION)) {
                        if (act_control == NULL) {
                            THROW_BY_STREAM("Key outside a control section");
                        }
                        if (!set_control_value(key, value, act_control)) {
                            THROW_BY_STREAM("Invalid key or value");
                        }
                    }
                }
            }
            catch (const std::stringstream &ex) {
                ADD_CONFIG_WARNING(ex.str().c_str() << " at line '" << line << "'");
            }
        }
    }
    catch (const std::exception &ex) {
        free(buf);
        if (actual_section != NULL) {
            free(actual_section);
        }
        std::stringstream new_ex(ex.what());
        throw new_ex;
    }
    catch (...) {
        free(buf);
        if (actual_section != NULL) {
            free(actual_section);
        }
        std::stringstream new_ex("Unknown error");
        throw new_ex;
    }
    free(buf);
    sort_config_by_crc_32(&roms_configuration);
    app_conf->num_valid_crc32s = remove_duplicates(&roms_configuration, true);
    if (actual_section != NULL) {
        free(actual_section);
    }

    fix_mobile_config();
    fix_incompatible_options();
}

// The ini (with the whole game database) is written to "<ini>.tmp" and then renamed over the old one, so a save
// interrupted by a crash, a killed app or a full disk no more leaves a truncated ini (before, it was rewritten in
// place without any check). rename() replaces the old file atomically on Linux and Android; where it cannot replace
// an existing file (Windows, maybe the Switch) the old ini is removed first: if the app stops right there, the next
// start takes the ".tmp" (load_configuration()).
static void write_file_ini(std::string ini_content) {
    const string tmp_name = string(properties_file_name) + ".tmp";
    std::ofstream fout(tmp_name.c_str());
    fout << ini_content;
    fout.close();
    if (fout.fail()) {
        Log(LOG_ERROR) << "Unable to write " << tmp_name << ": configuration not saved";
        remove(tmp_name.c_str());
        ADD_POPUP("Configuration not saved", "Unable to write " << tmp_name << " (disk full or read only?)\n\nThe previous configuration is kept.");
        return;
    }
    if (rename(tmp_name.c_str(), properties_file_name) != 0) {
        remove(properties_file_name);
        if (rename(tmp_name.c_str(), properties_file_name) != 0) {
            Log(LOG_ERROR) << "Unable to rename " << tmp_name << " to " << properties_file_name;
        }
    }
}
