#include "main.h"
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <array>
#ifdef WIN32
#include <windows.h> // GetFullPathNameA, GetShortPathNameA
#endif

bool exist_file(const char *fileName) {
    std::ifstream infile(fileName);
    return infile.good();
}

// "/..." (on Windows also "C:..." and "\..."): a full path, not a name relative to a folder
bool is_absolute_path(const char *path) {
    if (path == nullptr) {
        return false;
    }
#ifdef WIN32
    if ((isalpha((unsigned char) path[0]) && path[1] == ':') || path[0] == '\\') {
        return true;
    }
#endif
    return path[0] == '/';
}

bool exist_folder(string pathname) {
    char *realPathname = normalize_path(pathname.c_str(), false); // stat fails if there's a final slash
    bool res = false;
    struct stat info;

    int tmp = stat(realPathname, &info);
    if (tmp == 0 && info.st_mode & S_IFDIR) {
        res = true;
    }
    free(realPathname);
    return res;
}

bool copy_file(string source, string destination) {
    std::ifstream srce(source.c_str(), std::ios::binary);
    std::ofstream dest(destination.c_str(), std::ios::binary);
    dest << srce.rdbuf();
    return exist_file(destination.c_str());
}

char *get_file_name(string pathname) {
    char *tmp = normalize_path(pathname.c_str(), false);
    const std::vector<std::string> &vec_append_path = split(tmp, "/", false);
    free(tmp);
    int siz = vec_append_path.size();
    string res = siz > 0 ? vec_append_path[siz - 1] : "";
    return strdup(res.c_str());
}

char *get_absolute_path(const char *original_root_path, const char *append_path, bool is_path_free, int *result) {
    char *tmp = strdup(original_root_path);
    char *root_path = normalize_path(tmp, true);
    free(tmp);
    *result = 0;
    bool error_occurred = false;
    char *normalized_append_path = normalize_path(append_path, true);
    std::string final_path;

    if (!is_path_free) {
        if (normalized_append_path[0] == '/') {
            // was copied into a buffer of FILENAME_MAX chars (260 on Windows) with no check
            char *tmp = strdup(&normalized_append_path[1]);
            free(normalized_append_path);
            normalized_append_path = tmp;
        }

        if (strlen(normalized_append_path) >= 2 && normalized_append_path[0] == '.' && normalized_append_path[1] == '.') {
            error_occurred = true;
        }
    }

    if (!error_occurred) {
        char *prefix = strdup(root_path);
        const std::vector<std::string> &vec_append_path = split(normalized_append_path, "/", false);
        const char *drive_append_path = vec_append_path.empty() ? "" : vec_append_path[0].c_str();
        int len = strlen(drive_append_path);
        bool absolute_path_provided = normalized_append_path[0] == '/' || (len > 0 && drive_append_path[len - 1] == ':');

        if (absolute_path_provided) {
            free(prefix);
            prefix = strdup("");
            if (normalized_append_path[0] == '/') {
                char *tmp = strdup(root_path);
                const std::vector<std::string> &vec_root_path = split(tmp, "/", false);
                free(tmp);
                const char *drive_root_path = vec_root_path.empty() ? "" : vec_root_path[0].c_str();
                int len = strlen(drive_root_path);
                if (len > 0 && drive_root_path[len - 1] == ':') {
                    free(prefix);
                    prefix = strdup(drive_root_path);
                }
            }
        }
        std::string complete_path = std::string(prefix) + normalized_append_path; // was a char[FILENAME_MAX] with sprintf
        free(prefix);

        const std::vector<std::string> &vec = split(complete_path.c_str(), "/", false);
        int max = vec.size();

        std::vector<int> vecInt;

        for (int i = 0; i < max; i++) {
            vecInt.push_back(1);
        }

        for (int i = 0; i < max; i++) {
            if (!vec.at(i).compare("..")) {
                for (int j = i - 1; j >= -1; j--) {
                    if (j == -1) {
                        error_occurred = true;
                        break;
                    }
                    std::string tmp(vec.at(j).c_str());
                    trim(tmp);
                    if (tmp.compare("..") && tmp.compare(".")) {
                        if (vecInt.at(j) == 1) {
                            vecInt[j] = 0;
                            break;
                        }
                    }
                }
            }
        }

        if (!error_occurred) {
            if (complete_path[0] == '/') {
                final_path.append("/");
            }
            for (int i = 0; i < max; i++) {
                std::string tmp(vec.at(i).c_str());
                ltrim(tmp);
                const char *tmpCharp = tmp.c_str();
                if (strlen(tmpCharp) > 0 && strcmp(tmpCharp, ".") && strcmp(tmpCharp, "..") && vecInt.at(i) == 1) {
                    final_path.append(vec.at(i)).append("/");
                }
            }

            if (!is_path_free) {
                // Verificare che il path finale inizi con rootPath
                int compare_res = strncmp(root_path, final_path.c_str(), strlen(root_path));
                if (compare_res != 0) {
                    error_occurred = true;
                }
            }
        }
    }
    free(normalized_append_path);
    // On error the root path is returned (before, it was copied after being freed)
    char *res = strdup(error_occurred ? root_path : final_path.c_str());
    if (error_occurred) {
        *result = -1;
    }
    free(root_path);
    return res;
}

char *normalize_path(const char *path, bool is_directory) {
    char *replaceDoubleBack = replaceWord(path, "\\", "/");
    char *val2 = replaceWord(replaceDoubleBack, "//", "/");
    char *val = replaceWord(val2, "//", "/");
    free(replaceDoubleBack);
    free(val2);

    const size_t len = strlen(val);
    if (!is_directory) {
        if (len > 0 && val[len - 1] == '/') {
            val[len - 1] = 0;
        }
    } else {
        if (len == 0 || val[len - 1] != '/') {
            string tmp = val;
            tmp.append("/");
            free(val);
            val = strdup(tmp.c_str());
        }
    }
    return val;
}

// File and folder dialogs: ImGuiFileDialog on every platform. Before, Windows used WinDialog.dll (own project,
// native dialogs).
#include <ImGuiFileDialog.h>

// Opens the dialog to choose a folder or a file (ImGuiFileDialog >= 0.6): modal, only the "name" column, no "create
// directory" button. It is asynchronous: main.cpp draws it and writes the choice into app_config_struct.dialog_reference
// when it closes. Before, browse_item() (with browse_folder() and openfilename()) returned a choice, but only from the
// old synchronous dialogs: with ImGuiFileDialog it always returned the old value. Before ImGuiFileDialog 0.6, columns and
// button were removed by changes inside the library.
void open_browse_dialog(const std::string &initial_folder, bool directory, char **filter_descriptions, char **filter_extensions, int numFilters) {
    string filters;
    if (!directory) {
        for (int i = 0; i < numFilters; i++) {
            char *tmp = replaceWord(filter_extensions[i], ";", ",");
            char *tmp3 = replaceWord(filter_extensions[i], ";", " ");
            char *tmp2 = replaceWord(tmp, "*.", ".");
            filters.append(filter_descriptions[i]).append(" (").append(tmp3).append(")").append("{").append(tmp2).append("}");
            free(tmp);
            free(tmp2);
            free(tmp3);
        }
        if (filters.empty()) {
            filters = "All files (*.*){.*}";
        }
    }
    IGFD::FileDialogConfig config;
    config.path = initial_folder + "/";
    config.flags = ImGuiFileDialogFlags_Modal |
                   ImGuiFileDialogFlags_HideColumnType | ImGuiFileDialogFlags_HideColumnSize | ImGuiFileDialogFlags_HideColumnDate |
                   ImGuiFileDialogFlags_DisableCreateDirectoryButton;
    ImGuiFileDialog::Instance()->OpenDialog("ChooseDlgKey", directory ? "Choose Folder" : "Choose File",
                                            directory ? nullptr : filters.c_str(), config);
}

// The name without the chars not valid in a file name on Windows and on FAT/exFAT cards (\ / : * ? " < > | and the
// control chars)
std::string remove_invalid_file_name_chars(const std::string &name) {
    std::string res;
    for (char c: name) {
        if ((unsigned char) c >= 32 && strchr("\\/:*?\"<>|", c) == nullptr) {
            res += c;
        }
    }
    return res;
}

// True for a LUIGI file (".luigi", any case): the ROM list takes it (B8) and jzintv needs --locutus to load it (B10)
bool has_luigi_extension(const char *file_name) {
    const size_t len = strlen(file_name);
    return len >= 6 && !strcasecmp(file_name + len - 6, ".luigi");
}

// The file name without its extension (from the last '.'); before, the callers took away 4 chars ("x.luigi" -> "x.l")
std::string remove_file_extension(const std::string &file_name) {
    size_t dot = file_name.rfind('.');
    return dot == std::string::npos ? file_name : file_name.substr(0, dot);
}

// 3.0.5: the name of a file without the folders before it ("Folder/Game.bin" -> "Game.bin"): a ROM in a subfolder of the
// roms folder has a name relative to it, with '/' (load_roms, main.cpp); on Windows also '\' (a full path)
std::string without_folders(const std::string &file_name) {
#ifdef WIN32
    size_t slash = file_name.find_last_of("/\\");
#else
    size_t slash = file_name.rfind('/');
#endif
    return slash == std::string::npos ? file_name : file_name.substr(slash + 1);
}

void create_folder(string folder) {
#ifdef WIN32
    mkdir(folder.c_str());
#else
    mkdir(folder.c_str(), 0777);
#endif
}

std::string get_formatted_path(const char* path, bool keep_final_slash) {
#ifdef WIN32
    // Full path for the command line of jzintv, from the Windows API: the folder in the short 8.3 form (as "%~sf" of cmd ;
    // a folder that does not exist keeps its long form), and the name of the file as it is.
    // 3.0.6: until 3.0.5 the name of the file was in the short form too. But jzintv looks for the .cfg of a .bin with the name
    // of the ROM it is given, and the short names of the two files can be different ("FRANK_~2.BIN" and "FRANK_~1.CFG", when
    // another ROM begins in the same way and has no .cfg): the .cfg was not found, and the game did not work
    string res = path;
    std::replace(res.begin(), res.end(), '/', '\\');
    DWORD len = GetFullPathNameA(res.c_str(), 0, NULL, NULL);
    if (len > 0) {
        std::vector<char> full(len);
        if (GetFullPathNameA(res.c_str(), len, full.data(), NULL) > 0) {
            res = full.data();
        }
    }
    const size_t name = res.rfind('\\') + 1; // 0 without a folder (npos + 1)
    const string file_name = res.substr(name);
    res.erase(name);
    len = GetShortPathNameA(res.c_str(), NULL, 0);
    if (len > 0) {
        std::vector<char> short_path(len);
        if (GetShortPathNameA(res.c_str(), short_path.data(), len) > 0) {
            res = short_path.data();
        }
    }
    res += file_name;
    if (!keep_final_slash) {
        while (!res.empty() && res.back() == '\\') {
            res.pop_back();
        }
    }
    return res;
#else
    return path;
#endif
}
