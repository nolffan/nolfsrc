# native/CMakeLists.txt -- the game built for Linux and Android, without Win32.
#
# The Windows build (the Makefile at the root, through Wine and Visual C++
# 6.0) is untouched: this builds the same sources with clang, the modern
# build's way (NOLFSRC_MODERN), against native/include/ (stand-ins for the
# Windows headers) and native/plat/ (what those declare: the platform layer
# on SDL2). docs/ANDROID.md has the plan this is milestone 1 of.
#
#   cmake -S native -B out/native -G Ninja -DNOLF_ARCH=x86   (32-bit, the default)
#   cmake --build out/native
#
# The source compiles unchanged: it includes headers in any case and with
# backslashes, which a clang overlay (tools/mkoverlay.py) maps onto the real
# files, so nothing the Windows build compiles has to be edited for this one.

cmake_minimum_required(VERSION 3.16)
project(nolf_native C CXX ASM)
# everything position-independent: the game modules are shared libraries
# built from the same static libraries as the program
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
    # optimised, as every Windows build is, with symbols for debugging
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(NOLF_ARCH "x86" CACHE STRING "x86 (32-bit, retail layouts) or native (the host's own)")
set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
get_filename_component(SRC ${SRC} ABSOLUTE)
set(NATIVE ${CMAKE_CURRENT_SOURCE_DIR})

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "native/ needs clang (the include overlay is clang's): -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_C_COMPILER=clang")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# ---- the include overlay -----------------------------------------------------
set(OVERLAY ${CMAKE_BINARY_DIR}/overlay.yaml)
execute_process(
    COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/mkoverlay.py ${OVERLAY} ${SRC} ${NATIVE}/include
    RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "mkoverlay.py failed")
endif()

# ---- flags every target shares --------------------------------------------------
# Visual C++ 6.0's C++: Microsoft extensions, templates checked only when
# used, C++98. No _WIN32/WIN32/_WINDOWS: code that tests them takes its
# non-Windows branch where it has one; the rest gets native/include/.
# (the platform layer, new code, is compiled as today's C++: NOLF_PLAT)
set(VC6_CXX "$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<BOOL:$<TARGET_PROPERTY:NOLF_PLAT>>>>")
set(NOLF_COMMON
    # (C++ only: the C sources, zlib, are standard C)
    $<$<BOOL:${VC6_CXX}>:-fms-extensions>
    $<$<BOOL:${VC6_CXX}>:-fms-compatibility>
    $<$<BOOL:${VC6_CXX}>:-fdelayed-template-parsing>
    # Microsoft mode stops defining __GNUC__, which the C library's headers
    # need (its optimised inline functions)
    $<$<BOOL:${VC6_CXX}>:-fgnuc-version=4.2.1>
    # names VC6 allowed that are C++ keywords: 'or' (zNFA's token), 'export'
    # (a zNFA method)
    $<$<BOOL:${VC6_CXX}>:-fno-operator-names>
    -Dexport=nolf_export
    # VC's token pasting: '##' that forms no single token pastes nothing
    -Wno-invalid-token-paste
    # VC's address of a temporary (&LTVector(0, 0, 0) as an argument): it
    # lives to the end of the call, as in VC
    -Wno-address-of-temporary
    # one calling convention: every caller and callee is compiled here, and
    # Windows' conventions mean nothing off x86
    -D__stdcall= -D_stdcall= -D__cdecl= -D_cdecl= -D__fastcall= -D_fastcall= -D__thiscall=
    -fno-strict-aliasing -fwrapv -fsigned-char -funsigned-bitfields
    "SHELL:-ivfsoverlay ${OVERLAY}"
    # what Microsoft's stdlib.h and string.h declare (stricmp, _MAX_PATH, ...)
    "$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${NATIVE}/include/nolfcrt.h>"
    -w)
if(NOLF_ARCH STREQUAL "x86")
    list(APPEND NOLF_COMMON -m32 -msse2 -mfpmath=sse)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -m32")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -m32")
endif()
set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_EXTENSIONS ON)
add_compile_options(${NOLF_COMMON})
add_compile_definitions(NOLF_NATIVE NDEBUG NO_PRAGMA_LIBS NOLFSRC_MODERN)
include_directories(BEFORE SYSTEM ${NATIVE}/include)

set(LT2LS ${SRC}/LT2/lithshared)
set(LS ${SRC}/lithshared)

# ---- 1. the lithshared libraries (build.mk section 1) --------------------------------
function(nolf_lib name)
    cmake_parse_arguments(A "" "" "SOURCES;INCLUDES;DEFINES" ${ARGN})
    add_library(${name} STATIC ${A_SOURCES})
    target_include_directories(${name} PRIVATE ${A_INCLUDES})
    target_compile_definitions(${name} PRIVATE ${A_DEFINES})
endfunction()

nolf_lib(nolf_zlib
    SOURCES ${LS}/zlib/adler32.c ${LS}/zlib/compress.c ${LS}/zlib/crc32.c ${LS}/zlib/deflate.c
            ${LS}/zlib/gzio.c ${LS}/zlib/infblock.c ${LS}/zlib/infcodes.c ${LS}/zlib/inffast.c
            ${LS}/zlib/inflate.c ${LS}/zlib/inftrees.c ${LS}/zlib/infutil.c ${LS}/zlib/trees.c
            ${LS}/zlib/uncompr.c ${LS}/zlib/zutil.c
    INCLUDES ${LS}/zlib
    DEFINES STDC)

nolf_lib(nolf_stdlith
    SOURCES ${LS}/stdlith/abstractio.cpp ${LS}/stdlith/dynarray.cpp ${LS}/stdlith/fileio.cpp
            ${LS}/stdlith/goodlinklist.cpp ${LS}/stdlith/helpers.cpp ${LS}/stdlith/l_allocator.cpp
            ${LS}/stdlith/linklist.cpp ${LS}/stdlith/lithexception.cpp ${LS}/stdlith/memory.cpp
            ${LS}/stdlith/memoryio.cpp ${LS}/stdlith/stringholder.cpp ${LS}/stdlith/struct_bank.cpp
            ${LS}/stdlith/sys/win/compressedio.cpp
    INCLUDES ${LT2LS}/stdlith ${LT2LS}/lith ${LS}/stdlith ${LS}/stdlith/sys/win ${LS}/zlib)

nolf_lib(nolf_cryptmgr
    SOURCES ${LS}/CryptMgr/cryptmgr.cpp ${LS}/CryptMgr/blowfish.cpp
    INCLUDES ${LT2LS}/cryptmgr ${LT2LS}/incs ${LS}/CryptMgr)

nolf_lib(nolf_lith
    SOURCES ${LS}/lith/basehash.cpp ${LS}/lith/baselist.cpp ${LS}/lith/virtlist.cpp
    INCLUDES ${LS}/lith)

nolf_lib(nolf_rezmgr
    SOURCES ${LS}/rezmgr/rezmgr.cpp ${LS}/rezmgr/rezmgr2.cpp ${LS}/rezmgr/rezfile.cpp
            ${LS}/rezmgr/rezemu.cpp ${LS}/rezmgr/rezdir.cpp ${LS}/rezmgr/rezhash.cpp
    INCLUDES ${LT2LS}/incs ${LS}/rezmgr)

nolf_lib(nolf_regmgr
    SOURCES ${LS}/RegMgr/regmgr.cpp
    INCLUDES ${LT2LS}/incs ${LS}/RegMgr)

nolf_lib(nolf_mfcstub
    SOURCES ${LS}/MFCStub/mfcs_string.cpp ${LS}/MFCStub/mfcs_rect.cpp ${LS}/MFCStub/mfcs_point.cpp
    INCLUDES ${LT2LS}/mfcstub ${LT2LS}/incs ${LT2LS}/lith ${LS}/MFCStub)

file(GLOB LTGUIMGR_SRC ${LS}/ltguimgr/*.cpp)
nolf_lib(nolf_ltguimgr
    SOURCES ${LTGUIMGR_SRC}
    INCLUDES ${LT2LS}/ltguimgr ${LT2LS}/incs ${LT2LS}/mfcstub ${LT2LS}/lith ${SRC}/LT2/sdk/inc ${LS}/ltguimgr
    DEFINES _NOMFC _LITHTECH2)

file(GLOB LITHFONTMGR_SRC ${LS}/lithfontmgr/*.cpp)
nolf_lib(nolf_lithfontmgr
    SOURCES ${LITHFONTMGR_SRC}
    INCLUDES ${LT2LS}/lithfontmgr ${LT2LS}/incs ${SRC}/LT2/sdk/inc ${LS}/lithfontmgr
    DEFINES _LITHTECH2)

file(GLOB ZTOOLS_SRC ${LS}/ztools/*.cpp)
nolf_lib(nolf_butemgr
    SOURCES ${ZTOOLS_SRC} ${LS}/ButeMgr/butemgr.cpp
    INCLUDES ${LT2LS}/butemgr ${LT2LS}/mfcstub ${LT2LS}/incs ${LT2LS}/lith ${LT2LS}/cryptmgr ${LS}/ztools ${LS}/ButeMgr
    DEFINES _NOMFC)

nolf_lib(nolf_gamespy
    SOURCES ${LS}/gamespy/GameSpyMgr.cpp ${LS}/gamespy/GameSpyClientMgr.cpp
    INCLUDES ${LT2LS}/incs ${LT2LS}/mfcstub ${LS}/gamespy)

# ---- 2. the game modules (build.mk section 2) --------------------------------------------
# Source lists from the .dsp project files, as the Windows build takes them,
# plus the modern build's own code in src/modern/<cshell|object>/.
function(nolf_dsp out dsp)
    execute_process(
        COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/dspfiles.py ${SRC}/../tools/dsp2files.py ${dsp} Release cpp
        OUTPUT_VARIABLE files OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE rc)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "dspfiles.py ${dsp} failed (is the tools/ submodule checked out?)")
    endif()
    set(${out} ${files} PARENT_SCOPE)
endfunction()

set(GAME_DEFS _REZFILE _FINAL _NOLFBUILD)
set(GAME_INCS ${SRC}/LT2/sdk/inc ${LT2LS}/incs ${SRC}/modern)
# game/Shared for "..." includes only: it holds an empty unistd.h (for flex's
# output on Windows) that <unistd.h> must not find
set(GAME_IQUOTE "SHELL:-iquote ${SRC}/game/Shared")

set(CSHELL ${SRC}/game/ClientShellDLL)
nolf_dsp(CSHELL_SRC ${CSHELL}/ClientShellDLL.dsp)
file(GLOB CSHELL_MODERN ${SRC}/modern/cshell/*.cpp)
add_library(nolf_cshell STATIC ${CSHELL_SRC} ${SRC}/game/Shared/Stdafx.cpp ${CSHELL_MODERN})
list(REMOVE_DUPLICATES CSHELL_SRC)
target_include_directories(nolf_cshell PRIVATE ${CSHELL} ${GAME_INCS})
target_compile_definitions(nolf_cshell PRIVATE ${GAME_DEFS} _CLIENTBUILD)
target_compile_options(nolf_cshell PRIVATE ${GAME_IQUOTE})

# Object: the animation lexer and parser come from flex and bison, as the
# .dsp's custom build steps make them.
set(OBJDLL ${SRC}/game/ObjectDLL)
nolf_dsp(OBJDLL_SRC ${OBJDLL}/Object.dsp)
list(FILTER OBJDLL_SRC EXCLUDE REGEX "/(AnimationLex|AnimationParse)\\.cpp$")
find_program(FLEX flex REQUIRED)
find_program(BISON bison REQUIRED)
set(GEN ${CMAKE_BINARY_DIR}/gen/object)
add_custom_command(
    OUTPUT ${GEN}/AnimationLex.cpp
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN}
    COMMAND ${FLEX} -Pyyanimation -o${GEN}/AnimationLex.cpp ${OBJDLL}/AnimationLex.l
    DEPENDS ${OBJDLL}/AnimationLex.l)
add_custom_command(
    OUTPUT ${GEN}/AnimationParse.cpp ${GEN}/AnimationLexSymbols.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${GEN}
    COMMAND ${BISON} --defines=${GEN}/AnimationLexSymbols.h -pyyanimation -o${GEN}/AnimationParse.cpp ${OBJDLL}/AnimationParse.y
    DEPENDS ${OBJDLL}/AnimationParse.y)
file(GLOB OBJECT_MODERN ${SRC}/modern/object/*.cpp)
add_library(nolf_object STATIC ${OBJDLL_SRC} ${SRC}/game/Shared/Stdafx.cpp ${OBJECT_MODERN}
    ${GEN}/AnimationLex.cpp ${GEN}/AnimationParse.cpp)
target_include_directories(nolf_object PRIVATE ${GEN} ${OBJDLL} ${GAME_INCS})
target_compile_definitions(nolf_object PRIVATE ${GAME_DEFS})
target_compile_options(nolf_object PRIVATE ${GAME_IQUOTE})

# ---- 3. the engine (build.mk section 3) ----------------------------------------------------
# lithtech.exe's sources, as build.mk lists them: its own, the server's it
# compiles in, localdriver.cpp and controlfile.cpp, and the modern build's
# gamepad device. Built here as a library first; the program around it (the
# window, the main loop) is the platform layer's.
set(LT ${SRC}/engine/lithtech)
set(SV ${SRC}/engine/server)
set(LITHTECH_SRC
    lithtech.cpp ../server/msgterm.cpp ../server/sdkforce.cpp ../server/netobj.cpp
    ../server/smgrnew.cpp ../server/modelnew.cpp ../server/objmover.cpp ../server/smgrmisc.cpp
    ../server/shade.cpp wmrotate.cpp collelem.cpp cchandler.cpp cmodelload.cpp dmextra.cpp csvis.cpp
    diblit.cpp savobj.cpp conline.cpp nettrace.cpp modchunk.cpp partfm.cpp ccobj.cpp demodtx.cpp
    cissurf.cpp cltapi.cpp sndinst2.cpp sndmgr2.cpp predtick.cpp cmgrinit.cpp wgrid.cpp dmgrow.cpp
    cmgsurf.cpp warpblit.cpp startload.cpp fntdraw.cpp predobj.cpp fmcvt32.cpp fmconvert.cpp
    ccclient.cpp clientshell.cpp ccline.cpp binkvideo.cpp smackvideo.cpp lvideomgr.cpp soundinst2.cpp
    tcpqarray.cpp clientmgr3.cpp clientwin.cpp worldtree2.cpp transform.cpp clientinterface.cpp
    clientphysics.cpp clientsound.cpp dmloader.cpp clientmgr2.cpp stdlithalloc.cpp clientsoundinst.cpp
    clientworld.cpp cltcursor.cpp clientconsole.cpp clientdsi.cpp lttexmod.cpp clienttexmgr.cpp
    clientstreams.cpp clientinput.cpp clientsoundmgr.cpp clientworldinfo.cpp clientblit.cpp
    clientrender.cpp ltnew1.cpp cltnew.cpp cltrest.cpp lt2new1.cpp lt2new2.cpp lt2new3.cpp lt2new4.cpp
    ltnew2.cpp ../server/csbase.cpp ../server/servermgr.cpp ../server/servermsg.cpp
    ../server/netmgr.cpp ../server/servermath.cpp ../server/commonphysics.cpp ../server/commonmodel.cpp
    ../server/sharedcommon.cpp ../server/servermodel.cpp ../server/serverlightanim.cpp
    ../server/servercommon.cpp ../server/servermessage.cpp ../server/packet.cpp ../server/lthread.cpp
    ../server/smgr.cpp ../server/ltobject.cpp ../server/lmessage.cpp ../server/spritecontrol.cpp
    ../server/server.cpp ../server/stringbank.cpp ../server/dsi.cpp ../server/genericprop.cpp
    ../server/dhash.cpp ../server/filemgr.cpp ../server/console.cpp ../server/structbank.cpp
    ../server/counter.cpp ../server/dalloc.cpp ../server/modelanim.cpp ../server/basestream.cpp
    ../server/collection.cpp ../server/fsstream.cpp ../server/objbank.cpp ../server/objtypes.cpp
    ../server/saveio.cpp ../server/serverengine.cpp ../server/streamsim.cpp ../server/tcpdriver.cpp
    ../server/worldbsp.cpp ../server/worldmodels.cpp ../server/worldsim.cpp worldtree.cpp clientmusic.cpp
    ../server/localdriver.cpp controlfile.cpp ../../modern/engine/p7_gamepad.cpp)
list(TRANSFORM LITHTECH_SRC PREPEND ${LT}/)
# Three sources compiled through native/emit/'s file of the same name,
# which adds what the link aliases need from them (emit/README.md)
foreach(f tcpqarray modchunk commonmodel)
    list(FILTER LITHTECH_SRC EXCLUDE REGEX "/${f}\\.cpp$")
    list(APPEND LITHTECH_SRC ${NATIVE}/emit/${f}.cpp)
endforeach()
list(APPEND LITHTECH_SRC ${NATIVE}/emit/engine_emit.cpp)
# The engine's settings, shared by its two object libraries below.
add_library(nolf_engine_opts INTERFACE)
target_include_directories(nolf_engine_opts INTERFACE ${SRC}/LT2/sdk/inc ${SV} ${LT} ${SRC}/modern ${SRC}/nolfsrc)
# The engine's wide strings are Windows' 16-bit ones: its own declarations
# of the C runtime's wcs* functions are renamed to 16-bit versions
target_compile_options(nolf_engine_opts INTERFACE "SHELL:-include ${NATIVE}/include/nolfwchar16.h")
# No RTTI: the engine has no dynamic_cast, typeid or catch, and its vtables
# are partly the link's (tools/mklink.py), which have no type info
target_compile_options(nolf_engine_opts INTERFACE -fno-rtti)
# No inlining: the link's aliases point at functions Visual C++ kept out of
# line, which inlining would leave clang no copy of
target_compile_options(nolf_engine_opts INTERFACE -fno-inline)

# dmextra.cpp redeclares CLTDirectMusicMgr (clientmusic.h's class, only the
# members it touches) and so emits a second vtable for it, which Visual
# C++'s link folded away. Its copy is made weak, so clientmusic.cpp's, the
# real one, is the one linked.
list(FILTER LITHTECH_SRC EXCLUDE REGEX "/dmextra\\.cpp$")
add_library(nolf_engine_obj OBJECT ${LITHTECH_SRC})
target_link_libraries(nolf_engine_obj PRIVATE nolf_engine_opts)
add_library(nolf_dmextra_obj OBJECT ${LT}/dmextra.cpp)
target_link_libraries(nolf_dmextra_obj PRIVATE nolf_engine_opts)
set(DMEXTRA_WEAK ${CMAKE_BINARY_DIR}/dmextra_weak.o)
add_custom_command(
    OUTPUT ${DMEXTRA_WEAK}
    COMMAND ${CMAKE_OBJCOPY} --weaken-symbol=_ZTV17CLTDirectMusicMgr
            $<TARGET_OBJECTS:nolf_dmextra_obj> ${DMEXTRA_WEAK}
    DEPENDS nolf_dmextra_obj $<TARGET_OBJECTS:nolf_dmextra_obj>
    COMMAND_EXPAND_LISTS)
add_library(nolf_engine STATIC $<TARGET_OBJECTS:nolf_engine_obj> ${DMEXTRA_WEAK})
set_target_properties(nolf_engine PROPERTIES LINKER_LANGUAGE CXX)

# ---- 4. the platform layer (native/plat/) ---------------------------------------------------
# What native/include/ declares, on SDL2: the C runtime's Microsoft names,
# files, threads, modules and resources, the window and message loop,
# DirectInput, COM. A shared library, so the engine and the two game
# modules share one (one window, one set of handles).
find_package(PkgConfig REQUIRED)
if(NOLF_ARCH STREQUAL "x86" AND NOT DEFINED ENV{PKG_CONFIG_LIBDIR} AND EXISTS /usr/lib/i386-linux-gnu/pkgconfig)
    # the 32-bit SDL2 (Debian/Ubuntu: libsdl2-dev:i386)
    set(ENV{PKG_CONFIG_LIBDIR} /usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig)
endif()
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
file(GLOB PLAT_SRC ${NATIVE}/plat/*.cpp ${NATIVE}/plat/*.c)
add_library(nolfplat SHARED ${PLAT_SRC})
target_include_directories(nolfplat PRIVATE ${NATIVE}/plat)
target_link_libraries(nolfplat PRIVATE PkgConfig::SDL2 pthread dl)
# the platform layer is new code: today's C++
set_target_properties(nolfplat PROPERTIES NOLF_PLAT ON CXX_STANDARD 17 POSITION_INDEPENDENT_CODE ON)

# ---- 5. the renderer (src/modern/render) ----------------------------------------------------
# The modern renderer core on gles.ren's OpenGL ES 3 backend, drawing on
# the platform layer's SDL window: libnolf_render.so, which the platform
# layer loads for every render DLL the engine names (d3d.ren, d3d9.ren,
# opengl.ren). The same backend as the Android build.
pkg_check_modules(GLES REQUIRED IMPORTED_TARGET glesv2 egl)
set(MR ${SRC}/modern/render)
file(GLOB MR_SRC ${MR}/mr_*.cpp)
list(FILTER MR_SRC EXCLUDE REGEX "/mr_window\\.cpp$")
add_library(nolf_render SHARED ${MR_SRC} ${MR}/gles/gles_device.cpp ${MR}/gles/sdl_platform.cpp)
set_target_properties(nolf_render PROPERTIES NOLF_PLAT ON CXX_STANDARD 17 POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(nolf_render PRIVATE NOLF_SDL)
target_include_directories(nolf_render PRIVATE ${MR})
target_link_libraries(nolf_render PRIVATE nolfplat PkgConfig::SDL2 PkgConfig::GLES)

# ---- 6. the program and the game modules -------------------------------------------------------
# The engine's link (tools/mklink.py, native/README.md) is generated from
# the engine's archives, then `nolf` is linked from them: the generated
# aliases script first (its EXTERNs are seen before the archives), the
# engine whole, the lithshared libraries it uses, the platform layer.
set(LINK ${CMAKE_BINARY_DIR}/link)
set(ENGINE_LIBS nolf_rezmgr nolf_stdlith nolf_lith nolf_zlib)
add_custom_command(
    OUTPUT ${LINK}/nolf_aliases.ld ${LINK}/nolf_vtables.S ${LINK}/nolf_thunks.c
    COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/mklink.py ${CMAKE_BINARY_DIR}
            ${LT}/link/aliases.rsp ${LT}/link/vtables.txt ${LINK}
            $<TARGET_FILE:nolf_engine> $<TARGET_FILE:nolf_rezmgr> $<TARGET_FILE:nolf_stdlith>
            $<TARGET_FILE:nolf_lith> $<TARGET_FILE:nolf_zlib>
    DEPENDS nolf_engine ${ENGINE_LIBS} ${NATIVE}/tools/mklink.py ${NATIVE}/tools/symnames.py
            ${LT}/link/aliases.rsp ${LT}/link/vtables.txt
    COMMENT "Generating the engine's link (tools/mklink.py)")
add_executable(nolf ${NATIVE}/main.cpp ${LINK}/nolf_vtables.S ${LINK}/nolf_thunks.c)
set_target_properties(nolf PROPERTIES NOLF_PLAT ON CXX_STANDARD 17
    # the game modules and the renderer beside the program
    BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
target_link_options(nolf PRIVATE ${LINK}/nolf_aliases.ld)
target_link_libraries(nolf PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,nolf_engine>" ${ENGINE_LIBS}
    nolfplat PkgConfig::SDL2 pthread dl)
# the renderer is loaded at run time (LoadLibrary of a .ren); build it with the program
add_dependencies(nolf nolf_render nolf_cshell_so nolf_object_so)

# CShell.dll and Object.lto as libnolf_cshell.so and libnolf_object.so
# (the platform layer's LoadLibrary maps the names): each its own copy of
# the lithshared libraries, as each DLL had, bound to it (-Bsymbolic).
set(GAME_LIBS nolf_ltguimgr nolf_lithfontmgr nolf_butemgr nolf_cryptmgr nolf_regmgr nolf_mfcstub
    nolf_gamespy nolf_rezmgr nolf_stdlith nolf_lith nolf_zlib)
foreach(m cshell object)
    add_library(nolf_${m}_so SHARED ${NATIVE}/emit/empty.c)
    set_target_properties(nolf_${m}_so PROPERTIES OUTPUT_NAME nolf_${m} LINKER_LANGUAGE CXX)
    target_link_options(nolf_${m}_so PRIVATE -Wl,-Bsymbolic -Wl,--no-undefined)
    target_link_libraries(nolf_${m}_so PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,nolf_${m}>"
        -Wl,--start-group ${GAME_LIBS} -Wl,--end-group nolfplat pthread dl)
endforeach()
