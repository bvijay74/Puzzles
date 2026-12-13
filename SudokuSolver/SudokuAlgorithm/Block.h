// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Block.h
//  SudokuAlgorithm
//

#ifndef Block_h
#define Block_h

#include <array>
#include <memory>
#include <stdexcept>

#include "SudokuAlgorithm.h"
#include "Segment.h"

namespace SudokuAlgorithm {
	// Block in a Sudoku puzzle grid
    class Block final : public Segment {
    public:
        Block(UShort index) : Segment(index) {
        }
        
		// Add reference to an intersecting row
        void AddRowRef(const std::shared_ptr<Segment>& row) {
            if (index_/row_refs_.size() != row->GetIndex()/row_refs_.size()) {
                throw std::invalid_argument("row");
            }
            
            row_refs_[row->GetIndex()%row_refs_.size()] = row;
        }
        
		// Add reference to an intersecting column
        void AddColumnRef(const std::shared_ptr<Segment>& column) {
            if (index_%column_refs_.size() != column->GetIndex()/column_refs_.size()) {
                throw std::invalid_argument("column");
            }
            
            column_refs_[column->GetIndex()%column_refs_.size()] = column;
        }
        
		// Prepare the block for the solution
		void Initialize() override;
		// Solve visible and hidden singles
		[[nodiscard]] bool SolveSingles() override;
		// Solve intersections or pointing pairs
		[[nodiscard]] bool SolveIntersections() override;

    private:
		// References to the rows and columns that the block intersects
        std::array<std::weak_ptr<Segment>, (GRID_WIDTH/BLOCK_WIDTH)> row_refs_;
        std::array<std::weak_ptr<Segment>, (GRID_WIDTH/BLOCK_WIDTH)> column_refs_;
    };
}

#endif /* Block_h */
