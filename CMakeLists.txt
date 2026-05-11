cmake_minimum_required(VERSION 3.24)

project(GlassTicTacToe VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

set(RAYLIB_VERSION 5.5)
FetchContent_Declare(
    raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz
)

set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(raylib)

add_executable(glass_tictactoe
    src/main.cpp
)

target_link_libraries(glass_tictactoe PRIVATE raylib)

if (MSVC)
    target_compile_options(glass_tictactoe PRIVATE /W4 /permissive-)
else()
    target_compile_options(glass_tictactoe PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers)
endif()
