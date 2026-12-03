# CMake 3.10 or newer (the Android SDK has 3.22). Before: 3.4.1, which CMake 4 refuses without
# -DCMAKE_POLICY_VERSION_MINIMUM=3.5; the policies from 3.5 to 3.10 don't change the build
cmake_minimum_required(VERSION 3.10)

project(jzIntvImGui)
set(CMAKE_CXX_STANDARD 11)

# Every source by name: a missing file is an error (before, file(GLOB) left it out without a word). In alphabetical
# order, as file(GLOB) gave them
set(SOURCE_FILES
        configuration_window.cpp
        imgui_scrollable.cpp
        jzintv/avi/avi.c
        jzintv/ay8910/ay8910.c
        jzintv/bincfg/bincfg.c
        jzintv/bincfg/bincfg_grmr.tab.c
        jzintv/bincfg/bincfg_lex.c
        jzintv/bincfg/legacy.c
        jzintv/cfg/cfg.c
        jzintv/cfg/mapping.c
        jzintv/cfg/usage.c
        jzintv/cheat/cheat.c
        jzintv/cp1600/cp1600.c
        jzintv/cp1600/emu_link.c
        jzintv/cp1600/op_decode.c
        jzintv/cp1600/op_exec.c
        jzintv/cp1600/op_exec_ext.c
        jzintv/cp1600/req_q.c
        jzintv/cp1600/tbl/fn_cond_br.c
        jzintv/cp1600/tbl/fn_dir_2op.c
        jzintv/cp1600/tbl/fn_imm_2op.c
        jzintv/cp1600/tbl/fn_impl_1op_a.c
        jzintv/cp1600/tbl/fn_impl_1op_b.c
        jzintv/cp1600/tbl/fn_ind_2op.c
        jzintv/cp1600/tbl/fn_reg_1op.c
        jzintv/cp1600/tbl/fn_reg_2op.c
        jzintv/cp1600/tbl/fn_rot_1op.c
        jzintv/cp1600/tbl/formats.c
        jzintv/debug/debug.c
        jzintv/debug/debug_dasm1600.c
        jzintv/debug/source.c
        jzintv/demo/demo.c
        jzintv/ecs/ecs.c
        jzintv/event/event.c
        jzintv/event/event_sdl.c
        jzintv/event/event_sdl2.c
        jzintv/event/event_tbl.c
        jzintv/file/elfi.c
        jzintv/file/file.c
        jzintv/fujinet/fn_sock.c
        jzintv/fujinet/fujibus.c
        jzintv/fujinet/fujinet.c
        jzintv/fujinet/fujinet_config_rom.c
        jzintv/gfx/gfx.c
        jzintv/gfx/gfx_prescale.c
        jzintv/gfx/gfx_scale.c
        jzintv/gfx/gfx_sdl2.c
        jzintv/gfx/palette.c
        jzintv/gif/gif_enc.c
        jzintv/gif/lzw_enc.c
        jzintv/icart/icart.c
        jzintv/icart/icartbin.c
        jzintv/icart/icartfile.c
        jzintv/icart/icartrom.c
        jzintv/icart/icarttag.c
        jzintv/icart/icarttag_authors.c
        jzintv/icart/icarttag_printer.c
        jzintv/ivoice/ivoice.c
        jzintv/jlp/jlp.c
        jzintv/joy/joy_sdl.c
        jzintv/jzintv.c
        jzintv/locutus/bin_to_loc.cpp
        jzintv/locutus/loc_to_bin.cpp
        jzintv/locutus/locutus.cpp
        jzintv/locutus/locutus_adapt.cpp
        jzintv/locutus/locutus_types.cpp
        jzintv/locutus/luigi.cpp
        jzintv/locutus/rom_to_loc.cpp
        jzintv/lzoe/lzoe.c
        jzintv/mem/mem.c
        jzintv/metadata/cfgvar_metadata.c
        jzintv/metadata/icarttag_metadata.c
        jzintv/metadata/metadata.c
        jzintv/metadata/print_metadata.c
        jzintv/minilzo/minilzo.c
        jzintv/misc/avl.c
        jzintv/misc/crc16.c
        jzintv/misc/crc32.c
        jzintv/misc/file_crc32.c
        jzintv/misc/jzprint.c
        jzintv/misc/ll.c
        jzintv/misc/printer.c
        jzintv/misc/types.c
        jzintv/mouse/mouse_sdl.c
        jzintv/mvi/mvi.c
        jzintv/name/name.c
        jzintv/name/name_list.c
        jzintv/pads/pads.c
        jzintv/pads/pads_cgc.c
        jzintv/pads/pads_cgc_win32.c
        jzintv/pads/pads_intv2pc.c
        jzintv/periph/periph.c
        jzintv/plat/gnu_getopt.c
        jzintv/plat/plat_gen.c
        jzintv/plat/plat_lib.c
        jzintv/plat/plat_sdl.c
        jzintv/scale/scale2x.c
        jzintv/scale/scale3x.c
        jzintv/serializer/serializer.c
        jzintv/snd/snd_sdl.c
        jzintv/speed/speed.c
        jzintv/stic/stic.c
        jzintv/svn_revision.c
        jzintv/util/symtab.c
        jzintv/zlib/adler32.c
        jzintv/zlib/deflate.c
        jzintv/zlib/trees.c
        jzintv/zlib/zutil.c
        main.cpp
        main_window.cpp
        popup.cpp
        utils/controls.cpp
        utils/events.cpp
        utils/exceptions.cpp
        utils/file_system.cpp
        utils/gui_events.cpp
        utils/images.cpp
        utils/ini.cpp
        utils/memory.cpp
        utils/messages.cpp
        utils/resume.cpp
        utils/screen.cpp
        utils/sprint_files.cpp
        utils/strings.cpp
        utils/time.cpp
        )

##########################
#  Generic configuration #
##########################
set(LIBS_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/../../../libs)
# jzintv 20200822 with our changes: SDL2 is USE_SDL=2 (20200712: USE_SDL2)
if (ANDROID)
    add_definitions(-DUSE_SDL=2 -DLINUX -DDOSTMP -DUSE_BOOKMARK)
elseif (NINTENDO_SWITCH)
    # devkitPro toolchain (-DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake), which defines __SWITCH__. jzintv's
    # config.h has no Switch section: same definitions as the old Makefile.switch. OpenGL ES 3 for Dear ImGui, and
    # no default "open in shell" function (it runs xdg-open with fork/execvp: there is no shell on the Switch)
    add_definitions(-DUSE_SDL=2 -DBYTE_LE -DNO_SETUID -DUSE_STRCASECMP -DNO_FCNTL -DUSE_FCNTL_H -DIMGUI_IMPL_OPENGL_ES3
                    -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
elseif (WIN32)
    add_definitions(-DUSE_SDL=2 -DWIN32 -DDOSTMP -DDIRECT_INTV2PC)
else ()
    # The legacy libGL, as before: from CMake 3.11 FindOpenGL would choose GLVND (policy CMP0072)
    set(OpenGL_GL_PREFERENCE LEGACY)
    find_package(OpenGL REQUIRED)
    add_definitions(-DUSE_SDL=2 -DLINUX -DDOSTMP -DDIRECT_INTV2PC)
endif ()

include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/jzintv)

# Dear ImGui >= 1.90: files that include imgui_internal.h need the math operators defined before imgui.h
add_definitions(-DIMGUI_DEFINE_MATH_OPERATORS)
# ImGuiFileDialog >= 0.6: our settings (igfd_config.h) instead of changes inside the library
add_definitions(-DCUSTOM_IMGUIFILEDIALOG_CONFIG=\"igfd_config.h\")

#############
#  LibSDL2  #
#############
if (ANDROID)
    #################
    #  From sources #
    #################
    set(SDL2_FOLDER_STRING SDL2-2.32.10)
    set(SDL2_FOLDER ${LIBS_FOLDER}/${SDL2_FOLDER_STRING})
    set(SDL2_INCLUDE_DIR ${SDL2_FOLDER}/include)
    # Only the shared libSDL2.so loaded by SDLActivity: no static library, no test library
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    # The paths of the sources written into the libraries (__FILE__ in the messages of SDL) relative to the repository,
    # not with the folder of the computer that builds them
    get_filename_component(REPO_FOLDER "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
    add_compile_options("-ffile-prefix-map=${REPO_FOLDER}/=")
    add_subdirectory(${SDL2_FOLDER} buildSdl2)
    # SDL2 >= 2.0.18 links the Android system libraries PRIVATE: the app links the ones it uses itself
    set(SDL2_LIBRARY SDL2 SDL2main GLESv3 log android)
elseif (NINTENDO_SWITCH)
    ######################################
    #  From devkitPro (switch-sdl2 2.28) #
    ######################################
    # Static SDL2 with EGL, glapi, drm_nouveau and libnx (sdl2.pc); GLESv2 (switch-mesa) for the OpenGL ES 3 functions
    # called by the app and by Dear ImGui's OpenGL3 backend
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
    set(SDL2_INCLUDE_DIR ${SDL2_INCLUDE_DIRS})
    set(SDL2_LIBRARY GLESv2 PkgConfig::SDL2)
elseif (WIN32)
    ###############################################
    #  Precompiled (SDL2-devel-...-mingw, static)  #
    ###############################################
    set(SDL2_FOLDER ${LIBS_FOLDER}/SDL2-Precompiled)
    set(SDL2_INCLUDE_DIR "${SDL2_FOLDER}/include/SDL2")
    add_library(SDL2 STATIC IMPORTED)
    add_library(SDL2main STATIC IMPORTED)
    set_property(TARGET SDL2 PROPERTY IMPORTED_LOCATION "${SDL2_FOLDER}/lib/libSDL2.a")
    set_property(TARGET SDL2main PROPERTY IMPORTED_LOCATION "${SDL2_FOLDER}/lib/libSDL2main.a")
    # Static SDL2: the system libraries are the "Libs.private" of lib/pkgconfig/sdl2.pc
    set(SDL2_LIBRARY mingw32 SDL2main SDL2 m dinput8 dxguid dxerr8 user32 gdi32 winmm imm32 ole32 oleaut32 shell32 setupapi version uuid)
    # Sockets of jzintv's FujiNet client (fujinet/fn_sock.c)
    list(APPEND SDL2_LIBRARY ws2_32)
else ()
    ########################
    #  SDL2 of the system  #
    ########################
    # (before, the folder and the targets of the Windows one were also set here: replaced, or never used)
    find_package(SDL2 REQUIRED)
    list(APPEND SDL2_LIBRARY ${SDL2_LIBRARIES} dl)
endif ()
list(APPEND TARGET_INCLUDE_DIRECTORIES ${SDL2_INCLUDE_DIR})
list(APPEND TARGET_LINK_LIBRARIES ${SDL2_LIBRARY})

###############
#  Dear ImGui #
###############
set(IMGUI_PATH ${LIBS_FOLDER}/imgui)
# Our platform layer (plat_*.cpp): one for Android, one for the Switch, one for Linux and Windows
if (ANDROID)
    set(IMGUI_IMPL_PATH ${LIBS_FOLDER}/imgui_impl/android)
elseif (NINTENDO_SWITCH)
    set(IMGUI_IMPL_PATH ${LIBS_FOLDER}/imgui_impl/switch)
else ()
    set(IMGUI_IMPL_PATH ${LIBS_FOLDER}/imgui_impl/desktop)
endif ()

# Only plat_*.cpp (imgui_impl/switch also holds icon.jpg, the icon of the .nro)
file(GLOB IMGUI_FILES
        ${IMGUI_PATH}/*.cpp
        ${IMGUI_IMPL_PATH}/plat_*.cpp
        )
# Official Dear ImGui backends on every platform: platform SDL2, renderer OpenGL3 (OpenGL ES 3 on Android and on
# the Switch)
list(APPEND IMGUI_FILES
        ${IMGUI_PATH}/backends/imgui_impl_sdl2.cpp
        ${IMGUI_PATH}/backends/imgui_impl_opengl3.cpp)
list(APPEND TARGET_INCLUDE_DIRECTORIES ${IMGUI_PATH}/backends)

list(APPEND SOURCE_FILES ${IMGUI_FILES})
list(APPEND TARGET_INCLUDE_DIRECTORIES ${IMGUI_PATH})
list(APPEND TARGET_INCLUDE_DIRECTORIES ${IMGUI_IMPL_PATH})

############
#  OpenGL  #
############
# Only OpenGL 1.1 functions are called directly (SDL_opengl.h); Dear ImGui's OpenGL3 backend has its own loader
if (NOT ANDROID AND NOT NINTENDO_SWITCH)
    if (WIN32)
        list(APPEND TARGET_LINK_LIBRARIES opengl32)
    else ()
        list(APPEND TARGET_LINK_LIBRARIES OpenGL::GL)
    endif ()
endif ()

#####################
#  ImGuiFileDialog  #
#####################
# File and folder dialogs on every platform (before, Windows used WinDialog.dll)
set(IMGUI_FILE_DIALOG_DIR ${LIBS_FOLDER}/ImGuiFileDialog)
file(GLOB IMGUI_FILE_DIALOG_FILES ${IMGUI_FILE_DIALOG_DIR}/*.cpp)
include_directories(${IMGUI_FILE_DIALOG_DIR})
list(APPEND SOURCE_FILES ${IMGUI_FILE_DIALOG_FILES})

###########
#  Global #
###########
# Build as a library for Android, as an executable otherwise
if (ANDROID)
    add_library(jzIntvImGui SHARED ${SOURCE_FILES})
else ()
    add_executable(jzIntvImGui ${SOURCE_FILES})
    if (WIN32)
        # MinGW: libgcc, libstdc++ and winpthread linked statically, so jzIntvImGui.exe needs no DLL of the compiler
        # (before: libstdc++-6.dll, libgcc_s_dw2-1.dll, zlib1.dll, libpng16-16.dll and WinDialog.dll next to the exe)
        set_target_properties(jzIntvImGui PROPERTIES LINK_FLAGS "-static")
        # 3.0.5: the icon of the executable (windows/jzIntvImGui.rc), also the icon of the window
        enable_language(RC)
        target_sources(jzIntvImGui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/windows/jzIntvImGui.rc)
    endif ()
endif ()

target_link_libraries(jzIntvImGui ${TARGET_LINK_LIBRARIES})
target_include_directories(jzIntvImGui PRIVATE ${TARGET_INCLUDE_DIRECTORIES})

if (NINTENDO_SWITCH)
    # jzIntvImGui.nro for the Homebrew Menu (before: Makefile.switch). Name, author and icon as in the old .nro,
    # version from main.h
    file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/main.h VERSION_LINE REGEX "^#define VERSION ")
    string(REGEX REPLACE ".*\"(.*)\".*" "\\1" APP_VERSION "${VERSION_LINE}")
    nx_generate_nacp(OUTPUT jzIntvImGui.nacp NAME "jzIntvImGui" AUTHOR "jenergy" VERSION "${APP_VERSION}")
    nx_create_nro(jzIntvImGui NACP jzIntvImGui.nacp ICON ${IMGUI_IMPL_PATH}/icon.jpg)
endif ()

