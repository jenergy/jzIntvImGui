// jzIntvImGui settings for ImGuiFileDialog. The library stays unchanged: ImGuiFileDialog.h includes this file
// instead of its own ImGuiFileDialogConfig.h (CUSTOM_IMGUIFILEDIALOG_CONFIG, defined in CMakeLists.txt).
// Before (ImGuiFileDialog 0.5.6) the same choices were changes made inside the library.
#pragma once

// Places pane (the old "bookmarks" pane): only the places added by the app ("Internal SD" / "External SD" on
// Android, see add_storage_place() in main.cpp). No editable bookmarks group, no devices group.
#define USE_PLACES_FEATURE
#define defaultPlacePaneWith 300.0f
#ifdef __ANDROID__
// Shown when the dialog opens only where the app adds places
#define PLACES_PANE_DEFAULT_SHOWN true
#endif

#ifdef __ANDROID__
// One tap opens a folder or goes to a place, as in jzIntvImGui 2.3.7 (then a change inside the library, on every
// platform): with a finger the double tap of Dear ImGui is hard, the two taps must be within 6 pixels. Files still
// need a double tap (one tap selects the file, then OK). Used in ImGuiFileDialog.cpp (lines marked "jzIntvImGui").
#define IGFD_SINGLE_TAP_FOLDERS
#endif

// Wider filter combo (was 150, set to 350 in the old modified library)
#define FILTER_COMBO_MIN_WIDTH 350.0f

#define buttonResetPathString "Reset directory"
