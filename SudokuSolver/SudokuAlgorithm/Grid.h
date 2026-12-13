// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Grid.h
//  SudokuAlgorithm
//

#ifndef Grid_h
#define Grid_h

#include <array>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>

#include "SudokuAlgorithm.h"
#include "Cell.h"
#include "Row.h"
#include "Column.h"
#include "Block.h"

namespace SudokuAlgorithm {
    class Grid final {
    public:
        explicit Grid(SolveCallback callback = {}) : cells_{}, callback_(std::move(callback)) {
            Initialize();
        }

        // Create a grid loaded with the given board
        explicit Grid(const Board& board, SolveCallback callback = {}) : Grid(std::move(callback)) {
            Load(board);
        }

        Grid(const Grid&) = delete; // cells are cross referenced, so a grid cannot be copied
        Grid& operator=(const Grid&) = delete;
        
        ~Grid() = default;
        
		// Get the number in the given cell addressed by its row and column
		[[nodiscard]] UShort GetCellNumber(UShort row, UShort column) const {
			if (row >= GRID_WIDTH || column >= GRID_WIDTH) {
				throw std::out_of_range("Grid:: GetCellNumber");
			}

			return cells_[row*GRID_WIDTH + column]->GetNumber();
		}

        // Set the number to the cell at the given row, column
        void UpdateCell(UShort row, UShort column, UShort num);

        // Set all the cells from a board (0 = empty)
        void Load(const Board& board);

        // Snapshot of the numbers currently in the grid (0 = empty)
        [[nodiscard]] Board GetBoard() const;

        // Text rendering of the grid, as printed by DisplayGrid
        [[nodiscard]] std::string ToString() const;

        // Display the numbers in the grid
        void DisplayGrid() const;

        // Solve the puzzle
        [[nodiscard]] bool Solve();
		// Solve the candidates by identifying X Wing pattern in the grid
		[[nodiscard]] bool SolveXWing();

    private:
        // Allocate the arrays and initialize the cross references
        void Initialize();

        // Report a solved segment to the callback, if any
        void Notify(const Segment& segment) const {
            if (callback_) {
                callback_(segment);
            }
        }

        std::array<std::shared_ptr<Cell>, NUM_GRID_CELLS> cells_;
        std::array<std::shared_ptr<Row>, GRID_WIDTH> rows_;
        std::array<std::shared_ptr<Column>, GRID_WIDTH> columns_;
        std::array<std::shared_ptr<Block>, GRID_WIDTH> blocks_;
        SolveCallback callback_;
    };
}

#endif /* Grid_h */
