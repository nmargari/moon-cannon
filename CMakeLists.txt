cmake_minimum_required(VERSION 3.16)
project(moon_cannon CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(moon_cannon
    src/main.cpp
    src/Game.cpp
    src/Physics.cpp
)

# Prefer a raylib already installed on the system (e.g. via package manager,
# or `make install` from source) -- this is the common case on Linux/macOS.
find_package(raylib QUIET)

if(raylib_FOUND)
    target_link_libraries(moon_cannon PRIVATE raylib)
else()
    # Fall back to pkg-config, which is how raylib is registered on many
    # Linux distros even without a CMake package config.
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(RAYLIB QUIET raylib)
    endif()

    if(RAYLIB_FOUND)
        target_include_directories(moon_cannon PRIVATE ${RAYLIB_INCLUDE_DIRS})
        target_link_directories(moon_cannon PRIVATE ${RAYLIB_LIBRARY_DIRS})
        target_link_libraries(moon_cannon PRIVATE ${RAYLIB_LIBRARIES})
    else()
        message(FATAL_ERROR
            "raylib was not found via find_package(raylib) or pkg-config.\n"
            "Install raylib (e.g. your package manager's 'raylib'/'libraylib-dev',\n"
            "or build+install from https://github.com/raysan5/raylib), then re-run cmake.")
    endif()
endif()

if(APPLE)
    target_link_libraries(moon_cannon PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()
# Linux: no extra libs listed here on purpose -- a raylib installed as a
# shared library (the common case via a package manager or `make install`)
# already carries its own dependencies (X11/Wayland, GL, pthread, ...).
# If you built a *static* raylib and see undefined-reference link errors,
# add: target_link_libraries(moon_cannon PRIVATE m pthread dl X11)
