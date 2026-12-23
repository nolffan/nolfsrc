# native/android/CMakeLists.txt -- libmain.so: the 64-bit side of the game
# (native/plat, native/host, the OpenGL ES device) with SDL2, for Android.
# The game's own code comes from ../CMakeLists.txt with NOLF_IMAGES_ONLY.
# build.sh runs both.
cmake_minimum_required(VERSION 3.16)
project(nolf_android C CXX)
set(NATIVE ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SRC ${NATIVE}/../src)
set(MR ${SRC}/modern/render)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(SDL_SHARED ON)
set(SDL_STATIC OFF)
set(SDL_TEST OFF)
add_subdirectory(${SDL2_SOURCE} sdl)

get_filename_component(ASRC ${SRC} ABSOLUTE)
get_filename_component(AINC ${NATIVE}/include ABSOLUTE)
set(OVERLAY ${CMAKE_BINARY_DIR}/overlay.yaml)
execute_process(COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/mkoverlay.py ${OVERLAY} ${ASRC} ${AINC})
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/gen)
execute_process(COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/mkstrings.py ${SRC}/modern/cres ${CMAKE_BINARY_DIR}/gen/modstrings.inc)

file(GLOB SOURCES ${NATIVE}/plat/*.cpp ${NATIVE}/plat/*.c ${NATIVE}/host/*.cpp)
add_library(main SHARED ${NATIVE}/main.cpp ${SOURCES} ${MR}/gles/gles_device.cpp ${MR}/gles/sdl_platform.cpp)
set_target_properties(main PROPERTIES CXX_STANDARD 17 CXX_EXTENSIONS ON)
target_include_directories(main SYSTEM BEFORE PRIVATE ${AINC})
target_include_directories(main PRIVATE ${NATIVE}/plat ${MR} ${CMAKE_BINARY_DIR}/gen)
target_compile_definitions(main PRIVATE NOLF_NATIVE NDEBUG NO_PRAGMA_LIBS NOLFSRC_MODERN NOLF_SDL NOLF_REALPATHS
    __stdcall= __cdecl= __fastcall= __thiscall= export=nolf_export)
target_compile_options(main PRIVATE -O2 -g -fno-strict-aliasing -fwrapv -fsigned-char -fno-omit-frame-pointer -w
    "SHELL:-ivfsoverlay ${OVERLAY}" "SHELL:-include ${AINC}/nolfcrt.h")
target_link_options(main PRIVATE -Wl,-z,max-page-size=16384 -Wl,--no-undefined)
target_link_libraries(main PRIVATE SDL2::SDL2 GLESv3 EGL log android dl m)
