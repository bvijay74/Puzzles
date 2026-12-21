# Puzzles

Puzzle solvers and games.

| Folder | Contents |
| --- | --- |
| `SudokuSolver/` | the `SudokuAlgorithm` C++ library, console programs, tests, and the SnapSudoku game |

## SudokuSolver

The `SudokuAlgorithm` library's solver applies these techniques to solve the puzzle,
1. Visible singles
2. Hidden singles
3. Visible subset (pair, triple, quad)
4. Hidden subset (pair, triple, quad)
5. Intersection removal or pointing pair
6. X Wing

C++ classes that represent the puzzle components are implemented - **Grid, Cell, Row, Column, Block**

The **Cell** objects contain the solved number or a **Marking** object which represent the candidates for the cell.

Each cell is cross referenced by **Row, Column** and **Block** objects that contain the cell. The  **Row** object maintains the reference to the **Column** and **Block** objects that intersect the row, and similarly the **Column** and **Block** objects maintain reference to their intersections.

The Sudoku puzzle solving techniques are applied on each segment (row, column or block) which is not filled to solve the number or reduce the candidates. If a number is solved in a cell or if the candidates are reduced, row, column and blocks that refer it get updated. The process continues until all the cells are filled or if no further solution to reduce the candidates is possible.

The algorithm is validated by testing the 50 puzzles in [Project Euler ](https://projecteuler.net/problem=96)

### Building with make (macOS / VS Code)

Run the build commands from `SudokuSolver/`.

The Makefile builds the library and console programs with Homebrew LLVM's clang++ and libc++ (`brew install llvm`) when it is installed, and with Apple clang otherwise (`make LLVM_PREFIX=` forces Apple clang). The code sticks to the C++23 features Apple's libc++ provides, because the CMake build of the Qt game uses Apple clang.

```bash
make                    # debug build into build/debug/
make CONFIG=release     # optimised build into build/release/
make run-solver         # interactive solver
make run-euler PUZZLES=sudoku.txt   # Project Euler #96 puzzle file
make distclean          # remove build/
```

In VS Code, **Terminal → Run Build Task** (⇧⌘B) runs `make: debug`. The **Run and Debug** view has launch configurations for both programs, for the CodeLLDB extension and for the Microsoft C/C++ extension.

### Library API for games (`SudokuAlgorithm/Puzzle.h`)

Besides `Grid`, the library offers board-level helpers that work on a plain `Board` (`std::array<UShort, 81>`, row-major, 0 = empty):

| Function | Purpose |
| --- | --- |
| `FindConflicts`, `IsSolved` | validate a board |
| `CountSolutions`, `SolveByBacktracking` | uniqueness check and brute-force solve |
| `SolveLogically` | run `Grid::Solve` (the human-style techniques above) on a board |
| `Generate(Difficulty, seed)` | new puzzle with a unique solution that `Grid::Solve` can finish |
| `ParseBoard`, `FormatBoard` | 81-character text form |

`Grid` can be constructed from a `Board` and read back with `GetBoard()`. Both constructors take an optional `SolveCallback` (`std::function<void(const Segment&)>`). `Grid::Solve` and `Grid::SolveXWing` call it with each row, column or block in which a step succeeded, and the cells can be inspected with `Segment::GetCell(i)`. `SolveLogically(board, callback)` passes it through. Each `Cell` now gets its row and column from its `Grid`, so grids can be created on several threads at once.

### SnapSudoku

#### Qt version (`SudokuSolver/SnapSudoku/Qt/`)

The Qt version is a Qt 6 Widgets game. On macOS it can scan a puzzle from the camera, a screenshot or an image file by OCR (see below). Its icon is `SudokuSolver/SnapSudoku/Qt/icons/app-icon.png`: the window icon on other platforms, and on macOS the build turns it into `SnapSudoku.icns` (padded to Apple's icon grid) whenever it changes.

<img src="SudokuSolver/docs/snapsudoku-qt-macos.jpg" width="720" alt="SnapSudoku on macOS in dark mode: a puzzle scanned from a picture being played, with the scanned picture shown beside the board">

*SnapSudoku on macOS (dark appearance): playing a puzzle read with Scan, with the scanned picture beside the board for checking.*

- The first launch starts a new puzzle of random difficulty. An unsolved game, with its time, is saved on exit and resumed on the next launch. A game saved by the app under its old name, *Sudoku*, is carried over the first time SnapSudoku runs.

- Toolbar above the board: **New Puzzle** (Easy / Medium / Hard / Enter Your Own Puzzle), **Scan** (macOS only: From Camera… / From Clipboard / From Image File…), **Notes** (switch between numbers and pencil notes), **Erase** (toggle: eraser cursor, every click erases a number or note until Erase is pressed again). Notes and Erase turn blue while active, and Erase is unavailable while Notes is on. **Undo**, **Solve**. While a puzzle you typed in or scanned is being edited, **Start** plays it and **Cancel** goes back to the game you were playing (its moves, undo history and clock); after a scan only those two are shown, plus **Retake** after a camera scan, which opens the camera again.
- **View › Appearance**: *System* (the default, follows the macOS setting), *Light* or *Dark*. The choice is remembered.
- Menus: *Puzzle* (New Puzzle, Enter Your Own Puzzle, Scan Puzzle on macOS, Copy / Paste Puzzle), *Play* (Fill All Candidates, Undo, Erase All, Solve) and *View* (Appearance, and on macOS Scanned Picture).
- **Solve** fades the missing numbers in one after another, in the order the logical solver found them through the `Grid` callback. A click or key press shows them all at once. Undoing a solve puts the puzzle back into play and restarts the clock.
- **Scan Puzzle** (macOS only; Apple Vision, nothing to install) reads a printed puzzle from the camera, from a picture on the clipboard (⌘⇧⌃4 copies part of the screen) or from an image file. Dropping an image file on the window, or **Paste Puzzle** (⌘V) with a picture on the clipboard, scans it too. The puzzle opens in editing mode with the straightened picture beside the board; cells the scanner wasn't sure of are outlined in orange until you change them. Check the numbers, fix any misreads, then press **Start**, **Retake** (camera scans) to take the picture again, or **Cancel** to go back to your game. If nothing can be read, the app says "No puzzle found". The camera window reads the puzzle once it is held still and shows the digits read in a square beside the frame: green when sure, orange when unsure, red when wrong. When all are green a tick shows for a second and the puzzle opens; otherwise it keeps looking. With automatic capture off, **Capture** freezes the picture until you choose **Use Puzzle** or **Retake**; the first time, macOS asks for camera access. Design: [SudokuSolver/docs/OCR-Puzzle-Input.md](SudokuSolver/docs/OCR-Puzzle-Input.md). The scanner is [SudokuScanner](https://github.com/bvijay74/ComputerVision/tree/main/SudokuScanner) in the ComputerVision repo (a Swift package and C++ library, with a sample app for iPhone, iPad and Mac); the build finds it as described below.
- Numbers and notes that clash with a number in the same row, column or block are shown in red. Placing a number never changes other cells' notes.

It is built with CMake against the Qt kit (Apple clang + libc++, the same toolchain Qt was built with), from `SudokuSolver/`:

```bash
cmake -S . -B build/cmake   # finds the newest ~/Qt/<version>/macos; or pass -DCMAKE_PREFIX_PATH=<Qt kit>
cmake --build build/cmake
ctest --test-dir build/cmake
open build/cmake/SnapSudoku/Qt/SnapSudoku.app
```

Scan Puzzle needs the scanner from the ComputerVision repo. CMake looks for it in the submodule `SudokuSolver/External/ComputerVision` (`git submodule update --init`), then in a clone next to this repo (`../ComputerVision`), or wherever `-DSUDOKU_SCANNER_DIR=<ComputerVision>/SudokuScanner/iOS_macOS` points. Without it the game builds without Scan Puzzle.

Or open `SudokuSolver/CMakeLists.txt` in Qt Creator and pick the *Qt 6.x for macOS* kit.

Keys: 1–9 enter a number (or a note in Notes mode), arrows move, Tab / ⇧Tab step through a cell's notes and then to the next / previous cell, Delete / Backspace remove the focused number or note, N toggles Notes, Esc also leaves Erase mode, ⌘Z undo. Pressing ⇧ on its own, or double-clicking a cell, turns a cell's only pencil note into its number, and a number back into a note.

`ctest --test-dir build/cmake` runs the library tests and the headless GUI tests (`SudokuSolver/SnapSudoku/Qt/Tests/GuiTests.cpp`).

## License

The code is licensed under the **GNU General Public License v3.0 only** (`GPL-3.0-only`); see [LICENSE](LICENSE). Each source file starts with an SPDX notice. Versions published before this change remain under the Apache License 2.0.

- **Exception for the scanner:** Scan Puzzle on macOS uses [SudokuScanner](https://github.com/bvijay74/ComputerVision/tree/main/SudokuScanner), which is under the PolyForm Noncommercial License 1.0.0 (noncommercial use only). An additional permission under GPL section 7, in [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md), allows this code to be combined with it. A build that includes the scanner can be shared for noncommercial purposes; for any other use, build without the scanner (Scan Puzzle is then left out) or get a commercial licence for it.
- The *SnapSudoku* name and its icon (`SudokuSolver/SnapSudoku/Qt/icons/app-icon.png` and the `SnapSudoku.icns` made from it) are **not** covered by the GPL: all rights reserved. A fork must use its own name and icon.
- The Qt version uses the Qt libraries under the GNU LGPL v3.
