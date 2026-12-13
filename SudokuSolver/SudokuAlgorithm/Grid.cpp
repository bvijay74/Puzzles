// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Grid.cpp
//  SudokuAlgorithm
//

#include <algorithm>
#include <optional>
#include <print>
#include <ranges>

#include "Grid.h"

using namespace std;

namespace SudokuAlgorithm {
    // Allocate the arrays and initialize the cross references
    void Grid::Initialize() {
        for (auto i : views::iota(0, static_cast<int>(NUM_GRID_CELLS))) {
            cells_[i] = make_shared<Cell>(static_cast<UShort>(i / GRID_WIDTH), static_cast<UShort>(i % GRID_WIDTH));
        }
        
        for (UShort n=0; n<GRID_WIDTH ;n++) {
            rows_[n] = make_shared<Row>(n);
            
            columns_[n] = make_shared<Column>(n);
            
            blocks_[n] = make_shared<Block>(n);
        }
        
        // Initialize each row, column and block with their respective cells
        for (auto cell : cells_) {
            Row& row = *rows_.at(cell->GetRow());
            row[cell->GetColumn()] = cell;
            
            Column& col = *columns_.at(cell->GetColumn());
            col[cell->GetRow()] = cell;
            
            Block& block = *blocks_.at(((cell->GetRow()/BLOCK_WIDTH)*BLOCK_WIDTH) + (cell->GetColumn()/BLOCK_WIDTH));
            auto block_row = cell->GetRow() - (block.GetIndex()/BLOCK_WIDTH)*BLOCK_WIDTH;
            auto block_column = cell->GetColumn() % BLOCK_WIDTH;
            block[block_row*BLOCK_WIDTH+block_column] = cell;
        }
        
        // Initialize the rows<->columns cross references
        for (auto row : rows_) {
            for (auto column : columns_) {
                row->AddColumnRef(column);
                column->AddRowRef(row);
            }
        }
        
        // Initialize the blocks<->rows and blocks<->columns cross references
        for (auto block : blocks_) {
            for (auto row : rows_) {
                if (block->GetIndex()/BLOCK_WIDTH == row->GetIndex()/BLOCK_WIDTH) {
                    block->AddRowRef(row);
                    row->AddBlockRef(block);
                }
            }
            for (auto column : columns_) {
                if (block->GetIndex()%BLOCK_WIDTH == column->GetIndex()/BLOCK_WIDTH) {
                    block->AddColumnRef(column);
                    column->AddBlockRef(block);
                }
            }
        }
    }
    
    // Set the number to the cell at the given row, column
    void Grid::UpdateCell(UShort row, UShort column, UShort num) {
        if (row >= GRID_WIDTH || column >= GRID_WIDTH) {
            throw std::out_of_range("Grid::UpdateCell");
        }
        if (num > NUM_BASE) {
            throw std::invalid_argument("Grid::UpdateCell");
        }
        
        Cell& cell = *cells_[row*GRID_WIDTH+column];
        cell = num;
    }
    
    // Set all the cells from a board (0 = empty)
    void Grid::Load(const Board& board) {
        for (UShort i=0; i<NUM_GRID_CELLS; i++) {
            UpdateCell(i/GRID_WIDTH, i%GRID_WIDTH, board[i]);
        }
    }

    // Snapshot of the numbers currently in the grid (0 = empty)
    Board Grid::GetBoard() const {
        Board board{};
        for (UShort i=0; i<NUM_GRID_CELLS; i++) {
            board[i] = cells_[i]->IsEmpty() ? 0 : cells_[i]->GetNumber();
        }
        return board;
    }

    // Text rendering of the grid
    string Grid::ToString() const {
        constexpr auto row_separator = " ----- ----- ----- \n";
        string text;

        for (const auto& cell : cells_) {
            if (cell->GetColumn() == 0 && cell->GetRow() % BLOCK_WIDTH == 0) {
                text += row_separator;
            }

            text += cell->GetColumn() % BLOCK_WIDTH == 0 ? '|' : ' ';
            text += cell->IsEmpty() ? 'X' : static_cast<char>('0' + cell->GetNumber());

            if (cell->GetColumn() == GRID_WIDTH - 1) {
                text += "|\n";
                if (cell->GetRow() == GRID_WIDTH - 1) {
                    text += row_separator;
                }
            }
        }

        return text;
    }

    // Display the numbers in the grid
    void Grid::DisplayGrid() const {
        print("{}", ToString());
    }
    
    // Solve the puzzle
    bool Grid::Solve() {
        vector<shared_ptr<Segment>> unfilled_segs;

		// Intialize the row, column, block cross references
        for (UShort n=0; n<GRID_WIDTH; n++) {
            rows_[n]->Initialize();
            
            columns_[n]->Initialize();
            
            blocks_[n]->Initialize();
        }

		// Create the list of segments not filled
        for (auto seg : rows_) {
            if (!seg->IsFilled()) {
                unfilled_segs.push_back(seg);
            }
        }
        for (auto seg : columns_) {
            if (!seg->IsFilled()) {
                unfilled_segs.push_back(seg);
            }
        }
        for (auto seg : blocks_) {
            if (!seg->IsFilled()) {
                unfilled_segs.push_back(seg);
            }
        }
        
		while (!unfilled_segs.empty()) {
			ranges::sort(unfilled_segs, {}, &Segment::GetEmptyCellCount);

			auto solved = false;
			// Solve visible and hidden singles first
			for (auto seg : unfilled_segs) {
				if (seg->SolveSingles()) {
					solved = true;
					Notify(*seg);
				}
			}

			if (solved) {
				erase_if(unfilled_segs, [](const auto& seg){ return seg->IsFilled(); });
			}

			// Solve intersections, visible subsets and hidden subsets
			for (auto seg : unfilled_segs) {
				if (seg->SolveIntersections()) {
					solved = true;
					Notify(*seg);
				}
			}

			for (auto seg : unfilled_segs) {
				if (seg->SolveVisibleSubsets()) {
					solved = true;
					Notify(*seg);
				}
			}

			for (auto seg : unfilled_segs) {
				if (seg->SolveHiddenSubsets()) {
					solved = true;
					Notify(*seg);
				}
			}

			// If simple methods does not find any solution, solve X Wing
			if (!solved) {
				solved = SolveXWing();
			}

			if (solved) {
				continue;
			} else {
				break;
			}
        }
        
        return unfilled_segs.empty();
    }

	// Solve the candidates by identifying X Wing pattern in the grid
	bool Grid::SolveXWing() {
		auto solved = false;

		for (UShort n=1; n<=NUM_BASE; n++) {
			optional<UShort> x1, x2, y1, y2;

			// Find if the candidate is present in a X Wing pattern,
			// and the rows forming the pattern does not have the candidate
			// apart from the cells forming the pattern
			if (auto it = ranges::find_if(rows_, [n](const auto& row) {
					return !row->IsFilled() && row->GetCandidateCount(n) == 2;
				}); it != end(rows_)) {
				y1 = (*it)->GetIndex();
			} else {
				continue;
			}

			for (UShort column=0; column<GRID_WIDTH; column++) {
				auto cell = (*rows_[*y1])[column].lock();
				if (cell->IsEmpty() && cell->GetMarking().IsMarked(n)) {
					if (!x1) {
						x1 = column;
					} else {
						x2 = column;
						break;
					}
				}
			}

			if (x1 && x2) {
				for (UShort row=0; row<GRID_WIDTH; row++) {
					if (row == *y1) {
						continue;
					}

					if (!rows_[row]->IsFilled() && rows_[row]->GetCandidateCount(n) == 2) {
						auto cell_y2x1 = (*rows_[row])[*x1].lock();
						auto cell_y2x2 = (*rows_[row])[*x2].lock();

						if ((cell_y2x1->IsEmpty() && cell_y2x2->IsEmpty()) &&
							(cell_y2x1->GetMarking().IsMarked(n) && cell_y2x2->GetMarking().IsMarked(n))) {
							y2 = row;
							break;
						}
					}
				}
			}

			if (y2) {
				// Erase the outlying candidates in the rows which intersect the X Wing
				for (UShort row=0; row<GRID_WIDTH; row++) {
					if (row == *y1 || row == *y2) {
						continue;
					}
					auto cell_x1 = (*rows_[row])[*x1].lock();
					auto cell_x2 = (*rows_[row])[*x2].lock();
					if ((cell_x1->IsEmpty() && cell_x2->IsEmpty()) &&
						(cell_x1->GetMarking().IsMarked(n) && cell_x2->GetMarking().IsMarked(n))) {
						cell_x1->GetMarking().Erase(n);
						cell_x2->GetMarking().Erase(n);
						solved = true;
						Notify(*rows_[row]);
					}
				}

				if (!solved) {
					// Erase the outlying candidates in the columns which intersect the X Wing
					for (UShort column=0; column<GRID_WIDTH; column++) {
						if (column == *x1 || column == *x2) {
							continue;
						}
						auto cell_y1 = (*columns_[column])[*y1].lock();
						auto cell_y2 = (*columns_[column])[*y2].lock();
						if ((cell_y1->IsEmpty() && cell_y2->IsEmpty()) &&
							(cell_y1->GetMarking().IsMarked(n) && cell_y2->GetMarking().IsMarked(n))) {
							cell_y1->GetMarking().Erase(n);
							cell_y2->GetMarking().Erase(n);
							solved = true;
							Notify(*columns_[column]);
						}
					}
				}
			}
		}

		return solved;
	}
}
