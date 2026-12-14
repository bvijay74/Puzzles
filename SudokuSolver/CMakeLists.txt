# CMake build for SudokuSolver: the SudokuAlgorithm library, the console
# programs, library tests and (when Qt 6 is found) SnapSudoku's Qt version.
# The SwiftUI and WinUI versions in SnapSudoku/ use their own platform builds.
#
#   cmake -S . -B build/cmake   # finds the newest ~/Qt/<version>/macos; or pass -DCMAKE_PREFIX_PATH=<Qt kit>
#   cmake --build build/cmake
#   ctest --test-dir build/cmake
#
# Qt is built against Apple's toolchain, so this build uses the default
# (Apple) clang and libc++. The library therefore sticks to the C++23
# features that Apple's libc++ provides.

cmake_minimum_required(VERSION 3.21)

project(SudokuSolver VERSION 1.0 LANGUAGES CXX)

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    # std::print needs a recent libc++ (matches the Xcode projects)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 15.6 CACHE STRING "Minimum macOS version" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    # SnapSudoku's puzzle scanner (Apple Vision) is Objective-C++
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 23)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
endif()
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SUDOKU_BUILD_GUI "Build the Qt version of SnapSudoku (needs Qt 6 Widgets)" ON)
option(SUDOKU_BUILD_TESTS "Build the library tests" ON)

# --- SudokuAlgorithm library ---------------------------------------------------
add_library(SudokuAlgorithm STATIC
    SudokuAlgorithm/Block.cpp
    SudokuAlgorithm/Cell.cpp
    SudokuAlgorithm/Column.cpp
    SudokuAlgorithm/Grid.cpp
    SudokuAlgorithm/Marking.cpp
    SudokuAlgorithm/Puzzle.cpp
    SudokuAlgorithm/Row.cpp
    SudokuAlgorithm/Segment.cpp
)
add_library(SudokuAlgorithm::SudokuAlgorithm ALIAS SudokuAlgorithm)
target_include_directories(SudokuAlgorithm PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/SudokuAlgorithm)
target_compile_features(SudokuAlgorithm PUBLIC cxx_std_23)
if(NOT MSVC)
    target_compile_options(SudokuAlgorithm PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(MINGW)
    # libstdc++ (GCC 14/15) keeps std::print's Windows console support in a
    # separate library; without it every program using <print> fails to link.
    target_link_libraries(SudokuAlgorithm PUBLIC stdc++exp)
endif()

# --- Console programs --------------------------------------------------------------
add_executable(SudokuSolver SudokuSolver/SudokuSolver.cpp)
target_link_libraries(SudokuSolver PRIVATE SudokuAlgorithm::SudokuAlgorithm)

add_executable(SudokuEulerProject SudokuEulerProject/SudokuEulerProject.cpp)
target_link_libraries(SudokuEulerProject PRIVATE SudokuAlgorithm::SudokuAlgorithm)

# --- Tests ---------------------------------------------------------------------------
if(SUDOKU_BUILD_TESTS)
    enable_testing()
    add_executable(PuzzleTests Tests/PuzzleTests.cpp)
    target_link_libraries(PuzzleTests PRIVATE SudokuAlgorithm::SudokuAlgorithm)
    add_test(NAME PuzzleTests COMMAND PuzzleTests)
endif()

# --- Qt GUI ----------------------------------------------------------------------------
if(SUDOKU_BUILD_GUI)
    # Multimedia (the camera for Scan Puzzle) is optional
    find_package(Qt6 6.5 QUIET COMPONENTS Widgets Concurrent Svg OPTIONAL_COMPONENTS Multimedia)
    if(NOT Qt6_FOUND AND APPLE)
        # Fall back to the newest kit from the Qt online installer (~/Qt/<version>/macos),
        # so the build survives Qt upgrades that remove the previously used version.
        file(GLOB _qt_kits LIST_DIRECTORIES true "$ENV{HOME}/Qt/[0-9]*/macos")
        if(_qt_kits)
            list(SORT _qt_kits COMPARE NATURAL ORDER DESCENDING)
            list(GET _qt_kits 0 _qt_kit)
            message(STATUS "Using Qt kit ${_qt_kit}")
            unset(Qt6_DIR CACHE)
            find_package(Qt6 6.5 QUIET COMPONENTS Widgets Concurrent Svg OPTIONAL_COMPONENTS Multimedia
                         PATHS "${_qt_kit}" NO_DEFAULT_PATH)
        endif()
    endif()
    if(Qt6_FOUND)
        add_subdirectory(SnapSudoku/Qt)
    else()
        message(STATUS "Qt 6 not found: skipping SnapSudoku (Qt). Pass -DCMAKE_PREFIX_PATH=<Qt>/<version>/macos to build it.")
    endif()
endif()
