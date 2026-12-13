// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Cell.cpp
//  SudokuAlgorithm
//

#include <stdexcept>

#include "Cell.h"

namespace SudokuAlgorithm {
    // Each cell is told its position by the owning Grid, so any number of
    // grids can be created independently (and on different threads).
    Cell::Cell(UShort row, UShort column) : row_(row), column_(column) {
        if (row >= GRID_WIDTH || column >= GRID_WIDTH) {
            throw std::out_of_range("Cell");
        }
    }
}
