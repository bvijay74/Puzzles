// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  PuzzleScanner_stub.cpp
//  SnapSudoku (Qt)
//
//  Platforms without an OCR engine: nothing is ever found, and the app
//  hides Scan Puzzle (PuzzleScanner::kAvailable is false).
//

#include "PuzzleScanner.h"

namespace PuzzleScanner {
    std::optional<ScanResult> scanPuzzle(const QImage&) {
        return std::nullopt;
    }

    std::optional<QPolygonF> findGrid(const QImage&) {
        return std::nullopt;
    }
}
