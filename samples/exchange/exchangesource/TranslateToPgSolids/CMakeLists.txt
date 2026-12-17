# CMake build for the TranslateToPgSolids sample on Windows, Linux and macOS.
#
# Only two locations are needed: the HOOPS Exchange and Polygonica installations.
# They default to the HEXCHANGE_INSTALL_DIR and POLYGONICA_DIR environment variables,
# or can be set when configuring:
#
#   cmake -B build -DHEXCHANGE_INSTALL_DIR=/path/to/HOOPS_Exchange -DPOLYGONICA_DIR=/path/to/Polygonica
#   cmake --build build
#
# The bridge header is found relative to this file, in the include folder of this repository.

cmake_minimum_required(VERSION 3.16)

project(TranslateToPgSolids LANGUAGES CXX)
if(APPLE)
    enable_language(OBJCXX)
endif()

# ---- Locations --------------------------------------------------------------------------------

set(HEXCHANGE_INSTALL_DIR "$ENV{HEXCHANGE_INSTALL_DIR}" CACHE PATH "HOOPS Exchange installation folder")
set(POLYGONICA_DIR "$ENV{POLYGONICA_DIR}" CACHE PATH "Polygonica installation folder")

foreach(dir HEXCHANGE_INSTALL_DIR POLYGONICA_DIR)
    if(NOT EXISTS "${${dir}}/include")
        message(FATAL_ERROR "${dir} is not set to a valid installation folder (\"${${dir}}\"). "
                            "Set the environment variable or pass -D${dir}=<path>.")
    endif()
endforeach()

get_filename_component(BRIDGE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)

# Single-configuration generators (makefiles, Ninja): default to Debug, like the makefiles
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Polygonica library folder ----------------------------------------------------------------
# lib/<platform>/<flavour>, where the flavour is ddd_ for Debug and dod_ for Release

if(WIN32)
    # msoft14 is the folder the Visual Studio project uses and was tested with toolset v143
    set(PG_MSVC_FOLDER "msoft14" CACHE STRING "Polygonica Windows library folder (msoft14 or msoft143)")
    set(PG_PLATFORM "amd/winxp64/${PG_MSVC_FOLDER}")
elseif(APPLE)
    if(CMAKE_OSX_ARCHITECTURES MATCHES ";")
        set(PG_PLATFORM "apple/osx/universal2")
    elseif(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64"
           OR (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64"))
        set(PG_PLATFORM "apple/osx/clang")
    else()
        set(PG_PLATFORM "apple/osx/arm64")
    endif()
else()
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
        set(PG_PLATFORM "arm64/linux/gcc1220")
    else()
        set(PG_PLATFORM "x64/linux/gcc")
    endif()
endif()

set(PG_LIB_DIR "${POLYGONICA_DIR}/lib/${PG_PLATFORM}/$<IF:$<CONFIG:Debug>,ddd_,dod_>")

# The sample uses the Polygonica library with rendering
if(WIN32)
    set(PG_LIB_FILE "${PG_LIB_DIR}/pgogl.lib")
else()
    set(PG_LIB_FILE "${PG_LIB_DIR}/libpgogl.a")
endif()

# ---- Sources ------------------------------------------------------------------------------------

set(SOURCES TranslateToPgSolids.cpp pgwindow/WindowFactory.cpp)
if(WIN32)
    list(APPEND SOURCES pgwindow/WindowsWindow.cpp)
elseif(APPLE)
    list(APPEND SOURCES pgwindow/CocoaWindow.mm)
    set_source_files_properties(pgwindow/CocoaWindow.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
else()
    list(APPEND SOURCES pgwindow/X11Window.cpp)
endif()

add_executable(TranslateToPgSolids ${SOURCES})

target_include_directories(TranslateToPgSolids PRIVATE
    "${POLYGONICA_DIR}/include"
    "${HEXCHANGE_INSTALL_DIR}/include"
    "${BRIDGE_ROOT}/include")

# ---- Platform settings --------------------------------------------------------------------------

if(WIN32)
    target_compile_definitions(TranslateToPgSolids PRIVATE UNICODE _UNICODE _CONSOLE)
    target_link_libraries(TranslateToPgSolids PRIVATE "${PG_LIB_FILE}" opengl32 gdi32 user32)
elseif(APPLE)
    target_compile_definitions(TranslateToPgSolids PRIVATE GL_SILENCE_DEPRECATION)
    target_link_libraries(TranslateToPgSolids PRIVATE "${PG_LIB_FILE}"
        "-framework Cocoa" "-framework OpenGL" "-framework QuartzCore"
        "-framework CoreFoundation" "-framework IOKit")
else()
    target_link_libraries(TranslateToPgSolids PRIVATE "${PG_LIB_FILE}" X11 Xft fontconfig GL m dl pthread)
endif()

# Visual Studio: start the sample with the micro engine sample file when debugging
if(MSVC)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT TranslateToPgSolids)
    set_target_properties(TranslateToPgSolids PROPERTIES
        VS_DEBUGGER_COMMAND_ARGUMENTS
        "\"${HEXCHANGE_INSTALL_DIR}/samples/data/catiaV5/CV5_Micro_engine/_micro engine.CATProduct\"")
endif()
