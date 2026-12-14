# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

All code lives in `SudokuSolver/`; run build commands from there. C++23, macOS-first.

## Build and test

Two independent build systems, with different toolchains:

**CMake** (library, console programs, tests, and the Qt GUI). Uses Apple clang + libc++, because Qt is built with that toolchain:

```bash
cmake -S . -B build/cmake     # auto-finds newest ~/Qt/<ver>/macos, or pass -DCMAKE_PREFIX_PATH=<Qt kit>
cmake --build build/cmake
ctest --test-dir build/cmake  # PuzzleTests (library) + GuiTests (Qt, headless)
ctest --test-dir build/cmake -R PuzzleTests --output-on-failure   # one test executable
QT_QPA_PLATFORM=offscreen build/cmake/SnapSudoku/Qt/GuiTests windowSavesAndRestores  # one Qt Test function
open build/cmake/SnapSudoku/Qt/SnapSudoku.app
```

Options: `-DSUDOKU_BUILD_GUI=OFF`, `-DSUDOKU_BUILD_TESTS=OFF`. If Qt 6 isn't found, the GUI is skipped silently.

**Makefile** (library + console programs only, no tests or GUI). Prefers Homebrew LLVM's clang++/libc++ when installed (`LLVM_PREFIX=` to force system clang):

```bash
make                      # debug -> build/debug/
make CONFIG=release
make run-solver
make run-euler PUZZLES=sudoku.txt   # Project Euler #96 file, not in the repo
```

Because the CMake/GUI build uses Apple's libc++, library code must stick to C++23 features Apple's libc++ provides (e.g. no `std::views::enumerate`). Deployment target is macOS 15.6 (needed for `std::print`).

The Xcode workspace (`SudokuSolver.xcworkspace`) and Visual Studio solution (`SudokuSolver.sln`) are older and do not include `Puzzle.cpp`; CMake/Makefile are the maintained builds. New library `.cpp` files must be added to `CMakeLists.txt` by hand (the Makefile globs `SudokuAlgorithm/*.cpp`).

Tests are plain executables: `Tests/PuzzleTests.cpp` is a hand-rolled `Check()`-based runner (nonzero exit on failure); `SnapSudoku/Qt/Tests/GuiTests.cpp` uses Qt Test and can save screenshots.

## Architecture

**`SudokuAlgorithm/`** — static library, namespace `SudokuAlgorithm`.

- `Grid` owns 81 `Cell`s plus 9 each of `Row`, `Column`, `Block` (all `shared_ptr`). Segments hold `weak_ptr<Cell>` and cross-reference their intersecting segments, so `Grid` is non-copyable. Each `Cell` holds either a solved number or a `Marking` (candidate set), and gets its row/column from its `Grid` (no global state, so grids can be built on multiple threads).
- `Segment` is the abstract base for row/column/block. Shared techniques (visible/hidden subsets) live in `Segment`; `SolveSingles` and `SolveIntersections` are virtual per segment type. `Grid::Solve` loops the techniques over unfilled segments until solved or stuck; X-Wing is grid-level (`Grid::SolveXWing`). Solving a cell propagates through `UpdateSolvedNumber` to every segment that references it.
- `SolveCallback` (`std::function<void(const Segment&)>`) is called with each segment where a step succeeded; the GUI uses this order to animate the solve.
- `Puzzle.h/.cpp` is a board-level API on `Board` (`std::array<UShort, 81>`, row-major, 0 = empty): conflict checking, backtracking `CountSolutions`/`SolveByBacktracking`, `SolveLogically` (wraps `Grid`), `Generate(Difficulty, seed)` (unique puzzles that `Grid::Solve` can finish), and `ParseBoard`/`FormatBoard` (81-char text).

**Console programs:** `SudokuSolver/SudokuSolver.cpp` (interactive) and `SudokuEulerProject/SudokuEulerProject.cpp` (batch-solves the Euler #96 file, used to validate the solver).

**`SnapSudoku/`** — the SnapSudoku game, one folder per UI toolkit. Only `Qt/` exists so far; native `SwiftUI/` (Apple) and `WinUI/` (Windows) versions for the app stores are planned and will use their own build systems, sharing `SudokuAlgorithm/`. The Qt version is a portfolio piece and proof of concept.

**`SnapSudoku/Qt/`** — Qt 6 Widgets version (`SnapSudoku.app`; icon source `icons/app-icon.png`, which `icons/make-icns.sh` turns into the bundle's `.icns` at build time). CMake targets: the app `SnapSudokuQt` (output name `SnapSudoku`) and `GuiTests` both link `SnapSudokuQtCore`, which holds everything except `main.cpp`.
- `GameModel` (QObject) holds game state: Playing vs Editing mode, numbers, notes, undo history, conflicts; emits `changed()`/`solved()`. `finishEditing` validates user-entered puzzles (conflicts, no solution, multiple solutions).
- `MainWindow` builds toolbar and menus, runs `Generate` off the UI thread with `QtConcurrent` + `QFutureWatcher`, and saves/resumes the unfinished game with `QSettings`.
- `BoardWidget` handles painting and input; `BoardGeometry`/`BoardStyle` hold layout and colours; `RevealAnimation` fades in solved cells in callback order; icons are SVG Qt resources.

Behaviour the GUI tests enforce: placing a number never clears other cells' notes; Erase is a sticky toggle; undoing a Solve returns to play and restarts the clock. The root `README.md` (one level above `SudokuSolver/`) lists the full key bindings and UI behaviour.

Scan Puzzle (OCR, macOS only) follows `docs/OCR-Puzzle-Input.md`: `PuzzleScanner.mm` (Apple Vision + Core Image, ARC; `PuzzleScanner_stub.cpp` elsewhere, where `PuzzleScanner::kAvailable` is false and the Scan menu, toolbar button and drag and drop are hidden) and `CameraDialog` (Qt Multimedia; built only when `Qt6::Multimedia` is found, `SUDOKU_HAVE_CAMERA`). The bundle's `Info.plist.in` carries `NSCameraUsageDescription`. Scan tests in `GuiTests` `QSKIP` off macOS.

## License

GPL-3.0-only (root `LICENSE`). Every new `.cpp`/`.h`/`.mm` file starts with the same 7-line SPDX notice as the existing files (`// SPDX-License-Identifier: GPL-3.0-only`, then the copyright line with the current year). The SnapSudoku name and icon are all rights reserved, not GPL.
