// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  SudokuAlgorithm.h
//  SudokuAlgorithm
//

#ifndef SudokuAlgorithm_h
#define SudokuAlgorithm_h

#include <array>
#include <functional>

using UShort = unsigned short;

constexpr UShort NUM_BASE = 9;
constexpr UShort GRID_WIDTH = 9;
constexpr UShort BLOCK_WIDTH = 3;
constexpr UShort NUM_GRID_CELLS = (GRID_WIDTH*GRID_WIDTH);

namespace SudokuAlgorithm {
    // Plain value representation of a puzzle: cells in row-major order,
    // 0 for an empty cell and 1..9 for a filled one.
    using Board = std::array<UShort, NUM_GRID_CELLS>;

    class Segment;

    // Optional callback for Grid: Grid::Solve and Grid::SolveXWing call it with
    // each segment (row, column or block) in which a solving step succeeded,
    // i.e. numbers were filled in or candidates were eliminated.
    using SolveCallback = std::function<void(const Segment&)>;
}

#endif /* SudokuAlgorithm_h */
