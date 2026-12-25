#include "main.h"
#include <ImGuiFileDialog.h> // IGFD_VERSION, for the About tab

extern Popup *popup; // the popup on display (popup.cpp), answered with the keys over the Options (3.0.3)

#define TAB_CONFIGURATION_ID_STRING "##configuration_tabs"

extern void request_for_scroll(int mode);

extern gui_util_struct_t gui_util_str;

// One per link of the About tab (index of add_section_info_thanks())
bool old_held[8] = {false, false, false, false, false, false, false, false};
bool new_held[8] = {false, false, false, false, false, false, false, false};

static bool is_in_folder(string full_file_path, const char *folder) {
    bool res = false;
    if (full_file_path.find(folder) != std::string::npos) {
        res = true;
    }
#ifdef WIN32
    else {
        string full_file_path_uppercase = full_file_path.c_str();
        std::transform(full_file_path_uppercase.begin(), full_file_path_uppercase.end(), full_file_path_uppercase.begin(), ::toupper);
        string folder_uppercase = folder;
        std::transform(folder_uppercase.begin(), folder_uppercase.end(), folder_uppercase.begin(), ::toupper);
        if (full_file_path_uppercase.find(folder_uppercase) != std::string::npos) {
            res = true;
        }
    }
#endif
    return res;
}

static bool update_on_change(char **backup_ref,
                             char **final_ref,
                             char **final_absolute_ref,
                             const char *root_folder,
                             string popup_message_on_fail,
                             bool is_directory,
                             bool copy = false) {
    bool res = false;

    // Trim and manage new value
    string trimmed = *backup_ref;
    trim(trimmed);
    free(*backup_ref);
    if (trimmed.empty()) {
        if (is_directory) {
            *backup_ref = strdup(".");
        } else {
            *backup_ref = strdup("");
        }
    } else {
        *backup_ref = strdup(trimmed.c_str());
    }

    if (!(*final_ref) || strcmp(*backup_ref, *final_ref)) {
        res = true;
        bool accepted = false;
        string backup_absolute_ref;

        if (root_folder != NULL) {

            if (is_memory_empty(*backup_ref)) {
                // Inutile cercare absolute path, l'utente ha svuotato il campo
                if (*final_ref != NULL) {
                    free(*final_ref);
                }
                *final_ref = strdup("");
                return true;
            }

            int result;
            char *tmp2 = get_absolute_path(root_folder, *backup_ref, true, &result);
            if (!is_directory) {
                // Remove final slash
                tmp2[strlen(tmp2) - 1] = 0;
            }
            backup_absolute_ref = tmp2;
            free(tmp2);

            if (result != -1) {
                accepted = is_directory ? exist_folder(backup_absolute_ref) : exist_file(backup_absolute_ref.c_str());
            }
        } else {
            accepted = true;
        }

        if (accepted) {
            if (copy) {
                if (!exist_folder(root_folder)) {
                    // E.g. Images/Overlays (2026-11-15) in the resources of an older version: made here, with its parent
                    // (before, "Destination folder does not exist" and the image was not assigned)
                    const string folder = root_folder;
                    const size_t last_separator = folder.find_last_of("/\\");
                    if (last_separator != string::npos && last_separator > 0) {
                        create_folder(folder.substr(0, last_separator));
                    }
                    create_folder(folder);
                }
                if (!exist_folder(root_folder)) {
                    ADD_POPUP("Destination folder does not exist", "Destination folder does not exist:" << root_folder);
                    return false;
                }
                char *_filename = get_file_name(backup_absolute_ref);
                string filename = _filename;
                free(_filename);
                ostringstream original_file;
                original_file << root_folder << "/";
                if (*final_ref != NULL) {
                    original_file << *final_ref;
                }
                ostringstream final_file;
                final_file << root_folder << "/" << filename;
                if (backup_absolute_ref.compare(original_file.str())) {
                    int i = 0;
                    bool filename_changed = false;
                    if (is_in_folder(backup_absolute_ref, root_folder)) {
                        if (*final_ref != NULL) {
                            free(*final_ref);
                        }
                        *final_ref = get_file_name(final_file.str().c_str());
                    } else {
                        while (exist_file(final_file.str().c_str())) {
                            i++;
                            final_file.str("");
                            final_file.clear();
                            std::string::size_type const p(filename.find_last_of('.'));
                            std::string file_without_extension;
                            std::string file_extension;
                            if (p != std::string::npos) {
                                file_without_extension = filename.substr(0, p);
                                file_extension = filename.substr(p);
                            } else {
                                file_without_extension = filename;
                            }

                            final_file << root_folder << "/" << file_without_extension << "_" << i << file_extension;
                            filename_changed = true;
                        }
                        if (copy_file(backup_absolute_ref, final_file.str())) {
                            if (*final_ref != NULL) {
                                free(*final_ref);
                            }
                            *final_ref = get_file_name(final_file.str().c_str());
                            ADD_POPUP("File copied", "\n\nFile:\n\n" << backup_absolute_ref << "\n\nhas been copied to:\n\n" << final_file.str());
                        } else {
                            ADD_POPUP("Failed to copy file to destination folder", "Failed to copy file to destination folder:\n\n" << root_folder);
                        }

                        if (filename_changed) {
                            ADD_POPUP("Filename changed", "(File " << filename << " already exists, not overwritten)");
                        }
                    }
                }
            } else {
                if (*final_ref != NULL) {
                    free(*final_ref);
                }
                *final_ref = strdup(*backup_ref);
                if (final_absolute_ref != NULL && *final_absolute_ref != NULL) {
                    free(*final_absolute_ref);
                    *final_absolute_ref = strdup(backup_absolute_ref.c_str());
                }
            }
        } else {
            ADD_POPUP(popup_message_on_fail.c_str(), popup_message_on_fail.c_str());
        }
    }
    return res;
}

static bool clickableTextUrl(const char *label, const char *url, ImVec4 vColor, ImVec4 vHoveredColor, ImVec4 vClickColor, bool *old_held, bool *new_held) {
    ImGuiWindow *window = ImGui::GetCurrentWindow();
    if (window->SkipItems)
        return false;
    ImGuiContext &g = *GImGui;
    const ImGuiStyle &style = g.Style;
    const ImGuiID id = window->GetID(label);
    const ImVec2 label_size = ImGui::CalcTextSize(label, NULL, true);
    ImVec2 pos = window->DC.CursorPos;
    ImVec2 size = ImGui::CalcItemSize(ImVec2(0.0f, 0.0f), label_size.x + style.FramePadding.x * 1.0f, label_size.y);

    ImVec2 size2;
    size2.x = pos.x + size.x;
    size2.y = pos.y + size.y;
    const ImRect bb(pos, size2);

    ImGui::ItemSize(bb, 0.0f);
    if (!ImGui::ItemAdd(bb, id))
        return false;
    ImGuiButtonFlags flags = 0;
    bool hovered, held;
    bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held, flags);
    //ImGuiMouseCursor_Hand
    if (held || (g.HoveredId == id && g.HoveredIdPreviousFrame == id))
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    // Render
    ImGui::RenderNavHighlight(bb, id);
    ImVec4 col = (hovered && held) ? vClickColor : hovered ? vHoveredColor : vColor;
    ImVec2 p0 = bb.Min;
    ImVec2 p1 = bb.Max;
#if defined(WIN32) || defined(ANDROID)
    // Cannot open url from here web browser on Linux..why? :-(
    if ((*old_held) || (hovered && held)) {
        p0.x += 1;
        p0.y += 1;
        p1.x += 1;
        p1.y += 1;
        if (hovered && held) {
            *new_held = true;
        } else {
            *new_held = false;
        }
    }

    // Dear ImGui 1.93: AddLine() no more adds +0.5 px; AddLineH/V with the same coordinates look as before
    window->DrawList->AddLineH(p0.x, p1.x - style.FramePadding.x, p1.y, ImGui::GetColorU32(col));
#endif
    ImGui::PushStyleColor(ImGuiCol_Text, col);
    ImGui::RenderTextClipped(p0, p1, label, NULL, &label_size, style.ButtonTextAlign, &bb);
    ImGui::PopStyleColor(1);
#ifndef __SWITCH__
    // Windows: ShellExecute, Linux: SDL_OpenURL (before: nothing), Android: Java (plat_*.cpp)
    if (pressed) {
        openUrl(url);
    }
#endif
    return pressed;
}

// 3.0.2: a link inside a popup (a line of its text that is an address, main_window.cpp show_popup): drawn and opened as
// the links of the About tab, cut in pieces as wide as the popup (on the Switch only shown: there is no browser to open)
bool draw_popup_link(const char *url) {
    static bool link_old_held = false;
    static bool link_new_held = false;
    const ImVec4 col = {0, 120, 20, 140}; // the colour of the links of the About tab
    const vector<std::string> &parts = get_vector_string(url, (int) ImGui::GetContentRegionAvail().x, true);
    bool found = false;
    bool res = false;
    for (size_t i = 0; i < parts.size(); i++) {
        res |= clickableTextUrl(parts[i].c_str(), url, col, col, col, &link_old_held, &link_new_held);
        if (link_new_held) {
            found = true;
            link_old_held = true;
        }
    }
    if (!found || res) {
        link_old_held = false;
    }
    return res;
}

static void add_section_info_thanks(string title, string description, string url, bool border, int index) {
    ImVec4 col = {0, 120, 20, 140};

    if (border) {
        ImGui::Separator();
        ImGui::Text("%s", "\n");
    }

    ImVec2 size = ImGui::CalcTextSize(title.c_str(), NULL, true);

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_None;
    ImGui::PushStyleColor(ImGuiCol_Text, green_col);
    ImGui::TextWrapped("%s", title.c_str());
    ImGui::PopStyleColor();
    ImGui::TextWrapped("%s\n", description.c_str());
    if (!url.empty()) {
        ImVec2 siz = ImGui::GetCurrentWindowRead()->Size;
        const vector<std::string> &tmp = get_vector_string(url.c_str(), siz.x - 2 * gui_util_str.border.x, true);
        bool found = false;
        bool res = false;
        for (int i = 0; i < tmp.size(); i++) {
            // 3.0.6: an id of its own for every piece of every link (the id is made from the text): on a narrow screen two
            // links to the same site begin with the same piece, and a touch on the second one did nothing
            ImGui::PushID(index);
            ImGui::PushID(i);
            res |= clickableTextUrl(tmp[i].c_str(), url.c_str(), col, col, col, &(old_held[index]), &(new_held[index]));
            ImGui::PopID();
            ImGui::PopID();
            if (new_held[index]) {
                found = true;
                old_held[index] = true;
            }
        }
        if (!found || res) {
            old_held[index] = false;
        }
    }
}

static void show_info_and_thanks() {
    string jzIntvImGuiTitle = "jzIntvImGui";
    jzIntvImGuiTitle.append(" (V. ");
    jzIntvImGuiTitle.append(VERSION);
    jzIntvImGuiTitle.append(") - by jenergy (jenergy@tiscali.it)");
    string jzIntvImGuiDesc = "This is a cross-platform frontend for jzIntv, based on Dear ImGui. \n\n"
                             "With jzIntvImGui you can easily manage and play your collection of Intellivision games. You can configure global keyboard hack file, palette file and up to 10 jzIntv parameters, but for every game you can override them in order to have full customization. Obviously for every game, you can also assign images (screenshots, box and overlay), and its description.\n\n"
                             "Games are managed through a local database, if a new or unknown game is found in roms folder, it can be easily added and configured in database.\n\n"
                             "You can launch games using embedded jzIntv, which is a little modified version of the official one, allowing the use of configurable on-screen controls (useful for mobile devices), configurable globally or on every single game. "
                             "You can also save and load the state of a game at any time, and on Android a game interrupted when the system closes the app can be resumed at the next start.\n"
                             "On Windows and Linux, you can also launch an external jzIntv (the jzintv executable placed in the app folder) instead of the embedded one.\n"
                             "\nIt works on Windows, Linux, Android and Nintendo Switch.";
    add_section_info_thanks(jzIntvImGuiTitle, jzIntvImGuiDesc, "", false, -1);

    char buffer[2048];
    sprintf(buffer, "Thanks:");
    ImGui::Separator();
    ImGui::TextWrapped("%s\n\n", buffer);

    // No version: the embedded jzIntv is the official one with our changes (see the description above). Before,
    // "(Embedded version: jzintv-20200822-mod-<commit>)", which no longer matched the code.
    string jzintvTitle = "jzIntv";
    string jzintvDesc = "Terrific emulator of Intellivision written by Joe Zbiciak!";
    add_section_info_thanks(jzintvTitle, jzintvDesc, JZINTV_URL, false, 0);
    ImGui::TextWrapped("%s\n\n", "");

    string dearImguiTitle = "Dear ImGui";
    dearImguiTitle.append(" (V. ");
    dearImguiTitle.append(DEAR_IMGUI_VERSION);
    dearImguiTitle.append(")");
    string dearImguiDesc = "A bloat-free graphical user interface library for C++.";
    add_section_info_thanks(dearImguiTitle, dearImguiDesc, DEAR_IMGUI_URL, false, 1);
    if (ImGui::Button(SHOW_DEAR_IMGUI_DEMO_TEXT)) {
        if (!gui_util_str.show_demo_window) {
            gui_util_str.show_demo_window = true;
        } else {
            gui_util_str.flip_demo_window = true;
            gui_util_str.show_demo_window = false;
        }
    }
    ImGui::TextWrapped("%s\n\n", "");

    string libsdlTitle = "libSDL";
    libsdlTitle.append(" (V. ");
    // The SDL really in use (on Linux the one of the system), before a fixed "2.0.12"
    SDL_version sdl_version;
    SDL_GetVersion(&sdl_version);
    libsdlTitle.append(to_string(sdl_version.major) + "." + to_string(sdl_version.minor) + "." + to_string(sdl_version.patch));
    libsdlTitle.append(")");
    string libsdlDesc = "A cross-platform development library designed to provide low level access to audio, keyboard, mouse, joystick, and graphics hardware via OpenGL and Direct3D.";
    add_section_info_thanks(libsdlTitle, libsdlDesc, LIBSDL2_URL, false, 2);
    ImGui::TextWrapped("%s\n", "");

    string igfdTitle = "ImGuiFileDialog (V. ";
    igfdTitle.append(IGFD_VERSION[0] == 'v' ? &IGFD_VERSION[1] : IGFD_VERSION); // "v0.6.8" -> "0.6.8"
    igfdTitle.append(")");
    add_section_info_thanks(igfdTitle, "File and folder dialogs for Dear ImGui, by Aiekick.", IMGUI_FILE_DIALOG_URL, false, 5);
    ImGui::TextWrapped("%s\n", "");

    string stbImageTitle = "stb_image (V. ";
    stbImageTitle.append(STB_IMAGE_VERSION);
    stbImageTitle.append(")");
    add_section_info_thanks(stbImageTitle, "Image loader in a single file, by Sean Barrett (public domain).", STB_URL, false, 6);
    ImGui::TextWrapped("%s\n", "");

    add_section_info_thanks("Zendocon", "For his support, suggestions and tests for android port, images and much more!", ZENDOCON_URL, false, 3);
    ImGui::TextWrapped("%s\n", "");

    add_section_info_thanks("larryvgs", "For his support, suggestions and tests for Windows / Amazon fire sticks ports!", LARRYVGS_URL, false, 4);
    ImGui::TextWrapped("%s\n", "");

    add_section_info_thanks("Emanuele Zangara", "For creation of terrific configurations buttons and disc button too\nemanuele.zangara@yahoo.it", "",false, -1); // no link (was 5, now ImGuiFileDialog's)
    ImGui::TextWrapped("%s\n", "");

    // 3.0.1: thanks to the friends of AtariAge for version 3
    // (written as the other entries: the tab says thanks already)
    // 3.0.6: with the topic of jzIntvImGui
    add_section_info_thanks("All the friends of AtariAge", "For their support, feedback and tests for version 3!", ATARIAGE_URL, false, 7);

//    show_messages(&roms_list_struct);
}

static void reset_jzintv_backup_data(backup_config_struct_t *backup_struct,
                                     char *keyboard_hack_file,
                                     char *palette_file,
                                     vector<string> *custom_commands) {

    // Keyboard hack file
    backup_struct->app_flags.keyboard_hack_file = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (keyboard_hack_file != NULL) {
        strcpy(backup_struct->app_flags.keyboard_hack_file, keyboard_hack_file);
    } else {
        backup_struct->app_flags.keyboard_hack_file[0] = 0;
    }

    // Palette file
    backup_struct->app_flags.palette_file = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (palette_file != NULL) {
        strcpy(backup_struct->app_flags.palette_file, palette_file);
    } else {
        backup_struct->app_flags.palette_file[0] = 0;
    }

    // Custom commands
    backup_struct->custom_commands_array_data = (char **) malloc(sizeof(char *) * MAX_CUSTOM_COMMANDS);
    backup_struct->custom_commands_array_data_backup = (char **) malloc(sizeof(char *) * MAX_CUSTOM_COMMANDS);
    for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
        backup_struct->custom_commands_array_data[i] = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
        backup_struct->custom_commands_array_data_backup[i] = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
        if (i < custom_commands->size()) {
            strcpy(backup_struct->custom_commands_array_data[i], custom_commands->at(i).c_str());
            strcpy(backup_struct->custom_commands_array_data_backup[i], custom_commands->at(i).c_str());
        } else {
            backup_struct->custom_commands_array_data[i][0] = 0;
            backup_struct->custom_commands_array_data_backup[i][0] = 0;
        }
    }
}

void reset_backup_data_for_selected_game() {
    reset_jzintv_backup_data(&gui_util_str.backup_game,
                             selected_rom->keyboard_hack_file,
                             selected_rom->palette_file,
                             selected_rom->custom_commands);

    gui_util_str.backup_game.hack_file_use_global = is_memory_empty(selected_rom->keyboard_hack_file);
    gui_util_str.backup_game.hack_file_was_global = gui_util_str.backup_game.hack_file_use_global;
    if (!strcmp(selected_rom->keyboard_hack_file, DISABLE_GLOBAL_VALUE)) {
        gui_util_str.backup_game.app_flags.keyboard_hack_file[0] = 0;
    }

    gui_util_str.backup_game.palette_file_use_global = is_memory_empty(selected_rom->palette_file);
    gui_util_str.backup_game.palette_file_was_global = gui_util_str.backup_game.palette_file_use_global;
    if (!strcmp(selected_rom->palette_file, DISABLE_GLOBAL_VALUE)) {
        gui_util_str.backup_game.app_flags.palette_file[0] = 0;
    }

    for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
        gui_util_str.backup_game.custom_command_use_global[i] = is_memory_empty(gui_util_str.backup_game.custom_commands_array_data[i]);
        gui_util_str.backup_game.custom_command_was_global[i] = gui_util_str.backup_game.custom_command_use_global[i];
        if (!strcmp(gui_util_str.backup_game.custom_commands_array_data[i], DISABLE_GLOBAL_VALUE)) {
            gui_util_str.backup_game.custom_commands_array_data_backup[i][0] = 0;
        }
    }

    // Game Name
    gui_util_str.backup_game.rom_flags.game_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (selected_rom->game_name != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.game_name, selected_rom->game_name);
    } else {
        gui_util_str.backup_game.rom_flags.game_name[0] = 0;
    }

    // Image file name
    gui_util_str.backup_game.rom_flags.image_file_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (selected_rom->image_file_name != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.image_file_name, selected_rom->image_file_name);
    } else {
        gui_util_str.backup_game.rom_flags.image_file_name[0] = 0;
    }

    // Box file name
    gui_util_str.backup_game.rom_flags.box_file_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (selected_rom->box_file_name != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.box_file_name, selected_rom->box_file_name);
    } else {
        gui_util_str.backup_game.rom_flags.box_file_name[0] = 0;
    }

    // Overlay file name
    gui_util_str.backup_game.rom_flags.overlay_file_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (selected_rom->overlay_file_name != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.overlay_file_name, selected_rom->overlay_file_name);
    } else {
        gui_util_str.backup_game.rom_flags.overlay_file_name[0] = 0;
    }

    // Overlay of the right controller (3.0.5)
    gui_util_str.backup_game.rom_flags.overlay_right_file_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    if (selected_rom->overlay_right_file_name != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.overlay_right_file_name, selected_rom->overlay_right_file_name);
    } else {
        gui_util_str.backup_game.rom_flags.overlay_right_file_name[0] = 0;
    }

    // Show overlay: -1 (use global) / 1 / 0 -> combo 0 / 1 / 2
    gui_util_str.backup_game.show_overlay_combo = selected_rom->show_overlay == -1 ? 0 : selected_rom->show_overlay == 1 ? 1 : 2;
    // 3.0.3: the 4 groups of on-screen controls of the game, the same way
    const int show_groups[4] = {selected_rom->show_disc, selected_rom->show_actions, selected_rom->show_keypad, selected_rom->show_side_buttons};
    for (int group = 0; group < 4; group++) {
        gui_util_str.backup_game.show_group_combo[group] = show_groups[group] == -1 ? 0 : show_groups[group] == 1 ? 1 : 2;
    }

    // Tutorvision
    gui_util_str.backup_game.rom_flags.use_tutorvision_exec = selected_rom->use_tutorvision_exec;
    gui_util_str.backup_game.rom_flags.use_tutorvision_grom = selected_rom->use_tutorvision_grom;
    gui_util_str.backup_game.rom_flags.use_tutorvision_gram = selected_rom->use_tutorvision_gram;

    // Jlp
    gui_util_str.backup_game.rom_flags.jlp_save_file_auto = selected_rom->jlp_save_file_auto;

    // Ecs
    gui_util_str.backup_game.rom_flags.ecs_tape_name_auto = selected_rom->ecs_tape_name_auto;

    // Description
    gui_util_str.backup_game.rom_flags.description = (char *) malloc(sizeof(char) * (1 + DESCRIPTION_MAX_LENGTH));
    if (selected_rom->description != NULL) {
        strcpy(gui_util_str.backup_game.rom_flags.description, selected_rom->description);
    } else {
        gui_util_str.backup_game.rom_flags.description[0] = 0;
    }
}

static void draw_section(string section, ImVec4 border_col, int zindex, bool general_section, int *pos_y);

// 3.0.1 (the Game tab, with the options of each game, was easy to miss): at the top of the
// General and Game tabs, a line that says to which games their options apply
static void show_tab_scope_line(bool general) {
    const ImVec4 colour(1.0f, 0.85f, 0.4f, 1.0f);
    if (general) {
        ImGui::PushStyleColor(ImGuiCol_Text, colour);
        ImGui::TextWrapped("%s", "These options apply to every game.");
        ImGui::PopStyleColor();
        ImGui::TextWrapped("%s", "A game can have its own options in the \"Game\" tab.");
    } else {
        const char *name = selected_rom != nullptr && selected_rom->game_name != nullptr ? selected_rom->game_name : "";
        ImGui::PushStyleColor(ImGuiCol_Text, colour);
        ImGui::TextWrapped("These options apply only to: %s", name);
        ImGui::PopStyleColor();
        ImGui::TextWrapped("%s", "The others come from the \"General\" tab.");
    }
    ImGui::Spacing();
}

static void show_game_data() {
    char buffer[2048];
    int pos_y;

    bool gameNotFound = selected_rom->available_status == ROM_AVAILABLE_STATUS_NOT_FOUND;
    if (gameNotFound) {
        selected_rom->file_name = strdup("<Game not found>");
    }

    show_tab_scope_line(false);
    draw_section(INTERFACE_GAME_INFO_SECTION_NAME, darkcian_col, 0, false, &pos_y);

    if (selected_rom->available_status == ROM_AVAILABLE_STATUS_UNKNOWN) {
        sprintf(buffer, "Game not in database");
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 0.0f, 1.0f), "%s", buffer);
        Push_buttons_size();
        if (ImGui::Button("Add to database")) {
            uint32_t act_crc_32 = selected_rom->crc32;
            rom_config_struct_t *act_rom_config = add_new_game_by_crc32(act_crc_32);
            // was the name less 4 chars ("x.luigi") ; 3.0.5: without the folders of a ROM in a subfolder
            string game_name = remove_file_extension(without_folders(selected_rom->file_name));
            free(act_rom_config->game_name);
            act_rom_config->game_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
            strcpy(act_rom_config->game_name, game_name.c_str());
            sort_config_by_crc_32(&roms_configuration);
            app_config_struct.num_valid_crc32s++;
            reset_backup_data_for_selected_game();
            // Updating name and status
            free(gui_util_str.backup_game.rom_flags.game_name);
            gui_util_str.backup_game.rom_flags.game_name = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
            strcpy(gui_util_str.backup_game.rom_flags.game_name, game_name.c_str());
            selected_rom->available_status = ROM_AVAILABLE_STATUS_FOUND;
            request_for_scroll(RELOAD_ROMS_AND_RECOMPILE_MODE);
        }
        Pop_buttons_size();
    }

    if (selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {
        draw_section(JZINTV_OPTIONS_SECTION_NAME, darkcian_col, 0, false, &pos_y);
    }

    if (gameNotFound) {
        free(selected_rom->file_name);
        selected_rom->file_name = NULL;
    }
}

// The longest label: where the column of the fields begins (3.0.3: the new text of the images in turn, longer than
// "Show configuration controls", was cut at the left)
#define ALIGNMENT_STRING IMAGES_IN_TURN_TEXT

bool init_multiline = true;
#define CHECKBOX_TYPE 0
#define SCALAR_TYPE 1
#define COMBO_TYPE 2
#define MULTI_LINE_TYPE 3
#define SINGLE_LINE_TYPE 4
#define DOUBLE_TYPE 5

#define STYLE_COMBO_BEHAVIOUR 0
#define JZINTV_RESOLUTION_COMBO_BEHAVIOUR 1
ImGuiWindow *lastChild = NULL;

// 3.0.1 (a "?" next to the box of the JLP and to the fields of the images, that
// explains in a popup): the texts of the "?" buttons of the Game tab
#define JLP_INFO_TEXT "Some games keep data (for example the high scores) in the flash memory of the JLP cartridge. With this " \
    "box ticked, jzIntvImGui saves it in the folder resources/Jlp, in a file named after the game: no \"--jlp-savegame\" is " \
    "needed in the parameters. It is saved also with the box off when the .cfg file of the game asks for it (\"jlpflash\" " \
    "in its [vars])."
// 3.0.5: "with the name of the file of the ROM" (it said "of the game": the files are paired with the ROM by the name of
// its file, and a package with the ROM under two names gave no Sprint files with the other name)
#define IMAGES_INFO_TEXT "Many games come with the files of the Intellivision Sprint, next to the ROM and with the name of " \
    "its file without the extension (\"Frank the Grower.bin\" goes with \"Frank the Grower.json\" and so on), and they " \
    "work here too:\n\n" \
    "- \"<name>.json\" has the name and the description of the game\n" \
    "- \"<name>_snap1.png\" is a screenshot (folder resources/Images/Screenshots; \"_snap2\" and \"_snap3\" are other ones)\n" \
    "- \"<name>.png\" is the box (folder resources/Images/Boxes)\n" \
    "- \"<name>_big_overlay.png\" is the overlay (folder resources/Images/Overlays)\n\n" \
    "jzIntvImGui imports them by itself: when it finds something new to import it asks, and the \"" SPRINT_FILES_BUTTON_TEXT "\" " \
    "button of the General options asks again. Only what is missing is filled (an empty field, or an image whose file " \
    "is not in its folder), nothing else is replaced: the images are " \
    "copied into those folders, and a game that is not in the database is added to it.\n\n" \
    "By hand: copy an image into its folder, then choose it with \"" CHOOSE_ITEM_TEXT "\"."
// 3.0.3: the texts of the "?" of the "Sprint files..." button, of the images in turn and of the on-screen controls (they
// were explained only in the README)
// 3.0.5: how the files are paired with the ROM (by the name of its file), with an example, and the easiest way to have
// them right (all the files of the Sprint folder, the ROM too)
#define SPRINT_FILES_INFO_TEXT "Many games come with the files of the Intellivision Sprint next to their ROM: \"<name>.json\" " \
    "with the description, and PNG images (screenshots, box, overlay).\n\n" \
    "As on the Sprint, <name> is the name of the file of the ROM without its extension, and it must be the same: " \
    "\"Frank the Grower.bin\" goes with \"Frank the Grower.json\", \"Frank the Grower_snap1.png\", \"Frank the " \
    "Grower.png\" and \"Frank the Grower_big_overlay.png\", while \"Frank_The_Grower.bin\" does not (on Windows, upper " \
    "and lower case do not matter). If the same ROM is in the roms folder more than once, with other names or (with \"" \
    INCLUDE_SUBFOLDERS_TEXT "\") in other folders, the Sprint files are looked for next to each of them, and the name " \
    "with the most of them is used.\n\n" \
    "The easiest way: copy all the files of the Sprint folder of the game, its ROM included, into the roms folder (or " \
    "into a subfolder of it, with \"" INCLUDE_SUBFOLDERS_TEXT "\"), so that the ROM and its Sprint files have the same " \
    "name.\n\n" \
    "If the files are in a subfolder and jzIntvImGui does not see them, turn on \"" INCLUDE_SUBFOLDERS_TEXT "\" (General " \
    "tab): when it is off the subfolders are not read.\n\n" \
    "jzIntvImGui imports them by itself: when it finds something new to import it asks, and with Yes it copies the " \
    "images into the folders of the resources and fills what each game is missing: an empty field, or an image whose " \
    "file is not in its folder (nothing else is replaced). This button " \
    "asks again at any time."
// 3.0.5: the roms folder, and the roms in its subfolders (option "Include subfolders")
#define ROMS_FOLDER_INFO_TEXT "The folder with the roms of your collection and the BIOS: exec.bin and grom.bin are always " \
    "needed, ecs.bin for the ECS games.\n\n" \
    "With \"" INCLUDE_SUBFOLDERS_TEXT "\" the roms of its subfolders are in the list too."
#define INCLUDE_SUBFOLDERS_INFO_TEXT "The roms in the subfolders of the roms folder are in the list too, down to 8 levels " \
    "(for example \"Sports/Game.bin\"), all together, as if they were in one folder. When there are some, a list at the " \
    "top of the games chooses which ones are shown: all of them, only those of the roms folder, or only those of one " \
    "subfolder, with its own subfolders.\n\n" \
    "The BIOS are looked for only in the " \
    "roms folder, not in its subfolders. The Sprint files of a game are looked for next to its rom, in its subfolder.\n\n" \
    "In the subfolders, files larger than 4 MB (no Intellivision rom is that big: they are often the CD images of " \
    "other systems), files and folders whose name starts with a dot, and folders whose name starts with $ are not " \
    "read. The same rom in more than one " \
    "folder appears once in the list: the copy with its .cfg next to it, else the one less deep.\n\n" \
    "Leave it off if the roms folder holds the folders of other systems too: their files would be read at every " \
    "start, and some of them could look like Intellivision roms."
// 3.0.5: the overlay of the right controller
#define RIGHT_OVERLAY_INFO_TEXT "Some games have a different overlay for each controller (for example USCF Chess): this " \
    "is the one of the right controller, in the same folder as the other one (\"Images/Overlays\"). Empty: the same " \
    "overlay for both controllers.\n\n" \
    "The Overlay tab of the list shows the two overlays side by side. On Android, with the overlay on the keypad, the " \
    "keys of player 2 (P2) show the pieces of this one (also when the game has no other overlay: then only those keys)."
#define IMAGES_IN_TURN_INFO_TEXT "The screenshot, the box and the overlay of the selected game come one after another, " \
    "every 5 seconds, with a fade, as on the Intellivision Sprint. Touching or clicking a tab stops them for that game."
// 3.0.5: with the example of the README (it is not in the maps of the app: on Android a new version replaces a map that
// changed, also one changed by hand, so a map is changed only when it must)
#define ON_SCREEN_CONTROLS_INFO_TEXT "The controls drawn on the screen during a game, to play with the fingers: the disc, " \
    "the actions (pause, quit, reset, save, load, P1/P2, ECS keyboard, screenshot, and turbo with \"" SHOW_TURBO_TEXT "\"), " \
    "the keypad and the side buttons.\n\n" \
    "The button at the top right of the game shows or hides each of these 4 groups (option \"" SHOW_GROUPS_BUTTON_TEXT \
    "\"). Below, the same choice for every game; in the Game tab, for one game only.\n\n" \
    "With a game controller the keyboard hack file can do it too, for example with a COMBO: ONSCREEN_CONTROLS shows or " \
    "hides all the on-screen controls until the end of the game, ONSCREEN_KEYPAD the keypad (as its box of the button " \
    "at the top right), ONSCREEN_ECS_KEYBOARD the ECS keyboard. While the ECS keyboard is on the screen jzIntv uses its " \
    "map 2: to close it with the same button, write it in MAP 2 too.\n\n" \
    "For example, at the end of the file: Start + L of the first game controller (JS0) shows or hides the keypad, " \
    "Start + R opens and closes the ECS keyboard (if the file already uses COMBO 4 or 5, take two other numbers):\n" \
    "ADD_COMBO 4 JS0_BTN_06 JS0_BTN_09\n" \
    "COMBO4 ONSCREEN_KEYPAD\n" \
    "ADD_COMBO 5 JS0_BTN_06 JS0_BTN_10\n" \
    "COMBO5 ONSCREEN_ECS_KEYBOARD\n" \
    "MAP 2\n" \
    "COMBO5 ONSCREEN_ECS_KEYBOARD"
#define GROUPS_BUTTON_INFO_TEXT "The button with three dots and lines at the top right of the game: it shows or hides " \
    "the groups of on-screen controls (the 4 boxes below).\n\n" \
    "Without it there is nothing more on the screen: the groups are chosen here and in the Game tab, and with a game " \
    "controller also with ONSCREEN_KEYPAD and ONSCREEN_CONTROLS of the keyboard hack file (the \"?\" of \"" \
    SHOW_ON_SCREEN_CONTROLS_TEXT "\")."
#define TURBO_INFO_TEXT "The button TURBO, above PAUSE: the game runs as fast as possible, without sound, and goes " \
    "back to its speed when it is pressed again. For example, while the computer thinks in USCF Chess.\n\n" \
    "It is one of the actions: without \"" SHOW_ACTIONS_TEXT "\" it is hidden with them. With a game controller, give the " \
    "action TURBO to a button in the keyboard hack file: that works also without this button."
#define CONFIGURATION_CONTROLS_INFO_TEXT "The gear at the top right of the game: it opens the configuration of the " \
    "on-screen controls, to move them, resize them or hide them, for every game or only for one.\n\n" \
    "It needs the on-screen controls: turning it on turns them on too."
// 3.0.1: the text of the "?" of the description (the description can be copied from the .json of the Sprint files
// of the game and pasted with Ctrl+V)
#define DESCRIPTION_INFO_TEXT "The description of a game for the Intellivision Sprint is in the \"<name>.json\" file " \
    "next to its ROM (\"description\", one text per language), where <name> is the name of the file of the ROM without " \
    "its extension.\n\n" \
    "jzIntvImGui imports it by itself, with the images: when it finds something new to import it asks, and the \"" \
    SPRINT_FILES_BUTTON_TEXT "\" button of the General options asks again (only an empty description is filled).\n\n" \
    "By hand: copy the text from the .json and paste it here (Ctrl+V)."
// 3.0.2: the text of the "?" of the keyboard hack file (General and Game tabs), with a guide on how to write one: a line
// that is an address becomes a link in the popup (draw_popup_link)
// (the link near the top: the text of a popup scrolls only with its scrollbar, not with a finger)
#define KEYBOARD_HACK_FILE_INFO_TEXT "A keyboard hack file tells jzIntv what the keys of the keyboard, and the buttons " \
    "of a game controller or of a remote, do: the disc, the keypad and the side buttons of the Intellivision " \
    "controllers, and actions like saving or loading the state, pausing or quitting the game. How to write one (the " \
    "names of the keys, of the buttons and of the actions of jzIntv):\n" \
    "https://retropie.org.uk/docs/Mapping-a-Controller-for-Intellivision/\n\n" \
    "The files are in the folder resources/Configs: \"hackfile_nintendo_switch.cfg\" is made for the Nintendo Switch " \
    "controllers, \"hackfile_firetv.cfg\" for the remote of the Amazon Fire TV sticks, " \
    "\"hackfile_intv_controllers_left_desktop.cfg\" and \"hackfile_intv_controllers_right_desktop.cfg\" for real " \
    "Intellivision controllers connected to a computer with an adapter (the first controller is the left one or the " \
    "right one), and there are a few more. To " \
    "change one, save it with a name of its own: a new version of the program brings its own files with these names.\n\n" \
    "The game controllers are numbered in the order the system finds them: JS0 in the file is the first one, then " \
    "JS1, JS2... (on a Fire TV the remote can be one of them, before or after a controller). If a controller does " \
    "nothing in a game, it may have another number than the one in the file: the ROM \"Event diagnostics\" " \
    "(event_diag.rom, by the author of jzIntv) shows the name of every key and button that jzIntv sees. For the games " \
    "with one player, a file can give the same actions to the buttons of JS0, JS1 and JS2: then the order does not " \
    "matter.\n\n" \
    "TURBO is an action of jzIntvImGui: the game runs as fast as possible, without sound, and goes back to its speed " \
    "when it is pressed again (Tab on a keyboard). For example, for a button of the first controller that the file does " \
    "not use: JS0_BTN_06 TURBO\n\n" \
    "The file of the General tab is used by every game; a game can have one of its own in its Game tab (untick " \
    "\"Use global\")." \
    ON_SCREEN_ACTIONS_HACK_TEXT
// 3.0.3: the actions of jzIntvImGui for the on-screen controls (only where they are)
#ifdef __ANDROID__
#define ON_SCREEN_ACTIONS_HACK_TEXT "\n\nThree more actions of jzIntvImGui, for the on-screen controls: " \
    "ONSCREEN_CONTROLS, ONSCREEN_KEYPAD, ONSCREEN_ECS_KEYBOARD (the \"?\" of \"" SHOW_ON_SCREEN_CONTROLS_TEXT "\" " \
    "explains them)."
#else
#define ON_SCREEN_ACTIONS_HACK_TEXT ""
#endif
#define INFO_BUTTON_TEXT "?"

static bool draw_component(int component_type,
                           void *refer,
                           string message,
                           int start_x,
                           int end_x,
                           int *pos_y,
                           int min = 0,
                           int max = 0,
                           const char *restore_reference = NULL,
                           bool show_choose = false,
                           bool show_clear = false,
                           bool show_reset = false,
                           bool directory = false,
                           bool *use_global = NULL,
                           bool was_global = false,
                           bool force_disabled = false,
                           char **filter_descriptions = NULL,
                           char **filter_extensions = NULL,
                           int numFilters = 0,
                           const char *root_folder = NULL,
                           const char *combo_items = NULL,
                           uint64_t *combo_value = NULL,
                           int combo_behaviour = -1,
                           int size = -1,
                           const char *info = NULL  // 3.0.1: a "?" button at the end of the row, that shows this text
) {

    const ImU64 u64_zero = 0, u64_one = 1, u64_fifty = 50, u64_min = min, u64_max = max;
    const double f64_zero = 0., f64_one = 1., f64_lo_a = -1000000000000000.0, f64_hi_a = +1000000000000000.0;
    bool res = false;
    float size_x = (float) (end_x - start_x);
    float text_size_y = 0;
    float act_text_size_y;
    int next_width;
    int combo_idx;
    int *pInt;
    double *pDouble;
    char *reference = (char *) (refer);
    string label_string = "##";
    label_string.append(message);
    if (use_global) {
        label_string.append("_override");
    }
    const char *label = label_string.c_str();

    ImVec2 offs = ImGui::GetCursorPos();
    offs.x = start_x + gui_util_str.border.x;
    ImGui::SetCursorPos(offs);

    Push_buttons_size();

    vector<std::string> tmp;
    ImVec2 text_size;
    if (gui_util_str.portrait) {
        tmp = get_vector_string(message.c_str(), size_x - 3 * gui_util_str.border.x);
        for (int i = 0; i < tmp.size(); i++) {
            act_text_size_y = ImGui::CalcTextSize(tmp[i].c_str(), NULL, true).y;
            if (i == 0) {
                text_size_y += act_text_size_y;
            } else {
                text_size_y += 1.25 * act_text_size_y;
            }
        }
    } else {
        text_size = ImGui::CalcTextSize(message.c_str(), NULL, true);
        text_size_y = text_size.y;
    }

    ImVec2 button_ci_size = ImGui::CalcTextSize(CHOOSE_ITEM_TEXT, NULL, true);
    ImVec2 button_ct_size = ImGui::CalcTextSize(CLEAR_TEXT, NULL, true);
    ImVec2 button_rt_size = ImGui::CalcTextSize(RESET_TEXT, NULL, true);
    ImVec2 buttons_size = {0, 0};
    buttons_size.x += button_ci_size.x;
    buttons_size.y += ImGui::GetFrameHeight();
    buttons_size.x += button_ct_size.x;
    buttons_size.x += button_rt_size.x;
    buttons_size.x += 6 * gui_util_str.border.x;
    if (info != NULL) {
        buttons_size.x += ImGui::CalcTextSize(INFO_BUTTON_TEXT, NULL, true).x + 2 * ImGui::GetStyle().FramePadding.x +
                          2 * gui_util_str.border.x;
    }

    bool use_global_is_present_and_false = use_global != NULL && !(*use_global);
    bool use_global_is_present_and_true = use_global != NULL && *use_global;
    bool commands_visible = use_global_is_present_and_false || !use_global;

    int mmax = ImGui::GetFrameHeight();
    float additional_total_size_portrait = 0;
    float additional_total_size_landscape = 0;

    switch (component_type) {
        case MULTI_LINE_TYPE: {
            ImGuiContext &g = *GImGui;
            ImGuiStyle &style = ImGui::GetStyle();
            float frame_size_y = g.FontSize * 12.0f + style.FramePadding.y * 2.0f;
            mmax = frame_size_y;
            additional_total_size_landscape = gui_util_str.border.y + ImAbs(style.FramePadding.y);
            additional_total_size_portrait = additional_total_size_landscape + buttons_size.y;
        }
            break;
        default: {
            if (use_global_is_present_and_false) {
                additional_total_size_landscape = app_config_struct.buttons_size + gui_util_str.border.y;
            }
            additional_total_size_portrait = additional_total_size_landscape;
            if (commands_visible && (show_choose || show_clear || show_reset)) {
                additional_total_size_portrait += buttons_size.y;
                additional_total_size_portrait += gui_util_str.border.y;
            }
        }
    }

    if (mmax < app_config_struct.buttons_size) {
        mmax = app_config_struct.buttons_size;
    }

    float total_size_y = gui_util_str.border.y;
    if (gui_util_str.portrait) {
        total_size_y += text_size_y;
        total_size_y += mmax;
        total_size_y += gui_util_str.border.y;
        total_size_y += additional_total_size_portrait;
    } else {
        total_size_y += ImMax((int) text_size_y, (int) mmax);
        total_size_y += additional_total_size_landscape;
    }

    // NavFlattened (here and in the other children of the "Options" window): with a game controller (Switch) the
    // D-pad moves from field to field. Without it every child was a single item, entered with A and left with B.
    ImGui::BeginChild(message.c_str(), ImVec2{size_x - 3 * gui_util_str.border.x, total_size_y}, ImGuiChildFlags_NavFlattened);
    lastChild = ImGui::GetCurrentWindow();
    int new_pos_y = ImGui::GetCurrentWindowRead()->Pos.y + ImGui::GetCurrentWindowRead()->Size.y;
    *pos_y = new_pos_y;

    ImGui::PushStyleColor(ImGuiCol_Text, green_col);
    ImVec2 message_pos = ImGui::GetCursorPos();
    message_pos.y += ImGui::GetItemRectSize().y / 2; // was DC.LastItemRect.Max.y - Min.y
    ImGui::SetCursorPos(message_pos);
    int diff_y = (app_config_struct.font_size - app_config_struct.buttons_size);
    ImVec2 alignment_size;

    if (gui_util_str.portrait) {
        for (int i = 0; i < tmp.size(); i++) {
            ImVec2 act_pos = ImGui::GetCursorPos();
            act_pos.x = message_pos.x;
            ImGui::SetCursorPos(act_pos);
            ImGui::Text("%s", tmp[i].c_str());
        }
    } else {
        alignment_size = ImGui::CalcTextSize(ALIGNMENT_STRING, NULL, true);
        message_pos.x += alignment_size.x + gui_util_str.border.x;
        message_pos.y = 0;
        if (diff_y > 0) {
            message_pos.y += ((float) diff_y / 1.5);
        }
        ImGui::SetCursorPos(message_pos);
        message_pos.y = 0;
    }
    ImGui::PopStyleColor();

    if (use_global_is_present_and_true) {
        reference[0] = 0;
    }

    if (force_disabled) {
        ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
    }

    if (use_global != NULL) {
        ImVec2 cb = ImGui::GetCursorPos();
        ImGui::Checkbox("Use global", use_global);
        ImVec2 cb2 = ImGui::GetCursorPos();
        cb2.x = cb.x;
        ImGui::SetCursorPos(cb2);
    }

    if (commands_visible) {
        switch (component_type) {
            case CHECKBOX_TYPE:
                if (gui_util_str.portrait) {
                    ImGui::PushItemWidth(size_x - 4 * gui_util_str.border.x);
                } else {
                    ImGui::PushItemWidth(size_x - alignment_size.x - buttons_size.x - 5 * gui_util_str.border.x);
                }
                res = ImGui::Checkbox(label, static_cast<bool *>(refer));
                break;
            case SCALAR_TYPE:
                ImGui::PushItemWidth(gui_util_str.border.x + 2 * app_config_struct.buttons_size + ImGui::CalcTextSize("9999", NULL, true).x);
                pInt = static_cast<int *>(refer);
                if (ImGui::InputScalar(label, ImGuiDataType_U64, pInt, &u64_one)) {
                    if (*pInt < min) {
                        *pInt = min;
                    } else if (*pInt > max) {
                        *pInt = max;
                    }
                }
                break;
            case DOUBLE_TYPE:
                ImGui::PushItemWidth(gui_util_str.border.x + 2 * app_config_struct.buttons_size + ImGui::CalcTextSize("999999999", NULL, true).x);
                pDouble = static_cast<double *>(refer);
                if (ImGui::InputScalar(label, ImGuiDataType_Double, pDouble, &f64_one)) {
                    if (*pDouble < min) {
                        *pDouble = min;
                    } else if (*pDouble > max) {
                        *pDouble = max;
                    }
                }
                break;
            case COMBO_TYPE:
                if (gui_util_str.portrait) {
                    next_width = (size_x - 4 * gui_util_str.border.x);
                } else {
                    next_width = (size_x - alignment_size.x - buttons_size.x - 5 * gui_util_str.border.x);
                    int next_max_width = gui_util_str.act_window_width / 2;
                    if (next_width > next_max_width) {
                        next_width = next_max_width;
                    }
                }

                ImGui::PushItemWidth(next_width);

                combo_idx = *combo_value;
                if (ImGui::Combo(label, &combo_idx, combo_items)) {
                    *combo_value = combo_idx;
                    switch (combo_behaviour) {
                        case STYLE_COMBO_BEHAVIOUR:
                            apply_style(*combo_value);
                            break;
                        case JZINTV_RESOLUTION_COMBO_BEHAVIOUR:
                            break;
                    }
                }
                break;
            case MULTI_LINE_TYPE:
                if (gui_util_str.portrait) {
                    next_width = (size_x - 4 * gui_util_str.border.x);
                } else {
                    next_width = (size_x - alignment_size.x - buttons_size.x - 5 * gui_util_str.border.x);
                    int next_max_width = gui_util_str.act_window_width / 2;
                    if (next_width > next_max_width) {
                        next_width = next_max_width;
                    }
                }

                ImGui::PushItemWidth(next_width);
                // Word wrap by Dear ImGui (>= 1.92.3). Before: the wrap written by hand inside Dear ImGui 1.84
                // (extra parameters wrap_text, init), slow with big fonts in landscape (point 6 of the todo list).
                ImGui::InputTextMultiline(label, reference, size, ImVec2(next_width, 0), ImGuiInputTextFlags_WordWrap);
#ifdef __SWITCH__
                // System keyboard with the text of the field (plat_switch.cpp), then the field shows the new text
                if (ImGui::IsItemActivated()) {
                    switch_edit_text(reference, size, message.c_str(), true);
                    ImGui::ClearActiveID();
                }
#endif
                ImGui::PopItemWidth();
                break;
            case SINGLE_LINE_TYPE:
                if (gui_util_str.portrait) {
                    next_width = (size_x - 4 * gui_util_str.border.x);
                } else {
                    next_width = (size_x - alignment_size.x - buttons_size.x - 5 * gui_util_str.border.x);
                    int next_max_width = gui_util_str.act_window_width / 2;
                    if (next_width > next_max_width) {
                        next_width = next_max_width;
                    }
                }

                ImGui::PushItemWidth(next_width);
                ImGui::InputText(label, reference, size);
#ifdef __SWITCH__
                if (ImGui::IsItemActivated()) {
                    switch_edit_text(reference, size, message.c_str(), false);
                    ImGui::ClearActiveID();
                }
#endif
                ImGui::PopItemWidth();
                break;
            default:
                break;
        }
    }

    if (!gui_util_str.portrait && (show_choose || show_clear || show_reset)) {
        ImGui::SameLine();
    }
    if (commands_visible) {
        if (show_choose) {
            if (ImGui::Button(CHOOSE_ITEM_TEXT)) {
                int result;
                string ref = directory ? reference : "";
                trim(ref);
                if (ref.empty()) {
                    ref.append(".");
                }
                char *canonical_path = get_absolute_path(root_folder, ref.c_str(), true, &result);
                char *canonical_path_formatted = normalize_path(canonical_path, false);
                free(canonical_path);
#ifdef WIN32
                char *tmp = replaceWord(canonical_path_formatted, "/", "\\");
                free(canonical_path_formatted);
                canonical_path_formatted = tmp;
#endif
                // main.cpp writes the choice into reference when the dialog closes. Before, the value returned here (always
                // the old one, trimmed) was copied back into reference
                open_browse_dialog(canonical_path_formatted, directory, filter_descriptions, filter_extensions, numFilters);
                app_config_struct.dialog_reference = reference;
                app_config_struct.dialog_reference_size = size; // the choice is copied only if it fits (B9)
                free(canonical_path_formatted);
            }
        }
        if (show_clear) {
            if (show_choose) {
                ImGui::SameLine();
            }
            if (ImGui::Button(CLEAR_TEXT)) {
                reference[0] = 0;
                if (component_type == MULTI_LINE_TYPE) {
                    init_multiline = true;
                }
            }
        }
    }
    if (show_reset) {
        if (show_clear || show_choose) {
            ImGui::SameLine();
        }
        if (use_global == NULL || (was_global != *use_global) || !*use_global) {
            if (ImGui::Button(RESET_TEXT)) {
                if (use_global != NULL) {
                    *use_global = was_global;
                }

                if (strcmp(restore_reference == NULL ? "" : restore_reference, DISABLE_GLOBAL_VALUE)) {
                    if (component_type == MULTI_LINE_TYPE) {
                        init_multiline = true;
                    }
                    // Sigh..
                    if (restore_reference != NULL) {
                        strcpy(reference, restore_reference);
                    } else {
                        strcpy(reference, "");
                    }
                } else {
                    strcpy(reference, "");
                }
            }
        }
    }
    // 3.0.5: the "?" of a greyed row can be opened too (it may explain why the row is grey): the row is enabled again
    // before it (before, after it)
    if (force_disabled) {
        ImGui::PopItemFlag();
        ImGui::PopStyleVar();
    }
    if (info != NULL) {
        // after the box, or after the last button of the row
        if (component_type == CHECKBOX_TYPE || show_choose || show_clear || show_reset) {
            ImGui::SameLine();
        }
        // 3.0.5: also in a block greyed by the caller (ImGui::BeginDisabled, e.g. "Show the groups button" without the
        // on-screen controls) the "?" can be opened: Dear ImGui enables it again for this button only
        const bool in_disabled_block = (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled) != 0;
        if (in_disabled_block) {
            ImGui::BeginDisabledOverrideReenable();
        }
        const string info_id = string(INFO_BUTTON_TEXT "##info_") + message;
        if (ImGui::Button(info_id.c_str())) {
            // 3.0.5: "##help" in the name of the popup (not shown): "Description" was also the name of the window of
            // the description in the main window, the same window for Dear ImGui (the text of the description went into
            // the popup and the popup moved there, when the Options closed under it)
            ADD_POPUP((message + "##help").c_str(), info);
        }
        if (in_disabled_block) {
            ImGui::EndDisabledOverrideReenable();
        }
    }

    if (!gui_util_str.portrait) {
        message_pos.x -= text_size.x + gui_util_str.border.x;
        if (use_global == NULL || (was_global != *use_global) || !*use_global) {
            message_pos.y -= diff_y / 2;
        }
        if (message_pos.y < 0) {
            message_pos.y = 0;
        }
        ImGui::SetCursorPos(message_pos);

        ImGui::PushStyleColor(ImGuiCol_Text, green_col);
        ImGui::Text("%s", message.c_str());
        ImGui::PopStyleColor();
    }

    // Dear ImGui >= 1.89 stops the debug builds at EndChild() if the last SetCursorPos() is not followed by an item
    // (portrait, "Use global" checked and Reset hidden: nothing after the checkbox). The Dummy grows the child up to
    // the cursor, as SetCursorPos() itself did in Dear ImGui 1.84.
    if (ImGui::GetCurrentWindowRead()->DC.IsSetPos) {
        ImGui::Dummy(ImVec2(0, 0));
    }
    Pop_buttons_size();
    ImGui::EndChild();
    return res;
}

static bool draw_checkbox(bool *reference, string message, int start_x, int end_x, int *pos_y, const char *info = NULL) {
    return draw_component(CHECKBOX_TYPE, reference, message, start_x, end_x, pos_y, 0, 0, NULL, false, false, false, false, NULL,
                          false, false, NULL, NULL, 0, NULL, NULL, NULL, -1, -1, info);
}

static void draw_scalar_double(double *pdouble, string message, int start_x, int end_x, int *pos_y, int min, int max) {
    draw_component(DOUBLE_TYPE, pdouble, message, start_x, end_x, pos_y, min, max);
}

static void draw_scalar_64(uint64_t *pInt, string message, int start_x, int end_x, int *pos_y, int min, int max) {
    draw_component(SCALAR_TYPE, pInt, message, start_x, end_x, pos_y, min, max);
}

static void draw_combo(string message, int start_x, int end_x, int *pos_y, const char *combo_items, uint64_t *combo_value, int combo_behaviour) {
    draw_component(COMBO_TYPE, NULL, message, start_x, end_x, pos_y, 0, 0, NULL, false, false, false, false, NULL, false, false, NULL, NULL, 0, NULL, combo_items, combo_value, combo_behaviour);
}

static void draw_multiline(char *reference, string message, int start_x, int end_x, int *pos_y, const char *restore_reference,
                           const char *info = NULL) {
    draw_component(MULTI_LINE_TYPE, reference, message, start_x, end_x, pos_y, 0, 0, restore_reference, false, true, true, false, NULL, false, false, NULL, NULL, 0, NULL, NULL, NULL, -1, DESCRIPTION_MAX_LENGTH, info);
}

static void draw_select_item(char *reference,
                             const char *restore_reference,
                             const char *root_folder,
                             string message,
                             int start_x,
                             int end_x,
                             bool show_choose,
                             bool show_clear,
                             bool show_reset,
                             bool directory,
                             bool *use_global,
                             bool was_global,
                             int *pos_y,
                             bool force_disabled = false,
                             char **filter_descriptions = NULL,
                             char **filter_extensions = NULL,
                             int numFilters = 0,
                             const char *info = NULL) {
    draw_component(SINGLE_LINE_TYPE, reference, message, start_x, end_x, pos_y, 0, 0, restore_reference, show_choose, show_clear, show_reset, directory, use_global, was_global, force_disabled, filter_descriptions, filter_extensions, numFilters, root_folder, NULL, NULL, -1, FILENAME_MAX, info);
}

static void show_general_data() {
    int pos_y = 0;
    show_tab_scope_line(true);
    draw_section(INTERFACE_OPTIONS_SECTION_NAME, darkcian_col, 0, true, &pos_y);
    draw_section(JZINTV_OPTIONS_SECTION_NAME, darkcian_col, 0, true, &pos_y);
}

static void draw_custom_commands(string message, int start_x, int end_x, char **backup_custom_commands, char **original_custom_commands, bool *custom_command_use_global_data, bool *custom_command_was_global_data, int *res) {
    ImGuiWindow *win = ImGui::GetCurrentWindowRead();
    ImVec2 new_size;
    new_size.x = win->Size.x - 2 * gui_util_str.border.x;
    if (win->ScrollbarY) {
        new_size.x -= app_config_struct.scrollbar_size;
    }
    new_size.y = 7 * (gui_util_str.border.y + ImGui::GetFrameHeight());

    ImVec2 offs = ImGui::GetCursorPos();
    offs.x = 0;
    ImGui::SetCursorPos(offs);
    ImGui::BeginChild(message.c_str(), new_size, ImGuiChildFlags_NavFlattened);
    ImGuiWindow *container_window = ImGui::GetCurrentWindowRead();
    gui_util_str.options_sub_scrollable.window = ImGui::GetCurrentWindow();
    for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
        ostringstream param;
        param << "Parameter " << i + 1;
        bool *glob_data = NULL;
        bool was_glob = false;
        if (custom_command_use_global_data != NULL) {
            glob_data = &(custom_command_use_global_data[i]);
            was_glob = custom_command_was_global_data[i];
        }
        draw_select_item(backup_custom_commands[i], original_custom_commands[i], NULL, param.str().c_str(), start_x, end_x - (gui_util_str.portrait ? app_config_struct.scrollbar_size : -gui_util_str.border.x), false, true, true, false, glob_data, was_glob, res);

        if (*res < container_window->Pos.y) {
            *res = container_window->Pos.y;
        }

        if (*res > container_window->Pos.y + container_window->Size.y) {
            *res = container_window->Pos.y + container_window->Size.y;
        }
    }
    ImGui::EndChild();
}

static void draw_jzintv_sections(char **backup_hack_file,
                                 char *original_hack_file,
                                 char **backup_palette_file,
                                 char *original_palette_file,
                                 bool global_section,
                                 int start_x,
                                 int end_x,
                                 bool *hack_file_use_global,
                                 bool hack_file_was_global,
                                 bool *palette_file_use_global,
                                 bool palette_file_was_global,
                                 int *res) {
    ostringstream res_path;
    res_path << app_config_struct.resource_folder_absolute_path << "/Configs";

    draw_select_item(*backup_hack_file, original_hack_file, res_path.str().c_str(), "Keyboard hack file", start_x, end_x, true, true, true, false, hack_file_use_global, hack_file_was_global, res,
                     false, NULL, NULL, 0, KEYBOARD_HACK_FILE_INFO_TEXT); // 3.0.2: "?" with a guide
    draw_select_item(*backup_palette_file, original_palette_file, res_path.str().c_str(), "Palette file", start_x, end_x, true, true, true, false, palette_file_use_global, palette_file_was_global, res);
    draw_section(JZINTV_CUSTOM_COMMANDS_SECTION_NAME, blue_col, 1, global_section, res);
    if (!global_section) {
        draw_section(TUTORVISION_OPTIONS_SECTION_NAME, blue_col, 1, global_section, res);
    } else {
        if (app_config_struct.mobile_mode) {
            draw_section(ECS_OPTIONS_SECTION_NAME, blue_col, 1, global_section, res);
        }
    }
}

static void alloc_filters(const char *descriptions, const char *extensions, char ***out_descs, char ***out_exts, int *num) {
    const vector<std::string> &vec = split(descriptions, "_", true);
    *out_descs = (char **) malloc(sizeof(char *) * vec.size());
    for (int i = 0; i < vec.size(); i++) {
        (*out_descs)[i] = strdup(vec[i].c_str());
    }

    const vector<std::string> &vec2 = split(extensions, "_", true);
    *out_exts = (char **) malloc(sizeof(char *) * vec2.size());
    for (int i = 0; i < vec2.size(); i++) {
        (*out_exts)[i] = strdup(vec2[i].c_str());
    }

    *num = vec.size();
}

static void free_filters(char **out_descs, char **out_exts, int num) {
    for (int i = 0; i < num; i++) {
        free(out_descs[i]);
        free(out_exts[i]);
    }
    free(out_descs);
    free(out_exts);
}

string jzintv_resolution_string;
const char *jzintv_resolutions = NULL;

// 3.0.1: the "Sprint files..." button of the General options (active only if there are Sprint files, it asks
// again the question of the start, utils/sprint_files.cpp). The games are counted when the Options open (one reading
// of the roms folder), and again after an import.
static int sprint_files_last_frame = -10;
static int sprint_files_games = 0;
static int sprint_files_to_change = 0;

static void answer_sprint_files_from_options(bool yes) {
    if (yes) {
        // 3.0.3: the fields of the Game tab that the import can fill, as they are in the game before it: after the
        // import, a field of the tab not changed by hand shows the imported value, a field changed by hand stays as it
        // is. Before, the whole tab was made again: its changes not yet saved were lost, and its old memory never freed.
        // The tab has its data only for a game in the database (reset_backup_data): a game that the import adds to it
        // gets them now
        // 3.0.4: only while the Options are open. The Back key of Android, or Escape, closes them also under this
        // question (check_back_config_window): their data were freed, and a "Yes" then wrote into freed memory
        const bool has_game = gui_util_str.show_config_window && roms_list_struct.total_roms_num > 0;
        const bool was_in_database = has_game && selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN;
        char **rom_fields[4] = {nullptr, nullptr, nullptr, nullptr};
        char *tab_fields[4] = {nullptr, nullptr, nullptr, nullptr};
        const size_t tab_sizes[4] = {DESCRIPTION_MAX_LENGTH, FILENAME_MAX, FILENAME_MAX, FILENAME_MAX};
        string before[4];
        if (was_in_database) {
            rom_fields[0] = &selected_rom->description;
            rom_fields[1] = &selected_rom->image_file_name;
            rom_fields[2] = &selected_rom->box_file_name;
            rom_fields[3] = &selected_rom->overlay_file_name;
            tab_fields[0] = gui_util_str.backup_game.rom_flags.description;
            tab_fields[1] = gui_util_str.backup_game.rom_flags.image_file_name;
            tab_fields[2] = gui_util_str.backup_game.rom_flags.box_file_name;
            tab_fields[3] = gui_util_str.backup_game.rom_flags.overlay_file_name;
            for (int k = 0; k < 4; k++) {
                before[k] = *rom_fields[k] != nullptr ? *rom_fields[k] : "";
            }
        }
        sprint_files_import();
        if (was_in_database) {
            for (int k = 0; k < 4; k++) {
                if (tab_fields[k] != nullptr && before[k] == tab_fields[k]) {
                    snprintf(tab_fields[k], tab_sizes[k] + 1, "%s", *rom_fields[k] != nullptr ? *rom_fields[k] : "");
                }
            }
        } else if (has_game && selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {
            reset_backup_data_for_selected_game(); // added to the database just now
        }
        request_for_scroll(RELOAD_ROMS_AND_RECOMPILE_MODE);
    }
    // 3.0.3: what is left to import is what was answered: not asked again at the start (main_window.cpp)
    sprint_files_count(&sprint_files_to_change, &app_config_struct.sprint_files_asked);
    save_config_file();
    sprint_files_last_frame = -10; // counted again
}

static void draw_sprint_files_button(int start_x, int end_x, int *pos_y) {
    // 3.0.4: also when the count of the frames is lower than the last one (Dear ImGui starts again after every game,
    // with the count from 0: the first Options after a game showed the counts of before it)
    const int frames_since = ImGui::GetFrameCount() - sprint_files_last_frame;
    if (frames_since > 1 || frames_since < 0) {
        sprint_files_games = sprint_files_count(&sprint_files_to_change);
    }
    sprint_files_last_frame = ImGui::GetFrameCount();

    ImVec2 offs = ImGui::GetCursorPos();
    offs.x = start_x + gui_util_str.border.x;
    ImGui::SetCursorPos(offs);
    Push_buttons_size();
    const float height = ImGui::GetFrameHeight() + 2 * gui_util_str.border.y;
    ImGui::BeginChild("##sprint_files", ImVec2{(float) (end_x - start_x) - 3 * gui_util_str.border.x, height},
                      ImGuiChildFlags_NavFlattened);
    *pos_y = ImGui::GetCurrentWindowRead()->Pos.y + ImGui::GetCurrentWindowRead()->Size.y;
    if (!gui_util_str.portrait) {
        // As the other rows (draw_component): a green label ending where the column of the fields begins
        const float field_x = ImGui::GetCursorPosX() + ImGui::CalcTextSize(ALIGNMENT_STRING, NULL, true).x + gui_util_str.border.x;
        const char *label = "Intellivision Sprint";
        ImGui::SetCursorPosX(field_x - gui_util_str.border.x - ImGui::CalcTextSize(label, NULL, true).x);
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(green_col, "%s", label);
        ImGui::SameLine();
        ImGui::SetCursorPosX(field_x);
    }
    ImGui::BeginDisabled(sprint_files_games == 0);
    if (ImGui::Button(SPRINT_FILES_BUTTON_TEXT)) {
        if (sprint_files_to_change > 0) {
            add_question_popup(SPRINT_FILES_TITLE, sprint_files_question(sprint_files_to_change).c_str(),
                               answer_sprint_files_from_options);
        } else {
            ADD_POPUP(SPRINT_FILES_TITLE, "The games with the files of the Intellivision Sprint next to their ROM "
                                          "already have all their information.");
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine(); // 3.0.3: a "?" as the other options, right after the button (on a narrow screen the text after
                       // it may be cut, the "?" not)
    if (ImGui::Button(INFO_BUTTON_TEXT "##info_sprint_files")) {
        ADD_POPUP(SPRINT_FILES_TITLE, SPRINT_FILES_INFO_TEXT);
    }
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    if (sprint_files_games == 0) {
        ImGui::TextDisabled("%s", "No Sprint files found"); // 3.0.3: shorter texts
    } else {
        ImGui::Text("%d %s", sprint_files_games, sprint_files_games == 1 ? "game with Sprint files" : "games with Sprint files");
    }
    ImGui::EndChild();
    Pop_buttons_size();
}

static void draw_section_content(string section, int start_x, int end_x, int zindex, bool general_section, int *res) {
    if (!section.compare(INTERFACE_OPTIONS_SECTION_NAME)) {
        draw_combo("Style", start_x, end_x, res, "Blue\0Classic\0Dark\0Light\0", &gui_util_str.backup.app_flags.style_index, STYLE_COMBO_BEHAVIOUR);
        draw_select_item(gui_util_str.backup.app_flags.roms_folder_ini, app_config_struct.roms_folder_ini, app_config_struct.root_folder_for_configuration, "Roms folder", start_x, end_x, true, false, true, true, NULL, false, res, false, NULL, NULL, 0, ROMS_FOLDER_INFO_TEXT);
        // 3.0.5: the roms of the subfolders of the roms folder in the list (off by default)
        draw_checkbox(&gui_util_str.backup.app_flags.roms_include_subfolders, INCLUDE_SUBFOLDERS_TEXT, start_x, end_x, res, INCLUDE_SUBFOLDERS_INFO_TEXT);

        ostringstream ttf_path;
        ttf_path << app_config_struct.resource_folder_absolute_path << "Fonts";
        char **filters_desc;
        char **filters_ext;
        int num;
        alloc_filters("Font files_All files", "*.ttf;*.otf_*.*", &filters_desc, &filters_ext, &num);
        draw_select_item(gui_util_str.backup.app_flags.font_filename,
                         app_config_struct.font_filename,
                         ttf_path.str().c_str(),
                         "Font file", start_x, end_x, true, true, true, false, NULL, false, res, false, filters_desc, filters_ext, 2);
        free_filters(filters_desc, filters_ext, num);

        int max_size = app_config_struct.mobile_mode ? 90 : 48;
        draw_scalar_64(&gui_util_str.backup.app_flags.font_size, "Font size", start_x, end_x, res, app_config_struct.mobile_mode ? 30 : 15, max_size);
        draw_scalar_64(&gui_util_str.backup.app_flags.scrollbar_size, "Scrollbar size", start_x, end_x, res, app_config_struct.mobile_mode ? 40 : 15, max_size);
        draw_scalar_64(&gui_util_str.backup.app_flags.buttons_size, "Buttons size", start_x, end_x, res, app_config_struct.mobile_mode ? 30 : 15, max_size);
        if (app_config_struct.mobile_mode) {
            draw_scalar_double(&gui_util_str.backup.app_flags.mobile_landscape_left_gap_percentage, "% left offset (landscape)", start_x, end_x, res, 0, 15);
            draw_scalar_double(&gui_util_str.backup.app_flags.mobile_landscape_right_gap_percentage, "% right offset (landscape)", start_x, end_x, res, 0, 15);
            draw_scalar_double(&gui_util_str.backup.app_flags.mobile_portrait_top_gap_percentage, "% top offset (portrait)", start_x, end_x, res, 0, 15);
            draw_scalar_double(&gui_util_str.backup.app_flags.mobile_portrait_bottom_gap_percentage, "% bottom offset (portrait)", start_x, end_x, res, 0, 15);
        }
        draw_checkbox(&gui_util_str.backup.app_flags.hide_unavailable_roms, HIDE_UNAVAILABLE_GAMES_TEXT, start_x, end_x, res);
        draw_checkbox(&gui_util_str.backup.app_flags.images_in_turn, IMAGES_IN_TURN_TEXT, start_x, end_x, res, IMAGES_IN_TURN_INFO_TEXT);
        draw_sprint_files_button(start_x, end_x, res);
    } else if (!section.compare(TUTORVISION_OPTIONS_SECTION_NAME)) {
        draw_checkbox(&gui_util_str.backup_game.rom_flags.use_tutorvision_exec, "Use Tutorvision EXEC", start_x, end_x, res);
        draw_checkbox(&gui_util_str.backup_game.rom_flags.use_tutorvision_grom, "Use Tutorvision GROM", start_x, end_x, res);
        draw_checkbox(&gui_util_str.backup_game.rom_flags.use_tutorvision_gram, "Use Tutorvision GRAM", start_x, end_x, res);
    } else if (!section.compare(ECS_OPTIONS_SECTION_NAME)) {
        draw_scalar_64(&gui_util_str.backup_game.app_flags.mobile_ecs_portrait_alpha, "Portrait transparency", start_x, end_x, res, 0, 255);
        draw_scalar_64(&gui_util_str.backup_game.app_flags.mobile_ecs_landscape_alpha, "Landscape transparency", start_x, end_x, res, 0, 255);
    } else if (!section.compare(JZINTV_OPTIONS_SECTION_NAME)) {
        if (general_section) {
            if (app_config_struct.mobile_mode) {
                if (draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_controls, SHOW_ON_SCREEN_CONTROLS_TEXT, start_x, end_x, res,
                                  ON_SCREEN_CONTROLS_INFO_TEXT)) {
                    if (!gui_util_str.backup.app_flags.mobile_show_controls) {
                        gui_util_str.backup.app_flags.mobile_show_configuration_controls = false;
                    }
                }
                if (draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_configuration_controls, SHOW_CONFIGURATION_CONTROLS_TEXT, start_x, end_x, res,
                                  CONFIGURATION_CONTROLS_INFO_TEXT)) {
                    if (gui_util_str.backup.app_flags.mobile_show_configuration_controls) {
                        gui_util_str.backup.app_flags.mobile_show_controls = true;
                    }
                }
                // The 4 groups of on-screen controls in every game (3.0.1): the same values as the button next to the
                // gear during a game; nothing to choose without the on-screen controls. 3.0.3: that button can be hidden
                // (3.0.5: its "?" can be opened also when the row is grey, see draw_component)
                ImGui::BeginDisabled(!gui_util_str.backup.app_flags.mobile_show_controls);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_groups_button, SHOW_GROUPS_BUTTON_TEXT, start_x, end_x, res,
                              GROUPS_BUTTON_INFO_TEXT);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_disc, SHOW_DISC_TEXT, start_x, end_x, res);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_actions, SHOW_ACTIONS_TEXT, start_x, end_x, res);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_keypad, SHOW_KEYPAD_TEXT, start_x, end_x, res);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_side_buttons, SHOW_SIDE_BUTTONS_TEXT, start_x, end_x, res);
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_turbo, SHOW_TURBO_TEXT, start_x, end_x, res, TURBO_INFO_TEXT); // 3.0.6
                ImGui::EndDisabled();
                draw_checkbox(&gui_util_str.backup.reset_custom_controls, RESET_CUSTOM_CONTROLS, start_x, end_x, res);
#ifdef __ANDROID__
                draw_checkbox(&gui_util_str.backup.app_flags.mobile_show_overlays, "Show overlays on the keypad", start_x, end_x, res);
#endif
                draw_scalar_64(&gui_util_str.backup.app_flags.mobile_default_portrait_controls_size, "Portrait controls size", start_x, end_x, res, 1, 4);
                draw_scalar_64(&gui_util_str.backup.app_flags.mobile_default_landscape_controls_size, "Landscape controls size", start_x, end_x, res, 1, 4);
            }

            if (can_launch_external_jzintv()) {
                draw_checkbox(&gui_util_str.backup.app_flags.use_external_jzintv, USE_EXTERNAL_JZINTV_TEXT, start_x, end_x, res);
            }
            if (!get_force_fullscreen()) {
                draw_checkbox(&gui_util_str.backup.app_flags.jzintv_fullscreen, FULLSCREEN_TEXT, start_x, end_x, res);
            }

            char *forced_resolution = get_forced_resolution_argument();
            if (forced_resolution == NULL) {
                if (jzintv_resolutions == NULL) {
                    jzintv_resolution_string.append("320x200x8");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("640x480x8");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("320x240x16");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("1024x768x8");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("1680x1050x8");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("800x400x16");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("1600x1200x32");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolution_string.append("3280x1200x32");
                    jzintv_resolution_string.push_back('\0');
                    jzintv_resolutions = jzintv_resolution_string.c_str();
                }
                draw_combo("Resolution", start_x, end_x, res, jzintv_resolutions, &gui_util_str.backup.app_flags.jzintv_resolution_index, JZINTV_RESOLUTION_COMBO_BEHAVIOUR);
            } else {
                free(forced_resolution);
            }

            draw_jzintv_sections(&(gui_util_str.backup.app_flags.keyboard_hack_file),
                                 app_config_struct.keyboard_hack_file,
                                 &(gui_util_str.backup.app_flags.palette_file),
                                 app_config_struct.palette_file,
                                 general_section,
                                 start_x,
                                 end_x,
                                 NULL,
                                 false,
                                 NULL,
                                 false,
                                 res);
        } else {
            draw_jzintv_sections(&(gui_util_str.backup_game.app_flags.keyboard_hack_file),
                                 selected_rom->keyboard_hack_file,
                                 &(gui_util_str.backup_game.app_flags.palette_file),
                                 selected_rom->palette_file,
                                 general_section,
                                 start_x,
                                 end_x,
                                 &(gui_util_str.backup_game.hack_file_use_global),
                                 gui_util_str.backup_game.hack_file_was_global,
                                 &(gui_util_str.backup_game.palette_file_use_global),
                                 gui_util_str.backup_game.palette_file_was_global,
                                 res);

            draw_checkbox(&gui_util_str.backup_game.rom_flags.ecs_tape_name_auto, "Ecs tape (automatic name)", start_x, end_x, res);
            draw_checkbox(&gui_util_str.backup_game.rom_flags.jlp_save_file_auto, "Save JLP (automatic name)", start_x, end_x, res, JLP_INFO_TEXT);
#ifdef __ANDROID__
            draw_combo("Show overlay on the keypad", start_x, end_x, res, "Use global\0Yes\0No\0", &gui_util_str.backup_game.show_overlay_combo, -1);
#endif
            if (app_config_struct.mobile_mode) {
                // 3.0.3: the 4 groups of on-screen controls also for one game (as the overlay above); nothing to choose
                // without the on-screen controls (General tab)
                ImGui::BeginDisabled(!gui_util_str.backup.app_flags.mobile_show_controls);
                draw_combo(SHOW_DISC_TEXT, start_x, end_x, res, "Use global\0Yes\0No\0", &gui_util_str.backup_game.show_group_combo[0], -1);
                draw_combo(SHOW_ACTIONS_TEXT, start_x, end_x, res, "Use global\0Yes\0No\0", &gui_util_str.backup_game.show_group_combo[1], -1);
                draw_combo(SHOW_KEYPAD_TEXT, start_x, end_x, res, "Use global\0Yes\0No\0", &gui_util_str.backup_game.show_group_combo[2], -1);
                draw_combo(SHOW_SIDE_BUTTONS_TEXT, start_x, end_x, res, "Use global\0Yes\0No\0", &gui_util_str.backup_game.show_group_combo[3], -1);
                ImGui::EndDisabled();
            }
        }

    } else if (!section.compare(JZINTV_CUSTOM_COMMANDS_SECTION_NAME)) {
        if (general_section) {
            draw_custom_commands("General", start_x - gui_util_str.border.x, end_x, gui_util_str.backup.custom_commands_array_data_backup, gui_util_str.backup.custom_commands_array_data, NULL, NULL, res);
        } else {
            draw_custom_commands("Game", start_x - gui_util_str.border.x, end_x, gui_util_str.backup_game.custom_commands_array_data_backup, gui_util_str.backup_game.custom_commands_array_data, gui_util_str.backup_game.custom_command_use_global, gui_util_str.backup_game.custom_command_was_global, res);
        }
    } else if (!section.compare(INTERFACE_GAME_INFO_SECTION_NAME)) {
        draw_select_item(selected_rom->file_name,
                         selected_rom->file_name,
                         NULL,
                         "File name", start_x, end_x, false, false, false, false, NULL, false, res, true);

        if (selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {
            draw_select_item(gui_util_str.backup_game.rom_flags.game_name,
                             selected_rom->game_name,
                             NULL,
                             "Name", start_x, end_x, false, false, true, false, NULL, false, res, false);

            ostringstream res_path;
            res_path << app_config_struct.resource_folder_absolute_path << "/Images/Screenshots";

            char **filters_desc;
            char **filters_ext;
            int num;
            alloc_filters("Image files_All files", "*.gif;*.png;*.jpg;*.bmp_*.*", &filters_desc, &filters_ext, &num);
            draw_select_item(gui_util_str.backup_game.rom_flags.image_file_name,
                             selected_rom->image_file_name,
                             res_path.str().c_str(),
                             "Image file name", start_x, end_x, true, true, true, false, NULL, false, res, false, filters_desc, filters_ext, num,
                             IMAGES_INFO_TEXT);

            res_path.str("");
            res_path.clear();
            res_path << app_config_struct.resource_folder_absolute_path << "/Images/Boxes";

            draw_select_item(gui_util_str.backup_game.rom_flags.box_file_name,
                             selected_rom->box_file_name,
                             res_path.str().c_str(),
                             "Box file name", start_x, end_x, true, true, true, false, NULL, false, res, false, filters_desc, filters_ext, num,
                             IMAGES_INFO_TEXT);

            res_path.str("");
            res_path.clear();
            res_path << app_config_struct.resource_folder_absolute_path << "/Images/Overlays";

            draw_select_item(gui_util_str.backup_game.rom_flags.overlay_file_name,
                             selected_rom->overlay_file_name,
                             res_path.str().c_str(),
                             "Overlay file name", start_x, end_x, true, true, true, false, NULL, false, res, false, filters_desc, filters_ext, num,
                             IMAGES_INFO_TEXT);

            // 3.0.5: the overlay of the right controller (same folder)
            draw_select_item(gui_util_str.backup_game.rom_flags.overlay_right_file_name,
                             selected_rom->overlay_right_file_name,
                             res_path.str().c_str(),
                             "Right overlay file name", start_x, end_x, true, true, true, false, NULL, false, res, false, filters_desc, filters_ext, num,
                             RIGHT_OVERLAY_INFO_TEXT);

            free_filters(filters_desc, filters_ext, num);

            draw_multiline(gui_util_str.backup_game.rom_flags.description,
                           "Description",
                           start_x,
                           end_x,
                           res,
                           selected_rom->description,
                           DESCRIPTION_INFO_TEXT);
            gui_util_str.options_desc_scrollable.window = lastChild;
        }
    }

    if (zindex == 0) {
        ImGuiWindow *container_window = ImGui::GetCurrentWindowRead();

        if (*res > container_window->Pos.y + container_window->Size.y) {
            *res = container_window->Pos.y + container_window->Size.y;
        }
    }
}

static void draw_section(string section, ImVec4 border_col, int zindex, bool general_section, int *pos_y) {
    int y_gap = 2 * gui_util_str.border.y;
    ImGuiWindow *win = ImGui::GetCurrentWindowRead();
    ImVec2 window_size = win->Size;
    window_size.x -= 2 * gui_util_str.border.x * zindex;
    ImVec2 window_pos = win->Pos;
    window_pos.y += ImGui::GetCursorPosY();

    int x_offset = zindex * gui_util_str.border.x;
    int y_offset = zindex * gui_util_str.border.y;

    window_pos.x += x_offset;
    window_pos.y += y_offset;

    ImRect text_rect;

    // Section title
    ImVec2 text_section_size = ImGui::CalcTextSize(section.c_str(), NULL, true);
    ImVec2 start_title_pos;
    start_title_pos.x = x_offset + gui_util_str.border.x + NUM_PIXELS_BEFORE_SECTION_NAME + NUM_PIXELS_SPACE_SECTION_NAME;
    start_title_pos.y = y_offset + ImGui::GetCursorPosY();
    ImGui::SetCursorPos(start_title_pos);
    ImVec2 act_title_pos = start_title_pos;

    ImGui::PushStyleColor(ImGuiCol_Text, lightblue_col);
    const vector<std::string> &tmp = get_vector_string(section.c_str(), window_size.x - start_title_pos.x - gui_util_str.border.x - NUM_PIXELS_BEFORE_SECTION_NAME - NUM_PIXELS_SPACE_SECTION_NAME);
    for (int i = 0; i < tmp.size(); i++) {
        float act_text_size_y = ImGui::CalcTextSize(tmp[i].c_str(), NULL, true).y;
        ImGui::Text("%s", tmp[i].c_str());
        if (i == 0) {
            text_rect = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()); // was win->DC.LastItemRect
        }
        act_title_pos.y += (float) act_text_size_y;
        ImGui::SetCursorPos(act_title_pos);
    }
    ImGui::PopStyleColor();

    // First line
    ImVec2 start_line_1;
    start_line_1.x = window_pos.x + gui_util_str.border.x;
    start_line_1.y = window_pos.y + gui_util_str.border.y * (text_section_size.y / (float(16))) - win->Scroll.y;
    ImVec2 end_line_1;
    end_line_1.x = start_line_1.x + NUM_PIXELS_BEFORE_SECTION_NAME;
    end_line_1.y = start_line_1.y;
    win->DrawList->AddLineH(start_line_1.x, end_line_1.x, start_line_1.y, ImGui::GetColorU32(border_col));

    // Second line
    ImVec2 start_line_2;
    start_line_2.x += text_rect.Max.x + NUM_PIXELS_SPACE_SECTION_NAME;
    start_line_2.y = start_line_1.y;
    ImVec2 end_line_2;
    end_line_2.x = window_pos.x + window_size.x - gui_util_str.border.x;
    if (win->ScrollbarY) {
        end_line_2.x -= app_config_struct.scrollbar_size;
    }
    end_line_2.y = start_line_2.y;
    win->DrawList->AddLineH(start_line_2.x, end_line_2.x, start_line_2.y, ImGui::GetColorU32(border_col));

    // Do specific section stuff
    ImVec2 offs = ImGui::GetCursorPos();
    offs.y += y_gap;
    ImGui::SetCursorPos(offs);
    draw_section_content(section, start_line_1.x - gui_util_str.left_gap_pixels, end_line_2.x - gui_util_str.left_gap_pixels, zindex, general_section, pos_y);

    // Third line
    ImVec2 start_line_3;
    start_line_3.x = start_line_1.x;
    start_line_3.y = start_line_1.y;
    ImVec2 end_line_3;
    end_line_3.x = start_line_1.x;
    end_line_3.y = *pos_y + gui_util_str.border.y;
    win->DrawList->AddLineV(start_line_3.x, start_line_3.y, end_line_3.y, ImGui::GetColorU32(border_col));

    // Fourth line
    ImVec2 start_line_4;
    start_line_4.x = end_line_2.x;
    start_line_4.y = end_line_2.y;
    ImVec2 end_line_4;
    end_line_4.x = end_line_2.x;
    end_line_4.y = end_line_3.y;
    win->DrawList->AddLineV(start_line_4.x, start_line_4.y, end_line_4.y, ImGui::GetColorU32(border_col));

    // Fifth line
    ImVec2 start_line_5;
    start_line_5.x = end_line_3.x;
    start_line_5.y = end_line_3.y;
    ImVec2 end_line_5;
    end_line_5.x = end_line_4.x;
    end_line_5.y = end_line_4.y;
    win->DrawList->AddLineH(start_line_5.x, end_line_5.x, start_line_5.y, ImGui::GetColorU32(border_col));

    ostringstream s;
    s << "Offset_" << section;
    ImGui::BeginChild(s.str().c_str(), ImVec2{0, 2 * gui_util_str.border.y}, false);
    ImGui::EndChild();
    *pos_y += 2 * gui_util_str.border.y;
}

void reset_backup_data() {
    gui_util_str.backup.font_required = !is_memory_blank(app_config_struct.font_filename);
    gui_util_str.backup.app_flags.window_width = gui_util_str.act_window_width;
    gui_util_str.backup.app_flags.window_height = gui_util_str.act_window_height;
    gui_util_str.backup.app_flags.hide_unavailable_roms = app_config_struct.hide_unavailable_roms;
    gui_util_str.backup.app_flags.roms_include_subfolders = app_config_struct.roms_include_subfolders; // 3.0.5
    gui_util_str.backup.app_flags.images_in_turn = app_config_struct.images_in_turn;
    gui_util_str.backup.app_flags.font_size = app_config_struct.font_size;
    gui_util_str.backup.app_flags.style_index = app_config_struct.style_index;
    gui_util_str.backup.app_flags.jzintv_resolution_index = app_config_struct.jzintv_resolution_index;
    gui_util_str.backup.app_flags.buttons_size = app_config_struct.buttons_size;
    gui_util_str.backup.app_flags.scrollbar_size = app_config_struct.scrollbar_size;
    gui_util_str.backup.app_flags.mobile_show_controls = app_config_struct.mobile_show_controls;
    gui_util_str.backup.app_flags.mobile_show_configuration_controls = app_config_struct.mobile_show_configuration_controls;
    gui_util_str.backup.app_flags.mobile_show_groups_button = app_config_struct.mobile_show_groups_button;
    gui_util_str.backup.app_flags.mobile_show_disc = app_config_struct.mobile_show_disc;
    gui_util_str.backup.app_flags.mobile_show_actions = app_config_struct.mobile_show_actions;
    gui_util_str.backup.app_flags.mobile_show_keypad = app_config_struct.mobile_show_keypad;
    gui_util_str.backup.app_flags.mobile_show_side_buttons = app_config_struct.mobile_show_side_buttons;
    gui_util_str.backup.app_flags.mobile_show_turbo = app_config_struct.mobile_show_turbo;
    gui_util_str.backup.app_flags.mobile_show_overlays = app_config_struct.mobile_show_overlays;
    gui_util_str.backup.app_flags.jzintv_fullscreen = app_config_struct.jzintv_fullscreen;
    gui_util_str.backup.app_flags.use_external_jzintv = app_config_struct.use_external_jzintv;
    gui_util_str.backup.app_flags.mobile_portrait_top_gap_percentage = app_config_struct.mobile_portrait_top_gap_percentage;
    gui_util_str.backup.app_flags.mobile_portrait_bottom_gap_percentage = app_config_struct.mobile_portrait_bottom_gap_percentage;
    gui_util_str.backup.app_flags.mobile_landscape_right_gap_percentage = app_config_struct.mobile_landscape_right_gap_percentage;
    gui_util_str.backup.app_flags.mobile_landscape_left_gap_percentage = app_config_struct.mobile_landscape_left_gap_percentage;
    gui_util_str.backup.app_flags.mobile_default_portrait_controls_size = app_config_struct.mobile_default_portrait_controls_size;
    gui_util_str.backup.app_flags.mobile_default_landscape_controls_size = app_config_struct.mobile_default_landscape_controls_size;

    gui_util_str.backup.reset_custom_controls = false;

    // Roms folder
    gui_util_str.backup.app_flags.roms_folder_ini = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    strcpy(gui_util_str.backup.app_flags.roms_folder_ini, app_config_struct.roms_folder_ini);

    // Ttf
    gui_util_str.backup.app_flags.font_filename = (char *) malloc(sizeof(char) * (1 + FILENAME_MAX));
    strcpy(gui_util_str.backup.app_flags.font_filename, app_config_struct.font_filename);

    // Ecs
    gui_util_str.backup_game.app_flags.mobile_ecs_portrait_alpha = app_config_struct.mobile_ecs_portrait_alpha;
    gui_util_str.backup_game.app_flags.mobile_ecs_landscape_alpha = app_config_struct.mobile_ecs_landscape_alpha;

    reset_jzintv_backup_data(&gui_util_str.backup,
                             app_config_struct.keyboard_hack_file,
                             app_config_struct.palette_file,
                             app_config_struct.custom_commands);

    if (roms_list_struct.total_roms_num > 0) {
        if (selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {
            reset_backup_data_for_selected_game();
        }
    }
}

static bool check_basic_refresh() {
    bool res = false;
    bool portrait = gui_util_str.act_window_width < gui_util_str.act_window_height;
    bool was_portrait = gui_util_str.backup.app_flags.window_width < gui_util_str.backup.app_flags.window_height;

    if (!app_config_struct.mobile_mode || (portrait != was_portrait)) {
        res |= gui_util_str.act_window_width != gui_util_str.backup.app_flags.window_width;
        res |= gui_util_str.act_window_height != gui_util_str.backup.app_flags.window_height;
    }
    return res;
}

static void free_jzintv_backup_data(backup_config_struct_t *backup_struct) {
    // Keyboard hack file
    if (backup_struct->app_flags.keyboard_hack_file != NULL) {
        free(backup_struct->app_flags.keyboard_hack_file);
    }

    // Palette file
    if (backup_struct->app_flags.palette_file != NULL) {
        free(backup_struct->app_flags.palette_file);
    }

    // Custom commands
    for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
        free(backup_struct->custom_commands_array_data[i]);
        free(backup_struct->custom_commands_array_data_backup[i]);
    }
    free(backup_struct->custom_commands_array_data);
    free(backup_struct->custom_commands_array_data_backup);
}

static void free_backup_data() {
    // Roms folder
    if (gui_util_str.backup.app_flags.roms_folder_ini != NULL) {
        free(gui_util_str.backup.app_flags.roms_folder_ini);
    }

    // Ttf
    if (gui_util_str.backup.app_flags.font_filename != NULL) {
        free(gui_util_str.backup.app_flags.font_filename);
    }

    free_jzintv_backup_data(&gui_util_str.backup);

    if (roms_list_struct.total_roms_num > 0) {
        if (selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {
            free_jzintv_backup_data(&gui_util_str.backup_game);
            free(gui_util_str.backup_game.rom_flags.game_name);
            free(gui_util_str.backup_game.rom_flags.description);
            free(gui_util_str.backup_game.rom_flags.image_file_name);
            free(gui_util_str.backup_game.rom_flags.box_file_name);
            free(gui_util_str.backup_game.rom_flags.overlay_file_name);
            free(gui_util_str.backup_game.rom_flags.overlay_right_file_name); // 3.0.5
        }
    }
}

static void manage_backup_jzintv_data_on_save(backup_config_struct_t *backup_struct,
                                              char **keyboard_hack_file,
                                              char **palette_file,
                                              vector<string> *custom_commands) {

    ostringstream configs_path;
    configs_path << app_config_struct.resource_folder_absolute_path << "Configs";

    // Keyboard hack file
    update_on_change(&(backup_struct->app_flags.keyboard_hack_file),
                     keyboard_hack_file,
                     NULL,
                     configs_path.str().c_str(),
                     "Specified keyboard hack file is not valid",
                     false,
                     true);

    // Palette file
    update_on_change(&(backup_struct->app_flags.palette_file),
                     palette_file,
                     NULL,
                     configs_path.str().c_str(),
                     "Specified palette file is not valid",
                     false,
                     true);

    // Custom commands
    if (custom_commands->size() > 0) {
        custom_commands->clear();
    }
    for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
        string new_command = backup_struct->custom_commands_array_data_backup[i];
        trim(new_command);
        custom_commands->push_back(new_command);
    }
}

static bool manage_backup_data_on_save(bool *refresh_for_text) {
    bool res = false;
    bool roms_folder_changed = false;
    ostringstream err;

    // Roms folder
    if (is_memory_blank(gui_util_str.backup.app_flags.roms_folder_ini)) {
        ADD_POPUP("Specified roms folder is not valid", "Empty roms folder is not valid");
    } else {
        err.str("");
        err.clear();
        err << "Specified roms folder is not valid (" << gui_util_str.backup.app_flags.roms_folder_ini << ")";
        roms_folder_changed |= update_on_change(&(gui_util_str.backup.app_flags.roms_folder_ini),
                                                &(app_config_struct.roms_folder_ini),
                                                &(app_config_struct.roms_folder_absolute_path),
                                                app_config_struct.root_folder_for_configuration,
                                                err.str().c_str(),
                                                true);
        res |= roms_folder_changed;
        if (roms_folder_changed) {
            gui_util_str.reload_roms_on_refresh = true;
            sprint_files_check_after_reload(); // 3.0.6: the question of the files of the Sprint, for the new folder
            interrupted_game_check_after_reload(); // 3.0.6: and of the interrupted games
        }
    }

    // Ttf
    ostringstream ttf_path;
    ttf_path << app_config_struct.resource_folder_absolute_path << "Fonts";
    err.str("");
    err.clear();
    err << "Specified ttf file is not valid (" << gui_util_str.backup.app_flags.font_filename << ")";
    *refresh_for_text |= update_on_change(&(gui_util_str.backup.app_flags.font_filename),
                                          &(app_config_struct.font_filename),
                                          NULL,
                                          ttf_path.str().c_str(),
                                          err.str().c_str(),
                                          false,
                                          true);

    manage_backup_jzintv_data_on_save(&(gui_util_str.backup),
                                      &(app_config_struct.keyboard_hack_file),
                                      &(app_config_struct.palette_file),
                                      app_config_struct.custom_commands);

    // Hide unavailable roms
    bool tmp = app_config_struct.hide_unavailable_roms != gui_util_str.backup.app_flags.hide_unavailable_roms;
    res |= tmp;
    app_config_struct.hide_unavailable_roms = gui_util_str.backup.app_flags.hide_unavailable_roms;
    if (tmp) {
        gui_util_str.reload_roms_on_refresh = true;
    }

    // 3.0.5: the roms of the subfolders: the list is made again, as for a new roms folder
    tmp = app_config_struct.roms_include_subfolders != gui_util_str.backup.app_flags.roms_include_subfolders;
    res |= tmp;
    app_config_struct.roms_include_subfolders = gui_util_str.backup.app_flags.roms_include_subfolders;
    if (tmp) {
        gui_util_str.reload_roms_on_refresh = true;
        sprint_files_check_after_reload(); // 3.0.6
        interrupted_game_check_after_reload(); // 3.0.6
    }

    // Buttons size
    res |= app_config_struct.buttons_size != gui_util_str.backup.app_flags.buttons_size;
    app_config_struct.buttons_size = gui_util_str.backup.app_flags.buttons_size;

    // Scrollbar size
    res |= app_config_struct.scrollbar_size != gui_util_str.backup.app_flags.scrollbar_size;
    app_config_struct.scrollbar_size = gui_util_str.backup.app_flags.scrollbar_size;

    // Font size
    *refresh_for_text |= app_config_struct.font_size != gui_util_str.backup.app_flags.font_size;
    app_config_struct.font_size = gui_util_str.backup.app_flags.font_size;

    app_config_struct.style_index = gui_util_str.backup.app_flags.style_index;
    app_config_struct.jzintv_resolution_index = gui_util_str.backup.app_flags.jzintv_resolution_index;

    app_config_struct.mobile_show_controls = gui_util_str.backup.app_flags.mobile_show_controls;
    app_config_struct.mobile_show_configuration_controls = gui_util_str.backup.app_flags.mobile_show_configuration_controls;
    app_config_struct.mobile_show_groups_button = gui_util_str.backup.app_flags.mobile_show_groups_button;
    app_config_struct.mobile_show_disc = gui_util_str.backup.app_flags.mobile_show_disc;
    res |= app_config_struct.images_in_turn != gui_util_str.backup.app_flags.images_in_turn;
    app_config_struct.images_in_turn = gui_util_str.backup.app_flags.images_in_turn;
    app_config_struct.mobile_show_actions = gui_util_str.backup.app_flags.mobile_show_actions;
    app_config_struct.mobile_show_keypad = gui_util_str.backup.app_flags.mobile_show_keypad;
    app_config_struct.mobile_show_side_buttons = gui_util_str.backup.app_flags.mobile_show_side_buttons;
    app_config_struct.mobile_show_turbo = gui_util_str.backup.app_flags.mobile_show_turbo;
    app_config_struct.mobile_show_overlays = gui_util_str.backup.app_flags.mobile_show_overlays;
    app_config_struct.jzintv_fullscreen = gui_util_str.backup.app_flags.jzintv_fullscreen;
    app_config_struct.use_external_jzintv = gui_util_str.backup.app_flags.use_external_jzintv;

    // Mobile gaps
    res |= gui_util_str.backup.app_flags.mobile_portrait_top_gap_percentage != app_config_struct.mobile_portrait_top_gap_percentage;
    app_config_struct.mobile_portrait_top_gap_percentage = gui_util_str.backup.app_flags.mobile_portrait_top_gap_percentage;

    res |= gui_util_str.backup.app_flags.mobile_portrait_bottom_gap_percentage != app_config_struct.mobile_portrait_bottom_gap_percentage;
    app_config_struct.mobile_portrait_bottom_gap_percentage = gui_util_str.backup.app_flags.mobile_portrait_bottom_gap_percentage;

    res |= gui_util_str.backup.app_flags.mobile_landscape_right_gap_percentage != app_config_struct.mobile_landscape_right_gap_percentage;
    app_config_struct.mobile_landscape_right_gap_percentage = gui_util_str.backup.app_flags.mobile_landscape_right_gap_percentage;

    res |= gui_util_str.backup.app_flags.mobile_landscape_left_gap_percentage != app_config_struct.mobile_landscape_left_gap_percentage;
    app_config_struct.mobile_landscape_left_gap_percentage = gui_util_str.backup.app_flags.mobile_landscape_left_gap_percentage;

    app_config_struct.mobile_default_portrait_controls_size = gui_util_str.backup.app_flags.mobile_default_portrait_controls_size;
    app_config_struct.mobile_default_landscape_controls_size = gui_util_str.backup.app_flags.mobile_default_landscape_controls_size;

    // Ecs
    app_config_struct.mobile_ecs_portrait_alpha = gui_util_str.backup_game.app_flags.mobile_ecs_portrait_alpha;
    app_config_struct.mobile_ecs_landscape_alpha = gui_util_str.backup_game.app_flags.mobile_ecs_landscape_alpha;

    if (roms_list_struct.total_roms_num > 0) {
        if (selected_rom->available_status != ROM_AVAILABLE_STATUS_UNKNOWN) {

            manage_backup_jzintv_data_on_save(&(gui_util_str.backup_game),
                                              &(selected_rom->keyboard_hack_file),
                                              &(selected_rom->palette_file),
                                              selected_rom->custom_commands);

            int config_index = find_roms_config_index(gui_util_str.rom_index_selected);

            if (is_memory_empty(selected_rom->keyboard_hack_file) && !gui_util_str.backup_game.hack_file_use_global) {
                free(selected_rom->keyboard_hack_file);
                selected_rom->keyboard_hack_file = strdup(DISABLE_GLOBAL_VALUE);
            }
            if (roms_configuration[config_index].keyboard_hack_file != NULL) {
                free(roms_configuration[config_index].keyboard_hack_file);
                roms_configuration[config_index].keyboard_hack_file = NULL;
            }
            if (selected_rom->keyboard_hack_file != NULL) {
                roms_configuration[config_index].keyboard_hack_file = strdup(selected_rom->keyboard_hack_file);
            }

            if (is_memory_empty(selected_rom->palette_file) && !gui_util_str.backup_game.palette_file_use_global) {
                free(selected_rom->palette_file);
                selected_rom->palette_file = strdup(DISABLE_GLOBAL_VALUE);
            }
            if (roms_configuration[config_index].palette_file != NULL) {
                free(roms_configuration[config_index].palette_file);
                roms_configuration[config_index].palette_file = NULL;
            }
            if (selected_rom->palette_file != NULL) {
                roms_configuration[config_index].palette_file = strdup(selected_rom->palette_file);
            }

            vector<string> tmp;
            for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
                if (is_memory_empty(selected_rom->custom_commands->at(i).c_str()) && !gui_util_str.backup_game.custom_command_use_global[i]) {
                    tmp.push_back(DISABLE_GLOBAL_VALUE);
                } else {
                    tmp.push_back(selected_rom->custom_commands->at(i));
                }
            }

            selected_rom->custom_commands->clear();
            roms_configuration[config_index].custom_commands->clear();
            for (int i = 0; i < MAX_CUSTOM_COMMANDS; i++) {
                selected_rom->custom_commands->push_back(tmp[i]);
                roms_configuration[config_index].custom_commands->push_back(tmp[i]);
            }

            // Game name
            bool name_changed = update_on_change(&(gui_util_str.backup_game.rom_flags.game_name),
                                                 &selected_rom->game_name,
                                                 NULL,
                                                 NULL,
                                                 "",
                                                 false,
                                                 false);

            if (is_memory_blank(selected_rom->game_name)) { // 3.0.4: also only spaces (saved as an empty name)
                free(selected_rom->game_name);
                // 3.0.5: without the folders of a ROM in a subfolder, and the crc32 for a game of the database whose
                // file is not in the roms folder (no file name: strdup(NULL) before), as load_roms does
                char crc_name[16];
                snprintf(crc_name, sizeof(crc_name), "0x%08X", selected_rom->crc32);
                selected_rom->game_name = strdup(selected_rom->file_name != NULL ?
                                                 without_folders(selected_rom->file_name).c_str() : crc_name);
            }

            if (roms_configuration[config_index].game_name != NULL) {
                free(roms_configuration[config_index].game_name);
                roms_configuration[config_index].game_name = NULL;
            }
            if (selected_rom->game_name != NULL) {
                roms_configuration[config_index].game_name = strdup(selected_rom->game_name);
            }

            res |= name_changed;

            // Image file name
            ostringstream images_path;
            images_path << app_config_struct.resource_folder_absolute_path << "Images/Screenshots";

            bool image_changed = false;
            bool backup_blank = is_memory_blank(gui_util_str.backup_game.rom_flags.image_file_name);
            bool origin_blank = is_memory_blank(selected_rom->image_file_name);
            if (!backup_blank || !origin_blank) {
                image_changed = update_on_change(&(gui_util_str.backup_game.rom_flags.image_file_name),
                                                 &selected_rom->image_file_name,
                                                 NULL,
                                                 images_path.str().c_str(),
                                                 "Specified image screenshot is not valid",
                                                 false,
                                                 true);

                if (roms_configuration[config_index].image_file_name != NULL) {
                    free(roms_configuration[config_index].image_file_name);
                    roms_configuration[config_index].image_file_name = NULL;
                }
                if (selected_rom->image_file_name != NULL) {
                    roms_configuration[config_index].image_file_name = strdup(selected_rom->image_file_name);
                }
            }

            // Box file name
            images_path.str("");
            images_path.clear();
            images_path << app_config_struct.resource_folder_absolute_path << "Images/Boxes";

            backup_blank = is_memory_blank(gui_util_str.backup_game.rom_flags.box_file_name);
            origin_blank = is_memory_blank(selected_rom->box_file_name);
            if (!backup_blank || !origin_blank) {
                image_changed |= update_on_change(&(gui_util_str.backup_game.rom_flags.box_file_name),
                                                  &selected_rom->box_file_name,
                                                  NULL,
                                                  images_path.str().c_str(),
                                                  "Specified image box is not valid",
                                                  false,
                                                  true);

                if (roms_configuration[config_index].box_file_name != NULL) {
                    free(roms_configuration[config_index].box_file_name);
                    roms_configuration[config_index].box_file_name = NULL;
                }
                if (selected_rom->box_file_name != NULL) {
                    roms_configuration[config_index].box_file_name = strdup(selected_rom->box_file_name);
                }
            }

            // Overlay file name
            images_path.str("");
            images_path.clear();
            images_path << app_config_struct.resource_folder_absolute_path << "Images/Overlays";

            backup_blank = is_memory_blank(gui_util_str.backup_game.rom_flags.overlay_file_name);
            origin_blank = is_memory_blank(selected_rom->overlay_file_name);
            if (!backup_blank || !origin_blank) {
                image_changed |= update_on_change(&(gui_util_str.backup_game.rom_flags.overlay_file_name),
                                                  &selected_rom->overlay_file_name,
                                                  NULL,
                                                  images_path.str().c_str(),
                                                  "Specified overlay is not valid",
                                                  false,
                                                  true);

                if (roms_configuration[config_index].overlay_file_name != NULL) {
                    free(roms_configuration[config_index].overlay_file_name);
                    roms_configuration[config_index].overlay_file_name = NULL;
                }
                if (selected_rom->overlay_file_name != NULL) {
                    roms_configuration[config_index].overlay_file_name = strdup(selected_rom->overlay_file_name);
                }
            }

            // Overlay of the right controller (3.0.5), the same way
            backup_blank = is_memory_blank(gui_util_str.backup_game.rom_flags.overlay_right_file_name);
            origin_blank = is_memory_blank(selected_rom->overlay_right_file_name);
            if (!backup_blank || !origin_blank) {
                image_changed |= update_on_change(&(gui_util_str.backup_game.rom_flags.overlay_right_file_name),
                                                  &selected_rom->overlay_right_file_name,
                                                  NULL,
                                                  images_path.str().c_str(),
                                                  "Specified right overlay is not valid",
                                                  false,
                                                  true);

                if (roms_configuration[config_index].overlay_right_file_name != NULL) {
                    free(roms_configuration[config_index].overlay_right_file_name);
                    roms_configuration[config_index].overlay_right_file_name = NULL;
                }
                if (selected_rom->overlay_right_file_name != NULL) {
                    roms_configuration[config_index].overlay_right_file_name = strdup(selected_rom->overlay_right_file_name);
                }
            }

            if (image_changed) {
                gui_util_str.reload_roms_on_refresh = true;
            }
            res |= image_changed;

            // Description
            bool description_changed = update_on_change(&(gui_util_str.backup_game.rom_flags.description),
                                                        &selected_rom->description,
                                                        NULL,
                                                        NULL,
                                                        "",
                                                        false,
                                                        false);

            if (roms_configuration[config_index].description != NULL) {
                free(roms_configuration[config_index].description);
                roms_configuration[config_index].description = NULL;
            }
            if (selected_rom->description != NULL) {
                roms_configuration[config_index].description = strdup(selected_rom->description);
            }

            // Tutorvision
            selected_rom->use_tutorvision_exec = gui_util_str.backup_game.rom_flags.use_tutorvision_exec;
            selected_rom->use_tutorvision_grom = gui_util_str.backup_game.rom_flags.use_tutorvision_grom;
            selected_rom->use_tutorvision_gram = gui_util_str.backup_game.rom_flags.use_tutorvision_gram;
            roms_configuration[config_index].use_tutorvision_exec = selected_rom->use_tutorvision_exec;
            roms_configuration[config_index].use_tutorvision_grom = selected_rom->use_tutorvision_grom;
            roms_configuration[config_index].use_tutorvision_gram = selected_rom->use_tutorvision_gram;

            // Ecs
            selected_rom->ecs_tape_name_auto = gui_util_str.backup_game.rom_flags.ecs_tape_name_auto;
            roms_configuration[config_index].ecs_tape_name_auto = selected_rom->ecs_tape_name_auto;

            // Jlp
            selected_rom->jlp_save_file_auto = gui_util_str.backup_game.rom_flags.jlp_save_file_auto;
            roms_configuration[config_index].jlp_save_file_auto = selected_rom->jlp_save_file_auto;

            // Show overlay (combo 0 / 1 / 2 -> -1 use global / 1 / 0)
            const uint64_t show_overlay = gui_util_str.backup_game.show_overlay_combo;
            selected_rom->show_overlay = show_overlay == 0 ? -1 : show_overlay == 1 ? 1 : 0;
            roms_configuration[config_index].show_overlay = selected_rom->show_overlay;

            // 3.0.3: the 4 groups of on-screen controls of the game (combo 0 / 1 / 2 -> -1 use global / 1 / 0)
            int *show_groups[4] = {&selected_rom->show_disc, &selected_rom->show_actions, &selected_rom->show_keypad,
                                   &selected_rom->show_side_buttons};
            int *show_groups_db[4] = {&roms_configuration[config_index].show_disc, &roms_configuration[config_index].show_actions,
                                      &roms_configuration[config_index].show_keypad, &roms_configuration[config_index].show_side_buttons};
            for (int group = 0; group < 4; group++) {
                const uint64_t combo = gui_util_str.backup_game.show_group_combo[group];
                *show_groups[group] = combo == 0 ? -1 : combo == 1 ? 1 : 0;
                *show_groups_db[group] = *show_groups[group];
            }
        }
    }

    if ((gui_util_str.backup.font_required && is_memory_blank(app_config_struct.font_filename)) ||
        (!gui_util_str.backup.font_required && !is_memory_blank(app_config_struct.font_filename))) {
        *refresh_for_text = true;
    }

    return res |= *refresh_for_text;
}

static void on_configuration_window_close(bool save, bool *refresh_for_text) {
    gui_util_str.center_at_rom_index_if_needed = true;
    init_multiline = true;
    gui_util_str.configuration_change_tab_index = true;
    gui_util_str.configuration_act_tab_index = 0;
    gui_util_str.show_demo_window = false;
    gui_util_str.flip_demo_window = false;
    gui_util_str.show_config_window = false;
    bool refresh = check_basic_refresh();

    if (save) {
        refresh |= manage_backup_data_on_save(refresh_for_text);
        if (gui_util_str.backup.reset_custom_controls) {
            remove_custom_controls();
        }
    }
    gui_util_str.backup.reset_custom_controls = false;
    apply_style();
    free_backup_data();
    save_config_file();
    if (refresh) {
        request_for_scroll(RECOMPILE_MODE);
    }
    ImGuiStyle &style = ImGui::GetStyle();
    style.ScrollbarSize = app_config_struct.scrollbar_size;
    gui_util_str.reset_backup_data = true;
    sprint_files_last_frame = -10; // 3.0.4: the Sprint files counted again at the next opening
}

#include <ImGuiFileDialog.h>
// 3.0.6: Escape, or the Back key of Android, in the Options (or in their file dialog) with a combo box, a "?" or another
// popup of Dear ImGui open over them, or a text field being written: it closes that popup, or leaves the field, as B of a
// game controller waits for them (plat_android.cpp). Before, it closed the Options without saving them (the changes made
// were lost). The popup of the app is back_key_on_popup(). Escape in a text field is left to Dear ImGui (it reverts the
// text being written, as before 3.0.6 it did while the Options closed); Back leaves it. False: nothing to close.
// Also on the list of the games (3.0.6, the combo box of the subfolders): its list open, Escape or Back closes it (before,
// they quit the app); there the popup of the app, the only other one, is back_key_on_popup()
bool back_key_on_options_widget(bool escape) {
    ImGuiContext &g = *GImGui;
    if (!gui_util_str.show_config_window) {
        if (g.OpenPopupStack.Size > 0) {
            ImGui::ClosePopupToLevel(g.OpenPopupStack.Size - 1, true);
            Log(LOG_INFO) << (escape ? "Escape" : "Back") << " on the list: popup of Dear ImGui closed";
            return true;
        }
        return false;
    }
    const int popups_allowed = app_config_struct.dialog_reference != NULL ? 1 : 0;
    if (g.OpenPopupStack.Size > popups_allowed) {
        ImGui::ClosePopupToLevel(g.OpenPopupStack.Size - 1, true); // only the top one
        Log(LOG_INFO) << (escape ? "Escape" : "Back") << " in the Options: popup of Dear ImGui closed";
        return true;
    }
    if (g.ActiveId != 0) {
        if (!escape) {
            ImGui::ClearActiveID();
        }
        Log(LOG_INFO) << (escape ? "Escape" : "Back") << " in the Options: field left";
        return true;
    }
    return false;
}

bool check_back_config_window() {
     if (gui_util_str.show_config_window) {
        if (app_config_struct.dialog_reference != NULL) {
            ImGuiFileDialog::Instance()->Close();
            app_config_struct.dialog_reference = NULL;
        } else {
            on_configuration_window_close(false, NULL);
        }
        return true;
     }
    return false;
}

bool wait_for_click_to_reopen_keyb = false;

void soft_keyb_management() {
    // 3.0.3: no text field active, the next one opens the keyboard. A field activated with A of a game controller after
    // another one had no keyboard (only a touch on the field opened it again)
    if (!ImGui::GetIO().WantTextInput) {
        wait_for_click_to_reopen_keyb = false;
    }
    if (wait_for_click_to_reopen_keyb) {
        if (ImGui::IsMouseClicked(0)) {
            ImGuiContext &g = *GImGui;
            ImGuiID itID = g.InputTextState.ID;
            ImGuiID actID = g.ActiveId;
            if (itID == actID && 1 == g.WantTextInputNextFrame && g.HoveredId > 0) {
                wait_for_click_to_reopen_keyb = false;
            }
        }
    }
    if (ImGui::GetIO().WantTextInput && !wait_for_click_to_reopen_keyb) {
        SDL_StartTextInput();
        wait_for_click_to_reopen_keyb = true;
    }
}

// 3.0.1 (the "Game" tab was easy to miss; the tabs apart from each other, then the same for the tabs of
// the images): space between the tabs (ItemInnerSpacing.x, the gap used by TabBarLayout() of Dear ImGui), bigger tabs
// (FramePadding) and the selected tab in a colour of its own, the one of the line at the top of General and Game. Pushed
// only around a tab bar (pop_tab_bar_style() after EndTabBar()): Dear ImGui itself is not changed.
// With the labels of the tabs (for the tabs of the images, which have little room; then the same for the
// Options), the space is only what the
// width of the window leaves: a tab is its label + 2 paddings, with a gap between two tabs (TabBarLayout() of Dear
// ImGui), so 'count' tabs need the labels + (3 * count - 1) spaces; never less than the style of Dear ImGui (as before).
void push_tab_bar_style(const char *const *labels, int count) {
    const ImGuiStyle &tab_style = ImGui::GetStyle();
    const float tab_font = ImGui::GetFontSize();
    float space = tab_font * 0.8f;
    if (labels != NULL && count > 0) {
        float text = 0;
        for (int i = 0; i < count; i++) {
            text += ImGui::CalcTextSize(labels[i], NULL, true).x;
        }
        // Dear ImGui adds 1 pixel to every tab (TabItemCalcSize), and a tab short of a few pixels gets "..." in its
        // label: half a character of margin
        const float fit = (ImGui::GetContentRegionAvail().x - text - count * 1.0f - tab_font * 0.5f) / (3 * count - 1);
        if (fit < space) {
            space = fit;
        }
    }
    const float extra_y = tab_font * 0.25f * (space > 0 ? space / (tab_font * 0.8f) : 0);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing, ImVec2(ImMax(space, tab_style.ItemInnerSpacing.x), tab_style.ItemInnerSpacing.y));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImMax(space, tab_style.FramePadding.x), tab_style.FramePadding.y + extra_y));
    const ImVec4 tab_colour_selected(0.80f, 0.50f, 0.05f, 1.0f);
    const ImVec4 tab_colour_hovered(0.92f, 0.64f, 0.18f, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_TabSelected, tab_colour_selected);
    ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected, tab_colour_selected);
    ImGui::PushStyleColor(ImGuiCol_TabHovered, tab_colour_hovered);
    ImGui::PushStyleColor(ImGuiCol_TabSelectedOverline, tab_colour_hovered);
    ImGui::PushStyleColor(ImGuiCol_TabDimmedSelectedOverline, tab_colour_hovered);
}

void pop_tab_bar_style() {
    ImGui::PopStyleColor(5);
    ImGui::PopStyleVar(2);
}

// 3.0.6: the options scrolled down / not yet at the bottom (set at the end of their window in every frame): with a game
// controller the tabs and the Save & Close / Cancel buttons are reached only at the top / at the bottom
static bool options_can_scroll_up = false;
static bool options_can_scroll_down = false;

// The navigation of Dear ImGui with a game controller (Android, Switch; not on a PC)
static bool navigation_with_controller() {
    return (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) != 0;
}

void show_configuration_window(bool *refresh_for_text) {
    bool old_portrait = gui_util_str.portrait;
    int old_win_width = gui_util_str.act_window_width;
    int old_win_height = gui_util_str.act_window_height;
    int left_gap_pixels = 0;
    int right_gap_pixels = 0;
    int top_gap_pixels = 0;
    int bottom_gap_pixels = 0;
    get_gap_pixels(&left_gap_pixels, &right_gap_pixels, &top_gap_pixels, &bottom_gap_pixels);

    const ImVec2 &alignment_size = ImGui::CalcTextSize(ALIGNMENT_STRING, NULL, true);
    if (alignment_size.x > ((float) (gui_util_str.act_window_width - left_gap_pixels - right_gap_pixels) / 3.5)) {
        gui_util_str.portrait = true;
    }

    string save_and_close_button_message_string = "Save & Close";
    const char *save_and_close_button_message = save_and_close_button_message_string.c_str();

    string cancel_button_message_string = "Cancel";
    const char *cancel_button_message = cancel_button_message_string.c_str();

    // Background window
    ImVec2 window_size_vec_full_bg;
    window_size_vec_full_bg.x = gui_util_str.act_window_width - left_gap_pixels - right_gap_pixels;
    window_size_vec_full_bg.y = gui_util_str.act_window_height - top_gap_pixels - bottom_gap_pixels;

    ImGui::SetNextWindowPos(ImVec2{static_cast<float>(left_gap_pixels), static_cast<float>(top_gap_pixels)});
    ImGui::SetNextWindowSize(window_size_vec_full_bg, ImGuiCond_Always);
    ImGuiWindowFlags flags = get_window_flags(false, true, true, false);
    flags |= ImGuiWindowFlags_Modal;
    ImGui::Begin("##Background", NULL, flags);

    // Background image
    ImVec2 window_size_vec_full_bg_img;
    window_size_vec_full_bg_img.x = window_size_vec_full_bg.x;
    window_size_vec_full_bg_img.y = window_size_vec_full_bg.y;
    const ImVec2 &old_pos = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(0, 0));
    draw_background(window_size_vec_full_bg_img);
    ImGui::SetCursorPos(old_pos);

    // Options window
    ImVec2 options_window_size;
    options_window_size.x = gui_util_str.act_window_width;
    options_window_size.x -= left_gap_pixels;
    options_window_size.x -= right_gap_pixels;
    options_window_size.y = gui_util_str.act_window_height;
    options_window_size.y -= bottom_gap_pixels;
    options_window_size.y -= top_gap_pixels;

    ImVec2 options_window_pos;
    options_window_pos.x = left_gap_pixels;
    options_window_pos.y = top_gap_pixels;
    ImGui::SetNextWindowPos(options_window_pos);
    ImGui::SetNextWindowSize(options_window_size, ImGuiCond_Always);
    ImGui::Begin("Options", NULL, flags);

    int tab_selected = 0;
    ImGuiID id = ImGui::GetCurrentWindow()->GetID(TAB_CONFIGURATION_ID_STRING);
    int tab_size_pixel = 0; // no tab bar drawn (window skipped this frame): nothing to subtract (was not set)
    // Tabs apart as far as the width allows, the selected one orange (3.0.1; the same calculation as for the
    // tabs of the images). The labels of the tabs drawn below: "Game" only with games
    static const char *const tabs_with_game[] = {"General", "Game", "About"};
    static const char *const tabs_without_game[] = {"General", "About"};
    if (roms_list_struct.total_roms_num > 0) {
        push_tab_bar_style(tabs_with_game, 3);
    } else {
        push_tab_bar_style(tabs_without_game, 2);
    }
    if (ImGui::BeginTabBar(TAB_CONFIGURATION_ID_STRING, ImGuiTabBarFlags_None)) {
        ImGuiTabBar *tab_bar = (*GImGui).TabBars.GetOrAddByKey(id);
        tab_size_pixel = tab_bar->BarRect.Max.y - tab_bar->BarRect.Min.y;
        gui_util_str.num_configs_tabs = 0;
        // 3.0.6 (Fire TV, game controller and remote): with a game controller the tabs are reached with "up" only when
        // the options are at the top. Dear ImGui moves the focus to the NEAREST item in that direction: with the options
        // scrolled down, the tabs were nearer than the hidden row just above the first one in view, so the focus bounced
        // between a tab and the rows (one row more every two presses). Never the tab with the focus (it would be lost).
        // The same for the buttons at the bottom (options_can_scroll_down)
        bool nav_on_tab = false;
        for (int i = 0; i < tab_bar->Tabs.Size; i++) {
            nav_on_tab |= tab_bar->Tabs[i].ID == GImGui->NavId;
        }
        ImGui::PushItemFlag(ImGuiItemFlags_NoNav, navigation_with_controller() && options_can_scroll_up && !nav_on_tab);
        if (ImGui::BeginTabItem("General")) {
            ImGui::EndTabItem();
        }
        gui_util_str.num_configs_tabs++;

        if (roms_list_struct.total_roms_num > 0) {
            if (ImGui::BeginTabItem("Game")) {
                ImGui::EndTabItem();
            }
            gui_util_str.num_configs_tabs++;
        }

        if (ImGui::BeginTabItem("About")) {
            ImGui::EndTabItem();
        }
        gui_util_str.num_configs_tabs++;
        ImGui::PopItemFlag();

        ImGuiID act_id = tab_bar->SelectedTabId;
        int actual_id = -1;
        for (int i = 0; i < tab_bar->Tabs.Size; i++) {
            if (act_id == tab_bar->Tabs[i].ID) {
                actual_id = i;
                break;
            }
        }
        if (actual_id != -1 && gui_util_str.configuration_act_tab_index != actual_id && !gui_util_str.configuration_change_tab_index) {
            gui_util_str.configuration_change_tab_index = true;
            gui_util_str.configuration_act_tab_index = actual_id;
        }

        if (gui_util_str.configuration_change_tab_index) {
            if (gui_util_str.options_scrollable.window != NULL) {
                gui_util_str.options_scrollable.window->ScrollTarget.y = 0;
            }
            set_tab_index(gui_util_str.configuration_act_tab_index);
            gui_util_str.show_demo_window = false;
            gui_util_str.flip_demo_window = false;
            gui_util_str.configuration_change_tab_index = false;
        }
        tab_selected = get_tab_index();
        ImGui::EndTabBar();
    }
    pop_tab_bar_style();

    ImVec2 configuration_window_size;
    configuration_window_size.x = gui_util_str.act_window_width;
    configuration_window_size.x -= 2 * gui_util_str.border.x;

    configuration_window_size.y = gui_util_str.act_window_height;
    configuration_window_size.y -= 4 * gui_util_str.border.y;
    configuration_window_size.y -= tab_size_pixel;
    configuration_window_size.y -= gui_util_str.title_bar_size.y;
    configuration_window_size.y -= app_config_struct.buttons_size;

    configuration_window_size.x -= left_gap_pixels;
    configuration_window_size.x -= right_gap_pixels;
    configuration_window_size.y -= bottom_gap_pixels;
    configuration_window_size.y -= top_gap_pixels;

    gui_util_str.act_window_width -= left_gap_pixels + right_gap_pixels;
    gui_util_str.act_window_height -= top_gap_pixels + bottom_gap_pixels;
    ImGui::BeginChild("Configuration_info", configuration_window_size, ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    gui_util_str.options_scrollable.window = ImGui::GetCurrentWindow();
    gui_util_str.options_scrollable.hover_unneeded = true;
    // 3.0.1: the inner windows that scroll by themselves (the parameters of jzintv, the description) are only the ones
    // drawn in this frame: set again below when their tab draws them. Before, the description of the "Game" tab stayed
    // known after going to another tab, and a drag starting where it had been did not scroll the Options at once
    gui_util_str.options_sub_scrollable.window = NULL;
    gui_util_str.options_desc_scrollable.window = NULL;
    switch (tab_selected) {
        case 0:
            show_general_data();
            break;
        case 1:
            if (roms_list_struct.total_roms_num > 0) {
                show_game_data();
            } else {
                show_info_and_thanks();
            }
            break;
        case 2:
            show_info_and_thanks();
            break;
    }

    // Game controller (Switch, Android). Dear ImGui scrolls only as far as the item that gets the focus, and section
    // titles, labels, the texts of the About tab and the greyed rows (BeginDisabled, e.g. the 4 groups of on-screen
    // controls in the Game tab when those controls are off) are not navigable items: they stayed hidden above the first
    // field or below the last one. When "up" or "down" no more moves the focus (Dear ImGui applies a move in the next
    // frames), the options scroll by 3 lines that way (3.0.6; before, only "up", back to the top at once). Not while a
    // field is being edited: in the description Dear ImGui keeps up and down for the text, the focus does not move, and
    // the options scrolled under it. Nor while a list or a popup of Dear ImGui is open over them (up and down are
    // theirs). The right stick scrolls the options, like the description of the games.
    ImGuiContext &g = *GImGui;
    static ImGuiID nav_id_at_press = 0;
    static int frames_since_press = -1;
    static float press_direction = 0.0f; // -1 up, 1 down
    // 3.0.4: not while a popup is over the Options: there up and down scroll the text of the popup
    // (keys_of_popup_over_options), and the Options under it went back to the top
    const bool popup_over_options = popup != nullptr;
    // The D-pad with the same repeat as the navigation of Dear ImGui (RepeatRateNavMove, imgui.cpp NavUpdate): held
    // down, with the default repeat (later and slower) a press could come between two moves of the focus, and the
    // options scrolled by 3 lines while the focus was moving (seen above 60 frames a second, phones at 90/120 Hz). The
    // left stick does not move the focus in Dear ImGui 1.93: its repeat scrolls by 3 lines, as the default one
    const ImGuiInputFlags nav_repeat = ImGuiInputFlags_Repeat | (ImGuiInputFlags) ImGuiInputFlags_RepeatRateNavMove;
    const bool up_pressed = ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp, nav_repeat) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp);
    const bool down_pressed = ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown, nav_repeat) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown);
    if (popup_over_options || g.ActiveId != 0 || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) {
        frames_since_press = -1;
    } else if (up_pressed || down_pressed) {
        nav_id_at_press = g.NavId;
        frames_since_press = 0;
        press_direction = up_pressed ? -1.0f : 1.0f;
    } else if (frames_since_press >= 0 && ++frames_since_press >= 2) {
        if (g.NavId == nav_id_at_press) {
            const float step = press_direction * 3.0f * ImGui::GetTextLineHeightWithSpacing();
            ImGui::SetScrollY(ImClamp(ImGui::GetScrollY() + step, 0.0f, ImGui::GetScrollMaxY()));
        }
        frames_since_press = -1;
    }
    float stick = ImGui::GetKeyData(ImGuiKey_GamepadRStickDown)->AnalogValue -
                  ImGui::GetKeyData(ImGuiKey_GamepadRStickUp)->AnalogValue;
    if (stick != 0.0f && !popup_over_options) {
        ImGui::SetScrollY(ImGui::GetScrollY() + stick * 15.0f * ImGui::GetTextLineHeight() * ImGui::GetIO().DeltaTime);
    }
    // 3.0.6: where the options are now (half a pixel of tolerance): the buttons below in this frame, the tabs above
    // in the next one (they are drawn before)
    options_can_scroll_up = ImGui::GetScrollY() > 0.5f;
    options_can_scroll_down = ImGui::GetScrollY() < ImGui::GetScrollMaxY() - 0.5f;

    ImGui::EndChild();

    // Close buttons
    ImGui::BeginChild("Close_info", ImVec2{0, 0}, ImGuiChildFlags_NavFlattened);
    Push_buttons_size();
    const ImVec2 &save_and_close_button_message_size = ImGui::CalcTextSize(save_and_close_button_message, NULL, true);
    const ImVec2 &cancel_button_message_size = ImGui::CalcTextSize(cancel_button_message, NULL, true);
    float offset_x = save_and_close_button_message_size.x + 3 * gui_util_str.border.x + cancel_button_message_size.x;
    ImGui::SetCursorPos(ImVec2((ImGui::GetCurrentWindow()->Size.x - offset_x) / 2, ImGui::GetCurrentWindowRead()->Size.y - app_config_struct.buttons_size - gui_util_str.border.y));
    // 3.0.6: with a game controller, reached with "down" only when the options are at the bottom (see the tabs above:
    // the buttons were nearer than the hidden row just below the last one in view). Never the button with the focus
    const ImGuiID save_and_close_id = ImGui::GetID(save_and_close_button_message);
    const ImGuiID cancel_id = ImGui::GetID(cancel_button_message);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, navigation_with_controller() && options_can_scroll_down &&
                                              g.NavId != save_and_close_id && g.NavId != cancel_id);
    if (ImGui::Button(save_and_close_button_message)) {
        on_configuration_window_close(true, refresh_for_text);
    }
    ImGui::SameLine();
    if (ImGui::Button(cancel_button_message)) {
        on_configuration_window_close(false, refresh_for_text);
    }
    ImGui::PopItemFlag();
    Pop_buttons_size();
    ImGui::EndChild();

    ImGui::End();
    ImGui::End();
    if (TOUCH_UI) { // 3.0.1: also the touch screen of the Switch (main.h; before, mobile mode only)
        bool canScroll = gui_util_str.options_sub_scrollable.window == NULL || !gui_util_str.options_sub_scrollable.scroll(true);
        canScroll &= gui_util_str.options_desc_scrollable.window == NULL || !gui_util_str.options_desc_scrollable.scroll(true);
        if (canScroll) {
            gui_util_str.options_scrollable.scroll();
        }
    }

    gui_util_str.portrait = old_portrait;
    gui_util_str.act_window_width = old_win_width;
    gui_util_str.act_window_height = old_win_height;
    // Android. On the Switch the text fields open the system keyboard themselves (switch_edit_text in draw_component)
    if (gui_util_str.show_config_window && app_config_struct.mobile_mode) {
        soft_keyb_management();
    }
}

void manage_key_pressed_config() {
    static ostringstream oss;
    static int last_char = 0;
    static bool last_char_released = true;

    last_char_released = last_char == 0 || !ImGui::IsKeyDown((ImGuiKey) last_char);
    if (last_char_released && last_char != 0) {
        last_char = 0;
    }

    // 3.0.3: a popup over the Options (a "?", a question) answered with the keys (main_window.cpp); nothing else then
    if (popup != nullptr && app_config_struct.dialog_reference == NULL) {
        keys_of_popup_over_options();
        return;
    }

#ifndef __SWITCH__
    // 3.0.1 (with a remote the Options could be opened but never closed):
    // a remote can reach SDL as a game controller (SDL_sysjoystick.c: Menu = Start, Back = Back), Start opens the
    // Options, and nothing closed them (no gamepad navigation outside the Switch to reach "Cancel", and Back of a
    // controller was not handled). Now Back, B (the button that cancels in Dear ImGui) and Start again close them without
    // saving, like Escape and the Back key of Android. Not while a popup is open. The Switch has its own (plat_switch.cpp).
    {
        const ImGuiKey gamepad_cancel = ImGui::GetIO().ConfigNavSwapGamepadButtons ? ImGuiKey_GamepadFaceDown
                                                                                     : ImGuiKey_GamepadFaceRight;
        const int popups_allowed = app_config_struct.dialog_reference != NULL ? 1 : 0;
        bool close_key = ImGui::IsKeyReleased(ImGuiKey_GamepadStart);
#ifdef __ANDROID__
        close_key |= ImGui::IsKeyReleased(ImGuiKey_Menu); // the Menu key of a remote seen as a keyboard (plat_android.cpp)
        // 3.0.3: on Android B is the "cancel" of the navigation with a controller (plat_android.cpp, where B is handled
        // when pressed): at its release here, a combo box or a text field it had just closed was not open any more, and
        // the Options would have closed too. Back of a controller too: handled there when pressed (here at its release
        // it closed the Options after the file dialog it had already closed)
        (void) gamepad_cancel;
#else
        close_key |= ImGui::IsKeyReleased(ImGuiKey_GamepadBack) || ImGui::IsKeyReleased(gamepad_cancel);
#endif
        if (close_key && GImGui->OpenPopupStack.Size <= popups_allowed) {
            Log(LOG_INFO) << "Options closed by a button of a game controller (or of a remote)";
            check_back_config_window();
            return;
        }
    }
#endif

    int pressed = get_key_pressed();
    if (pressed == TAB_KEY_INDEX || pressed == TAB_BACK_KEY_INDEX) {
        if (pressed != 0) {
            switch (pressed) {
                case TAB_KEY_INDEX:
                    // Tab
                    gui_util_str.configuration_act_tab_index++;
                    if (gui_util_str.configuration_act_tab_index > gui_util_str.num_configs_tabs - 1) {
                        gui_util_str.configuration_act_tab_index = 0;
                    }
                    gui_util_str.configuration_change_tab_index = true;
                    break;
                case TAB_BACK_KEY_INDEX:
                    // Shift+Tab, L of a game controller (3.0.1): the previous tab
                    gui_util_str.configuration_act_tab_index--;
                    if (gui_util_str.configuration_act_tab_index < 0) {
                        // 3.0.4: never -1 (before the tabs are drawn the first time their number is 0: an index out of them)
                        gui_util_str.configuration_act_tab_index = std::max(gui_util_str.num_configs_tabs - 1, 0);
                    }
                    gui_util_str.configuration_change_tab_index = true;
                    break;
            }
        }
    }
}
