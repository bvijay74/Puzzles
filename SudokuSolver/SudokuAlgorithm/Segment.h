// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Segment.h
//  SudokuAlgorithm
//

#ifndef Segment_h
#define Segment_h

#include <array>
#include <vector>
#include <memory>

#include "SudokuAlgorithm.h"
#include "Cell.h"

namespace SudokuAlgorithm {
	// Base class for the segment types in the grid - row, column and block
    class Segment {
    public:
        Segment(UShort index)  : index_(index), filled_(false) {
        }
        
        Segment() = delete;
        Segment(const Segment&) = delete;
        
        ~Segment() = default;
        
        [[nodiscard]] UShort GetIndex() const {
            return index_;
        }

        [[nodiscard]] bool IsFilled() const {
            return filled_;
        }

        [[nodiscard]] UShort GetEmptyCellCount() const {
            return static_cast<UShort>(unsolved_nums_.size());
        }

		// Refer the cell in a segment
		std::weak_ptr<Cell>& operator[] (UShort index);
		// Read-only access to a cell in the segment (0 to 8)
		[[nodiscard]] std::shared_ptr<const Cell> GetCell(UShort index) const {
			return cells_.at(index).lock();
		}

		// Count the candidate's marking in a segment
        [[nodiscard]] UShort GetCandidateCount(UShort num) const;
		// Update the solved number in the segment and its cell markings
        void UpdateSolvedNumber(UShort number);
		// Find if the number is solved in the given segment
        [[nodiscard]] bool FindNumber(UShort number) const;

		// Solve visible pairs, triples, quads etc.,
        [[nodiscard]] bool SolveVisibleSubsets();
		// Solve hidden pairs,triples, quads etc.,
		[[nodiscard]] bool SolveHiddenSubsets();

		// Intialize is called to prepare the segment for the solution
		virtual void Initialize();
		// Solve visible and hidden singles
		[[nodiscard]] virtual bool SolveSingles() = 0;
		// Solve intersections or pointing pairs
		[[nodiscard]] virtual bool SolveIntersections() = 0;

    protected:
        UShort index_;
        bool filled_;
        
        std::array<std::weak_ptr<Cell>, GRID_WIDTH> cells_;
        std::vector<UShort> unsolved_nums_;
    };
}

#endif /* Segment_h */
