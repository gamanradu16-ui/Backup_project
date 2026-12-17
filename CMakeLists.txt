# Minimum CMake version this file needs
cmake_minimum_required(VERSION 3.20)

# Project name and language
project(teddy LANGUAGES CXX)

# Use C++20, and don't silently fall back to an older standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine, as a library. Both the tool and (later) the tests use it.
add_library(backup_engine Back_up_project/backup_engine.cpp)

# Where to find backup_engine.h. PUBLIC means anything that links
# this library gets the same include folder.
target_include_directories(backup_engine PUBLIC Back_up_project)

# The tool itself: main.cpp plus the engine library
add_executable(teddy Back_up_project/main.cpp)
target_link_libraries(teddy PRIVATE backup_engine)


# --- Tests ---
include(FetchContent)

# Download Catch2 (the testing library) from GitHub
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG        v3.7.1
)
FetchContent_MakeAvailable(Catch2)

# The test program: your test file + the engine + Catch2 (which supplies main)
add_executable(teddy_tests tests/test_backup.cpp)
target_link_libraries(teddy_tests PRIVATE backup_engine Catch2::Catch2WithMain)