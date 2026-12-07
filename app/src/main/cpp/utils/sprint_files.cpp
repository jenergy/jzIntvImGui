#include "main.h"
#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

// The files of the Intellivision Sprint next to the ROMs (3.0.1). The description of a game for the Sprint is in the
// .json file next to its ROM, and its images are next to it too: before, they had to be copied by hand.
// Now they are imported by themselves, asking at the start when there is something new to import (3.0.3; before, the
// question came once ever), and a button "Sprint files..." of the General options asks again.
//
// A game for the Sprint comes as files with the name of the ROM ("<name>.bin" or ".rom") in the same folder:
//   <name>.json            "name" and "description" (an object with one text per language, or a text)
//   <name>_snap1.png       a screenshot (_snap2 and _snap3 are other ones, not used)
//   <name>.png             the box
//   <name>_big_overlay.png the overlay of the controller, the format of the overlays of jzIntvImGui (300 x 478)
// The import fills only what a game does not have: the empty description, screenshot, box and overlay of the games of
// the database (nothing is replaced), and a game that is not in the database (in yellow, the usual case of a game
// downloaded with its Sprint files) is added to it, with the name of the .json, as "Add to database" does. The images are
// copied into the folders of the images (the fields of a game hold a file name of those folders); a file with the same
// name and other content is never overwritten (the copy gets "_sprint" before its extension).
// An image whose file is not in its folder is missing too (3.0.3): an ini copied into a new folder of the app, without
// the images it names, showed no images, and the import said that the games already had all their information.
// 3.0.5: a ROM in a subfolder of the roms folder has its Sprint files next to it, in its subfolder (its name in the list
// is "Folder/Game.bin"); the images copied and the name of a game added to the database are without the folders.

static const char *const SPRINT_SUFFIXES[] = {".json", "_snap1.png", ".png", "_big_overlay.png"};
#define SPRINT_JSON 0
#define SPRINT_SNAP 1
#define SPRINT_BOX 2
#define SPRINT_OVERLAY 3

struct sprint_game_t {
    int rom_index;    // in roms_list_struct.all_roms (3.0.6: every game found; before, the index in the list, which with the
                      // filter of the subfolders shows only some of them)
    string base;      // the file name of the ROM without its extension
    bool has[4];      // the files of SPRINT_SUFFIXES
};

// 3.0.3: a name of a file as it is compared: on Windows without case, as Windows does ("PITFALL.BIN" with "Pitfall.json":
// the same names there, but before they were not found); elsewhere as it is
static string name_key(const string &name) {
#ifdef WIN32
    string key = name;
    std::transform(key.begin(), key.end(), key.begin(), [](unsigned char ch) { return (char) std::tolower(ch); });
    return key;
#else
    return name;
#endif
}

// The names of the files of a folder (one reading of the folder, not one access per file: on Android a folder of an SD
// card is slow to access file by file), as name_key() gives them
static std::unordered_set<string> list_folder(const char *folder) {
    std::unordered_set<string> names;
    DIR *dir = opendir(folder);
    if (dir == nullptr) {
        return names;
    }
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        names.insert(name_key(entry->d_name));
    }
    closedir(dir);
    return names;
}

// The games of the list with at least one Sprint file next to their ROM (only ROMs of the roms folder).
// 3.0.5: when the same ROM is in the folder more than once, with other names or in other folders (the list shows only one
// of them: keep_best_copy_of_every_rom in main.cpp), the Sprint files are looked for next to all of them, and the name
// with the most Sprint files is taken; with the same number, the first name in the order of the names (byte by byte),
// whichever file the list kept. Only that name is used: the files of two names are not mixed. Before, only next to the
// file of the list: with the two files of a package, "Game_Name.bin" and "Game Name.bin" with "Game Name.json"..., they
// were found or not by chance
static vector<sprint_game_t> find_sprint_games() {
    vector<sprint_game_t> games;
    if (app_config_struct.roms_folder_absolute_path == nullptr) {
        return games;
    }
    // 3.0.5: the names of the files of every folder with ROMs (the roms folder and its subfolders), each folder read once
    // (before, only the roms folder)
    std::unordered_map<string, std::unordered_set<string>> folders;
    auto names_next_to = [&folders](const string &base) -> const std::unordered_set<string> & {
        const size_t slash = base.rfind('/');
        const string folder = slash == string::npos ? "" : base.substr(0, slash);
        auto it = folders.find(folder);
        if (it == folders.end()) {
            it = folders.emplace(folder, list_folder((app_config_struct.roms_folder_absolute_path + folder).c_str())).first;
        }
        return it->second;
    };
    for (int i = 0; i < (int) roms_list_struct.all_roms.size(); i++) {
        const listed_rom_t &rom = roms_list_struct.all_roms[i];
        if (rom.file_name.empty() || is_absolute_path(rom.file_name.c_str())) {
            continue;
        }
        vector<string> bases = {remove_file_extension(rom.file_name)};
        for (const std::pair<uint32_t, string> &file : roms_list_struct.same_crc_files) {
            if (file.first != rom.crc32) {
                continue;
            }
            const string base = remove_file_extension(file.second);
            bool known = false;
            for (const string &b : bases) {
                known |= name_key(b) == name_key(base);
            }
            if (!known) {
                bases.push_back(base);
            }
        }
        // In the order of their names: the choice does not depend on which file the list kept
        std::sort(bases.begin(), bases.end());
        sprint_game_t best;
        int best_count = 0;
        for (const string &base : bases) {
            sprint_game_t game;
            game.rom_index = i;
            game.base = base;
            const std::unordered_set<string> &names = names_next_to(base);
            const string name = without_folders(base);
            int count = 0;
            for (int k = 0; k < 4; k++) {
                game.has[k] = names.count(name_key(name + SPRINT_SUFFIXES[k])) > 0;
                count += game.has[k] ? 1 : 0;
            }
            if (count > best_count) {
                best = game;
                best_count = count;
            }
        }
        if (best_count > 0) {
            games.push_back(best);
        }
    }
    return games;
}

static bool read_file(const string &path, string *content) {
    std::ifstream f(path.c_str(), std::ios::binary);
    if (!f) {
        return false;
    }
    std::ostringstream s;
    s << f.rdbuf();
    *content = s.str();
    return true;
}

// ---- A small reader of the .json of the Sprint: only what is needed (strings of an object, with their escapes) ----

static size_t skip_spaces(const string &s, size_t i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) {
        i++;
    }
    return i;
}

static void append_utf8(string *out, uint32_t c) {
    if (c < 0x80) {
        out->push_back((char) c);
    } else if (c < 0x800) {
        out->push_back((char) (0xC0 | (c >> 6)));
        out->push_back((char) (0x80 | (c & 0x3F)));
    } else if (c < 0x10000) {
        out->push_back((char) (0xE0 | (c >> 12)));
        out->push_back((char) (0x80 | ((c >> 6) & 0x3F)));
        out->push_back((char) (0x80 | (c & 0x3F)));
    } else {
        out->push_back((char) (0xF0 | (c >> 18)));
        out->push_back((char) (0x80 | ((c >> 12) & 0x3F)));
        out->push_back((char) (0x80 | ((c >> 6) & 0x3F)));
        out->push_back((char) (0x80 | (c & 0x3F)));
    }
}

static bool read_hex4(const string &s, size_t i, uint32_t *value) {
    if (i + 4 > s.size()) {
        return false;
    }
    uint32_t v = 0;
    for (size_t k = i; k < i + 4; k++) {
        const char c = s[k];
        v <<= 4;
        if (c >= '0' && c <= '9') {
            v |= c - '0';
        } else if (c >= 'a' && c <= 'f') {
            v |= c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            v |= c - 'A' + 10;
        } else {
            return false;
        }
    }
    *value = v;
    return true;
}

// The string that starts at s[i] ('"'): its text in *out, *end = the position after its closing '"'
static bool json_string(const string &s, size_t i, string *out, size_t *end) {
    if (i >= s.size() || s[i] != '"') {
        return false;
    }
    out->clear();
    for (i++; i < s.size(); i++) {
        const char c = s[i];
        if (c == '"') {
            *end = i + 1;
            return true;
        }
        if (c != '\\') {
            out->push_back(c);
            continue;
        }
        if (++i >= s.size()) {
            return false;
        }
        switch (s[i]) {
            case 'n': out->push_back('\n'); break;
            case 't': out->push_back(' '); break;
            case 'r': break;
            case 'b': case 'f': break;
            case 'u': {
                uint32_t c1;
                if (!read_hex4(s, i + 1, &c1)) {
                    return false;
                }
                i += 4;
                // A pair of surrogates (a character beyond 0xFFFF)
                uint32_t c2;
                if (c1 >= 0xD800 && c1 < 0xDC00 && i + 6 < s.size() && s[i + 1] == '\\' && s[i + 2] == 'u' &&
                    read_hex4(s, i + 3, &c2) && c2 >= 0xDC00 && c2 < 0xE000) {
                    c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                    i += 6;
                }
                append_utf8(out, c1);
                break;
            }
            default: out->push_back(s[i]); break; // \" \\ \/
        }
    }
    return false;
}

// The position of the value of 'key' in the object that starts at s[obj] ('{'), only its own keys (not the ones of the
// objects inside it); string::npos if there is none
static size_t json_value(const string &s, size_t obj, const char *key) {
    if (obj >= s.size() || s[obj] != '{') {
        return string::npos;
    }
    int depth = 0;
    size_t i = obj + 1;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '"') {
            string text;
            size_t end;
            if (!json_string(s, i, &text, &end)) {
                return string::npos;
            }
            i = end;
            if (depth == 0) {
                const size_t colon = skip_spaces(s, i);
                if (colon < s.size() && s[colon] == ':') {
                    if (text == key) {
                        return skip_spaces(s, colon + 1);
                    }
                    i = colon + 1;
                }
            }
            continue;
        }
        if (c == '{' || c == '[') {
            depth++;
        } else if (c == '}' || c == ']') {
            if (depth == 0) {
                return string::npos;
            }
            depth--;
        }
        i++;
    }
    return string::npos;
}

// The text of 'key' of the main object: a string, or an object of texts (one per language): "en", or else the first
static string json_text(const string &s, const char *key) {
    const size_t root = skip_spaces(s, s.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0);
    size_t value = json_value(s, root, key);
    if (value == string::npos || value >= s.size()) {
        return "";
    }
    if (s[value] == '{') {
        size_t en = json_value(s, value, "en");
        if (en == string::npos || en >= s.size() || s[en] != '"') {
            // The first text of the object
            en = skip_spaces(s, value + 1);
            string first_key;
            size_t end;
            if (!json_string(s, en, &first_key, &end)) {
                return "";
            }
            en = json_value(s, value, first_key.c_str());
        }
        value = en;
    }
    string text;
    size_t end;
    if (value == string::npos || !json_string(s, value, &text, &end)) {
        return "";
    }
    // Spaces and new lines at the ends away
    const size_t first = text.find_first_not_of(" \n");
    const size_t last = text.find_last_not_of(" \n");
    return first == string::npos ? "" : text.substr(first, last - first + 1);
}

// At most 'max' bytes, never cutting a character of UTF-8 in two
static string cut_utf8(const string &text, size_t max) {
    if (text.size() <= max) {
        return text;
    }
    size_t n = max;
    while (n > 0 && (text[n] & 0xC0) == 0x80) {
        n--;
    }
    return text.substr(0, n);
}

// ---- What the import would do, and the import ----

struct sprint_change_t {
    sprint_game_t game;
    int config_index;   // in roms_configuration, -1 = not in the database
    string name;        // of the .json (for a game added to the database)
    string description; // to write, "" = nothing
    bool snap, box, overlay;
};

static bool blank(const char *s) {
    return s == nullptr || is_memory_blank(s);
}

// An image of a game is missing when its field is empty or names a file that is not in its folder (3.0.3)
static bool image_missing(const char *field, const char *sub_folder) {
    if (blank(field)) {
        return true;
    }
    const string path = string(app_config_struct.resource_folder_absolute_path) + sub_folder + "/" + field;
    return !exist_file(path.c_str());
}

// 3.0.3: a text of the .json as it goes into the ini: a name on one line (a new line in it broke the ini at the next start:
// a "[...]" after it was read as the section of another game), a description without CR and other control characters
// (its new lines are written as "\n")
static string clean_text(const string &text, bool one_line) {
    string out;
    out.reserve(text.size());
    for (unsigned char ch : text) {
        if (ch == '\r' && !one_line) {
            continue;
        }
        if (ch == '\n' && !one_line) {
            out += '\n';
        } else {
            out += (ch < 0x20 || ch == 0x7f) ? ' ' : (char) ch;
        }
    }
    return out;
}

static int config_index_by_crc(uint32_t crc32) {
    for (int i = 0; i < app_config_struct.num_valid_crc32s; i++) {
        if (roms_configuration[i].crc32 == crc32) {
            return i;
        }
    }
    return -1;
}

static vector<sprint_change_t> plan_changes(int *games_with_files) {
    vector<sprint_change_t> changes;
    const vector<sprint_game_t> games = find_sprint_games();
    *games_with_files = (int) games.size();
    const string folder = app_config_struct.roms_folder_absolute_path;
    for (const sprint_game_t &game : games) {
        const listed_rom_t &rom = roms_list_struct.all_roms[game.rom_index];
        sprint_change_t c;
        c.game = game;
        // 3.0.6: in the database or not by its CRC32 (all_roms keeps the state of when the list was made: a game added
        // with "Add to database" of the Options is in the database already)
        c.config_index = config_index_by_crc(rom.crc32);
        const rom_config_struct_t *conf = c.config_index >= 0 ? &roms_configuration[c.config_index] : nullptr;
        string json;
        if (game.has[SPRINT_JSON] && read_file(folder + game.base + SPRINT_SUFFIXES[SPRINT_JSON], &json)) {
            if (conf == nullptr) {
                c.name = clean_text(json_text(json, "name"), true);
            }
            if (conf == nullptr || blank(conf->description)) {
                c.description = cut_utf8(clean_text(json_text(json, "description"), false), DESCRIPTION_MAX_LENGTH);
            }
        }
        if (blank(c.name.c_str())) { // 3.0.4: also a name of only spaces or tabs (before, only an empty one)
            c.name = without_folders(game.base); // 3.0.5: without the folders of a ROM in a subfolder
        }
        c.snap = game.has[SPRINT_SNAP] && (conf == nullptr || image_missing(conf->image_file_name, "Images/Screenshots"));
        c.box = game.has[SPRINT_BOX] && (conf == nullptr || image_missing(conf->box_file_name, "Images/Boxes"));
        c.overlay = game.has[SPRINT_OVERLAY] &&
                    (conf == nullptr || image_missing(conf->overlay_file_name, "Images/Overlays"));
        if (conf == nullptr || !c.description.empty() || c.snap || c.box || c.overlay) {
            changes.push_back(c);
        }
    }
    return changes;
}

// What an import would do now, as a number (FNV-1a of every game and of what it would get, in the order of their names):
// the question at the start comes again only when this number changes (3.0.3, main_window.cpp)
static uint32_t plan_id(const vector<sprint_change_t> &changes) {
    vector<string> items;
    for (const sprint_change_t &c : changes) {
        string item = c.game.base;
        item += '\0';
        item += string(c.config_index < 0 ? "a" : "") + (c.description.empty() ? "" : "d") + (c.snap ? "s" : "") +
                (c.box ? "b" : "") + (c.overlay ? "o" : "");
        items.push_back(item);
    }
    std::sort(items.begin(), items.end());
    uint32_t h = 2166136261u;
    for (const string &item : items) {
        for (unsigned char ch : item) {
            h = (h ^ ch) * 16777619u;
        }
        h = (h ^ '\n') * 16777619u;
    }
    return h;
}

// Copies a Sprint file into a folder of the images: the name of the copy ("" = not copied). Same name and same content
// already there: that one. Same name and other content: "<name>_sprint<ext>", and if that one is there too and other
// (3.0.5), "<name>_<CRC32 of the ROM><ext>": with the subfolders, three games with the same name of their files (and
// other images) can be in the roms folder; before, the third one was never copied and stayed "to import".
static string copy_image(const string &source, const char *sub_folder, const string &file_name, uint32_t crc32) {
    string content;
    if (!read_file(source, &content) || content.empty()) {
        return "";
    }
    const string folder = string(app_config_struct.resource_folder_absolute_path) + sub_folder;
    create_folder(folder);
    const size_t dot = file_name.rfind('.');
    char crc_text[16];
    snprintf(crc_text, sizeof(crc_text), "_%08X", crc32);
    const string names[3] = {file_name, file_name.substr(0, dot) + "_sprint" + file_name.substr(dot),
                             file_name.substr(0, dot) + crc_text + file_name.substr(dot)};
    for (const string &name : names) {
        const string destination = folder + "/" + name;
        string old;
        if (exist_file(destination.c_str())) {
            if (read_file(destination, &old) && old == content) {
                return name;
            }
            continue;
        }
        std::ofstream out(destination.c_str(), std::ios::binary);
        out.write(content.data(), (std::streamsize) content.size());
        out.close();
        if (out && exist_file(destination.c_str())) {
            return name;
        }
        Log(LOG_ERROR) << "Sprint files: could not write " << destination;
        return "";
    }
    Log(LOG_INFO) << "Sprint files: " << file_name << " not copied, other files with its names in " << folder;
    return "";
}

static void set_field(char **field, const string &value) {
    free(*field);
    *field = strdup(value.c_str());
}

int sprint_files_count(int *games_to_change, uint64_t *plan) {
    int games_with_files = 0;
    const vector<sprint_change_t> changes = plan_changes(&games_with_files);
    *games_to_change = (int) changes.size();
    if (plan != nullptr) {
        *plan = plan_id(changes);
    }
    return games_with_files;
}

string sprint_files_question(int games_to_change) {
    std::ostringstream s;
    s << games_to_change << (games_to_change == 1 ? " game has" : " games have")
      << " the files of the Intellivision Sprint next to the ROM, with information that is not in jzIntvImGui: "
         "description, screenshot, box, overlay.\n\n"
         "Import it? Only what is missing is filled (an empty field, or an image whose file is not in its folder): "
         "nothing else is replaced. A game that is not in the database is added to it, with its name.\n\n"
         "It can be done later with the \"" SPRINT_FILES_BUTTON_TEXT "\" button of the General options.";
    return s.str();
}

int sprint_files_import() {
    int games_with_files = 0;
    const vector<sprint_change_t> changes = plan_changes(&games_with_files);
    const string folder = app_config_struct.roms_folder_absolute_path;
    int changed = 0;
    for (const sprint_change_t &c : changes) {
        listed_rom_t &rom = roms_list_struct.all_roms[c.game.rom_index];
        const uint32_t crc32 = rom.crc32;
        // 3.0.6: the game in the list, if the filter of the subfolders shows it (the Options show the game of the list)
        rom_config_struct_t *listed = nullptr;
        for (int i = 0; i < roms_list_struct.total_roms_num; i++) {
            if (roms_list_struct.list[i].crc32 == crc32) {
                listed = &roms_list_struct.list[i];
                break;
            }
        }
        string snap, box, overlay;
        // 3.0.5: the copies are named without the folders of a ROM in a subfolder (the folders of the images have none)
        const string name = without_folders(c.game.base);
        if (c.snap) {
            snap = copy_image(folder + c.game.base + SPRINT_SUFFIXES[SPRINT_SNAP], "Images/Screenshots",
                              name + SPRINT_SUFFIXES[SPRINT_SNAP], crc32);
        }
        if (c.box) {
            box = copy_image(folder + c.game.base + SPRINT_SUFFIXES[SPRINT_BOX], "Images/Boxes",
                             name + SPRINT_SUFFIXES[SPRINT_BOX], crc32);
        }
        if (c.overlay) {
            overlay = copy_image(folder + c.game.base + SPRINT_SUFFIXES[SPRINT_OVERLAY], "Images/Overlays",
                                 name + SPRINT_SUFFIXES[SPRINT_OVERLAY], crc32);
        }
        // Found by its CRC now: a game added to the database just before sorted the database again (the index of the
        // plan may be another game now)
        const int config_index = config_index_by_crc(crc32);
        rom_config_struct_t *conf;
        if (config_index < 0) {
            // Not in the database: added as "Add to database" does (configuration_window.cpp)
            conf = add_new_game_by_crc32(crc32);
            set_field(&conf->game_name, cut_utf8(c.name, FILENAME_MAX));
        } else {
            conf = &roms_configuration[config_index];
        }
        // In the database and in the list (the Options show the game of the list)
        rom_config_struct_t *targets[2] = {conf, listed};
        for (rom_config_struct_t *t : targets) {
            if (t == nullptr) {
                continue;
            }
            if (!c.description.empty()) {
                set_field(&t->description, c.description);
            }
            if (!snap.empty()) {
                set_field(&t->image_file_name, snap);
                if (t->texture_screenshot == (uint32_t) -1) {
                    t->texture_screenshot = 0;
                }
            }
            if (!box.empty()) {
                set_field(&t->box_file_name, box);
                if (t->texture_box == (uint32_t) -1) {
                    t->texture_box = 0;
                }
            }
            if (!overlay.empty()) {
                set_field(&t->overlay_file_name, overlay);
                if (t->texture_overlay == (uint32_t) -1) {
                    t->texture_overlay = 0;
                }
            }
        }
        if (config_index < 0) {
            if (listed != nullptr) {
                set_field(&listed->game_name, cut_utf8(c.name, FILENAME_MAX));
                listed->available_status = ROM_AVAILABLE_STATUS_FOUND;
            }
            sort_config_by_crc_32(&roms_configuration);
            app_config_struct.num_valid_crc32s++;
            // in the database now: counted as such until the list is made again (the Options count right after)
            rom.available_status = ROM_AVAILABLE_STATUS_FOUND;
        }
        if (c.game.base != remove_file_extension(rom.file_name)) {
            Log(LOG_INFO) << "Sprint files of " << c.game.base << ": next to another file of the same ROM, " << rom.file_name;
        }
        Log(LOG_INFO) << "Sprint files of " << c.game.base << ":" << (config_index < 0 ? " added to the database," : "")
                      << (c.description.empty() ? "" : " description,") << (snap.empty() ? "" : " screenshot,")
                      << (box.empty() ? "" : " box,") << (overlay.empty() ? "" : " overlay,");
        changed++;
    }
    Log(LOG_INFO) << "Sprint files: " << changed << " games changed (" << games_with_files << " with Sprint files)";
    return changed;
}
