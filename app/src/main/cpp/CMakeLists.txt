cmake_minimum_required(VERSION 3.4.1)

project(jzIntvImGui)
set(CMAKE_CXX_STANDARD 11)

file(GLOB SOURCE_FILES main.cpp
        main_window.cpp
        configuration_window.cpp
        utils/strings.cpp
        utils/time.cpp
        utils/ini.cpp
        utils/messages.cpp
        utils/memory.cpp
        utils/file_system.cpp
        utils/images.cpp
        utils/gui_events.cpp
        utils/events.cpp
        utils/controls.cpp
        utils/screen.cpp
        utils/exceptions.cpp
        utils/resume.cpp
        imgui_scrollable.cpp
        popup.cpp
        jzintv/misc/file_crc32.c
        jzintv/misc/crc32.c
        jzintv/lzoe/lzoe.c
        jzintv/plat/plat_gen.c
        jzintv/minilzo/minilzo.c
        jzintv/jzintv.c
        jzintv/pads/pads_cgc_win32.c
        jzintv/pads/pads_intv2pc.c
        jzintv/cfg/cfg.c
        jzintv/cfg/usage.c
        jzintv/cfg/mapping.c
        jzintv/misc/crc16.c
        jzintv/misc/avl.c
        jzintv/misc/ll.c
        jzintv/misc/types.c
        jzintv/misc/jzprint.c
        jzintv/misc/printer.c
        jzintv/plat/gnu_getopt.c
        jzintv/event/event.c
        jzintv/event/event_tbl.c
        jzintv/gfx/palette.c
        jzintv/gfx/gfx.c
        jzintv/mvi/mvi.c
        jzintv/debug/debug.c
        jzintv/debug/debug_dasm1600.c
        jzintv/util/symtab.c
        jzintv/debug/source.c
        jzintv/periph/periph.c
        jzintv/cp1600/cp1600.c
        jzintv/cp1600/op_decode.c
        jzintv/cp1600/op_exec.c
        jzintv/cp1600/emu_link.c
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
        jzintv/mem/mem.c
        jzintv/icart/icart.c
        jzintv/icart/icartrom.c
        jzintv/icart/icartbin.c
        jzintv/icart/icartfile.c
        jzintv/icart/icarttag.c
        jzintv/icart/icarttag_authors.c
        jzintv/icart/icarttag_printer.c
        jzintv/stic/stic.c
        jzintv/pads/pads.c
        jzintv/pads/pads_cgc.c
        jzintv/ay8910/ay8910.c
        jzintv/ecs/ecs.c
        jzintv/ivoice/ivoice.c
        jzintv/speed/speed.c
        jzintv/file/file.c
        jzintv/file/elfi.c
        jzintv/metadata/metadata.c
        jzintv/metadata/cfgvar_metadata.c
        jzintv/metadata/icarttag_metadata.c
        jzintv/metadata/print_metadata.c
        jzintv/bincfg/bincfg.c
        jzintv/bincfg/bincfg_lex.c
        jzintv/bincfg/bincfg_grmr.tab.c
        jzintv/bincfg/legacy.c
        jzintv/gif/gif_enc.c
        jzintv/gif/lzw_enc.c
        jzintv/demo/demo.c
        jzintv/name/name.c
        jzintv/name/name_list.c
        jzintv/serializer/serializer.c
        jzintv/jlp/jlp.c
        jzintv/scale/scale2x.c
        jzintv/scale/scale3x.c
        jzintv/zlib/deflate.c
        jzintv/zlib/adler32.c
        jzintv/zlib/trees.c
        jzintv/zlib/zutil.c
        jzintv/avi/avi.c
        jzintv/cheat/cheat.c
        jzintv/plat/plat_sdl.c
        jzintv/plat/plat_lib.c
        jzintv/event/event_sdl.c
        jzintv/event/event_sdl2.c
        jzintv/gfx/gfx_sdl2.c
        jzintv/gfx/gfx_scale.c
        jzintv/gfx/gfx_prescale.c
        jzintv/snd/snd_sdl.c
        jzintv/joy/joy_sdl.c
        jzintv/mouse/mouse_sdl.c
        jzintv/locutus/locutus.cpp
        jzintv/locutus/luigi.cpp
        jzintv/locutus/locutus_adapt.cpp
        jzintv/locutus/locutus_types.cpp
        jzintv/locutus/loc_to_bin.cpp
        jzintv/locutus/bin_to_loc.cpp
        jzintv/locutus/rom_to_loc.cpp
        jzintv/svn_revision.c
        jzintv/fujinet/fujinet.c
        jzintv/fujinet/fujibus.c
        jzintv/fujinet/fn_sock.c
        jzintv/fujinet/fujinet_config_rom.c
        )

##########################
#  Generic configuration #
##########################
# jzintv 20200822 (our jzintv, see jzintv-8bc08d8-src.zip): SDL2 is USE_SDL=2 (20200712: USE_SDL2)
if (ANDROID)
    set(LIBS_FOLDER ${PROJECT_SOURCE_DIR}/../../../libs)
    add_definitions(-DUSE_SDL=2 -DLINUX -DDOSTMP -DUSE_BOOKMARK)
elseif (NINTENDO_SWITCH)
    # devkitPro toolchain (-DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake), which defines __SWITCH__. jzintv's
    # config.h has no Switch section: same definitions as the old Makefile.switch. OpenGL ES 3 for Dear ImGui, and
    # no default "open in shell" function (it runs xdg-open with fork/execvp: there is no shell on the Switch)
    add_definitions(-DUSE_SDL=2 -DBYTE_LE -DNO_SETUID -DUSE_STRCASECMP -DNO_FCNTL -DUSE_FCNTL_H -DIMGUI_IMPL_OPENGL_ES3
                    -DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
    set(LIBS_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/../../../libs)
else ()
    if (UNIX)
        find_package(OpenGL REQUIRED)
        add_definitions(-DUSE_SDL=2 -DLINUX -DDOSTMP -DDIRECT_INTV2PC)
    else ()
        add_definitions(-DUSE_SDL=2 -DWIN32 -DDOSTMP -DDIRECT_INTV2PC)
    endif ()
    set(LIBS_FOLDER ${CMAKE_CURRENT_SOURCE_DIR}/../../../libs)
endif ()

set(CPP_FOLDER ${LIBS_FOLDER}/../src/main/cpp)
include_directories(${CPP_FOLDER} ${CPP_FOLDER}/jzintv)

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
else ()
    ##########################
    ## From precompiled lib  #
    ##########################
    set(SDL2_FOLDER_STRING SDL2-Precompiled)
    set(SDL2_FOLDER ${LIBS_FOLDER}/${SDL2_FOLDER_STRING})
    set(SDL2_INCLUDE_DIR "${SDL2_FOLDER}/include/SDL2")
    set(SDL2_LIB_DIR "${SDL2_FOLDER}/lib")
    add_library(SDL2 STATIC IMPORTED)
    add_library(SDL2main STATIC IMPORTED)
    if (WIN32)
        set_property(TARGET SDL2 PROPERTY IMPORTED_LOCATION "${SDL2_LIB_DIR}/libSDL2.a")
        set_property(TARGET SDL2main PROPERTY IMPORTED_LOCATION "${SDL2_LIB_DIR}/libSDL2main.a")
        # Static SDL2: the system libraries are the "Libs.private" of lib/pkgconfig/sdl2.pc
        set(SDL2_LIBRARY mingw32 SDL2main SDL2 m dinput8 dxguid dxerr8 user32 gdi32 winmm imm32 ole32 oleaut32 shell32 setupapi version uuid)
        # Sockets of jzintv's FujiNet client (fujinet/fn_sock.c)
        list(APPEND SDL2_LIBRARY ws2_32)
    else ()
        find_package(SDL2 REQUIRED)
        list(APPEND SDL2_LIBRARY ${SDL2_LIBRARIES} dl)
    endif ()
endif ()
list(APPEND TARGET_INCLUDE_DIRECTORIES ${SDL2_INCLUDE_DIR})
list(APPEND TARGET_LINK_LIBRARIES ${SDL2_LIBRARY})

###############
#  Dear ImGui #
###############
set(IMGUI_FOLDER_STRING imgui)
set(IMGUI_PATH ${LIBS_FOLDER}/${IMGUI_FOLDER_STRING})
set(IMGUI_IMPL_ROOT_PATH ${LIBS_FOLDER}/imgui_impl)

if (ANDROID)
    set(IMGUI_IMPL_PATH ${IMGUI_IMPL_ROOT_PATH}/android)
elseif (NINTENDO_SWITCH)
    set(IMGUI_IMPL_PATH ${IMGUI_IMPL_ROOT_PATH}/switch)
else ()
    if (WIN32)
        set(IMGUI_IMPL_PATH ${IMGUI_IMPL_ROOT_PATH}/desktop)
    else ()
        if (UNIX)
            set(IMGUI_IMPL_PATH ${IMGUI_IMPL_ROOT_PATH}/desktop)
        endif ()
    endif ()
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
set(IMGUI_FILE_DIALOG_FOLDER_STRING ImGuiFileDialog)
set(IMGUI_FILE_DIALOG_DIR ${LIBS_FOLDER}/${IMGUI_FILE_DIALOG_FOLDER_STRING})
file(GLOB IMGUI_FILE_DIALOG_FILES ${IMGUI_FILE_DIALOG_DIR}/*.cpp )
include_directories(${IMGUI_FILE_DIALOG_DIR})
list(APPEND SOURCE_FILES ${IMGUI_FILE_DIALOG_FILES})

###########
#  Global #
###########
# Build as a library for Android, as an executable otherwise
if (ANDROID)
    add_library(jzIntvImGui SHARED ${SOURCE_FILES})
else ()
    add_executable(jzIntvImGui ${SOURCE_FILES} configuration_window.cpp)
    if (WIN32)
        # MinGW: libgcc, libstdc++ and winpthread linked statically, so jzIntvImGui.exe needs no DLL of the compiler
        # (before: libstdc++-6.dll, libgcc_s_dw2-1.dll, zlib1.dll, libpng16-16.dll and WinDialog.dll next to the exe)
        set_target_properties(jzIntvImGui PROPERTIES LINK_FLAGS "-static")
    endif ()
endif ()

target_link_libraries(jzIntvImGui ${TARGET_LINK_LIBRARIES})
target_include_directories(jzIntvImGui PRIVATE ${TARGET_INCLUDE_DIRECTORIES})
target_compile_definitions(jzIntvImGui PRIVATE ${TARGET_COMPILE_DEFINITIONS})

if (NINTENDO_SWITCH)
    # jzIntvImGui.nro for the Homebrew Menu (before: Makefile.switch). Name, author and icon as in the old .nro,
    # version from main.h
    file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/main.h VERSION_LINE REGEX "^#define VERSION ")
    string(REGEX REPLACE ".*\"(.*)\".*" "\\1" APP_VERSION "${VERSION_LINE}")
    nx_generate_nacp(OUTPUT jzIntvImGui.nacp NAME "jzIntvImGui" AUTHOR "jenergy" VERSION "${APP_VERSION}")
    nx_create_nro(jzIntvImGui NACP jzIntvImGui.nacp ICON ${IMGUI_IMPL_PATH}/icon.jpg)
endif ()

