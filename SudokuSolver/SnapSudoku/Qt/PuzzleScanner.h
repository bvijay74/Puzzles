// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  PuzzleScanner.h
//  SnapSudoku (Qt)
//
//  Reads a printed Sudoku from a picture (photo, screenshot, image file or
//  camera frame): finds the grid, straightens it, and reads the digit in
//  each cell. On macOS this uses Apple Vision and Core Image
//  (PuzzleScanner.mm); elsewhere there is no OCR engine yet, the functions
//  find nothing (PuzzleScanner_stub.cpp) and the app hides Scan Puzzle.
//

#pragma once

#include <QImage>
#include <QPolygonF>

#include <array>
#include <optional>

#include "Puzzle.h"

namespace PuzzleScanner {

#ifdef SUDOKU_HAVE_SCANNER
    inline constexpr bool kAvailable = true;
#else
    inline constexpr bool kAvailable = false;
#endif

    // A cell whose confidence is below this is outlined for the player to check
    inline constexpr float kUncertain = 0.5f;

    struct ScanResult {
        SudokuAlgorithm::Board board{};        // digits read, 0 = empty
        std::array<float, NUM_GRID_CELLS> confidence{};   // per cell, 0..1; empty cells are 1
        QImage gridImage;                      // the straightened grid, shown for comparison
    };

    // Read the puzzle in the picture. nullopt: no puzzle found (fewer than 10 digits read).
    // Slow (up to a second or two): call it off the UI thread.
    std::optional<ScanResult> scanPuzzle(const QImage& image);

    // Just find the grid: its corners in image pixels, clockwise from the top left.
    // Quick enough for camera preview frames; used for auto-capture.
    std::optional<QPolygonF> findGrid(const QImage& image);
}
