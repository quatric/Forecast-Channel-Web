# Native PC build of the Forecast Channel (see docs/pc_port.md).
#
#   cmake -S pc -B build-win32 -G Ninja
#   ninja -C build-win32
#   build-win32/forecastchannel --help
#
# The game (src/channel) and NW4R (src/nw4r) are recompiled natively. The Wii
# SDK (src/revolution), MSL, the runtime, MetroTRK and vcmv are NOT compiled:
# the PC backend in src/pc provides the SDK API and the host libc replaces MSL.

cmake_minimum_required(VERSION 3.24)
project(forecastchannel LANGUAGES C CXX)

get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
# The browser shell and launch arguments, shared by both programs.
get_filename_component(PC_WEB_DIR "${REPO}/../web" ABSOLUTE)
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # pc/tools/status.py reads it
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON) # gnu++17
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

# ------------------------------------------------------------------------------
# Target ABI: 32-bit x86 Linux, 16-bit wchar_t (as on the Wii).
#
# -m32            pointers stay 4 bytes, so the struct layouts the game overlays
#                 on files (and the offsets noted in the headers) stay valid
# -fshort-wchar   wchar_t is an unsigned 16-bit type, like CodeWarrior's
# -msse2 -mfpmath=sse
#                 f32 arithmetic is done in single precision, as on the PowerPC
#                 (the x87 would keep 80-bit intermediates)
# -ffp-contract=off
#                 no fused multiply-adds: the game and NW4R were built with
#                 -fp_contract off
# ------------------------------------------------------------------------------
if(EMSCRIPTEN)
    # WebAssembly (wasm32): pointers are 4 bytes as well, and wasm floats are
    # single precision, so no -m32 / SSE math switches. See docs/web_port.md.
    set(PC_ABI_FLAGS -fshort-wchar -ffp-contract=off)
elseif(WIN32)
    # The i686 MinGW-w64 target is 32-bit already, and its wchar_t is 16 bits
    # by default (no -m32 / -fshort-wchar, which would disagree with the
    # prebuilt C++ runtime).
    set(PC_ABI_FLAGS -msse2 -mfpmath=sse -ffp-contract=off)
else()
    set(PC_ABI_FLAGS -m32 -fshort-wchar -msse2 -mfpmath=sse -ffp-contract=off)
    add_link_options(-m32)
endif()
add_compile_options(${PC_ABI_FLAGS})

if(NOT WIN32)
    # Everything is built with hidden visibility. src/pc/libc defines 16-bit
    # versions of wcslen() etc. under the libc names; hidden visibility keeps
    # them out of the dynamic symbol table, so SDL/curl/Mesa keep using glibc's
    # own. PE/COFF has no such symbol table, so this does not apply there.
    set(CMAKE_CXX_VISIBILITY_PRESET hidden)
    set(CMAKE_C_VISIBILITY_PRESET hidden)
    set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
endif()

# ------------------------------------------------------------------------------
# Host libraries (32-bit): SDL3 (window/input/audio), OpenGL, libcurl (HTTP)
# ------------------------------------------------------------------------------
if(WIN32)
    # SDL3 is built and installed into work/prefix32 (static). It is found
    # through its CMake package, which also brings the Windows system libs it
    # needs. libcurl comes from the i686 MinGW-w64 environment (pkg-config).
    if(NOT PC_SDL3_DIR)
        get_filename_component(PC_SDL3_DIR "${REPO}/../prefix32" ABSOLUTE)
    endif()
    list(APPEND CMAKE_PREFIX_PATH "${PC_SDL3_DIR}")
    find_package(SDL3 CONFIG REQUIRED)
    set(PC_SDL3_TARGET SDL3::SDL3-static)

    find_package(PkgConfig REQUIRED)
    get_filename_component(PC_MINGW_BIN "${CMAKE_C_COMPILER}" DIRECTORY)
    get_filename_component(PC_MINGW_PREFIX "${PC_MINGW_BIN}" DIRECTORY)
    set(PC_PKG_CONFIG_LIBDIR "${PC_MINGW_PREFIX}/lib/pkgconfig" CACHE PATH
        "Directory with the .pc files")
    set(ENV{PKG_CONFIG_LIBDIR} "${PC_PKG_CONFIG_LIBDIR}")
    pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
    # OpenGL has no pkg-config file in MinGW-w64; it is a system library.
    set(PC_HOST_LIBS ${PC_SDL3_TARGET} PkgConfig::CURL opengl32)
elseif(EMSCRIPTEN)
    # Browser build (docs/web_port.md): SDL3, WebGL 2 and pthreads come from
    # emscripten's ports. There is no libcurl: news_http.cpp has a web stub.
    # Every object (the decompiled libraries too) must be built with pthreads.
    add_compile_options(-pthread -sUSE_SDL=3)
    add_library(pc_host_web INTERFACE)
    target_link_options(pc_host_web INTERFACE -pthread -sUSE_SDL=3 -sUSE_WEBGL2=1 -sFULL_ES3=1)
    set(PC_HOST_LIBS pc_host_web)
else()
    set(PC_PKG_CONFIG_LIBDIR "/usr/lib32/pkgconfig" CACHE PATH
        "Directory with the 32-bit .pc files")
    set(ENV{PKG_CONFIG_LIBDIR} "${PC_PKG_CONFIG_LIBDIR}")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)
    pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
    pkg_check_modules(GL REQUIRED IMPORTED_TARGET gl)
    set(PC_HOST_LIBS PkgConfig::SDL3 PkgConfig::CURL PkgConfig::GL)
endif()

# ------------------------------------------------------------------------------
# Flags for decompiled CodeWarrior code (src/news, src/nw4r)
# ------------------------------------------------------------------------------
include(NewsLibrary)

# ------------------------------------------------------------------------------
# Decompiled libraries. The files that are built into `newschannel` are listed
# in pc/ported/<library>.txt (one path per line, relative to the library's
# source directory; `*` means every file). The complete directory is always
# available as the object library `status_<library>` for pc/tools/status.py.
# ------------------------------------------------------------------------------
news_library(nw4r_math DIR src/nw4r/math)
news_library(nw4r_ut   DIR src/nw4r/ut)
news_library(nw4r_lyt  DIR src/nw4r/lyt)
news_library(nw4r_g3d  DIR src/nw4r/g3d)
news_library(nw4r_ef   DIR src/nw4r/ef)
news_library(nw4r_snd  DIR src/nw4r/snd)
news_library(channel   DIR src/channel)

# SDK libraries that are portable C and are compiled as they are instead of
# being rewritten in src/pc/sdk (expanded, frame and unit heaps, allocators).
# They are built as C++ like everything else, because the SDK headers they
# include are only C++-clean on PC (<pc/gx_fifo.h>).
news_library(rvl_mem   DIR src/revolution/MEM)
file(GLOB PC_SDK_C_SOURCES CONFIGURE_DEPENDS "${REPO}/src/revolution/MEM/*.c")
set_source_files_properties(${PC_SDK_C_SOURCES} PROPERTIES LANGUAGE CXX)
# SDK libraries whose decompiled source is portable C with no hardware access.
# They are compiled as they are instead of being rewritten in src/pc/sdk.
news_library(sdk_tmcc_jpeg DIR src/revolution/TMCC_JPEG)
news_library(sdk_axfx      DIR src/revolution/AXFX CXX)
# AX: everything except the DSP's own program. Its hardware (DSP, AI) is
# src/pc/sdk/dsp.cpp, src/pc/sdk/ai.cpp and src/pc/audio.
news_library(sdk_ax        DIR src/revolution/AX CXX)
news_library(sdk_net       DIR src/revolution/NET CXX)
news_library(sdk_wenc      DIR src/revolution/WENC)

# The NET sources define their functions without including the header that
# declares them. As C++ they need the declarations (extern "C") first.
foreach(target sdk_net status_sdk_net)
    target_compile_options(${target} PRIVATE
        "SHELL:-include \"${REPO}/include/revolution/net.h\"")
endforeach()

# ------------------------------------------------------------------------------
# PC backend (src/pc): SDK replacement, libc glue, main()
# ------------------------------------------------------------------------------
file(GLOB PC_SDK_SOURCES    CONFIGURE_DEPENDS "${REPO}/src/pc/sdk/*.cpp")
file(GLOB PC_LIBC_SOURCES   CONFIGURE_DEPENDS "${REPO}/src/pc/libc/*.cpp")
# The boot driver and the run-time pieces the game itself uses. The self-tests
# and the development tools of the News port are not part of the Forecast
# build.
set(PC_CORE_SOURCES
    "${REPO}/src/pc/main.cpp"
    "${REPO}/src/pc/enhance.cpp"
    "${REPO}/src/pc/pc_config.cpp"
    "${REPO}/src/pc/pc_input.cpp"
    "${REPO}/src/pc/pc_report.cpp")
# Byte order: one converter per asset format (docs/pc_port.md, "Byte order")
file(GLOB PC_ENDIAN_SOURCES CONFIGURE_DEPENDS "${REPO}/src/pc/endian/*.cpp")
# GX backend parts (texture codec; docs/pc_port.md, "Texture formats")
file(GLOB PC_GX_SOURCES     CONFIGURE_DEPENDS "${REPO}/src/pc/gx/*.cpp")
list(REMOVE_ITEM PC_GX_SOURCES
    "${REPO}/src/pc/gx/texdecode_selftest.cpp"
    "${REPO}/src/pc/gx/texdecode_tool.cpp")
# Audio backend: the AX DSP program, the output device (docs/pc_port.md, "Audio")
file(GLOB PC_AUDIO_SOURCES  CONFIGURE_DEPENDS "${REPO}/src/pc/audio/*.cpp")
list(REMOVE_ITEM PC_AUDIO_SOURCES "${REPO}/src/pc/audio/selftest_audio.cpp")
# Where the downloader gets the served files (docs/pc_port.md, "How the channel
# gets its news"): the directory and HTTP sources are generic.
set(PC_NEWS_SOURCES
    "${REPO}/src/pc/news/news_source.cpp"
    "${REPO}/src/pc/news/news_http.cpp"
    "${REPO}/src/pc/news/pc_nav_forecast.cpp")
# Text: sharper glyph sheets (docs/pc_port.md, "Enhancement: sharp text")
file(GLOB PC_TEXT_SOURCES   CONFIGURE_DEPENDS "${REPO}/src/pc/text/*.cpp")
list(REMOVE_ITEM PC_TEXT_SOURCES "${REPO}/src/pc/text/selftest_text.cpp")
# Making a sharp copy of a glyph sheet is arithmetic on a few million texels,
# done while the game waits for its frame: optimised in every build type.
set_source_files_properties("${REPO}/src/pc/text/sharp_text.cpp" PROPERTIES
    COMPILE_OPTIONS "-O3")

# The generated stubs are linked only into `forecastchannel`;
# `forecastchannel_nostubs` is the same program without them, which
# pc/tools/gen_stubs.py links to get the list of undefined symbols.
set(PC_STUBS_FILE "${REPO}/src/pc/sdk/stubs_generated.cpp")
list(REMOVE_ITEM PC_SDK_SOURCES "${PC_STUBS_FILE}")

add_library(pc_backend OBJECT
    ${PC_SDK_SOURCES} ${PC_LIBC_SOURCES} ${PC_CORE_SOURCES}
    ${PC_ENDIAN_SOURCES} ${PC_GX_SOURCES} ${PC_AUDIO_SOURCES} ${PC_NEWS_SOURCES} ${PC_TEXT_SOURCES})
news_backend_options(pc_backend)
target_link_libraries(pc_backend PUBLIC ${PC_HOST_LIBS})

# Definitions the DOL's linker dead-stripped but gcc needs (vtable anchors,
# static members). They include the decompiled headers, so they are built with
# the same lenient flags as the decompiled code.
file(GLOB PC_DEADSTRIPPED_SOURCES CONFIGURE_DEPENDS "${REPO}/src/pc/deadstripped/*.cpp")
add_library(pc_deadstripped OBJECT ${PC_DEADSTRIPPED_SOURCES})
target_compile_options(pc_deadstripped PRIVATE ${NEWS_DECOMP_FLAGS})

set(PC_OBJECT_LIBS pc_backend pc_deadstripped ${NEWS_LIBRARIES})

function(news_executable name)
    add_executable(${name} ${ARGN})
    foreach(lib IN LISTS PC_OBJECT_LIBS)
        target_sources(${name} PRIVATE $<TARGET_OBJECTS:${lib}>)
    endforeach()
    target_link_libraries(${name} PRIVATE ${PC_HOST_LIBS} m)
    if(WIN32)
        # Standalone executable for the user: no MinGW runtime DLLs to ship.
        target_link_options(${name} PRIVATE -static-libgcc -static-libstdc++)
    elseif(EMSCRIPTEN)
        # A web page per program (docs/web_port.md): the shell (touch, sizing),
        # the program's arguments (pre-js) and its data (PC_WEB_DATA, which
        # web/build.sh fills from the WADs). The game's main() runs on a pthread
        # so that its blocking loop (VIWaitForRetrace) can wait.
        set_target_properties(${name} PROPERTIES SUFFIX ".html")
        # The page's title, description, icons and text for search engines (web/site/<site>/).
        set(PC_WEB_SITE forecast)
        file(READ "${PC_WEB_DIR}/shell.html" PC_WEB_SHELL)
        file(READ "${PC_WEB_DIR}/site/${PC_WEB_SITE}/head.html" PC_WEB_SEO_HEAD)
        file(READ "${PC_WEB_DIR}/site/${PC_WEB_SITE}/body.html" PC_WEB_SEO_BODY)
        string(REPLACE "<!--SEO_HEAD-->" "${PC_WEB_SEO_HEAD}" PC_WEB_SHELL "${PC_WEB_SHELL}")
        string(REPLACE "<!--SEO_BODY-->" "${PC_WEB_SEO_BODY}" PC_WEB_SHELL "${PC_WEB_SHELL}")
        file(WRITE "${CMAKE_BINARY_DIR}/shell-${name}.html" "${PC_WEB_SHELL}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${PC_WEB_DIR}/shell.html" "${PC_WEB_DIR}/site/${PC_WEB_SITE}/head.html" "${PC_WEB_DIR}/site/${PC_WEB_SITE}/body.html")
        target_link_options(${name} PRIVATE
            "SHELL:--shell-file \"${CMAKE_BINARY_DIR}/shell-${name}.html\""
            "SHELL:--pre-js \"${PC_WEB_DIR}/region.js\""
            "SHELL:--pre-js \"${PC_WEB_DIR}/twist.js\""
            "SHELL:--pre-js \"${PC_WEB_DIR}/args-${name}.js\""
            -sPROXY_TO_PTHREAD=1 -sPTHREAD_POOL_SIZE=8 -sOFFSCREEN_FRAMEBUFFER=1
            -sINITIAL_MEMORY=268435456 -sALLOW_MEMORY_GROWTH=1 -sMAXIMUM_MEMORY=1073741824
            -sSTACK_SIZE=2097152 -sEXPORTED_RUNTIME_METHODS=FS,callMain,ENV
            -sENVIRONMENT=web,worker)
        if(PC_WEB_DATA)
            target_link_options(${name} PRIVATE "SHELL:--preload-file \"${PC_WEB_DATA}@/data\"")
        endif()
    else()
        # Keep the game's operator new/delete to ourselves (see the file).
        target_link_options(${name} PRIVATE
            "-Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/cmake/private_symbols.ver")
        set_target_properties(${name} PROPERTIES
            LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/private_symbols.ver")
    endif()
    set_target_properties(${name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
endfunction()

if(NOT EXISTS "${PC_STUBS_FILE}")
    file(WRITE "${PC_STUBS_FILE}"
        "// Generated by pc/tools/gen_stubs.py. Do not edit.\n")
endif()
add_library(pc_stubs OBJECT "${PC_STUBS_FILE}")
news_backend_options(pc_stubs)

news_executable(forecastchannel $<TARGET_OBJECTS:pc_stubs>)

news_executable(forecastchannel_nostubs)
set_target_properties(forecastchannel_nostubs PROPERTIES EXCLUDE_FROM_ALL ON)
# Print mangled names and do not stop at the first few undefined symbols.
target_link_options(forecastchannel_nostubs PRIVATE -Wl,--no-demangle)
