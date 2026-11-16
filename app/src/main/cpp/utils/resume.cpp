#include "main.h"

// Resuming the game that Android closed in background (point 7 of the todo list).
// When the app goes in background during a game (Home, another app...), jzintv saves the state in "<crc>.auto.sav" of the
// Saves folder before SDL stops its thread (jzintv.c, event_sdl.c), then autosave_written() writes a note with the game and
// that file. Back in the app with the process still alive, both are deleted: nothing changes. If Android closed the app
// meanwhile, the note is still there at the next start: the GUI asks whether to resume the game (main_window.cpp) and
// jzintv loads the state half a second after the start (see RESUME_AFTER_CYCLES), then deletes it. The request comes only
// on Android (events.cpp): elsewhere there's never a note.

#define INTERRUPTED_GAME_NOTE "interrupted_game.txt" // line 1: the ROM (full path), line 2: its automatic save

static string running_game_path; // ROM of the running game ("" = no game)
static string resume_game_path;   // ROM of the game to resume at its next start, with the automatic save resume_state_path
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

static bool read_note(string *rom_path, string *state_path) {
    std::ifstream note(get_note_path().c_str());
    return getline(note, *rom_path) && getline(note, *state_path) && !rom_path->empty() && !state_path->empty();
}

// The ROM of the game interrupted when Android closed the app ("false" = none)
bool get_interrupted_game(string *rom_path) {
    string state_path;
    return read_note(rom_path, &state_path);
}

// The interrupted game is not resumed (or not any more): the note and the automatic save it names are deleted
void forget_interrupted_game() {
    string rom_path, state_path;
    if (read_note(&rom_path, &state_path) && remove(state_path.c_str()) == 0) {
        Log(LOG_INFO) << "Automatic save deleted: " << state_path;
    }
    remove(get_note_path().c_str());
}

// The interrupted game will be resumed: the next start of that game loads its automatic save (the note is not needed
// any more: if Android closes the app again, a new note is written)
void resume_interrupted_game() {
    if (read_note(&resume_game_path, &resume_state_path)) {
        remove(get_note_path().c_str());
    }
}

// jzintv saved the state because the app goes in background (only if the whole file was written)
extern "C" void autosave_written(const char *state_path) {
    std::ofstream note(get_note_path().c_str());
    note << running_game_path << "\n" << state_path << "\n";
    note.close();
    if (note.fail()) {
        Log(LOG_ERROR) << "Unable to write " << get_note_path() << ": the game could not be resumed";
        remove(get_note_path().c_str());
    } else {
        Log(LOG_INFO) << "Automatic save for the background: " << state_path;
    }
}

// Just before jzintv starts the game "index": it's the running game, and jzintv loads the automatic save first if it's
// the game to resume
void resume_game_starting(int index) {
    running_game_path = get_rom_path(index);
    jzintvimgui_resume_state = !resume_game_path.empty() && resume_game_path == running_game_path ? 1 : 0;
}

// After every start of a game (ended, or not started at all): nothing to resume any more
void resume_game_ended() {
    if (!resume_state_path.empty()) {
        remove(resume_state_path.c_str()); // already deleted by jzintv after loading it, unless the game did not start
    }
    resume_game_path.clear();
    resume_state_path.clear();
    running_game_path.clear();
    jzintvimgui_resume_state = 0;
    forget_interrupted_game();
}
