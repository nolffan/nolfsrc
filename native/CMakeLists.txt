# native/CMakeLists.txt -- the game built for Linux and Android, without Win32.
#
# The Windows build (the Makefile at the root, through Wine and Visual C++
# 6.0) is untouched: this builds the same sources with clang, the modern
# build's way (NOLFSRC_MODERN), against native/include/ (stand-ins for the
# Windows headers) and native/plat/ (what those declare: the platform layer
# on SDL2). docs/ANDROID.md has the plan this is milestone 1 of.
#
#   cmake -S native -B out/native -G Ninja -DNOLF_ARCH=x86        (32-bit, the default)
#   cmake -S native -B out/native64 -G Ninja -DNOLF_ARCH=x86_64   (64-bit)
#   cmake --build out/native64
#   cmake -S native -B out/arm64 -G Ninja -DNOLF_ARCH=aarch64 -DCMAKE_SYSTEM_NAME=Linux
#         -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_C_COMPILER_TARGET=aarch64-linux-gnu
#         -DCMAKE_CXX_COMPILER_TARGET=aarch64-linux-gnu   (64-bit ARM, built on a PC)
#
# The source compiles unchanged: it includes headers in any case and with
# backslashes, which a clang overlay (tools/mkoverlay.py) maps onto the real
# files, so nothing the Windows build compiles has to be edited for this one.

cmake_minimum_required(VERSION 3.16)
project(nolf_native C CXX ASM)
# everything position-independent: the game modules are shared libraries
# built from the same static libraries as the program
# (the flags are below: clang's Windows targets refuse -fPIC)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
if(NOT CMAKE_BUILD_TYPE)
    # optimised, as every Windows build is, with symbols for debugging
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# x86: a 32-bit program. x86_64 and aarch64: a 64-bit one, around the game's
# code compiled for that processor with 32-bit pointers (tools/ir32.py),
# which keeps every class and structure as the 32-bit game's.
set(NOLF_ARCH "x86" CACHE STRING "x86, x86_64 or aarch64")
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
#
# And Microsoft's C++ ABI, in ELF objects (clang's windows-msvc-elf target).
# The reconstruction describes the engine's classes at Visual C++'s layout
# and vtable slots, over and over (each file has its own views of what it
# calls, and the renderer calls by slot number); only that ABI makes them
# all right: a destructor is one vtable slot, not the Itanium ABI's two.
# The names are then Visual C++'s too, so the engine's own link lists apply
# (tools/mklink.py). `long` stays 32 bits in it on 64-bit machines as well.
# What crosses to code of the system's ABI is C functions, and interfaces
# whose methods are cdecl (nolfcom.h's STDMETHOD).
#
# The platform layer and the renderer, new code, are today's C++ for this
# system: NOLF_PLAT.
set(VC6_CXX "$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<BOOL:$<TARGET_PROPERTY:NOLF_PLAT>>>>")
if(NOLF_ARCH STREQUAL "x86")
    set(NOLF64 OFF)
    set(M32 -m32 -msse2 -mfpmath=sse)
elseif(NOLF_ARCH STREQUAL "x86_64" OR NOLF_ARCH STREQUAL "aarch64")
    set(NOLF64 ON)
    # -m32 tells tools/cc64.py that a file is the game's: this side's has none
    set(M32)
    foreach(f -m32 -msse2 -mfpmath=sse)
        list(APPEND M32 "$<$<NOT:$<BOOL:$<TARGET_PROPERTY:NOLF_PLAT>>>:${f}>")
    endforeach()
    set(CC64 ${Python3_EXECUTABLE} ${NATIVE}/tools/cc64.py ${NOLF_ARCH})
    # a change to the tools recompiles what they made
    set(TOOLS64 ${NATIVE}/tools/cc64.py ${NATIVE}/tools/ir32.py)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${TOOLS64})
    file(MD5 ${NATIVE}/tools/cc64.py h1)
    file(MD5 ${NATIVE}/tools/ir32.py h2)
    list(APPEND M32 "$<$<NOT:$<BOOL:$<TARGET_PROPERTY:NOLF_PLAT>>>:-DNOLF_TOOLS=${h1}${h2}>")
    set(CMAKE_C_COMPILER_LAUNCHER ${CC64})
    set(CMAKE_CXX_COMPILER_LAUNCHER ${CC64})
else()
    message(FATAL_ERROR "NOLF_ARCH is x86, x86_64 or aarch64")
endif()
execute_process(COMMAND ${CMAKE_CXX_COMPILER} -m32 -E -x c++ -v /dev/null
    ERROR_VARIABLE cxxv OUTPUT_QUIET)
string(REGEX MATCH "search starts here:\n(.*)\nEnd of search list" _ "${cxxv}")
string(REGEX MATCHALL "/[^\n]+" SYSINC "${CMAKE_MATCH_1}")
set(MS_FLAGS --target=i686-pc-windows-msvc-elf
    # the system it runs on is still Linux, for the C library's headers
    -U_WIN32 -U_MSC_VER -D__linux__ -D__gnu_linux__ -D__ELF__ -nostdinc++ -nostdlibinc)
if(NOLF64 AND NOT EXISTS /usr/include/i386-linux-gnu/bits)
    # no 32-bit C library here: the 64-bit one's headers serve both
    # (gnu/stubs-32.h, which they then ask for, is in native/include)
    execute_process(COMMAND ${CMAKE_CXX_COMPILER} --target=${CMAKE_HOST_SYSTEM_PROCESSOR}-linux-gnu -E -x c++ -v /dev/null
        ERROR_VARIABLE cxxv OUTPUT_QUIET)
    string(REGEX MATCH "search starts here:\n(.*)\nEnd of search list" _ "${cxxv}")
    string(REGEX MATCHALL "/[^\n]+" SYSINC "${CMAKE_MATCH_1}")
    set(CINC)
    foreach(d ${SYSINC})
        if(NOT d MATCHES "/c\\+\\+/")
            list(APPEND CINC "$<$<AND:$<COMPILE_LANGUAGE:C>,$<NOT:$<BOOL:$<TARGET_PROPERTY:NOLF_PLAT>>>>:SHELL:-isystem ${d}>")
        endif()
    endforeach()
endif()
foreach(d ${SYSINC})
    if(NOT d MATCHES "/c\\+\\+/")
        list(APPEND MS_FLAGS "SHELL:-isystem ${d}")
    endif()
endforeach()
list(APPEND MS_FLAGS
    -fms-extensions -fms-compatibility -fdelayed-template-parsing
    # Microsoft mode stops defining __GNUC__, which the C library's headers need
    -fgnuc-version=4.2.1
    # names VC6 allowed that are C++ keywords: 'or' (zNFA's token)
    -fno-operator-names
    # neither works in this target, and nothing relies on them (StdLith's
    # file classes throw, which nothing catches: NO_EXCEPTIONS)
    -fno-rtti -fno-exceptions
    -fno-threadsafe-statics
    # Linux's stack alignment, which the C library's code relies on
    -mstack-alignment=16
    # position-independent, for the game modules (the driver refuses -fPIC here)
    "SHELL:-Xclang -mrelocation-model -Xclang pic -Xclang -pic-level -Xclang 2"
    -gdwarf-4
    # one convention for functions and COM methods alike; the default for
    # methods is thiscall, as Visual C++'s
    -D__stdcall=__cdecl -D_stdcall=__cdecl -D_cdecl=__cdecl)
set(NOLF_COMMON)
foreach(f ${MS_FLAGS})
    list(APPEND NOLF_COMMON "$<${VC6_CXX}:${f}>")
endforeach()
list(APPEND NOLF_COMMON
    # this system's C and C++: Windows' conventions mean nothing in it but
    # thiscall, which the renderer calls the engine's methods with
    $<$<NOT:${VC6_CXX}>:-D__stdcall=>
    $<$<NOT:${VC6_CXX}>:-D__cdecl=>
    $<$<NOT:${VC6_CXX}>:-D__fastcall=>
    "$<$<NOT:${VC6_CXX}>:-D__thiscall=$<$<NOT:$<BOOL:${NOLF64}>>:__attribute__((thiscall))>>"
    $<$<NOT:${VC6_CXX}>:-fPIC>
    -Dexport=nolf_export
    # VC's token pasting: '##' that forms no single token pastes nothing
    -Wno-invalid-token-paste
    # VC's address of a temporary (&LTVector(0, 0, 0) as an argument): it
    # lives to the end of the call, as in VC
    -Wno-address-of-temporary
    -fno-strict-aliasing -fwrapv -fsigned-char -funsigned-bitfields
    "SHELL:-ivfsoverlay ${OVERLAY}"
    # what Microsoft's stdlib.h and string.h declare (stricmp, _MAX_PATH, ...)
    "$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${NATIVE}/include/nolfcrt.h>"
    ${M32}
    # (for host/image.cpp's crash reports)
    $<$<BOOL:${NOLF64}>:-fno-omit-frame-pointer>
    -w)
if(NOT NOLF64)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -m32")
    set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} -m32")
endif()
set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_EXTENSIONS ON)
add_compile_options(${NOLF_COMMON} ${CINC})
# (a Windows drive under WSL, and Android's storage, have files whose numbers
# do not fit the narrow stat and readdir, which fail with EOVERFLOW)
add_compile_definitions(_FILE_OFFSET_BITS=64)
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
    INCLUDES ${LT2LS}/stdlith ${LT2LS}/lith ${LS}/stdlith ${LS}/stdlith/sys/win ${LS}/zlib
    # (compressedio.cpp, which nothing uses, is left out: it needs exceptions)
    DEFINES NO_EXCEPTIONS)

# The engine's own copy of it: StdLith and the engine each have a
# CAbstractIO (files; reference-counted streams) and a CMoArray/GenList
# (different virtuals), one name each. Visual C++'s link kept them apart
# by expanding them in place; emitted out of line (-fno-inline) they would
# be merged (tools/odraudit.py), so StdLith's are renamed for the engine.
nolf_lib(nolf_stdlith_engine
    SOURCES ${LS}/stdlith/abstractio.cpp ${LS}/stdlith/dynarray.cpp ${LS}/stdlith/fileio.cpp
            ${LS}/stdlith/goodlinklist.cpp ${LS}/stdlith/helpers.cpp ${LS}/stdlith/l_allocator.cpp
            ${LS}/stdlith/linklist.cpp ${LS}/stdlith/lithexception.cpp ${LS}/stdlith/memory.cpp
            ${LS}/stdlith/memoryio.cpp ${LS}/stdlith/stringholder.cpp ${LS}/stdlith/struct_bank.cpp
    INCLUDES ${LT2LS}/stdlith ${LT2LS}/lith ${LS}/stdlith ${LS}/stdlith/sys/win ${LS}/zlib
    DEFINES NO_EXCEPTIONS CAbstractIO=CAbstractIOStdLith CMoArray=CMoArrayStdLith GenList=GenListStdLith)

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
list(APPEND LITHTECH_SRC ${NATIVE}/emit/engine_emit.cpp ${NATIVE}/emit/jmpbuf.cpp ${NATIVE}/emit/dmusic.cpp)
if(NOLF64)
    list(APPEND LITHTECH_SRC ${NATIVE}/emit/diformats.cpp ${NATIVE}/emit/printviews.cpp)
endif()
# The engine's settings.
add_library(nolf_engine_opts INTERFACE)
target_include_directories(nolf_engine_opts INTERFACE ${SRC}/LT2/sdk/inc ${SV} ${LT} ${SRC}/modern ${SRC}/nolfsrc)
# The engine's wide strings are Windows' 16-bit ones: its own declarations
# of the C runtime's wcs* functions are renamed to 16-bit versions
target_compile_options(nolf_engine_opts INTERFACE "SHELL:-include ${NATIVE}/include/nolfwchar16.h")
# No inlining: the link's aliases point at functions Visual C++ kept out of
# line, which inlining would leave clang no copy of
target_compile_options(nolf_engine_opts INTERFACE -fno-inline)

add_library(nolf_engine STATIC ${LITHTECH_SRC})
target_link_libraries(nolf_engine PRIVATE nolf_engine_opts)

# ---- 4. the platform layer (native/plat/) ---------------------------------------------------
# What native/include/ declares, on SDL2: the C runtime's Microsoft names,
# files, threads, modules and resources, the window and message loop,
# DirectInput, COM. A shared library, so the engine and the two game
# modules share one (one window, one set of handles).
if(NOT NOLF_IMAGES_ONLY)                # (the game's code alone, for native/android)
find_package(PkgConfig REQUIRED)
if(NOLF_ARCH STREQUAL "x86" AND NOT DEFINED ENV{PKG_CONFIG_LIBDIR} AND EXISTS /usr/lib/i386-linux-gnu/pkgconfig)
    # the 32-bit SDL2 (Debian/Ubuntu: libsdl2-dev:i386)
    set(ENV{PKG_CONFIG_LIBDIR} /usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig)
endif()
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
file(GLOB PLAT_SRC ${NATIVE}/plat/*.cpp ${NATIVE}/plat/*.c)
file(GLOB MODCRES ${SRC}/modern/cres/*.rc ${SRC}/modern/cres/*.h)
set(MODSTR ${CMAKE_BINARY_DIR}/gen/plat/modstrings.inc)
add_custom_command(OUTPUT ${MODSTR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/gen/plat
    COMMAND python3 ${NATIVE}/tools/mkstrings.py ${SRC}/modern/cres ${MODSTR}
    DEPENDS ${MODCRES} ${NATIVE}/tools/mkstrings.py)
if(NOLF64)
    add_library(nolfplat STATIC ${PLAT_SRC} ${MODSTR})
else()
    add_library(nolfplat SHARED ${PLAT_SRC} ${MODSTR})
endif()
target_include_directories(nolfplat PRIVATE ${NATIVE}/plat ${CMAKE_BINARY_DIR}/gen/plat)
target_link_libraries(nolfplat PRIVATE PkgConfig::SDL2 pthread dl)
# the platform layer is new code: today's C++
set_target_properties(nolfplat PROPERTIES NOLF_PLAT ON CXX_STANDARD 17)
target_compile_definitions(nolfplat PRIVATE NOLF_REALPATHS)
endif()

# ---- 5. the renderer (src/modern/render) ----------------------------------------------------
# The modern renderer core on gles.ren's OpenGL ES 3 backend, drawing on
# the platform layer's SDL window: libnolf_render.so, which the platform
# layer loads for every render DLL the engine names (d3d.ren, d3d9.ren,
# opengl.ren). The same backend as the Android build.
if(NOT NOLF_IMAGES_ONLY)
    pkg_check_modules(GLES REQUIRED IMPORTED_TARGET glesv2 egl)
endif()
set(MR ${SRC}/modern/render)
file(GLOB MR_SRC ${MR}/mr_*.cpp)
list(FILTER MR_SRC EXCLUDE REGEX "/mr_window\\.cpp$")
if(NOLF64)
    # the core reads the engine's structures, so it is with the game's code;
    # the device and the window are on this side
    add_library(nolf_rendercore STATIC ${MR_SRC} ${NATIVE}/emit/rdcaps.cpp)
    set_target_properties(nolf_rendercore PROPERTIES CXX_STANDARD 17)
    target_compile_definitions(nolf_rendercore PRIVATE NOLF_SDL NOLF_REALPATHS)
    target_include_directories(nolf_rendercore PRIVATE ${MR})
    if(NOT NOLF_IMAGES_ONLY)
        add_library(nolf_render STATIC ${MR}/gles/gles_device.cpp ${MR}/gles/sdl_platform.cpp)
    endif()
else()
    add_library(nolf_render SHARED ${MR_SRC} ${MR}/gles/gles_device.cpp ${MR}/gles/sdl_platform.cpp)
endif()
if(NOT NOLF_IMAGES_ONLY)
set_target_properties(nolf_render PROPERTIES NOLF_PLAT ON CXX_STANDARD 17)
target_compile_definitions(nolf_render PRIVATE NOLF_SDL NOLF_REALPATHS)
target_include_directories(nolf_render PRIVATE ${MR})
target_link_libraries(nolf_render PRIVATE nolfplat PkgConfig::SDL2 PkgConfig::GLES)
endif()

# ---- 6. the program and the game modules -------------------------------------------------------
# tools/mklink.py copies the archives with names an ELF linker accepts, then
# writes each link's aliases, vtables and traps from the reconstruction's
# lists. msrt/ is the little that clang's Windows target calls from
# Microsoft's runtime.
set(LINK ${CMAKE_BINARY_DIR}/link)
set(MKLINK ${Python3_EXECUTABLE} ${NATIVE}/tools/mklink.py)
set(GAME_LIBS nolf_ltguimgr nolf_lithfontmgr nolf_butemgr nolf_cryptmgr nolf_regmgr nolf_mfcstub
    nolf_gamespy nolf_rezmgr nolf_stdlith nolf_lith nolf_zlib)
set(ENGINE_LIBS nolf_rezmgr nolf_stdlith_engine nolf_lith nolf_zlib)

if(NOLF64)
# The game's code: four ELF files of 32-bit pointers, which the program
# (native/host/image.cpp) loads itself. What they need of the C library and
# the platform goes through jumps mklink.py makes.
if(NOLF_ARCH STREQUAL "x86_64")
    set(TRIPLE32 x86_64-unknown-linux-gnux32)
    find_program(LD32 NAMES ld REQUIRED)
    set(LD32_FLAGS -m elf32_x86_64)
else()
    set(TRIPLE32 aarch64-unknown-linux-gnu_ilp32)
    find_program(LD32 NAMES aarch64-linux-gnu-ld REQUIRED)
    set(LD32_FLAGS -m aarch64linux32)
endif()
add_library(nolf_msrt64 STATIC ${NATIVE}/msrt/msrt.c ${NATIVE}/msrt/msrt64.c)
set(MSRT64S ${CMAKE_BINARY_DIR}/msrt64.o)
add_custom_command(OUTPUT ${MSRT64S}
    COMMAND ${CMAKE_C_COMPILER} --target=${TRIPLE32} -c ${NATIVE}/msrt/msrt64.S -o ${MSRT64S}
    DEPENDS ${NATIVE}/msrt/msrt64.S)

function(nolf_image name main aliases vtables)
    set(libs)
    foreach(l ${ARGN})
        list(APPEND libs $<TARGET_FILE:${l}>)
    endforeach()
    set(d ${LINK}/${name})
    set(aliasarg ${aliases})
    if(NOT aliases STREQUAL "-")
        set(aliasarg ${aliases},${NATIVE}/emit/aliases.rsp)
        set(deps ${aliases} ${NATIVE}/emit/aliases.rsp ${vtables})
    endif()
    set(out ${CMAKE_BINARY_DIR}/libnolf_${name}.so)
    add_custom_command(OUTPUT ${out}
        COMMAND ${Python3_EXECUTABLE} ${NATIVE}/tools/mklink.py link64 ${NOLF_ARCH} ${d} "${aliasarg}" ${vtables}
            $<TARGET_FILE:${main}> ${libs} $<TARGET_FILE:nolf_msrt64> ${MSRT64S}
        COMMAND ${CMAKE_C_COMPILER} --target=${TRIPLE32} -c ${d}/tables.S -o ${d}/tables.o
        COMMAND ${LD32} ${LD32_FLAGS} -shared -Bsymbolic --no-undefined --hash-style=sysv --build-id=none
            -z max-page-size=0x4000 -z noexecstack -soname libnolf_${name}.so -o ${out}
            ${d}/aliases.ld ${d}/tables.o ${MSRT64S}
            --whole-archive $<TARGET_FILE:${main}> --no-whole-archive
            --start-group ${libs} $<TARGET_FILE:nolf_msrt64> --end-group
        DEPENDS ${main} ${ARGN} nolf_msrt64 ${MSRT64S} ${NATIVE}/tools/mklink.py ${deps}
        VERBATIM)
    add_custom_target(image_${name} ALL DEPENDS ${out})
endfunction()
nolf_image(engine nolf_engine ${LT}/link/aliases.rsp ${LT}/link/vtables.txt ${ENGINE_LIBS})
nolf_image(cshell nolf_cshell - - ${GAME_LIBS})
nolf_image(object nolf_object - - ${GAME_LIBS})
nolf_image(render nolf_rendercore - -)

if(NOLF_IMAGES_ONLY)
    return()
endif()
file(GLOB HOST_SRC ${NATIVE}/host/*.cpp)
add_executable(nolf ${NATIVE}/main.cpp ${HOST_SRC})
set_target_properties(nolf PROPERTIES NOLF_PLAT ON CXX_STANDARD 17)
target_compile_definitions(nolf PRIVATE NOLF_REALPATHS NOLF_SDL)
target_link_libraries(nolf PRIVATE -Wl,--start-group nolfplat nolf_render -Wl,--end-group PkgConfig::SDL2
    PkgConfig::GLES pthread)
add_dependencies(nolf image_engine image_cshell image_object image_render)
return()
endif()

foreach(l nolf_engine nolf_cshell nolf_object nolf_stdlith_engine ${GAME_LIBS})
    add_custom_command(OUTPUT ${LINK}/lib${l}.a
        COMMAND ${MKLINK} escape ${LINK} $<TARGET_FILE:${l}>
        DEPENDS ${l} ${NATIVE}/tools/mklink.py)
endforeach()

# One program or module: MAIN linked whole, LIBS as needed.
function(nolf_link target name main aliases vtables)
    set(libs)
    foreach(l ${ARGN})
        list(APPEND libs ${LINK}/lib${l}.a)
    endforeach()
    set(d ${LINK}/${name})
    set(deps)
    set(aliasarg ${aliases})
    if(NOT aliases STREQUAL "-")
        set(aliasarg ${aliases},${NATIVE}/emit/aliases.rsp)
        set(deps ${aliases} ${NATIVE}/emit/aliases.rsp ${vtables})
    endif()
    add_custom_command(OUTPUT ${d}/aliases.ld ${d}/tables.S
        COMMAND ${MKLINK} link ${d} "${aliasarg}" ${vtables} ${LINK}/lib${main}.a ${libs}
        DEPENDS ${LINK}/lib${main}.a ${libs} ${NATIVE}/tools/mklink.py ${deps})
    target_sources(${target} PRIVATE ${d}/tables.S ${NATIVE}/msrt/msrt.c ${NATIVE}/msrt/msrt_x86.S)
    set_target_properties(${target} PROPERTIES NOLF_PLAT ON LINKER_LANGUAGE CXX CXX_STANDARD 17
        LINK_DEPENDS "${d}/aliases.ld;${LINK}/lib${main}.a;${libs}"
        # the other pieces are beside the program
        BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
    target_link_options(${target} PRIVATE ${d}/aliases.ld)
    target_link_libraries(${target} PRIVATE -Wl,--whole-archive ${LINK}/lib${main}.a -Wl,--no-whole-archive
        -Wl,--start-group ${libs} -Wl,--end-group nolfplat pthread dl)
endfunction()

add_executable(nolf ${NATIVE}/main.cpp)
nolf_link(nolf engine nolf_engine ${LT}/link/aliases.rsp ${LT}/link/vtables.txt ${ENGINE_LIBS})
target_link_libraries(nolf PRIVATE PkgConfig::SDL2)
target_link_options(nolf PRIVATE -no-pie)
# loaded at run time (LoadLibrary): built with the program
add_dependencies(nolf nolf_render nolf_cshell_so nolf_object_so)

# CShell.dll and Object.lto as libnolf_cshell.so and libnolf_object.so
# (the platform layer's LoadLibrary maps the names): each with its own copy
# of the lithshared libraries, as each DLL had, bound to it (-Bsymbolic).
foreach(m cshell object)
    add_library(nolf_${m}_so SHARED ${NATIVE}/emit/empty.c)
    nolf_link(nolf_${m}_so ${m} nolf_${m} - - ${GAME_LIBS})
    set_target_properties(nolf_${m}_so PROPERTIES OUTPUT_NAME nolf_${m})
    target_link_options(nolf_${m}_so PRIVATE -Wl,-Bsymbolic -Wl,--no-undefined
        # this target makes absolute references in code: relocated at load
        -Wl,-z,notext)
endforeach()
