// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Row.h
//  SudokuAlgorithm
//

#ifndef Row_h
#define Row_h

#include <array>
#include <memory>
#include <stdexcept>

#include "SudokuAlgorithm.h"
#include "Segment.h"

namespace SudokuAlgorithm {
	// Row in a Sudoku puzzle grid
    class Row final : public Segment {
    public:
        Row(UShort index) : Segment(index) {
        }
        
        ~Row() = default;
        
		// Add reference to an intersecting column
        void AddColumnRef(const std::shared_ptr<Segment>& column) {
            column_refs_[column->GetIndex()] = column;
        }
        
		// Add reference to an intersecting block
        void AddBlockRef(const std::shared_ptr<Segment>& block) {
            if (index_/block_refs_.size() != block->GetIndex()/block_refs_.size()) {
                throw std::invalid_argument("block");
            }
            
            block_refs_[block->GetIndex()%block_refs_.size()] = block;
        }
        
		// Prepare the row for the solution
		void Initialize() override;
		// Solve visible and hidden singles
		[[nodiscard]] bool SolveSingles() override;
		// Solve intersections or pointing pairs
		[[nodiscard]] bool SolveIntersections() override;

    private:
		// References to the columns and blocks that the row intersects
        std::array<std::weak_ptr<Segment>, GRID_WIDTH> column_refs_;
        std::array<std::weak_ptr<Segment>, GRID_WIDTH/BLOCK_WIDTH> block_refs_;
    };
}

#endif /* Row_h */
