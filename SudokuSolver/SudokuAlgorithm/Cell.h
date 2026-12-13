// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Cell.h
//  SudokuAlgorithm
//

#ifndef Cell_h
#define Cell_h

#include "SudokuAlgorithm.h"
#include "Marking.h"

namespace SudokuAlgorithm {
	// Defines the cell in the Sudoku puzzle grid
    class Cell final {
    public:
        Cell(UShort row, UShort column);
        Cell(const Cell&) = delete; // cell cannot be copied
        
		// Assign number to the cell
        Cell& operator= (UShort num) {
            number_ = num;
			if (num == 0) {
				empty_ = true;
			} else {
				empty_ = false;
				marking_.EraseAll();
			}
            return *this;
        }

        [[nodiscard]] UShort GetRow() const {
            return row_;
        }

        [[nodiscard]] UShort GetColumn() const {
            return column_;
        }

        [[nodiscard]] UShort GetNumber () const {
            return number_;
        }

        [[nodiscard]] bool IsEmpty() const {
            return empty_;
        }
        
        Marking& GetMarking() {
            return marking_;
        }
        
    private:
        UShort row_;
        UShort column_;
        UShort number_ = 0;
        bool empty_ = true;
        Marking marking_;
    };
}

#endif /* Cell_h */
