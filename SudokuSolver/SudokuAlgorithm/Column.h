// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Column.h
//  SudokuAlgorithm
//

#ifndef Column_h
#define Column_h

#include <array>
#include <memory>
#include <stdexcept>

#include "SudokuAlgorithm.h"
#include "Segment.h"

namespace SudokuAlgorithm {
	// Column in a Sudoku puzzle grid
    class Column final : public Segment {
    public:
        Column(UShort index) : Segment(index) {
        }
        
		// Add reference to an intersecting row
        void AddRowRef(const std::shared_ptr<Segment>& row) {
            row_refs_[row->GetIndex()] = row;
        }
       
		// Add reference to an intersecting block
        void AddBlockRef(const std::shared_ptr<Segment>& block) {
            if (index_/block_refs_.size() != block->GetIndex()%block_refs_.size()) {
                throw std::invalid_argument("block");
            }
            
            block_refs_[block->GetIndex()/block_refs_.size()] = block;
        }
        
		// Prepare the column for the solution
		void Initialize() override;
		// Solve visible and hidden singles
		[[nodiscard]] bool SolveSingles() override;
		// Solve intersections or pointing pairs
		[[nodiscard]] bool SolveIntersections() override;

    private:
		// References to the rows and blocks that the column intersects
        std::array<std::weak_ptr<Segment>, GRID_WIDTH> row_refs_;
        std::array<std::weak_ptr<Segment>, GRID_WIDTH/BLOCK_WIDTH> block_refs_;
    };
}

#endif /* Column_h */
