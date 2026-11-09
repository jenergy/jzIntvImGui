# Cross-compilation of jzIntvImGui for Windows 64 bit with MinGW-w64 (for example from Linux: package
# mingw-w64-gcc on Arch). Usage, from the root of the repository:
#   cmake -S app/src/main/cpp -B build/windows -DCMAKE_BUILD_TYPE=Release \
#         -DCMAKE_TOOLCHAIN_FILE=$PWD/app/src/main/cpp/cmake/mingw-w64-x86_64.cmake
# (absolute path: a relative one is looked for in the build folder)
#   make -C build/windows
# SDL2 comes from app/libs/SDL2-Precompiled (MinGW package, x86_64), linked statically.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(TOOLCHAIN_PREFIX x86_64-w64-mingw32)
set(CMAKE_C_COMPILER ${TOOLCHAIN_PREFIX}-gcc)
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_PREFIX}-g++)
set(CMAKE_RC_COMPILER ${TOOLCHAIN_PREFIX}-windres)
set(CMAKE_FIND_ROOT_PATH /usr/${TOOLCHAIN_PREFIX})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
