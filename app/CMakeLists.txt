cmake_minimum_required(VERSION 3.25)
project(Nighthawk VERSION 1.5.0 LANGUAGES CXX)

# ── C++ Standard ──────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_path(MUPDF_INCLUDE_DIR NAMES mupdf/fitz.h REQUIRED)
    find_library(MUPDF_LIBRARY NAMES mupdf REQUIRED)

    add_executable(nighthawk-render
        linux/RenderPage.cpp
        src/render/ColorFilter.cpp
    )
    target_include_directories(nighthawk-render PRIVATE "${MUPDF_INCLUDE_DIR}")
    target_link_libraries(nighthawk-render PRIVATE "${MUPDF_LIBRARY}")
    return()
endif()

if(NOT WIN32)
    message(FATAL_ERROR "Nighthawk currently builds on Windows and Linux.")
endif()


# ── Static CRT (single exe, no MSVC redist) ───────────────────────────────────
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# ── Compiler / Linker Flags (MSVC) ────────────────────────────────────────────
if(MSVC)
    # Performance
    add_compile_options(
        $<$<CONFIG:Release>:/O2>
        $<$<CONFIG:Release>:/GL>
        $<$<CONFIG:Release>:/Gw>
        $<$<CONFIG:Release>:/Gy>
        /Zi                    # Always produce PDB
    )
    add_link_options(
        $<$<CONFIG:Release>:/LTCG>
        $<$<CONFIG:Release>:/OPT:REF>
        $<$<CONFIG:Release>:/OPT:ICF>
        /DEBUG:FULL
    )

    # Security & conformance
    add_compile_options(
        /GS                    # Buffer security check
        /guard:cf              # Control-flow guard
        /W4                    # Warning level 4
        /WX-                   # Warnings not errors (scaffold phase)
        /permissive-           # Standards conformance
        /Zc:__cplusplus        # Correct __cplusplus macro
        /Zc:preprocessor       # New preprocessor
        /EHsc                  # C++ exceptions (UI layer only)
        /utf-8                 # UTF-8 source files
    )

    # Suppress specific noisy warnings in 3rd-party headers
    add_compile_options(/wd4100 /wd4201 /wd4324)

    # Note: embedded manifest is handled via VS_APPLICATION_MANIFEST property below
endif()

# ── vcpkg packages ────────────────────────────────────────────────────────────
find_package(nlohmann_json CONFIG REQUIRED)
set(ZLIB_USE_STATIC_LIBS ON)
# Resolve the compression targets referenced by vcpkg's static FreeType build.
find_package(BZip2 REQUIRED)
find_package(PNG REQUIRED)
find_package(unofficial-libmupdf CONFIG REQUIRED)

# ── Source collection ─────────────────────────────────────────────────────────
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS
    "src/*.cpp"
)

# Resource file
set(RESOURCES res/nighthawk.rc)

# ── Executable ────────────────────────────────────────────────────────────────
add_executable(Nighthawk WIN32 ${SOURCES} ${RESOURCES})

target_include_directories(Nighthawk PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/app
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/render
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pdf
    ${CMAKE_CURRENT_SOURCE_DIR}/src/thread
    ${CMAKE_CURRENT_SOURCE_DIR}/src/utils
)

# ── System Libraries ──────────────────────────────────────────────────────────
target_link_libraries(Nighthawk PRIVATE
    nlohmann_json::nlohmann_json

    # Direct2D / DirectWrite / DXGI
    d2d1
    dwrite
    dxgi
    d3d11
    windowscodecs

    # Shell / UI
    dwmapi
    uxtheme
    comctl32
    shlwapi
    shell32
    ole32
    oleaut32
    comdlg32

    # Win32 core
    user32
    gdi32
    kernel32

    unofficial::libmupdf::libmupdf
)

# ── Preprocessor definitions ──────────────────────────────────────────────────
target_compile_definitions(Nighthawk PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    NTDDI_VERSION=NTDDI_WIN10_19H1   # Windows 10 1903+
    _WIN32_WINNT=0x0A00
    $<$<CONFIG:Debug>:NIGHTHAWK_DEBUG>
    $<$<CONFIG:Release>:NIGHTHAWK_RELEASE>
    NIGHTHAWK_HAVE_MUPDF=1
)

# ── Output naming ─────────────────────────────────────────────────────────────
set_target_properties(Nighthawk PROPERTIES
    OUTPUT_NAME "Nighthawk"
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)

# ── Embedded manifest (proper CMake way for VS generator) ────────────────────
set_target_properties(Nighthawk PROPERTIES
    VS_APPLICATION_MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/res/nighthawk.manifest"
)
