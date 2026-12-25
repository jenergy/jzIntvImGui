#include "main.h"

extern gui_util_struct_t gui_util_str;
extern Popup *popup;
extern long loading_millis;

#define TAB_ID_STRING "##images_tabs"

// Portrait, mobile mode: a tap on a game starts it after this time, with the game highlighted (3.0.1)
#define PORTRAIT_LAUNCH_DELAY_MS 400
// Portrait, mobile mode: a finger held still on a game for this time chooses it without starting it (3.0.1)
#define PORTRAIT_LONG_PRESS_MS 500

// Images in turn (3.0.1, as on the Intellivision Sprint, where they fade in and out by themselves; option
// images_in_turn): every image of the selected game stays
// IMAGES_TURN_MS, the last IMAGES_FADE_MS fading out, then the next tab with an image comes in IMAGES_FADE_MS. A new game
// starts from the screenshot; a tab chosen by hand (touch, mouse, Tab key or controller) stops the turns for that game.
#define IMAGES_TURN_MS 5000
#define IMAGES_FADE_MS 300
static int images_turn_rom = -1;        // the game whose images go round
static int images_turn_stopped_rom = -1; // the game whose tab was chosen by hand
static long images_turn_start = 0;      // when the image on display came
static bool images_turn_fade_in = false; // the image on display came by a turn (it fades in)

static void images_turn_stop() {
    images_turn_stopped_rom = gui_util_str.rom_index_selected;
}

// Whether the tab 'tab' of the game has an image: a name, and not a file already found missing (texture -1)
static bool images_turn_has_image(const rom_config_struct_t *rom, int tab) {
    const char *name = tab == 0 ? rom->image_file_name : tab == 1 ? rom->box_file_name : rom->overlay_file_name;
    const uint32_t texture = tab == 0 ? rom->texture_screenshot : tab == 1 ? rom->texture_box : rom->texture_overlay;
    // 3.0.5: the overlay tab also with only the overlay of the right controller
    if (tab == 2 && rom->overlay_right_file_name != NULL && rom->overlay_right_file_name[0] != '\0' &&
        rom->texture_overlay_right != (uint32_t) -1) {
        return true;
    }
    return name != NULL && name[0] != '\0' && texture != (uint32_t) -1;
}

// Called before the tab bar of the images, every frame: changes the tab when it is time, returns the alpha of the image
static float images_turn_update() {
    const long now = get_act_millis();
    const int rom_index = gui_util_str.rom_index_selected;
    if (rom_index != images_turn_rom) {
        images_turn_rom = rom_index;
        images_turn_start = now;
        images_turn_fade_in = false;
        if (images_turn_stopped_rom != rom_index) {
            images_turn_stopped_rom = -1;
        }
        if (app_config_struct.images_in_turn && images_turn_stopped_rom == -1 && gui_util_str.act_tab_index != 0) {
            gui_util_str.act_tab_index = 0;
            gui_util_str.change_tab_index = true;
        }
    }
    if (!app_config_struct.images_in_turn || images_turn_stopped_rom == rom_index || rom_index < 0 ||
        rom_index >= roms_list_struct.total_roms_num) {
        images_turn_fade_in = false;
        return 1.0f;
    }
    if (gui_util_str.roms_list_scrollable.is_dragging || gui_util_str.roms_list_scrollable.is_auto_scrolling) {
        images_turn_start = now; // the list moves: the image waits
        images_turn_fade_in = false;
        return 1.0f;
    }
    const rom_config_struct_t *rom = &roms_list_struct.list[rom_index];
    const int current = gui_util_str.act_tab_index;
    int next = current;
    for (int k = 1; k < 3; k++) {
        if (images_turn_has_image(rom, (current + k) % 3)) {
            next = (current + k) % 3;
            break;
        }
    }
    const long elapsed = now - images_turn_start;
    if (next == current) {
        // No other image: this one stays (no fading)
        if (elapsed >= IMAGES_TURN_MS) {
            images_turn_start = now;
        }
        return (images_turn_fade_in && elapsed < IMAGES_FADE_MS) ? (float) elapsed / IMAGES_FADE_MS : 1.0f;
    }
    if (elapsed >= IMAGES_TURN_MS) {
        gui_util_str.act_tab_index = next;
        gui_util_str.change_tab_index = true;
        images_turn_start = now;
        images_turn_fade_in = true;
        return 0.0f;
    }
    if (elapsed >= IMAGES_TURN_MS - IMAGES_FADE_MS) {
        return (float) (IMAGES_TURN_MS - elapsed) / IMAGES_FADE_MS;
    }
    if (images_turn_fade_in && elapsed < IMAGES_FADE_MS) {
        return (float) elapsed / IMAGES_FADE_MS;
    }
    return 1.0f;
}

void request_for_scroll(int mode) {
    gui_util_str.request_for_update_list_view = true;
    if (mode == RELOAD_ROMS_AND_RECOMPILE_MODE) {
        Log(LOG_INFO) << "Request for reload roms, cache size: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
        gui_util_str.reload_roms_on_refresh = true;
    } else if (mode == RECOMPILE_MODE) {
        Log(LOG_INFO) << "Request for list dirty, cache size: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
        gui_util_str.force_list_to_dirty = true;
    }
}

// Mobile extreme case
void request_for_recompilation_on_change_size_while_dirty() {
    gui_util_str.changed_size_while_cleaning = true;
    gui_util_str.reference_window_width = gui_util_str.act_window_width;
    gui_util_str.reference_window_height = gui_util_str.act_window_height;
    Log(LOG_INFO) << "New reference size: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
    request_for_scroll(RECOMPILE_MODE);
}

float get_position_at_index(int index) {
    if (roms_list_struct.total_roms_num == 0) {
        return 0;
    } else if (gui_util_str.positions->empty()) {
        // Orientation or size change, recompute all..
        Log(LOG_INFO) << "Quick change size..resynch..";
        request_for_recompilation_on_change_size_while_dirty();
        return 1;
    } else {
        return (*gui_util_str.positions)[index];
    }
}

static int get_index_at_scroll_position(float index) {
    if (index < 0) {
        index = 0;
    }
    int res = roms_list_struct.total_roms_num - 1;
    for (int i = 0; i < roms_list_struct.total_roms_num; i++) {
        if (i < gui_util_str.positions->size()) {
            if (get_position_at_index(i) >= index) {
                res = get_position_at_index(i) == index ? i : i - 1;
                break;
            }
        }
    }
    return res;
}

static bool is_selected_game_visible(float scrollbar_pos, int ref_index) {
    if (roms_list_struct.total_roms_num > 0) {
        float max = scrollbar_pos + gui_util_str.roms_child_size.y;
        float act_pos = get_position_at_index(ref_index);
        float act_next_pos = get_position_at_index(ref_index + 1);
        if (act_next_pos >= max || act_pos + 5 < scrollbar_pos) {
            return false;
        }
    }
    return true;
}

static int get_num_jump_for_page_up_or_down(bool down) {
    int num_jump;
    if (!is_selected_game_visible(gui_util_str.roms_list_scrollable.window->Scroll.y, gui_util_str.rom_index_selected)) {
        num_jump = (down ? gui_util_str.roms_per_page : -gui_util_str.roms_per_page);
    } else {
        float act_index_pos = get_position_at_index(gui_util_str.rom_index_selected);
        float next_index_pos = get_position_at_index(gui_util_str.rom_index_selected + 1);
        float diff = (next_index_pos - act_index_pos) / 2;
        int index = get_index_at_scroll_position(act_index_pos + diff + (down ? gui_util_str.roms_child_size.y : -gui_util_str.roms_child_size.y));
        if (index < 0) {
            index = 0;
        } else if (index > roms_list_struct.total_roms_num - 1) {
            index = roms_list_struct.total_roms_num - 1;
        }
        num_jump = index - gui_util_str.rom_index_selected;
    }
    return num_jump;
}

static float get_scroll_position_for_key_pressed(bool down) {
    float res;
    float act_pos = get_position_at_index(gui_util_str.rom_index_selected);
    if (down) {
        float act_next_pos = get_position_at_index(gui_util_str.rom_index_selected + 1);
        res = act_next_pos + ((act_next_pos - act_pos) / 2) - gui_util_str.roms_child_size.y;
    } else {
        res = act_pos - 5;
    }
    return res;
}

static bool custom_is_dragging() {
    // Must be after manage_window_size_changes
    int x, y;

    // To be sure drag is over
    return SDL_GetGlobalMouseState(&x, &y) != 0;
}

void update_positions_ptr() {
    // We cannot update positions before! That's because:
    // In "manage_window_size_changes", we check for window size change. In linux, size change event come out even while
    // we're dragging, but since there would be toooo much events, we want to check size change only when we release mouse.
    // So when it happens, we calculate the center rom index.. but we need to do this using OLD positions, otherwise if our event
    // is generated from an orientation change, we would compute center rom index with wrong positions.
    // This implies that we change positions here, and of course we must be sure we're not dragging mouse, otherwise we would
    // update positions related new orientation, and when we release mouse, manage_window_size_changes would use again wrong positions.
    // The first time always: there are no old positions yet, and the list would use a null pointer (crash on the Switch
    // now and then, 2026-11-18: SDL saw a mouse button pressed during all the start of the app).
    if (gui_util_str.positions == nullptr || !custom_is_dragging()) {
        if (gui_util_str.portrait) {
            gui_util_str.positions = &(gui_util_str.portrait_positions_vec);
            gui_util_str.landscape_positions_vec.clear();
        } else {
            gui_util_str.positions = &(gui_util_str.landscape_positions_vec);
            gui_util_str.portrait_positions_vec.clear();
        }
    }
}

static bool list_is_dirty() {
    return gui_util_str.request_for_update_list_view || gui_util_str.list_is_dirty;
}

long start_millis = 0;

// Dear ImGui >= 1.87 has no io.KeysDown[] indexed by SDL scancode any more: the typed character is mapped
// to its ImGuiKey (letters and digits, the only characters used by the search; ImGuiKey_None otherwise).
static int imgui_key_from_char(ImWchar c) {
    if (c >= 'a' && c <= 'z') return ImGuiKey_A + (c - 'a');
    if (c >= 'A' && c <= 'Z') return ImGuiKey_A + (c - 'A');
    if (c >= '0' && c <= '9') return ImGuiKey_0 + (c - '0');
    return ImGuiKey_None;
}

#ifdef __SWITCH__
// The search by name with a USB keyboard on the Switch (todo S8, 2026-11-20): there SDL sends no text for its keys (its
// text input is the system keyboard, so SDL_StartTextInput is never called: plat_switch.cpp), only the keys. A letter or
// digit key pressed in this frame is taken as its character, the one the text would have given; 0 = none.
int get_switch_key_char() {
    for (int k = ImGuiKey_A; k <= ImGuiKey_Z; k++) {
        if (ImGui::IsKeyPressed((ImGuiKey) k, false)) {
            return 'a' + (k - ImGuiKey_A);
        }
    }
    for (int k = ImGuiKey_0; k <= ImGuiKey_9; k++) {
        if (ImGui::IsKeyPressed((ImGuiKey) k, false)) {
            return '0' + (k - ImGuiKey_0);
        }
    }
    return 0;
}
#endif

void search_by_name(bool *change_rom, int *num_jump, int *last_char, bool *last_char_released) {
    static ostringstream oss;

    ImGuiIO &io = ImGui::GetIO();
#ifdef __SWITCH__
    ImWchar c = io.InputQueueCharacters.Size > 0 ? io.InputQueueCharacters[0] : (ImWchar) get_switch_key_char();
#else
    ImWchar c = io.InputQueueCharacters[0];
#endif
    int act_char = imgui_key_from_char(c); // before: left uninitialized when no scancode matched
    bool concat = true;
    if (act_char == *last_char && !(*last_char_released)) {
        concat = false;
    }
    if (concat) {
        long act_millis = get_act_millis();
        if (act_millis - start_millis > 300) {
            oss.str("");
            oss.clear();
        }
        *last_char = act_char;
        char ch = (c > ' ' && c <= 255) ? (char) c : '?';
        if (roms_list_struct.total_roms_num > 0 && isalnum((unsigned char) ch)) { // 128-255 = negative char: undefined
            oss << ch;
        }
        start_millis = act_millis;
    }

    string data = oss.str();
    std::transform(data.begin(), data.end(), data.begin(), [](unsigned char c) { return std::tolower(c); });
    const char *search_string = data.c_str();
    int len = strlen(search_string);
    if (search_string && len > 0) {
        int index = -1;
        bool forward = false;
        for (int ii = gui_util_str.rom_index_selected + 1; ii < roms_list_struct.total_roms_num; ii++) {
            string game_name_string = roms_list_struct.list[ii].game_name;
            std::transform(game_name_string.begin(), game_name_string.end(), game_name_string.begin(), [](unsigned char c) { return std::tolower(c); });
            const char *game_name_const = game_name_string.c_str();
            if (!strncmp(game_name_const, search_string, len)) {
                index = ii - gui_util_str.rom_index_selected;
                forward = true;
                break;
            }
        }
        if (index == -1) {
            for (int ii = 0; ii < gui_util_str.rom_index_selected; ii++) {
                string game_name_string = roms_list_struct.list[ii].game_name;
                std::transform(game_name_string.begin(), game_name_string.end(), game_name_string.begin(), [](unsigned char c) { return std::tolower(c); });
                const char *game_name_const = game_name_string.c_str();
                if (!strncmp(game_name_const, search_string, len)) {
                    index = gui_util_str.rom_index_selected - ii;
                    forward = false;
                    break;
                }
            }
        }
        if (index != -1) {
            *change_rom = true;
            *num_jump = forward ? index : -index;
        }
    }
}

static void send_linux_fake_event() {
// In Linux, first mouseButtonDown is ignored (why?!) This fixes the problem..
    SDL_Event new_event;
    new_event.type = SDL_MOUSEBUTTONUP;
    SDL_PushEvent(&new_event);
    SDL_Delay(100);
}

static void open_config_window();

// The popup is answered (OK, or Yes / No for a question): it's closed by the next GUI event, the answer is given at once
static void answer_popup() {
    submit_gui_event(CLOSE_POPUP_EVENT, 0, 0);
    if (popup->on_answer != nullptr && !popup->answered) {
        popup->answered = true;
        popup->on_answer(popup->yes_selected);
    }
}

// At the start, the game that Android closed in background can be resumed (point 7 of the todo list, utils/resume.cpp)
static string interrupted_game_path;

static int find_rom_index_by_path(const string &rom_path) {
    for (int i = 0; i < roms_list_struct.total_roms_num; i++) {
        if (roms_list_struct.list[i].available_status != ROM_AVAILABLE_STATUS_NOT_FOUND &&
            roms_list_struct.list[i].file_name != nullptr && get_rom_path(i) == rom_path) {
            return i;
        }
    }
    return -1;
}

static void answer_interrupted_game(bool yes) {
    if (!yes) {
        Log(LOG_INFO) << "Interrupted game not resumed";
        forget_interrupted_game(interrupted_game_path);
        return;
    }
    const int index = find_rom_index_by_path(interrupted_game_path);
    if (index < 0) { // not in the list any more (the list cannot change under the question): kept, as at the start
        Log(LOG_INFO) << "Interrupted game not in the list (kept for when it is): " << interrupted_game_path;
        return;
    }
    // Started as with Enter on that game
    resume_interrupted_game(interrupted_game_path);
    gui_util_str.rom_index_selected = index;
    selected_rom = &(roms_list_struct.list[index]);
    app_config_struct.last_crc32 = selected_rom->crc32;
    send_linux_fake_event();
    submit_gui_event(PREPARE_FOR_LAUNCH_GAME_EVENT, index, 0);
}

// Once, when the list is ready and nothing else is going on. 3.0.5: not while the Options are open (opened in the same
// frame): the question went over them, and "Yes" changed the selected game while the Options held the data of another
// one (saved into the wrong game, data freed twice); now it waits for them to close
// 3.0.6: false again when the list is read again after a change of the roms folder, of "Include subfolders" or of the
// filter of the subfolders (interrupted_game_check_after_reload()): before, a game not in the list at the first check
// was asked only at a start after
static bool interrupted_game_checked = false;
static bool interrupted_game_check_pending = false;
static bool interrupted_game_asked = false; // the question came in this start: not again (one for each start)

void interrupted_game_check_after_reload() {
    // Only while no question came: a question left without an answer comes again at the next start, not after every
    // change of the list (with a game controller, its "Yes" chosen and A pressed to start a game resumed it)
    if (!interrupted_game_asked) {
        interrupted_game_check_pending = true;
    }
}

static void check_interrupted_game() {
    bool &checked = interrupted_game_checked;
    if (checked || popup != nullptr || !gui_events.empty() || gui_util_str.show_config_window) {
        return;
    }
    checked = true;
    // 3.0.5: the last interrupted game that is in the list (one question for each start: the others wait, utils/resume.cpp).
    // A game not in the list keeps its automatic save (before, deleted without a question): it can be in the list again
    // (the roms folder of before, "Include subfolders" on again, also changed in the Options opened before this question
    // came), then the question comes at a start after
    int index = -1;
    for (const string &rom_path : get_interrupted_games()) {
        index = find_rom_index_by_path(rom_path);
        if (index >= 0) {
            interrupted_game_path = rom_path;
            break;
        }
        Log(LOG_INFO) << "Interrupted game not in the list (kept for when it is): " << rom_path;
    }
    if (index < 0) {
        return;
    }
    Log(LOG_INFO) << "Interrupted game: " << interrupted_game_path;
    std::stringstream message;
    message << "Resume the game interrupted when the app was closed?\n\n" << roms_list_struct.list[index].game_name;
    interrupted_game_asked = true;
    add_question_popup("Resume game", message.str().c_str(), answer_interrupted_game);
}

// 3.0.6 (asked by a user): the combo box at the top of the list chooses the games of one subfolder of the first level of
// the roms folder (its deeper subfolders too), or of the roms folder itself, or all of them. It filters the list only
// (load_roms, main.cpp): the roms folder, the BIOS and the paths stay the same. Shown with "Include subfolders" and at
// least one subfolder with games. A mouse or a finger opens it; a game controller, which moves in the list with its own
// keys (get_key_pressed), changes it with its top button (the next entry), with no list opened
static bool subfolder_combo_open = false;   // the list of the combo box was open in the last frame: the keys of the list wait

// 3.0.1: in portrait a game tapped starts a moment later (draw_left_child): the game and when it was tapped. 3.0.3: here
// (they were in draw_left_child), so that opening the Options takes it away: the game started at once when they closed.
// 3.0.6: before the combo box of the subfolders, which takes it away too (the list made again: another game at its index)
static int pending_launch_index = -1;
static long pending_launch_millis = 0;

static bool subfolder_filter_shown() {
    return !roms_list_struct.subfolders.empty();
}

// A name of a folder as Dear ImGui shows it: "##" would hide what follows it (a label with "##" is an id), so "# #";
// and a name that ends with '#' gets a space after it, or its '#' would make a "##" with the id added to the label in
// the list ("Games#" + "##3": "Games" shown)
static string subfolder_label(const string &name) {
    string label = name;
    for (size_t pos = label.find("##"); pos != string::npos; pos = label.find("##", pos + 2)) {
        label.insert(pos + 1, " ");
    }
    if (!label.empty() && label.back() == '#') {
        label += ' ';
    }
    return label;
}

// The entries of the combo box: value (as in the ini) and label
static vector<std::pair<string, string>> subfolder_filter_entries() {
    vector<std::pair<string, string>> entries;
    entries.emplace_back("", "All");
    if (roms_list_struct.root_has_games) {
        entries.emplace_back(ROMS_FILTER_ROOT, "(Roms folder)");
    }
    for (const string &folder : roms_list_struct.subfolders) {
        entries.emplace_back(folder, subfolder_label(folder));
    }
    return entries;
}

static void set_subfolder_filter(const string &value) {
    if (value == app_config_struct.roms_subfolder_filter) {
        return;
    }
    Log(LOG_INFO) << "Subfolder filter: '" << value << "'";
    free(app_config_struct.roms_subfolder_filter);
    app_config_struct.roms_subfolder_filter = strdup(value.c_str());
    pending_launch_index = -1; // a game tapped just before (portrait) does not start: the list is made again
    save_config_file();
    request_for_scroll(RELOAD_ROMS_AND_RECOMPILE_MODE); // made again from the database, as for "Hide unavailable games"
    interrupted_game_check_after_reload();
}

// A game controller: the next entry, round
static void step_subfolder_filter() {
    if (!subfolder_filter_shown()) {
        return;
    }
    const vector<std::pair<string, string>> entries = subfolder_filter_entries();
    int current = 0;
    for (int i = 0; i < (int) entries.size(); i++) {
        if (entries[i].first == roms_list_struct.subfolder_filter) {
            current = i;
        }
    }
    const int n = (int) entries.size();
    set_subfolder_filter(entries[(current + 1) % n].first);
}

static void draw_subfolder_filter(float width) {
    const vector<std::pair<string, string>> entries = subfolder_filter_entries();
    const char *preview = entries[0].second.c_str();
    for (const std::pair<string, string> &entry : entries) {
        if (entry.first == roms_list_struct.subfolder_filter) {
            preview = entry.second.c_str();
        }
    }
    Push_buttons_size(true); // as high as the "Options" button
    ImGui::SetNextItemWidth(width);
    // Not reached by the navigation of Dear ImGui (a game controller on Android and on the Switch): A, which launches the
    // game of the list, would open it too
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    string choice;
    bool chosen = false;
    subfolder_combo_open = ImGui::BeginCombo("##subfolders", preview, ImGuiComboFlags_HeightLarge);
    if (subfolder_combo_open) {
        for (int i = 0; i < (int) entries.size(); i++) {
            const std::pair<string, string> &entry = entries[i];
            const bool selected = entry.first == roms_list_struct.subfolder_filter;
            // its index as id: a folder called "All" or "(Roms folder)" is another entry
            if (ImGui::Selectable((entry.second + "##" + std::to_string(i)).c_str(), selected)) {
                choice = entry.first;
                chosen = true;
            }
            if (selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::PopItemFlag();
    Pop_buttons_size();
    if (chosen) {
        set_subfolder_filter(choice);
    }
}

// The files of the Intellivision Sprint next to the ROMs (3.0.1, utils/sprint_files.cpp): at the start, when the list is
// ready, after the question of the interrupted game and nothing else going on. Not asked while no game has something to
// import. 3.0.3: asked again only when there is something else to import than at the last answer (a game added with its
// Sprint files, images that are not in their folders any more...), never twice for the same things, also after "No"
// (then the "Sprint files..." button of the General options). Before, it was asked once ever.
static void answer_sprint_files(bool yes) {
    if (yes) {
        sprint_files_import();
        request_for_scroll(RELOAD_ROMS_AND_RECOMPILE_MODE);
    }
    // What is left to import (after "Yes" nothing, unless a copy failed) is what was answered
    int games_to_change = 0;
    sprint_files_count(&games_to_change, &app_config_struct.sprint_files_asked);
    save_config_file();
}

// 3.0.6: false again when the list is read again after the roms folder or "Include subfolders" changed in the Options
// (sprint_files_check_after_reload()): before, the question came only at the start, also when the roms folder was chosen
// afterwards (the first start of a new installation: the default roms folder, with nothing to import)
static bool sprint_files_checked = false;
static bool sprint_files_check_pending = false;

void sprint_files_check_after_reload() {
    sprint_files_check_pending = true;
}

static void check_sprint_files() {
    bool &checked = sprint_files_checked;
    // 3.0.5: not while the Options are open (as check_interrupted_game): "Yes" imported into the selected game and the
    // Game tab, holding its data of before, wrote them back at Save & Close
    if (checked || popup != nullptr || !gui_events.empty() || gui_util_str.show_config_window) {
        return;
    }
    checked = true;
    int games_to_change = 0;
    uint64_t plan = 0;
    const int games_with_files = sprint_files_count(&games_to_change, &plan);
    const bool answered = plan == app_config_struct.sprint_files_asked;
    Log(LOG_INFO) << "Sprint files: " << games_with_files << " games have them, " << games_to_change << " would change"
                  << (games_to_change > 0 && answered ? " (already answered)" : "");
    if (games_to_change > 0 && !answered) {
        add_question_popup(SPRINT_FILES_TITLE, sprint_files_question(games_to_change).c_str(), answer_sprint_files);
    }
}

void manage_key_pressed_main(bool any_popup_visible) {
    static int last_char = 0;
    static bool last_char_released = true;
    last_char_released = last_char == 0 || !ImGui::IsKeyDown((ImGuiKey) last_char);
    if (last_char_released && last_char != 0) {
        last_char = 0;
    }

    if (!list_is_dirty() && gui_events.empty()) {
        int rom_index_sel = gui_util_str.rom_index_selected;
        bool change_rom = false;
        int num_jump = 0;
        bool scroll_before = false;
        int pressed = get_key_pressed();
        if (subfolder_combo_open) {
            pressed = 0; // 3.0.6: the list of the combo box of the subfolders is open: the keys of the list wait
        }
        // Tab and Options work with an empty list too (Options = where the roms folder is chosen)
        if (pressed == TAB_KEY_INDEX || pressed == TAB_BACK_KEY_INDEX || pressed == OPTIONS_KEY_INDEX ||
            roms_list_struct.total_roms_num > 0) {
            if (pressed != 0) {
                if (!any_popup_visible) {
                    switch (pressed) {
                        case OPTIONS_KEY_INDEX:
                            open_config_window();
                            break;
                        case FILTER_NEXT_KEY_INDEX:
                            step_subfolder_filter(); // 3.0.6
                            break;
                        case RIGHT_KEY_INDEX:
                            // Right
                            change_rom = true;
                            num_jump = app_config_struct.num_roms_jump;
                            break;
                        case LEFT_KEY_INDEX:
                            // Left
                            change_rom = true;
                            num_jump = -app_config_struct.num_roms_jump;
                            break;
                        case DOWN_KEY_INDEX:
                            // Down
                            change_rom = true;
                            num_jump = +1;
                            break;
                        case UP_KEY_INDEX:
                            // Up
                            change_rom = true;
                            num_jump = -1;
                            break;
                        case ENTER_KEY_INDEX:
                            // Enter
                            if (roms_list_struct.list[rom_index_sel].available_status == ROM_AVAILABLE_STATUS_NOT_FOUND) {
                                ADD_POPUP("Game not found", "Unable to start, game is not in roms path");
                            } else {
                                // 3.0.6: the game started is the chosen one (the first game of a subfolder, chosen
                                // at once while the one chosen before is hidden by the list of the subfolders)
                                app_config_struct.last_crc32 = roms_list_struct.list[rom_index_sel].crc32;
                                send_linux_fake_event();
                                submit_gui_event(PREPARE_FOR_LAUNCH_GAME_EVENT, rom_index_sel, 0);
                            }
                            break;
                        case TAB_KEY_INDEX:
                            // Tab
//                            if (gui_util_str.show_config_window) {
//                                gui_util_str.configuration_act_tab_index++;
//                                if (gui_util_str.configuration_act_tab_index > gui_util_str.num_configs_tabs - 1) {
//                                    gui_util_str.configuration_act_tab_index = 0;
//                                }
//                                gui_util_str.configuration_change_tab_index = true;
//                            } else {
                            gui_util_str.act_tab_index = (gui_util_str.act_tab_index + 1) % 3; // Screenshots, Boxes, Overlays
                            gui_util_str.change_tab_index = true;
                            images_turn_stop(); // chosen by hand: no more turns for this game (3.0.1)
//                            }
                            break;
                        case TAB_BACK_KEY_INDEX:
                            // Shift+Tab, L of a game controller (3.0.1): the previous tab of the images
                            gui_util_str.act_tab_index = (gui_util_str.act_tab_index + 2) % 3; // Screenshots, Boxes, Overlays
                            gui_util_str.change_tab_index = true;
                            images_turn_stop(); // chosen by hand: no more turns for this game
                            break;
                        case PGDOWN_KEY_INDEX:
                            // PgDown
                            change_rom = true;
                            num_jump = get_num_jump_for_page_up_or_down(true);
                            scroll_before = true;
                            break;
                        case PGUP_KEY_INDEX:
                            // PgUp
                            change_rom = true;
                            num_jump = get_num_jump_for_page_up_or_down(false);
                            scroll_before = true;
                            break;
                        case 9:
                            search_by_name(&change_rom, &num_jump, &last_char, &last_char_released);
                            // Search by name
                            break;
                        default:
                            break;
                    }
                    if (change_rom) {
                        gui_util_str.rom_index_selected += num_jump;
                        if ((gui_util_str.rom_index_selected) < 0) {
                            (gui_util_str.rom_index_selected) = 0;
                        } else if ((gui_util_str.rom_index_selected) > roms_list_struct.total_roms_num - 1) {
                            (gui_util_str.rom_index_selected) = roms_list_struct.total_roms_num - 1;
                        }
                        app_config_struct.last_crc32 = roms_list_struct.list[gui_util_str.rom_index_selected].crc32;
                        selected_rom = &(roms_list_struct.list[gui_util_str.rom_index_selected]);

                        // We could automatically scroll here (= call force_scroll), but we launch event just to avoid increment of callers
                        float next_scroll = -1;
                        if (!scroll_before) {
                            // Up, down, left or right pressed
                            if (!is_selected_game_visible(gui_util_str.roms_list_scrollable.window->Scroll.y, gui_util_str.rom_index_selected)) {
                                next_scroll = get_scroll_position_for_key_pressed(num_jump > 0);
                            }
                        } else {
                            // Page down or page up pressed
                            float act_scroll_pos = gui_util_str.roms_list_scrollable.window->Scroll.y;
                            next_scroll = act_scroll_pos + (num_jump > 0 ? gui_util_str.roms_child_size.y : -gui_util_str.roms_child_size.y);
                            if (!is_selected_game_visible(next_scroll, gui_util_str.rom_index_selected)) {
                                next_scroll = get_scroll_position_for_key_pressed(num_jump > 0);
                            }
                        }
                        if (next_scroll != -1) {
                            submit_gui_event(SCROLL_EVENT, GO_EXACTLY_AT_THIS_POSITION, next_scroll);
                        }
                    }
                } else {
                    // Popup: Enter answers (OK, or the highlighted Yes / No of a question), the arrows choose Yes or No
                    if (pressed == ENTER_KEY_INDEX) {
                        answer_popup();
                    } else if ((pressed == LEFT_KEY_INDEX || pressed == RIGHT_KEY_INDEX) && popup->on_answer != nullptr) {
                        popup->yes_selected = !popup->yes_selected;
                    }
                }
            }
        }
    }
}

static void get_center_rom_index(int *dest_rom_index, float *dest_rom_scroll_offset) {
    gui_util_str.reference_window_width = gui_util_str.act_window_width;
    gui_util_str.reference_window_height = gui_util_str.act_window_height;
    float act_scrollbar_pos = gui_util_str.roms_list_scrollable.window->Scroll.y;
    float middle = act_scrollbar_pos + (gui_util_str.roms_child_size.y / 2);
    int res_int = get_index_at_scroll_position(middle);
    float diff = 1;
    float max = 1;
    *dest_rom_index = res_int;
    if (res_int >= 0) {
        diff = middle - get_position_at_index(res_int);
        max = get_position_at_index(res_int + 1) - get_position_at_index(res_int);
    }
    *dest_rom_scroll_offset = diff / max;
    Log(LOG_INFO) << "Computed center for size " << app_config_struct.window_width << "x" << app_config_struct.window_height << " ---> " << *dest_rom_index;
}


// "Options" button, or Start / + of a game controller (with gamepad navigation the button, below the list of the
// games, could be reached only after the last game)
static void open_config_window() {
    pending_launch_index = -1;
    // This will be used on exit config window, to scroll in the correct position
    get_center_rom_index(&gui_util_str.par_int, &gui_util_str.par_float);
    gui_util_str.show_config_window = true;
    gui_util_str.show_demo_window = false;
    gui_util_str.flip_demo_window = false;
    // 3.0.4: the backup data of the Options made at once. Before, only in the main loop of the next frame, after the
    // events of that frame: closed there by Back or B (plat_android.cpp, plat_switch.cpp), the Options compared and
    // freed the backup data of their previous closing a second time (free_backup_data does not clear the pointers)
    if (gui_util_str.reset_backup_data) {
        reset_backup_data();
        gui_util_str.reset_backup_data = false;
    }
}

static void force_scroll(int rom_index, float scrollOffset) {
    ImGuiWindow *window = gui_util_str.roms_list_scrollable.window;
    float dest;
    int index = rom_index;
    if (index == GO_EXACTLY_AT_THIS_POSITION) {
        Log(LOG_INFO) << "Scrolling to exact position:" << scrollOffset;
        dest = scrollOffset;
    } else {
        if (index == USE_CURRENT_ROM_INDEX) {
            Log(LOG_INFO) << "Scrolling keeping centered index " << USE_CURRENT_ROM_INDEX << " (centering selected rom)";
            index = gui_util_str.rom_index_selected;
            // On android, at startup there's the glitch due to the fact that resolution changes
            // (from the one with nav/status bars to the other one without nav/status bars).
            // So a double scroll is triggered.
            // We set here as center the selected rom index, that will be used in the second scroll to
            // have the correct rom selected
            gui_util_str.par_int = index;
            gui_util_str.par_float = 0.5;
            scrollOffset = 0.5;
        } else {
            Log(LOG_INFO) << "Scrolling keeping centered index " << index;
        }
        float middle = (gui_util_str.roms_child_size.y / 2);
        float pos = get_position_at_index(index);
        float wanted_scrollbar_pos = pos - middle;
        float max = get_position_at_index(index + 1) - get_position_at_index(index);
        float diff = max * scrollOffset;
        dest = wanted_scrollbar_pos + diff;
    }
    window->ScrollTargetCenterRatio.y = 0.0f;
    window->ScrollTarget.y = dest;
}

#ifdef __ANDROID__
// Version of the edges of the screen used by the margins of the list: they change also without a change of size (the
// band of the camera hole and the rounded corners go to the other side when the device turns by 180 degrees, point 9
// of the todo list)
static int list_edges_version = 0;
#endif

static void update_clean_data() {
    app_config_struct.window_width = gui_util_str.act_window_width;
    app_config_struct.window_height = gui_util_str.act_window_height;
    gui_util_str.last_splitter_size_left = gui_util_str.splitter_size_left;
}

static bool manage_window_size_changes() {
    bool mouse_released = false;
    bool res = false;
    bool edges_changed = false;
#ifdef __ANDROID__
    edges_changed = get_screen_edges_version() != list_edges_version;
#endif

    if (app_config_struct.window_width != gui_util_str.act_window_width ||
        app_config_struct.window_height != gui_util_str.act_window_height || edges_changed) {

        mouse_released = !custom_is_dragging();
    }

    if (mouse_released) {
        // Window size changed and we're no more dragging window: we need to update list!

        if (app_config_struct.mobile_mode) {
            gui_util_str.roms_list_scrollable.stop_scroll();
        }

        request_for_scroll(RECOMPILE_MODE);
        res = true;
    }
    return res;
}

static void set_pixel_percentage(int whole, float val_float, double *perc) {
    float whole_float = (float) whole;
    float ratio = 100 * (val_float / whole_float);
    *perc = ratio;
}

static bool manage_left_right_splitter_changes() {
    bool res = false;
    if (gui_util_str.last_splitter_size_left != gui_util_str.splitter_size_left) {
        bool mouse_released = !ImGui::IsMouseDown(0);
        if (!mouse_released) {
            // Temporary position
            set_pixel_percentage(gui_util_str.main_window_size.x, gui_util_str.splitter_size_left, &(app_config_struct.roms_list_width_percentage));
            if (app_config_struct.roms_list_width_percentage > 80) {
                app_config_struct.roms_list_width_percentage = 80;
            } else if (app_config_struct.roms_list_width_percentage < 20) {
                app_config_struct.roms_list_width_percentage = 20;
            }
        } else {
            // Definitive position
            // Left/right splitter: we need to recalculate positions
            set_pixel_percentage(gui_util_str.main_window_size.x, gui_util_str.splitter_size_left, &(app_config_struct.roms_list_width_percentage));
            Log(LOG_INFO) << "Left-Right Splitter moved";
            request_for_scroll(RECOMPILE_MODE);
            res = true;
        }
    }
    return res;
}

static void manage_up_down_splitter_changes() {
    if (gui_util_str.last_splitter_size_up == -1) {
        gui_util_str.last_splitter_size_up = gui_util_str.splitter_size_up;
    }
    if (gui_util_str.last_splitter_size_up != gui_util_str.splitter_size_up) {
        bool mouse_released = !ImGui::IsMouseDown(0);

        if (!mouse_released) {
            // Temporary position
            set_pixel_percentage(gui_util_str.main_window_size.y, gui_util_str.splitter_size_up, &(app_config_struct.image_height_percentage));
            if (app_config_struct.image_height_percentage > 80) {
                app_config_struct.image_height_percentage = 80;
            } else if (app_config_struct.image_height_percentage < 20) {
                app_config_struct.image_height_percentage = 20;
            }
        } else {
            // Definitive position
            set_pixel_percentage(gui_util_str.main_window_size.y, gui_util_str.splitter_size_up, &(app_config_struct.image_height_percentage));
            // Up/Down splitter: we don't need to recalculate positions
            Log(LOG_INFO) << "Up-Down Splitter moved";
            gui_util_str.update_graphic_child = true;
            gui_util_str.last_splitter_size_up = gui_util_str.splitter_size_up;
        }
    }
}

static void compute_roms_per_page() {
    gui_util_str.roms_per_page = 0;
    if (roms_list_struct.total_roms_num > 0) {
        float act_scrollbar_pos = gui_util_str.roms_list_scrollable.window->Scroll.y;
        int first = get_index_at_scroll_position(act_scrollbar_pos);
        float max = act_scrollbar_pos + (gui_util_str.roms_child_size.y);
        int last = get_index_at_scroll_position(max);

        int roms_per_page = 0;
        for (int i = first; i < last; i++) {
            roms_per_page++;
            if (roms_list_struct.list[i].double_row) {
                roms_per_page++;
            }
        }
        gui_util_str.roms_per_page = roms_per_page;
    }
}

static void check_for_clean_status() {
    // Dear Imgui compute wrongly scrollbar position..we need to fill the list a couple of times in order to have correct values
    float max_scroll = gui_util_str.roms_list_scrollable.window->ScrollMax.y;
    bool clean = false;
    if (gui_util_str.portrait) {
        int diff = max_scroll - gui_util_str.portrait_max_scrollbar_pos;
        if (!diff) {
            clean = true;
//            gui_util_str.mobile_portrait_positions = gui_util_str.positions_ptr;
        } else {
            gui_util_str.portrait_max_scrollbar_pos = max_scroll;
        }
    } else {
        int diff = max_scroll - gui_util_str.landscape_max_scrollbar_pos;
        if (!diff) {
            clean = true;
//            gui_util_str.mobile_landscape_positions = gui_util_str.positions_ptr;
        } else {
            gui_util_str.landscape_max_scrollbar_pos = max_scroll;
        }
    }

    if (clean) {
        if (gui_util_str.reference_window_width != gui_util_str.act_window_width ||
            gui_util_str.reference_window_height != gui_util_str.act_window_height) {
            Log(LOG_INFO) << "Size changed while list dirty";
            request_for_recompilation_on_change_size_while_dirty();
        } else {
            Log(LOG_INFO) << "List clean";
            if (!custom_is_dragging()) {
                update_clean_data();
            }
            gui_util_str.list_is_dirty = false;
            gui_util_str.show_loading = false;
            gui_util_str.force_list_to_dirty = false;

            compute_roms_per_page();
        }
    }
}

// 3.0.4: the window of the text of the popup drawn last, and its popup: keys_of_popup_over_options() scrolls it
static Popup *popup_of_text_window = nullptr;
static ImGuiWindow *popup_text_window = nullptr;

static bool show_popup(Popup *p, int act_window_width, int act_window_height) {
    bool res = false;

    string ok_button_message_string = "OK";
    const char *ok_button_message = ok_button_message_string.c_str();

    ImVec2 window_size_vec;
    window_size_vec.x = act_window_width / 2;
    window_size_vec.y = act_window_height / 3;
    ImVec2 window_pos_vec(act_window_width / 4, act_window_height / 3);
    // 3.0.1: a long text (the "?" of the options, the messages of jzIntv when a game can't start) gets a bigger popup,
    // so that it can be read without scrolling (a child of Dear ImGui doesn't scroll with a finger)
    size_t text_length = 0;
    for (const std::string &m: p->messages) {
        text_length += m.size();
    }
    bool big = text_length > 200;
    if (!big) {
        // 3.0.3: also a shorter text that does not fit in the small popup (a big font on a narrow screen: the text of a
        // popup scrolls only with its scrollbar). Its lines as Dear ImGui wraps them, against the height left by the
        // title and the button
        const ImGuiStyle &style = ImGui::GetStyle();
        const float wrap = window_size_vec.x - 2 * style.WindowPadding.x - style.ScrollbarSize;
        float text_height = 0;
        for (const std::string &m: p->messages) {
            text_height += ImGui::CalcTextSize(m.c_str(), nullptr, false, wrap).y + style.ItemSpacing.y;
        }
        big = wrap > 0 && text_height > window_size_vec.y - 3 * ImGui::GetFrameHeightWithSpacing();
    }
    if (big) {
        if (act_window_height > act_window_width) {
            // portrait: the lines are short, the text is long
            window_size_vec.x = act_window_width * 0.9f;
            window_size_vec.y = act_window_height * 0.75f;
            window_pos_vec = ImVec2(act_window_width * 0.05f, act_window_height * 0.12f);
        } else {
            window_size_vec.x = act_window_width * 0.8f;
            window_size_vec.y = act_window_height * 0.6f;
            window_pos_vec = ImVec2(act_window_width * 0.1f, act_window_height * 0.2f);
        }
    }
    ImGui::SetNextWindowPos(window_pos_vec);
    ImGui::SetNextWindowSize(window_size_vec, ImGuiCond_Always);
    ImGui::OpenPopup(p->title); // called every frame: Dear ImGui keeps the already open popup open
    ImGuiWindowFlags flags = get_window_flags(true, true, true, false);
    // A popup must be begun with BeginPopupModal() and closed with EndPopup(). Before: Begin() with
    // ImGuiWindowFlags_Popup | ImGuiWindowFlags_Modal and End(), which Dear ImGui 1.93 refuses (assertion).
    if (!ImGui::BeginPopupModal(p->title, nullptr, flags)) {
        return false;
    }

    // Messages
    ImGui::BeginChild("messagesPopup", ImVec2{0, window_size_vec.y - app_config_struct.buttons_size - 3 * gui_util_str.border.y});
    popup_of_text_window = p;
    popup_text_window = ImGui::GetCurrentWindow();
    std::set<std::string>::iterator messages_it = p->messages.begin();
    while (messages_it != p->messages.end()) {
        const std::string &message = *messages_it;
        if (message.find("http://") == std::string::npos && message.find("https://") == std::string::npos) {
            ImGui::TextWrapped("%s", message.c_str());
        } else {
            // 3.0.2: line by line, and a line that is an address is a link that opens the browser (draw_popup_link,
            // configuration_window.cpp; e.g. the guide in the "?" of the keyboard hack file)
            size_t start = 0;
            while (true) {
                const size_t end = message.find('\n', start);
                const std::string line = message.substr(start, end == std::string::npos ? std::string::npos : end - start);
                if (line.rfind("http://", 0) == 0 || line.rfind("https://", 0) == 0) {
                    draw_popup_link(line.c_str());
                } else {
                    ImGui::TextWrapped("%s", line.c_str());
                }
                if (end == std::string::npos) {
                    break;
                }
                start = end + 1;
            }
        }
        messages_it++;
    }
    ImGui::EndChild();

    ImGui::Separator();

    // Ok Button, or Yes and No for a question
    ImGui::BeginChild("okPopup", ImVec2{0, 0});
    Push_buttons_size(true);
    if (p->on_answer == nullptr) {
        const ImVec2 &ok_button_message_size = ImGui::CalcTextSize(ok_button_message, nullptr, true);
        ImGui::SetCursorPos(ImVec2((ImGui::GetCurrentWindow()->Size.x - ok_button_message_size.x) / 2, ImGui::GetCurrentWindowRead()->Size.y - app_config_struct.buttons_size));
        if (ImGui::Button("OK")) {
            res = true;
        }
    } else {
        // Both as wide, the one chosen with the arrows / D-pad highlighted
        const ImGuiStyle &style = ImGui::GetStyle();
        const float button_width = ImGui::CalcTextSize("Yes").x + 4 * style.FramePadding.x;
        const float spacing = button_width / 2;
        ImGui::SetCursorPos(ImVec2((ImGui::GetCurrentWindow()->Size.x - 2 * button_width - spacing) / 2, ImGui::GetCurrentWindowRead()->Size.y - app_config_struct.buttons_size));
        for (int i = 0; i < 2; i++) {
            const bool yes = i == 0;
            const bool highlighted = yes == p->yes_selected;
            if (!yes) {
                ImGui::SameLine(0, spacing);
            }
            if (highlighted) {
                ImGui::PushStyleColor(ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive]);
            }
            if (ImGui::Button(yes ? "Yes" : "No", ImVec2(button_width, 0))) {
                p->yes_selected = yes;
                res = true;
            }
            if (highlighted) {
                ImGui::PopStyleColor();
            }
        }
    }
    Pop_buttons_size();
    ImGui::EndChild();
    ImGui::SetItemDefaultFocus();
    ImGui::EndPopup();
    return res;
}

static void manage_popup() {
    if (popup != nullptr) {
        if (show_popup(popup, gui_util_str.act_window_width, gui_util_str.act_window_height)) {
            if (app_config_struct.mobile_mode) {
                gui_util_str.force_unhover = true;
            }
            answer_popup();
        }
    }
}

// 3.0.1: the popup also over the Options window (main.cpp). Before, while the Options were open the main window (and its
// popup) was not drawn: a popup made there (the "?" buttons, a message of a field) came only after closing them. Its
// answer closes it at once: the event CLOSE_POPUP_EVENT of answer_popup() is handled by the main window only, so it
// would wait for the Options to close (and then close the popup open at that moment, maybe another one).
void manage_popup_over_options() {
    if (popup != nullptr && show_popup(popup, gui_util_str.act_window_width, gui_util_str.act_window_height)) {
        if (app_config_struct.mobile_mode) {
            gui_util_str.force_unhover = true;
        }
        if (popup->on_answer != nullptr && !popup->answered) {
            popup->answered = true;
            popup->on_answer(popup->yes_selected);
        }
        free_popup();
    }
}

// A popup answered on the list is closed by the event CLOSE_POPUP_EVENT (answer_popup), at most one in the queue
static bool close_popup_pending() {
    for (const GuiEvent *gui_event : gui_events) {
        if (gui_event->event == CLOSE_POPUP_EVENT) {
            return true;
        }
    }
    return false;
}

// 3.0.5: the Escape key (desktop, Android) and the Back key of Android with a popup open close the popup: a message as
// with OK; a question WITHOUT an answer, so it comes again at a next start (the question "Resume game": "No" deletes the
// automatic save of the interrupted game, the Back key must not do it, also when other games are played before; the
// question of the Sprint files: not recorded as answered). The B button of a game controller never reaches the Options or
// the app while a popup is open. Before, they closed the Options under a popup without saving them (a "?" of the Options:
// the changes were lost and the popup stayed, over the list), or with a popup over the list they quit the app. True if a
// popup was closed or is closing (plat_desktop.cpp, plat_android.cpp: then nothing else is closed)
bool back_key_on_popup() {
    if (popup == nullptr) {
        return false;
    }
    if (popup->answered || close_popup_pending()) {
        // Already closing (answered, or OK pressed): the key does nothing. A second key in that moment, before the popup
        // was closed by the next GUI event, quit the app
        return true;
    }
    const bool question = popup->on_answer != nullptr;
    popup->answered = true; // on_answer is never called: no answer
    if (gui_util_str.show_config_window) {
        free_popup(); // over the Options: closed at once, as with Enter (keys_of_popup_over_options)
    } else {
        answer_popup(); // closed by the next GUI event, as with a click on its button (on_answer skipped: answered)
    }
    Log(LOG_INFO) << (question ? "Question closed without an answer" : "Popup closed") << " with the Escape or Back key";
    return true;
}

// 3.0.3: the keys of a popup over the Options, as in the main window (manage_key_pressed_main): Enter or A answers (OK,
// or the highlighted Yes / No of a question), the arrows or the D-pad choose Yes or No. Before, only a touch, the mouse
// or the navigation of Dear ImGui (A twice: into the text of the popup, then on its button). Called before the Options are
// drawn (manage_key_pressed_config), when a key is pressed: the popup closes in this frame
void keys_of_popup_over_options() {
    if (popup == nullptr || popup->answered) {
        return;
    }
    const ImGuiKey activate = ImGui::GetIO().ConfigNavSwapGamepadButtons ? ImGuiKey_GamepadFaceRight : ImGuiKey_GamepadFaceDown;
    if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) ||
        ImGui::IsKeyPressed(activate, false)) {
        if (popup->on_answer != nullptr) {
            popup->answered = true;
            popup->on_answer(popup->yes_selected);
        }
        free_popup();
    } else if (popup->on_answer != nullptr &&
               (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false) || ImGui::IsKeyPressed(ImGuiKey_RightArrow, false) ||
                ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, false) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false))) {
        popup->yes_selected = !popup->yes_selected;
    } else if (popup_of_text_window == popup && popup_text_window != nullptr) {
        // 3.0.4: up and down (arrows, D-pad, left stick, also held) scroll a text longer than the popup. Since 3.0.3 A
        // answers at once, so the navigation of Dear ImGui never went into the text: with only a game controller or a
        // remote (Nintendo Switch on the TV, Fire TV) the rest of a long "?" could not be read
        const int dir = (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) ||
                         ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown)) ? 1 :
                        (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) ||
                         ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp)) ? -1 : 0;
        if (dir != 0) {
            const float step = 3 * ImGui::GetTextLineHeightWithSpacing();
            ImGui::SetScrollY(popup_text_window, ImClamp(popup_text_window->Scroll.y + dir * step, 0.0f,
                                                         popup_text_window->ScrollMax.y));
        }
    }
}

// 3.0.4: before every game (suspend_gui, main.cpp). After the game Dear ImGui and SDL start again: the clock of SDL
// starts from 0 (SDL_Quit) and the windows of Dear ImGui are new. Before, the times kept from before the game made the
// image of the selected game transparent and still for as long as the app had run before it (the turn of the images),
// a game tapped in portrait and started at once with A or Enter could start again by itself later, and the scrolling
// of the text of a popup could reach a window of the old context
void reset_main_window_before_game() {
    images_turn_rom = -1;
    images_turn_fade_in = false;
    pending_launch_index = -1;
    popup_of_text_window = nullptr;
    popup_text_window = nullptr;
}

static bool Splitter(bool split_vertically, float thickness, float *size1, float *size2, float min_size1, float min_size2, float splitter_long_axis_size = -1.0f, const char *ide = "") {
    using namespace ImGui;
    ImGuiContext &g = *GImGui;
    ImGuiWindow *window = g.CurrentWindow;
    ImGuiID id = window->GetID(ide);
    ImRect bb;
    bb.Min.x = window->DC.CursorPos.x + (split_vertically ? ImVec2(*size1, 0.0f) : ImVec2(0.0f, *size1)).x;
    bb.Min.y = window->DC.CursorPos.y + (split_vertically ? ImVec2(*size1, 0.0f) : ImVec2(0.0f, *size1)).y;
    bb.Max.x = bb.Min.x + CalcItemSize(split_vertically ? ImVec2(thickness, splitter_long_axis_size) : ImVec2(splitter_long_axis_size, thickness), 0.0f, 0.0f).x;
    bb.Max.y = bb.Min.y + CalcItemSize(split_vertically ? ImVec2(thickness, splitter_long_axis_size) : ImVec2(splitter_long_axis_size, thickness), 0.0f, 0.0f).y;
    return SplitterBehavior(bb, id, split_vertically ? ImGuiAxis_X : ImGuiAxis_Y, size1, size2, min_size1, min_size2, 0.0f);
}

static void draw_left_right_splitter() {
    if (list_is_dirty()) {
        ImVec2 size = gui_util_str.main_window_size;
        if (app_config_struct.mobile_mode && gui_util_str.portrait) {
            gui_util_str.splitter_size_left = gui_util_str.act_window_width;
            gui_util_str.splitter_size_right = gui_util_str.act_window_width;
            gui_util_str.splitter_left_right_percent_in_pixels = gui_util_str.act_window_width / 2;
        } else {
            int splitter_size_x = get_pixel_percentage(size.x, app_config_struct.roms_list_width_percentage);
            gui_util_str.splitter_size_left = splitter_size_x;
            gui_util_str.splitter_size_right = size.x - splitter_size_x;
            gui_util_str.splitter_left_right_percent_in_pixels = ((int) 20 * size.x / 100) + MY_FAVOURITE_BORDER;
        }
    }
    Splitter(true, gui_util_str.splitter_tickness, &(gui_util_str.splitter_size_left), &gui_util_str.splitter_size_right, gui_util_str.splitter_left_right_percent_in_pixels, gui_util_str.splitter_left_right_percent_in_pixels, -1, "##Splitter_left_right");
    if (list_is_dirty()) {
        ImGuiContext &g = *GImGui;
        ImGuiWindow *window = g.CurrentWindow;
        ImRect rect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); // was window->DC.LastItemRect
        ImVec2 pos = ImGui::GetCursorPos();
        rect.Min.x -= pos.x;
        rect.Min.x -= gui_util_str.main_window_pos.x;
        rect.Max.x -= pos.x;
        rect.Max.x -= gui_util_str.main_window_pos.x;
        gui_util_str.left_right_splitter_rect = rect;
    }
}

static void draw_up_down_splitter() {
    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        ImVec2 size = gui_util_str.main_window_size;
        int splitter_size_y = get_pixel_percentage(size.y, app_config_struct.image_height_percentage);
        gui_util_str.splitter_size_up = splitter_size_y;
        gui_util_str.splitter_size_down = size.y - splitter_size_y;
        gui_util_str.splitter_up_down_percent_in_pixels = ((int) 20 * size.y / 100) + MY_FAVOURITE_BORDER;
    }
    Splitter(false, gui_util_str.splitter_tickness, &gui_util_str.splitter_size_up, &gui_util_str.splitter_size_down, gui_util_str.splitter_up_down_percent_in_pixels, gui_util_str.splitter_up_down_percent_in_pixels, -1, "##Splitter_up_down");
    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        ImGuiContext &g = *GImGui;
        ImGuiWindow *window = g.CurrentWindow;
        ImRect rect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); // was window->DC.LastItemRect
        ImVec2 pos = ImGui::GetCursorPos();
        rect.Min.y -= pos.y;
        rect.Min.y -= gui_util_str.main_window_pos.y;
        rect.Max.y -= pos.y;
        rect.Max.y -= gui_util_str.main_window_pos.y;
        gui_util_str.up_down_splitter_rect = rect;
    }
}

static bool create_next_window(ImVec2 pos, ImVec2 window_size_vec, bool no_title_bar, bool no_scroll_bar, bool no_scroll_with_mouse, bool no_focus, const char *title) {
    ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(window_size_vec, ImGuiCond_Always);
    ImGuiWindowFlags window_flags = get_window_flags(no_title_bar, no_scroll_bar, no_scroll_with_mouse, no_focus);

    if (!ImGui::Begin(title, nullptr, window_flags)) {
        // Early out if the window is collapsed, as an optimization.
        ImGui::End();
        return false;
    }
    return true;
}

static void draw_left_child() {
    float selectable_height;
    ImGuiSelectableFlags mobile_selectable_flags = ImGuiSelectableFlags_SelectOnClick | ImGuiSelectableFlags_AllowDoubleClick;

    ImVec2 pos_vec2 = {0, 0};

    if (list_is_dirty()) {
        int width = gui_util_str.splitter_size_left - MY_FAVOURITE_BORDER + gui_util_str.border.x;
        int height = gui_util_str.main_window_size.y;
        gui_util_str.left_child_size.x = width;
        gui_util_str.left_child_size.y = height;

        ImGui::SetCursorPos(pos_vec2);
        ImGui::BeginChild("left_child", gui_util_str.left_child_size, false);
        ImGuiWindow *win = ImGui::GetCurrentWindowRead();
        gui_util_str.left_child_pos.x = win->Pos.x;
        gui_util_str.left_child_pos.y = win->Pos.y;
    } else {
        ImGui::SetCursorPos(pos_vec2);
        ImGui::BeginChild("left_child", gui_util_str.left_child_size, false);
    }

    create_next_window(gui_util_str.left_child_pos, gui_util_str.left_child_size, false, true, true, false, "Roms");
    const ImVec2 &title_bar_size = ImGui::GetCursorPos();
    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        int width = gui_util_str.left_child_size.x - (2 * (float) gui_util_str.border.x);
        int height = gui_util_str.left_child_size.y - title_bar_size.y - app_config_struct.buttons_size - gui_util_str.border.y - 2 * MY_FAVOURITE_BORDER;
        if (subfolder_filter_shown()) { // 3.0.6: the combo box of the subfolders above the list
            height -= app_config_struct.buttons_size + (int) ImGui::GetStyle().ItemSpacing.y;
        }
        gui_util_str.roms_child_size.x = width;
        gui_util_str.roms_child_size.y = height;
        gui_util_str.title_bar_size = title_bar_size;
    }

    // 3.0.6: the combo box of the subfolders, as wide as the list
    if (subfolder_filter_shown()) {
        draw_subfolder_filter(gui_util_str.roms_child_size.x);
    } else {
        subfolder_combo_open = false;
    }

    /////////////// Roms child  ////////////////////
    ImGui::BeginChild("roms_child", gui_util_str.roms_child_size, true);
    if (gui_util_str.border.x == -1) {
        ImVec2 border = ImGui::GetCursorPos();
        gui_util_str.border = border;
    }
    if (gui_util_str.roms_list_scrollable.window == nullptr) {
        gui_util_str.roms_list_scrollable.window = ImGui::GetCurrentWindowRead();
    }

    if (roms_list_struct.total_roms_num > 0) {
        if (list_is_dirty()) {
            gui_util_str.positions->clear();
            gui_util_str.rom_index_selected = -1;
            selectable_height = round(gui_util_str.roms_list_scrollable.window->Size.y / 10);
            if (selectable_height < font_size * 2 + MY_FAVOURITE_BORDER) {
                selectable_height = font_size * 2 + MY_FAVOURITE_BORDER;
            }
            gui_util_str.selectable_imvec.x = gui_util_str.roms_list_scrollable.window->Size.x;
            gui_util_str.selectable_imvec.y = selectable_height;

            gui_util_str.roms_names.clear();
            for (int i = 0; i < roms_list_struct.total_roms_num; i++) {
                char *key_game_name = wrap_string_by_size(roms_list_struct.list[i].game_name,
                                                          gui_util_str.left_child_size.x -
                                                          app_config_struct.scrollbar_size -
                                                          2 * gui_util_str.border.x -
                                                          4 * MY_FAVOURITE_BORDER);
                // Name (wrapped on two rows if needed) + "##<crc32>" as Dear ImGui id. Before, a char[100]: a name of
                // ~85+ characters overflowed it. wrap_string_by_size() returned NULL when nothing fitted (before point
                // 17 of the todo list; now it puts at least one character on the first row): the checks stay, harmless.
                const char *game_name = roms_list_struct.list[i].game_name;
                string key = key_game_name != nullptr ? key_game_name : (game_name != nullptr ? game_name : "");
                key.append("##").append(to_string((int) roms_list_struct.list[i].crc32));
                free(key_game_name);
                gui_util_str.roms_names.emplace_back(key);
                if (key.find('\n') != string::npos) {
                    roms_list_struct.list[i].double_row = true;
                } else {
                    roms_list_struct.list[i].double_row = false;
                }

                if (roms_list_struct.list[i].crc32 == app_config_struct.last_crc32) {
                    gui_util_str.rom_index_selected = i;
                }
            }
            if (gui_util_str.rom_index_selected == -1) {
                gui_util_str.rom_index_selected = 0;
                // 3.0.6: a game only hidden by the list of the subfolders stays the chosen one (last_crc32), chosen
                // again when it is shown (back to "All"); before, the first game of the subfolder took its place
                bool hidden_by_filter = false;
                if (!roms_list_struct.subfolder_filter.empty()) {
                    for (const listed_rom_t &rom : roms_list_struct.all_roms) {
                        hidden_by_filter |= rom.crc32 == app_config_struct.last_crc32;
                    }
                }
                if (!hidden_by_filter) {
                    app_config_struct.last_crc32 = roms_list_struct.list[gui_util_str.rom_index_selected].crc32;
                }
            }
            selected_rom = &(roms_list_struct.list[gui_util_str.rom_index_selected]);
        }

        // 3.0.1 (a swipe should not choose a game):
        // with a finger the game is chosen when the finger is lifted, and only after a tap: not if the finger moved
        // more than the slop, not if the touch only stopped the list scrolling by itself. Before, at the touch
        // (SelectOnClick), so a swipe chose the game it started on. The rest is as before (portrait: the tap starts the
        // game; landscape and Switch: two taps; mouse and controller unchanged).
        static bool touch_stopped_scroll = false;
        // 3.0.1 (in portrait a game could no more be chosen without starting it, e.g.
        // to see its Options; before, a swipe chose it, the defect above): in portrait, a finger held still on a game
        // for PORTRAIT_LONG_PRESS_MS chooses it at once (highlighted while the finger is still down) and the game does
        // not start when the finger is lifted
        const bool portrait_touch = TOUCH_UI && gui_util_str.portrait && app_config_struct.mobile_mode;
        static bool long_press_done = false;
        if (ImGui::IsMouseClicked(0)) {
            touch_stopped_scroll = gui_util_str.roms_list_scrollable.is_auto_scrolling;
            long_press_done = false;
        }
        const float touch_slop = font_size * 0.4f > 5 ? font_size * 0.4f : 5;
        const bool touch_moved = touch_stopped_scroll || ImGui::GetIO().MouseDragMaxDistanceSqr[0] > touch_slop * touch_slop;

        // 3.0.1 (the game that starts should be seen, even for a moment): in portrait a tap starts the game, and it
        // started in the same frame, so the game chosen was never
        // seen highlighted. Now the tap selects it (highlighted, with its images) and the game starts
        // PORTRAIT_LAUNCH_DELAY_MS later; if the list is scrolled in the meantime, it does not start.
        if (pending_launch_index >= 0) {
            // 3.0.4: nor with a popup on the screen (a tap while the list was loading, then the question of the
            // interrupted game or of the Sprint files: the game started under the question)
            if (gui_util_str.roms_list_scrollable.is_dragging || gui_util_str.roms_list_scrollable.is_auto_scrolling ||
                popup != nullptr) {
                pending_launch_index = -1;
            } else if (get_act_millis() - pending_launch_millis >= PORTRAIT_LAUNCH_DELAY_MS) {
                const int index = pending_launch_index;
                pending_launch_index = -1;
                if (index == gui_util_str.rom_index_selected) {
                    send_linux_fake_event();
                    submit_gui_event(PREPARE_FOR_LAUNCH_GAME_EVENT, index, 0);
                }
            }
        }

        for (int i = 0; i < roms_list_struct.total_roms_num; i++) {
            if (roms_list_struct.list[i].available_status == ROM_AVAILABLE_STATUS_FOUND) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 1.0f, 0.0f, 1.0f));
            } else if (roms_list_struct.list[i].available_status == ROM_AVAILABLE_STATUS_NOT_FOUND) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.0f, 0.0f, 1.0f));
            } else {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 0.0f, 1.0f));
            }

            // While scrolling (mobile mode), don't highlight
            if (!gui_util_str.force_unhover) {
                gui_util_str.force_unhover = (gui_util_str.roms_list_scrollable.is_dragging ||
                                              gui_util_str.roms_list_scrollable.is_auto_scrolling);
            }
            bool selectable_res = false;
            if (!gui_util_str.roms_names.empty()) {
                const char *label = gui_util_str.roms_names[i].c_str();
                if (app_config_struct.mobile_mode) {
                    bool stop_highlight = (gui_util_str.roms_list_scrollable.is_dragging ||
                                           gui_util_str.roms_list_scrollable.is_auto_scrolling);
                    // While scrolling, don't highlight selected
                    bool is_selected = !stop_highlight && gui_util_str.rom_index_selected == i;
                    // Don't highlight the item under the finger: only the selected item is coloured.
                    // Before Dear ImGui 1.93 this was an extra parameter added to Dear ImGui's Selectable().
                    if (!is_selected) {
                        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
                        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
                    }
                    selectable_res = ImGui::Selectable(label, is_selected, mobile_selectable_flags, gui_util_str.selectable_imvec);
                    if (!is_selected) {
                        ImGui::PopStyleColor(2);
                    }
                } else {
#ifdef __SWITCH__
                    // With a finger, as in mobile mode above but with the rows of the desktop: the selected game is not
                    // highlighted while the list scrolls, and the game under the finger never is
                    const bool touch = ImGui::GetIO().MouseSource == ImGuiMouseSource_TouchScreen;
                    const bool is_selected = gui_util_str.rom_index_selected == i &&
                                             !(touch && (gui_util_str.roms_list_scrollable.is_dragging ||
                                                         gui_util_str.roms_list_scrollable.is_auto_scrolling));
                    if (touch && !is_selected) {
                        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
                        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
                    }
                    selectable_res = ImGui::Selectable(label, is_selected,
                                                       ImGuiSelectableFlags_SelectOnClick | ImGuiSelectableFlags_AllowDoubleClick);
                    if (touch && !is_selected) {
                        ImGui::PopStyleColor(2);
                    }
#else
                    selectable_res = ImGui::Selectable(label,
                                                       gui_util_str.rom_index_selected == i,
                                                       ImGuiSelectableFlags_SelectOnClick | ImGuiSelectableFlags_AllowDoubleClick);
#endif
                }
            }
            // Long press in portrait (see long_press_done above): the game held by the finger is chosen now
            if (portrait_touch && !long_press_done && ImGui::IsItemActive() && ImGui::IsMouseDown(0) && !touch_moved &&
                ImGui::GetIO().MouseDownDuration[0] * 1000.0f >= PORTRAIT_LONG_PRESS_MS) {
                long_press_done = true;
                gui_util_str.rom_index_selected = i;
                selected_rom = &(roms_list_struct.list[i]);
                app_config_struct.last_crc32 = selected_rom->crc32;
            }
            // With a finger (see touch_moved above): the first touch only waits for the release; a release after a
            // swipe chooses nothing. The second touch of a double tap is reported by Dear ImGui when the finger touches
            // (and its release is not: imgui_widgets.cpp, is_double_click_release), so it stays as before. A
            // controller (no mouse button pressed or released) chooses as before.
            const bool finger_tap = selectable_res && TOUCH_UI && ImGui::IsMouseReleased(0) && !touch_moved;
            if (selectable_res && TOUCH_UI) {
                if (ImGui::IsMouseReleased(0)) {
                    if (touch_moved) {
                        selectable_res = false;
                        gui_util_str.force_unhover = false;
                    }
                } else if (ImGui::IsMouseClicked(0) && !ImGui::IsMouseDoubleClicked(0)) {
                    selectable_res = false;
                }
            }
            if (selectable_res) {
                bool launch_game = (gui_util_str.portrait && app_config_struct.mobile_mode)
                                   ? ImGui::IsMouseReleased(0) : ImGui::IsMouseDoubleClicked(0);

                // Prevent selection on mobile click while scrolling (a tap with a finger is known not to scroll)
                launch_game &= finger_tap || !gui_util_str.force_unhover;
                // A long press in portrait only chooses the game (see long_press_done above)
                launch_game &= !(portrait_touch && long_press_done);

                gui_util_str.rom_index_selected = i;
                selected_rom = &(roms_list_struct.list[gui_util_str.rom_index_selected]);
                app_config_struct.last_crc32 = selected_rom->crc32;
                gui_util_str.force_unhover = false;

                // A double click must be done in the exact mouse position for both clicks.
                // This is quiet impossible in mobile mode.
                // So, in mobile mode (only landscape) we force a double click when second click is done
                // in the same item of first click, even if it's not in the same exact mouse position
                // (3.0.1: the two taps are counted when the finger is lifted, it was when it touched)
                if (!launch_game &&
                    ImGui::IsItemHovered() &&
                    TOUCH_UI &&
                    !gui_util_str.portrait &&
                    finger_tap) {
                    long millis = get_act_millis();
                    if (gui_util_str.rom_index_selected == gui_util_str.last_rom_index_selected) {
                        if (millis - gui_util_str.last_rom_index_millis < 500) {
                            launch_game = true;
                        }
                    }
                    gui_util_str.last_rom_index_selected = gui_util_str.rom_index_selected;
                    gui_util_str.last_rom_index_millis = millis;
                }

                if (launch_game && ImGui::IsItemHovered()) {
                    // OK, really start game
                    find_bios_again(gui_util_str.rom_index_selected); // 3.0.6: copied into the roms folder after the list was read
                    int execbinstatus = selected_rom->use_tutorvision_exec? roms_list_struct.tutorvisionExecBinStatus :roms_list_struct.execBinStatus;
                    int grombinstatus = selected_rom->use_tutorvision_grom? roms_list_struct.tutorvisionGromBinStatus :roms_list_struct.gromBinStatus;
                    if (execbinstatus != 0 && grombinstatus != 0) {
                        if (selected_rom->available_status == ROM_AVAILABLE_STATUS_NOT_FOUND) {
                            ADD_POPUP("Game not found", "Unable to start, game is not in roms path");
                        } else if (gui_util_str.portrait && app_config_struct.mobile_mode && finger_tap) {
                            // Started a moment later (see pending_launch_index above)
                            pending_launch_index = gui_util_str.rom_index_selected;
                            pending_launch_millis = get_act_millis();
                        } else {
                            send_linux_fake_event();
                            submit_gui_event(PREPARE_FOR_LAUNCH_GAME_EVENT, gui_util_str.rom_index_selected, 0);
                        }
                    } else {
                        ADD_POPUP("Bios not found", "Unable to start, at least one mandatory bios (exec.bin and grom.bin) not found in roms path.");
                    }
                }
            }
            if (list_is_dirty()) {
                float pos = gui_util_str.roms_list_scrollable.window->DC.CursorPosPrevLine.y -
                            gui_util_str.roms_list_scrollable.window->DC.CursorStartPos.y;
                gui_util_str.positions->push_back(pos);
            }

            ImGui::Separator();
            ImGui::PopStyleColor();
        }

        if (list_is_dirty()) {
            // Position of (n+1)th element
            float pos = gui_util_str.roms_list_scrollable.window->DC.CursorPos.y -
                        gui_util_str.roms_list_scrollable.window->DC.CursorStartPos.y;
            gui_util_str.positions->push_back(pos);
        }
    } else {
        ImGui::Text("No games found. \nPlease select roms folder.");
    }

    if (TOUCH_UI) {
        gui_util_str.roms_list_scrollable.scroll();
    }

    ImGui::EndChild();

    //////////  Little offset   /////////
    const ImVec2 &old_pos = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(old_pos.x, old_pos.y + MY_FAVOURITE_BORDER));

    //////////  Config window   /////////
    Push_buttons_size(true);

    // 3.0.3: "Go to game" at the right edge, away from "Options" (it was right after it)
    const float right_edge_x = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    if (ImGui::Button("Options")) {
        open_config_window();
    }

    if (roms_list_struct.total_roms_num > 0 && !list_is_dirty()) {
        float act_scrollbar_pos = gui_util_str.roms_list_scrollable.window->Scroll.y;
        bool res = is_selected_game_visible(act_scrollbar_pos, gui_util_str.rom_index_selected);
        if (!res) {
            const char *go_to_game = "Go to game";
            const float go_to_game_w = ImGui::CalcTextSize(go_to_game, NULL, true).x + 2 * ImGui::GetStyle().FramePadding.x;
            const float options_end_x = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + ImGui::GetStyle().ItemSpacing.x;
            ImGui::SameLine(right_edge_x - go_to_game_w > options_end_x ? right_edge_x - go_to_game_w : 0.0f);
            if (ImGui::Button(go_to_game)) {
                gui_util_str.center_at_rom_index_if_needed = true;
                request_for_scroll(SIMPLE_SCROLL_MODE);
            }
        }
    }

    Pop_buttons_size();

    ImGui::End();
    ImGui::EndChild();
}

// Image
static void draw_right_up_child() {
    ImVec2 pos = {0, 0};

    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        int width = gui_util_str.splitter_size_right - MY_FAVOURITE_BORDER - gui_util_str.border.x - gui_util_str.splitter_tickness;
        int height = gui_util_str.splitter_size_up - MY_FAVOURITE_BORDER;
        gui_util_str.right_up_child_size.x = width;
        gui_util_str.right_up_child_size.y = height;

        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_up_child", gui_util_str.right_up_child_size, false);
        ImGuiWindow *win = ImGui::GetCurrentWindowRead();
        gui_util_str.right_up_child_pos.x = win->Pos.x;
        gui_util_str.right_up_child_pos.y = win->Pos.y;
    } else {
        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_up_child", gui_util_str.right_up_child_size, false);
    }

    create_next_window(gui_util_str.right_up_child_pos, gui_util_str.right_up_child_size, false, true, true, false, "Images");

    if (roms_list_struct.total_roms_num > 0) {
        int tab_selected = 0;
        ImGuiID id = ImGui::GetCurrentWindow()->GetID(TAB_ID_STRING);
        int tab_size_pixel = 0; // no tab bar drawn (window skipped this frame): nothing to subtract (was not set)
        // As the tabs of the Options (3.0.1): the selected one orange, apart as far as the width allows
        static const char *const image_tabs[] = {"Screenshot", "Box", "Overlay"};
        const float image_alpha = images_turn_update(); // images in turn (3.0.1)
        push_tab_bar_style(image_tabs, 3);
        if (ImGui::BeginTabBar(TAB_ID_STRING, ImGuiTabBarFlags_None)) {
            ImGuiTabBar *tab_bar = (*GImGui).TabBars.GetOrAddByKey(id);
            tab_size_pixel = tab_bar->BarRect.Max.y - tab_bar->BarRect.Min.y;
            // A tab touched or clicked, also the one already selected, stops the images in turn for this game (3.0.1)
            const bool screenshot_open = ImGui::BeginTabItem("Screenshot");
            if (ImGui::IsItemClicked()) {
                images_turn_stop();
            }
            if (screenshot_open) {
                ImGui::EndTabItem();
            }

            const bool box_open = ImGui::BeginTabItem("Box");
            if (ImGui::IsItemClicked()) {
                images_turn_stop();
            }
            if (box_open) {
                ImGui::EndTabItem();
            }

            // The overlay of the controller (shown on every platform; on Android its pieces also go on the keys)
            const bool overlay_open = ImGui::BeginTabItem("Overlay");
            if (ImGui::IsItemClicked()) {
                images_turn_stop();
            }
            if (overlay_open) {
                ImGui::EndTabItem();
            }

            ImGuiID act_id = tab_bar->SelectedTabId;
            int actual_id = -1;
            for (int t = 0; t < tab_bar->Tabs.Size && t < 3; t++) {
                if (tab_bar->Tabs[t].ID == act_id) {
                    actual_id = t;
                }
            }
            if (actual_id != -1 && gui_util_str.act_tab_index != actual_id && !gui_util_str.change_tab_index) {
                gui_util_str.change_tab_index = true;
                gui_util_str.act_tab_index = actual_id;
                images_turn_stop(); // a tab touched or clicked: no more turns for this game (3.0.1)
            }

            if (gui_util_str.change_tab_index) {
                set_tab_index(gui_util_str.act_tab_index);
                gui_util_str.change_tab_index = false;
            }
            tab_selected = get_tab_index();
            ImGui::EndTabBar();
        }
        pop_tab_bar_style();

        ImVec2 siz = gui_util_str.right_up_child_size;
        siz.x -= 2 * gui_util_str.border.x;
        siz.y -= tab_size_pixel;
        siz.y -= gui_util_str.title_bar_size.y;
        siz.y -= gui_util_str.border.y;
        manage_image_window(siz,
                            &roms_list_struct,
                            &app_config_struct,
                            tab_selected,
                            gui_util_str.rom_index_selected,
                            gui_util_str.roms_list_scrollable.window->Scroll.y,
                            &(gui_util_str.roms_list_scrollable),
                            &(gui_util_str.last_roms_checked_millis),
                            &(gui_util_str.last_rom_index_checked),
                            image_alpha
        );
    }
    ImGui::End();
    ImGui::EndChild();
}

// Description
static void draw_right_down_child() {

    float pos_x = 0;
    float pos_y = gui_util_str.up_down_splitter_rect.Max.y + MY_FAVOURITE_BORDER;
    ImVec2 pos = {pos_x, pos_y};

    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        int width = gui_util_str.splitter_size_right - MY_FAVOURITE_BORDER - gui_util_str.border.x - gui_util_str.splitter_tickness;
        int height = gui_util_str.splitter_size_down - MY_FAVOURITE_BORDER - gui_util_str.splitter_tickness;
        gui_util_str.right_down_child_size.x = width;
        gui_util_str.right_down_child_size.y = height;

        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_down_child", gui_util_str.right_down_child_size, false);
        ImGuiWindow *win = ImGui::GetCurrentWindowRead();
        gui_util_str.right_down_child_pos.x = win->Pos.x;
        gui_util_str.right_down_child_pos.y = win->Pos.y;
    } else {
        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_down_child", gui_util_str.right_down_child_size, false);
    }

    create_next_window(gui_util_str.right_down_child_pos, gui_util_str.right_down_child_size, false, false, false, false, "Description");

    if (gui_util_str.description_scrollable.window == nullptr) {
        gui_util_str.description_scrollable.window = ImGui::GetCurrentWindow();
    }

    if (roms_list_struct.total_roms_num > 0) {
        ImGui::TextWrapped(
                "%s", is_memory_blank(selected_rom->description)
                      ? "No description available"
                      : selected_rom->description);
    }
    if (TOUCH_UI) {
        gui_util_str.description_scrollable.scroll();
    }
    // Right stick of a game controller: scrolls the description, faster when pushed more (Switch todo S3). The
    // description has no widgets, so Dear ImGui's gamepad navigation cannot scroll it.
    float stick = ImGui::GetKeyData(ImGuiKey_GamepadRStickDown)->AnalogValue -
                  ImGui::GetKeyData(ImGuiKey_GamepadRStickUp)->AnalogValue;
    if (stick != 0.0f && !gui_util_str.show_config_window) {
        // Up to 15 lines per second
        ImGui::SetScrollY(ImGui::GetScrollY() + stick * 15.0f * ImGui::GetTextLineHeight() * ImGui::GetIO().DeltaTime);
    }
    ImGui::End();
    ImGui::EndChild();
}

static void draw_right_child() {
    ImGui::SameLine();

    float pos_x = gui_util_str.left_right_splitter_rect.Max.x + MY_FAVOURITE_BORDER + gui_util_str.border.x;
    float pos_y = 0;
    ImVec2 pos = {pos_x, pos_y};

    if (list_is_dirty() || gui_util_str.update_graphic_child) {
        int width = gui_util_str.splitter_size_right - MY_FAVOURITE_BORDER - gui_util_str.border.x - gui_util_str.splitter_tickness;
        int height = gui_util_str.main_window_size.y;
        gui_util_str.right_child_size.x = width;
        gui_util_str.right_child_size.y = height;

        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_child", gui_util_str.right_child_size, false);
    } else {
        ImGui::SetCursorPos(pos);
        ImGui::BeginChild("right_child", gui_util_str.right_child_size, false);
    }

    draw_up_down_splitter();
    draw_right_up_child();   // Image
    draw_right_down_child(); // Description
    ImGui::EndChild();
    gui_util_str.update_graphic_child = false;
}

static void draw_img(bool background) {
    const ImVec2 &old_pos = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(0, 0));
    if (background) {
        draw_background(gui_util_str.main_window_size);
    } else {
        draw_loading(gui_util_str.main_window_size);
    }
    ImGui::SetCursorPos(old_pos);
}

static void draw_window() {
    if (gui_util_str.show_loading && list_is_dirty()) {
        if (loading_millis == -1) {
            loading_millis = get_act_millis();
        }
        draw_img(false);
    } else if (loading_millis != -1) {
        long act_millis = get_act_millis();
        if (act_millis - loading_millis < 250) {
            draw_img(false);
        } else {
            loading_millis = -1;
            gui_util_str.show_loading = false;
        }
    }
    if (list_is_dirty()) {
        gui_util_str.main_window_size.x = gui_util_str.act_window_width;
        gui_util_str.main_window_size.y = gui_util_str.act_window_height;
        gui_util_str.main_window_pos.x = 0;
        gui_util_str.main_window_pos.y = 0;

        int left_gap_pixels = 0;
        int right_gap_pixels = 0;
        int top_gap_pixels = 0;
        int bottom_gap_pixels = 0;
#ifdef __ANDROID__
        list_edges_version = get_screen_edges_version(); // before the edges are read: a change after it is not lost
#endif
        get_gap_pixels(&left_gap_pixels, &right_gap_pixels, &top_gap_pixels, &bottom_gap_pixels);

        if (app_config_struct.mobile_mode) {
            if (gui_util_str.portrait) {
                gui_util_str.main_window_size.y -= bottom_gap_pixels;
                gui_util_str.main_window_size.y -= top_gap_pixels;
                gui_util_str.main_window_pos.y = top_gap_pixels;
            } else {
                gui_util_str.main_window_size.x -= right_gap_pixels;
                gui_util_str.main_window_size.x -= left_gap_pixels;
                gui_util_str.main_window_pos.x = left_gap_pixels;
            }
        }
    }
    create_next_window(gui_util_str.main_window_pos, gui_util_str.main_window_size, true, true, true, true, "jzIintv");
    draw_img(true);
    draw_left_right_splitter();
    draw_left_child();
    if (!(app_config_struct.mobile_mode && gui_util_str.portrait)) {
        draw_right_child();
    }
    ImGui::End();
}

static bool manage_next_gui_event() {
    bool res = false;
    static long millis;
    GuiEvent *act_gui_event = nullptr;

    if (!gui_events.empty()) {
        act_gui_event = gui_events.front();
        gui_events.erase(gui_events.begin());
    }

    if (act_gui_event != nullptr) {
        res = true;
        int par_int = act_gui_event->param_int;
        float par_float = act_gui_event->param_float;
        bool emulation_ok;
        switch (act_gui_event->event) {
            case SCROLL_EVENT:
                force_scroll(par_int, par_float);
                break;
            case START_GAME_EVENT:
                if ((get_act_millis() - millis) < 10) {
                    submit_gui_event(START_GAME_EVENT, par_int, par_float);
                } else {
                    app_config_struct.starting_game = false;
                    save_config_file();
                    if (app_config_struct.custom_font_loaded) {
                        ImGui::PopFont();
                        app_config_struct.custom_font_loaded = false;
                    }
                    suspend_gui();

                    // Must be resetted otherwise changing resolution by command line (-z2, -z3) would fail between multiple emulations
                    window_x = 0;
                    window_y = 0;
                    if (app_config_struct.mobile_mode) {
                        init_effective_and_config_game_controls(find_roms_config_index(gui_util_str.rom_index_selected));
                    }
                    init_jzintv_screen_references();

                    emulation_ok = start_emulation(gui_util_str.rom_index_selected);
                    resume_game_ended();
                    gui_util_str.center_at_rom_index_if_needed = true;
                    app_config_struct.act_player = 0;
                    if (app_config_struct.mobile_mode) {
                        clear_effective_and_config_game_controls();
                    }
                    reset_mappings();
                    resume_gui();
                    app_config_struct.ending_game = true;

                    if (!emulation_ok) {
                        gui_util_str.par_int = gui_util_str.rom_index_selected;
                        gui_util_str.par_float = 0;
                        request_for_scroll(RELOAD_ROMS_AND_RECOMPILE_MODE);
                    } else {
                        request_for_scroll(SIMPLE_SCROLL_MODE);
                    }
                    start_millis = 0;
                    emulation_end();
                }
                break;
            case PREPARE_FOR_LAUNCH_GAME_EVENT:
                app_config_struct.starting_game = true;
                get_center_rom_index(&gui_util_str.par_int, &gui_util_str.par_float);
                submit_gui_event(START_GAME_EVENT, par_int, par_float);
                millis = get_act_millis();
                emulation_start();
                SDL_StopTextInput();
                break;
            case CLOSE_POPUP_EVENT:
                free_popup();
                break;
        }
        delete (act_gui_event);
    }
    return res;
}

static bool need_center_rom_index() {
    float act_scrollbar_pos = gui_util_str.roms_list_scrollable.window->Scroll.y;
    bool res = !is_selected_game_visible(act_scrollbar_pos, gui_util_str.rom_index_selected);
    return res;
}

void check_for_update_list() {
    if (!list_is_dirty()) {
        bool sent_request = manage_window_size_changes();
        if (!app_config_struct.mobile_mode || !gui_util_str.portrait) {
            if (!sent_request) {
                sent_request = manage_left_right_splitter_changes();
            }
            if (!sent_request) {
                if (!(app_config_struct.mobile_mode && gui_util_str.portrait)) {
                    manage_up_down_splitter_changes();
                }
            }
        }
        if (sent_request) {
            // List is dirty now
            gui_util_str.reference_window_width = gui_util_str.act_window_width;
            gui_util_str.reference_window_height = gui_util_str.act_window_height;
            Log(LOG_INFO) << "New reference size will be: " << gui_util_str.reference_window_width << "x" << gui_util_str.reference_window_height;
            if (gui_util_str.par_int == -1) {
                if (gui_util_str.positions != nullptr) {
                    get_center_rom_index(&gui_util_str.par_int, &gui_util_str.par_float);
                } else {
                    gui_util_str.par_int = gui_util_str.rom_index_selected;
                    gui_util_str.par_float = 0;
                }
            }
        }
    }

    // Manage list data
    if (gui_util_str.request_for_update_list_view) {
        int parInt;
        float parFloat;
        // Need to reload roms ( = complete refresh: reload roms, update list graphics and scroll)
        // Need to update list graphics, and then scroll
        if (gui_util_str.reload_roms_on_refresh) {
            // Reloading list of roms from fileSystem
            // 1 - At beginning of app
            // 2 - When we switch flag "Hide unavailable games"
            // 3 - When jzIntv emulation fails
            // 4 - When we add a game to DB
            gui_util_str.list_is_dirty = true;
            update_roms_list();
            gui_util_str.show_loading = true;
            gui_util_str.reload_roms_on_refresh = false;
            if (sprint_files_check_pending) { // 3.0.6: the files of the Sprint counted again in the new list
                sprint_files_check_pending = false;
                sprint_files_checked = false;
            }
            if (interrupted_game_check_pending) { // 3.0.6: the interrupted games looked for again in the new list
                interrupted_game_check_pending = false;
                interrupted_game_checked = false;
            }
            parInt = USE_CURRENT_ROM_INDEX;
            parFloat = NOT_NEEDED;
        } else if (gui_util_str.force_list_to_dirty) {
            // On window size change
            // On splitter move
            // On text size, on buttons size or on scrollbar size change
            gui_util_str.list_is_dirty = true;
            gui_util_str.force_list_to_dirty = false;
            parInt = gui_util_str.par_int;
            parFloat = gui_util_str.par_float;
        } else {
            // Simple scroll
            parInt = gui_util_str.force_center_at_rom_index ? USE_CURRENT_ROM_INDEX : gui_util_str.par_int;
            parFloat = gui_util_str.force_center_at_rom_index ? NOT_NEEDED : gui_util_str.par_float;
        }

        gui_util_str.force_center_at_rom_index = false;

        if (list_is_dirty()) {
            if (gui_util_str.reload_roms_on_refresh || gui_util_str.portrait) {
                gui_util_str.portrait_max_scrollbar_pos = -1;
//                    gui_util_str.mobile_portrait_scrollbar_pos = -1;
//                    gui_util_str.mobile_portrait_positions = nullptr;
//                    gui_util_str.mobile_portrait_scrollbar_index = -1;
//                    gui_util_str.mobile_portrait_scrollbar_index_offset = -1;
            }
            if (gui_util_str.reload_roms_on_refresh || !gui_util_str.portrait) {
                gui_util_str.landscape_max_scrollbar_pos = -1;
//                    gui_util_str.mobile_landscape_scrollbar_pos = -1;
//                    gui_util_str.mobile_landscape_positions = nullptr;
//                    gui_util_str.mobile_landscape_scrollbar_index = -1;
//                    gui_util_str.mobile_landscape_scrollbar_index_offset = -1;
            }
        }

        // Add scroll event: it will be used when list will be clean again
        submit_gui_event(SCROLL_EVENT, parInt, parFloat);
        gui_util_str.request_for_update_list_view = false;
    }
    gui_util_str.changed_size_while_cleaning = false;
}

void draw_main_window() {
    if (!app_config_struct.starting_game) {
        update_positions_ptr();
        manage_popup(); // Show popup if needed
        draw_window();
    }

    if (list_is_dirty()) {
        if (!gui_util_str.request_for_update_list_view) {
            // This condition can happen when returning from emulation or config window
            check_for_clean_status();
        }
    } else if (!gui_util_str.changed_size_while_cleaning) {
        check_interrupted_game();
        if (popup == nullptr && gui_events.empty()) {
            check_sprint_files(); // after the question of the interrupted game (3.0.1)
        }
        if (!manage_next_gui_event()) {
            if (gui_util_str.center_at_rom_index_if_needed) {
                if (need_center_rom_index()) {
                    Log(LOG_INFO) << "Selected rom not visible, requesting scroll";
                    gui_util_str.force_center_at_rom_index = true;
                    request_for_scroll(SIMPLE_SCROLL_MODE);
                }
                gui_util_str.center_at_rom_index_if_needed = false;
            } else {
                if (gui_util_str.par_int != -1 && !gui_util_str.show_config_window) {
                    Log(LOG_INFO) << "____________________";
                    gui_util_str.par_int = -1;
                }
            }
        }
    }
}
