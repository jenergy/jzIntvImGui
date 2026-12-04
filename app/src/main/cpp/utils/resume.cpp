#include "main.h"

// Resuming the game that Android closed in background (point 7 of the todo list).
// When the app goes in background during a game (Home, another app, the screen turned off...), jzintv saves the state in
// "<crc>.auto.sav" of the Saves folder before SDL stops its thread (jzintv.c, event_sdl.c), then autosave_written() writes
// a note with the game and that file. Back in the app with the process still alive, both are deleted: nothing changes. If
// Android closed the app meanwhile, the note is still there at the next start: the GUI asks whether to resume the game
// (main_window.cpp) and jzintv loads the state half a second after the start (see RESUME_AFTER_CYCLES), then deletes it.
// The request comes only on Android (events.cpp): elsewhere there's never a note.
// 3.0.5: the note has every interrupted game still waiting, the last one first (the question closed with Escape or Back
// without an answer, or its game not in the list at the start), at most MAX_INTERRUPTED_GAMES. An automatic save is
// deleted only with "No", when it's loaded, when the same game writes a new one (the same file), or when it was written
// during the running game that came back or ended. Before, the note had one game: every game that ended (or came back
// from the background) deleted it, also the one of another game whose question was left without an answer.

#define INTERRUPTED_GAME_NOTE "interrupted_game.txt" // two lines for each game: the ROM (full path), its automatic save
#define MAX_INTERRUPTED_GAMES 10

struct interrupted_game_t {
    string rom_path;
    string state_path;
};

static string running_game_path;       // ROM of the running game ("" = no game)
static string running_game_state_path; // 3.0.5: its automatic save, written during it ("" = none)
static string resume_game_path;        // ROM of the game to resume at its next start, with the automatic save resume_state_path
static string resume_state_path;

string get_saves_folder() {
    return string(app_config_struct.resource_folder_absolute_path) + "Saves";
}

static string get_note_path() {
    return get_saves_folder() + "/" + INTERRUPTED_GAME_NOTE;
}

// The ROM of the game "index": its file in the roms folder, or a full path already (a game started from the command
// line, point 3 of the todo list)
string get_rom_path(int index) {
    const char *file_name = roms_list_struct.list[index].file_name;
    if (is_absolute_path(file_name)) {
        return file_name;
    }
    return string(app_config_struct.roms_folder_absolute_path) + file_name;
}

// A line of the note without the "\r" at its end (a note written on another system)
static void strip_carriage_return(string *line) {
    if (!line->empty() && (*line)[line->size() - 1] == '\r') {
        line->erase(line->size() - 1);
    }
}

// The interrupted games of the note, the last one first (a line without its pair is left out)
static std::vector<interrupted_game_t> read_note() {
    std::vector<interrupted_game_t> games;
    std::ifstream note(get_note_path().c_str());
    interrupted_game_t game;
    while (getline(note, game.rom_path) && getline(note, game.state_path)) {
        strip_carriage_return(&game.rom_path);
        strip_carriage_return(&game.state_path);
        if (!game.rom_path.empty() && !game.state_path.empty()) {
            games.push_back(game);
        }
    }
    return games;
}

// Written in a temporary file put in place of the note: a failed write (storage full...) leaves the note as it was. False
// if it failed (then the automatic saves it names are not deleted)
static bool write_note(const std::vector<interrupted_game_t> &games) {
    const string note_path = get_note_path();
    if (games.empty()) {
        if (remove(note_path.c_str()) != 0 && std::ifstream(note_path.c_str()).good()) {
            Log(LOG_ERROR) << "Unable to delete " << note_path << ": the interrupted games are the ones of before";
            return false;
        }
        return true;
    }
    const string temp_path = note_path + ".tmp";
    std::ofstream note(temp_path.c_str());
    for (const interrupted_game_t &game : games) {
        note << game.rom_path << "\n" << game.state_path << "\n";
    }
    note.close();
    bool written = !note.fail();
    if (written && rename(temp_path.c_str(), note_path.c_str()) != 0) {
        remove(note_path.c_str()); // rename() of Windows does not replace a file
        written = rename(temp_path.c_str(), note_path.c_str()) == 0;
    }
    if (!written) {
        Log(LOG_ERROR) << "Unable to write " << note_path << ": the interrupted games are the ones of before";
        remove(temp_path.c_str());
    }
    return written;
}

// The file name of an automatic save ("<crc>.auto.sav", all in the Saves folder): two lines name the same file also when
// its folder is written in another way
static string state_file_name(const string &state_path) {
    const size_t separator = state_path.find_last_of("/\\");
    return separator == string::npos ? state_path : state_path.substr(separator + 1);
}

// Only an automatic save of jzintv ("<crc>.auto.sav"): a damaged note never makes the app delete another file
static void delete_automatic_save(const string &state_path) {
    const string name = state_file_name(state_path);
    const string ending = ".auto.sav";
    if (name.size() <= ending.size() || name.compare(name.size() - ending.size(), ending.size(), ending) != 0) {
        Log(LOG_ERROR) << "Not an automatic save, not deleted: " << state_path;
        return;
    }
    if (remove(state_path.c_str()) == 0) {
        Log(LOG_INFO) << "Automatic save deleted: " << state_path;
    }
}

// The ROMs of the interrupted games, the last one first (none: also an unreadable note is deleted)
std::vector<string> get_interrupted_games() {
    std::vector<string> rom_paths;
    for (const interrupted_game_t &game : read_note()) {
        rom_paths.push_back(game.rom_path);
    }
    if (rom_paths.empty()) {
        remove(get_note_path().c_str());
    }
    return rom_paths;
}

// The interrupted game "rom_path" is not resumed: its line of the note and its automatic save are deleted
void forget_interrupted_game(const string &rom_path) {
    std::vector<interrupted_game_t> games = read_note();
    std::vector<string> states_to_delete;
    for (std::vector<interrupted_game_t>::iterator it = games.begin(); it != games.end();) {
        if (it->rom_path == rom_path) {
            states_to_delete.push_back(it->state_path);
            it = games.erase(it);
        } else {
            ++it;
        }
    }
    if (write_note(games)) {
        for (const string &state_path : states_to_delete) {
            delete_automatic_save(state_path);
        }
    }
}

// The interrupted game "rom_path" will be resumed: the next start of that game loads its automatic save (its line of the
// note is not needed any more: if Android closes the app again, a new one is written)
void resume_interrupted_game(const string &rom_path) {
    std::vector<interrupted_game_t> games = read_note();
    for (std::vector<interrupted_game_t>::iterator it = games.begin(); it != games.end(); ++it) {
        if (it->rom_path == rom_path) {
            resume_game_path = it->rom_path;
            resume_state_path = it->state_path;
            games.erase(it);
            write_note(games);
            return;
        }
    }
}

// Back in the app during the game, which Android did not close, or the game ended: the automatic save written during it
// is not needed (utils/events.cpp). 3.0.5: only that one, the other interrupted games wait
void forget_running_game_autosave() {
    if (running_game_state_path.empty()) {
        return;
    }
    std::vector<interrupted_game_t> games = read_note();
    for (std::vector<interrupted_game_t>::iterator it = games.begin(); it != games.end();) {
        if (it->rom_path == running_game_path && it->state_path == running_game_state_path) {
            it = games.erase(it);
        } else {
            ++it;
        }
    }
    if (write_note(games)) {
        delete_automatic_save(running_game_state_path);
    }
    running_game_state_path.clear();
}

// jzintv saved the state because the app goes in background (only if the whole file was written): the running game goes
// first in the note. 3.0.5: the other interrupted games stay after it; a line of the same game, or of the same file, is
// replaced (jzintv wrote the file again); past MAX_INTERRUPTED_GAMES the oldest one goes, with its automatic save
extern "C" void autosave_written(const char *state_path) {
    const string new_state_path = state_path;
    running_game_state_path = new_state_path; // deleted when the game comes back from the background or ends
    if (running_game_path.find_first_of("\r\n") != string::npos || new_state_path.find_first_of("\r\n") != string::npos) {
        // A name with a line break would mix up the lines of the note
        Log(LOG_ERROR) << "The path of the game cannot be written in " << get_note_path() << ": the game could not be resumed";
        return;
    }
    std::vector<interrupted_game_t> games;
    games.push_back({running_game_path, new_state_path});
    std::vector<string> old_states_to_delete;
    for (const interrupted_game_t &game : read_note()) {
        const bool same_file = state_file_name(game.state_path) == state_file_name(new_state_path);
        if (game.rom_path == running_game_path || same_file) {
            if (!same_file) {
                old_states_to_delete.push_back(game.state_path); // the same ROM file with another content (another CRC32)
            }
        } else if (games.size() < MAX_INTERRUPTED_GAMES) {
            games.push_back(game);
        } else {
            old_states_to_delete.push_back(game.state_path);
        }
    }
    if (write_note(games)) {
        for (const string &old_state_path : old_states_to_delete) {
            delete_automatic_save(old_state_path);
        }
        Log(LOG_INFO) << "Automatic save for the background: " << new_state_path;
    }
}

// Just before jzintv starts the game "index": it's the running game, and jzintv loads the automatic save first if it's
// the game to resume
void resume_game_starting(int index) {
    running_game_path = get_rom_path(index);
    running_game_state_path.clear(); // nothing written during this game yet
    jzintvimgui_resume_state = !resume_game_path.empty() && resume_game_path == running_game_path ? 1 : 0;
}

// After every start of a game (ended, or not started at all): nothing to resume any more for this game (3.0.5: the other
// interrupted games wait)
void resume_game_ended() {
    if (!resume_state_path.empty() && std::ifstream(resume_state_path.c_str()).good()) {
        // 3.0.5: jzintv deletes it after loading it: still there, the game did not start (BIOS, ROM, hackfile or palette
        // not found...) or ended before loading it. Before, it was deleted and the game could not be resumed any more:
        // now it goes back first in the note (removed by resume_interrupted_game()), asked again at the next start
        std::vector<interrupted_game_t> games;
        games.push_back({resume_game_path, resume_state_path});
        std::vector<string> old_states_to_delete; // as in autosave_written()
        for (const interrupted_game_t &game : read_note()) {
            const bool same_file = state_file_name(game.state_path) == state_file_name(resume_state_path);
            if (game.rom_path == resume_game_path || same_file) {
                if (!same_file) {
                    old_states_to_delete.push_back(game.state_path);
                }
            } else if (games.size() < MAX_INTERRUPTED_GAMES) {
                games.push_back(game);
            } else {
                old_states_to_delete.push_back(game.state_path);
            }
        }
        if (write_note(games)) {
            for (const string &old_state_path : old_states_to_delete) {
                delete_automatic_save(old_state_path);
            }
            Log(LOG_INFO) << "Interrupted game not resumed, kept for the next start: " << resume_game_path;
        }
    }
    forget_running_game_autosave();
    resume_game_path.clear();
    resume_state_path.clear();
    running_game_path.clear();
    jzintvimgui_resume_state = 0;
}
