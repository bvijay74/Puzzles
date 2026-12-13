// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.


//
//  Puzzle.cpp
//  SudokuAlgorithm
//

#include <algorithm>
#include <bit>
#include <numeric>
#include <optional>
#include <random>
#include <ranges>

#include "Grid.h"
#include "Puzzle.h"

using namespace std;

namespace SudokuAlgorithm {
    namespace {
        constexpr UShort BlockRowOf(UShort index) {
            return (index / GRID_WIDTH) / BLOCK_WIDTH;
        }

        constexpr UShort BlockColumnOf(UShort index) {
            return (index % GRID_WIDTH) / BLOCK_WIDTH;
        }

        constexpr UShort BlockOf(UShort index) {
            return BlockRowOf(index) * BLOCK_WIDTH + BlockColumnOf(index);
        }

        constexpr UShort ALL_CANDIDATES = (1u << (NUM_BASE + 1)) - 2;   // bits 1..9

        // Bitmask bookkeeping for fast backtracking
        struct Masks {
            array<UShort, GRID_WIDTH> rows{}, columns{}, blocks{};

            // Returns false if the board's givens already conflict
            bool Load(const Board& board) {
                for (UShort i=0; i<NUM_GRID_CELLS; i++) {
                    if (auto n = board[i]; n != 0) {
                        UShort bit = 1u << n;
                        if (((rows[i/GRID_WIDTH] | columns[i%GRID_WIDTH] | blocks[BlockOf(i)]) & bit) != 0) {
                            return false;
                        }
                        Set(i, n);
                    }
                }
                return true;
            }

            UShort Candidates(UShort i) const {
                return ALL_CANDIDATES & ~(rows[i/GRID_WIDTH] | columns[i%GRID_WIDTH] | blocks[BlockOf(i)]);
            }

            void Set(UShort i, UShort n) {
                UShort bit = 1u << n;
                rows[i/GRID_WIDTH] |= bit;
                columns[i%GRID_WIDTH] |= bit;
                blocks[BlockOf(i)] |= bit;
            }

            void Clear(UShort i, UShort n) {
                UShort bit = ~(1u << n);
                rows[i/GRID_WIDTH] &= bit;
                columns[i%GRID_WIDTH] &= bit;
                blocks[BlockOf(i)] &= bit;
            }
        };

        // Depth-first search, choosing the empty cell with the fewest candidates.
        // `order` (optional) randomises the order numbers are tried in.
        // `on_solution` returns true to stop the search.
        template <typename OnSolution>
        bool Search(Board& board, Masks& masks, const array<UShort, NUM_BASE>* order, OnSolution&& on_solution) {
            // Empty cell with the fewest candidates; none left means the board is full
            optional<UShort> best;
            int best_count = NUM_BASE + 1;
            for (UShort i=0; i<NUM_GRID_CELLS; i++) {
                if (board[i] == 0) {
                    int count = popcount(static_cast<unsigned>(masks.Candidates(i)));
                    if (count < best_count) {
                        best = i;
                        best_count = count;
                        if (count <= 1) {
                            break;
                        }
                    }
                }
            }

            if (!best) {
                return on_solution(board);
            }

            const UShort cell = *best;
            auto candidates = masks.Candidates(cell);
            for (UShort k=0; k<NUM_BASE; k++) {
                UShort n = order ? (*order)[k] : static_cast<UShort>(k + 1);
                if ((candidates & (1u << n)) == 0) {
                    continue;
                }
                board[cell] = n;
                masks.Set(cell, n);
                bool stop = Search(board, masks, order, on_solution);
                masks.Clear(cell, n);
                board[cell] = 0;
                if (stop) {
                    return true;
                }
            }
            return false;
        }

        Board RandomFullBoard(mt19937& rng) {
            array<UShort, NUM_BASE> order{};
            iota(order.begin(), order.end(), UShort{1});
            ranges::shuffle(order, rng);

            Board board{};
            Masks masks;
            Board result{};
            Search(board, masks, &order, [&](const Board& b) { result = b; return true; });
            return result;
        }

        // Number of givens to aim for, picked at random within the difficulty's range
        size_t TargetGivens(Difficulty difficulty, mt19937& rng) {
            auto [low, high] = [difficulty]() -> pair<size_t, size_t> {
                switch (difficulty) {
                    case Difficulty::Easy:   return {37, 40};
                    case Difficulty::Medium: return {31, 36};
                    case Difficulty::Hard:   return {24, 30};
                }
                return {31, 36};
            }();
            return uniform_int_distribution<size_t>(low, high)(rng);
        }
    }

    vector<UShort> FindConflicts(const Board& board) {
        vector<UShort> conflicts;
        for (UShort i=0; i<NUM_GRID_CELLS; i++) {
            if (board[i] == 0) {
                continue;
            }
            for (UShort j=0; j<NUM_GRID_CELLS; j++) {
                if (i != j && board[i] == board[j] &&
                    (i/GRID_WIDTH == j/GRID_WIDTH || i%GRID_WIDTH == j%GRID_WIDTH || BlockOf(i) == BlockOf(j))) {
                    conflicts.push_back(i);
                    break;
                }
            }
        }
        return conflicts;
    }

    bool IsSolved(const Board& board) {
        return ranges::find(board, UShort{0}) == board.end() && FindConflicts(board).empty();
    }

    unsigned CountSolutions(const Board& board, unsigned limit) {
        Masks masks;
        if (limit == 0 || !masks.Load(board)) {
            return 0;
        }
        Board work = board;
        unsigned count = 0;
        Search(work, masks, nullptr, [&](const Board&) { return ++count >= limit; });
        return count;
    }

    optional<Board> SolveByBacktracking(const Board& board) {
        Masks masks;
        if (!masks.Load(board)) {
            return nullopt;
        }
        Board work = board;
        optional<Board> result;
        Search(work, masks, nullptr, [&](const Board& b) { result = b; return true; });
        return result;
    }

    optional<Board> SolveLogically(const Board& board, SolveCallback callback) {
        if (!FindConflicts(board).empty()) {
            return nullopt;
        }
        Grid grid(board, std::move(callback));
        if (!grid.Solve()) {
            return nullopt;
        }
        auto solved = grid.GetBoard();
        if (!IsSolved(solved)) {
            return nullopt;
        }
        return solved;
    }

    GeneratedPuzzle Generate(Difficulty difficulty, uint32_t seed) {
        mt19937 rng(seed);
        GeneratedPuzzle result;
        result.solution = RandomFullBoard(rng);
        result.puzzle = result.solution;

        array<UShort, NUM_GRID_CELLS> cells{};
        iota(cells.begin(), cells.end(), UShort{0});
        ranges::shuffle(cells, rng);

        const size_t target = TargetGivens(difficulty, rng);
        size_t givens = NUM_GRID_CELLS;

        // Dig holes one at a time, keeping a hole only if the puzzle still has
        // exactly one solution and the library's logical solver can finish it.
        for (auto cell : cells) {
            if (givens <= target) {
                break;
            }
            auto saved = result.puzzle[cell];
            result.puzzle[cell] = 0;

            bool keep = CountSolutions(result.puzzle, 2) == 1;
            if (keep) {
                auto solved = SolveLogically(result.puzzle);
                keep = solved && *solved == result.solution;
            }

            if (keep) {
                givens--;
            } else {
                result.puzzle[cell] = saved;
            }
        }

        return result;
    }

    optional<Board> ParseBoard(string_view text) {
        Board board{};
        size_t count = 0;
        for (char c : text) {
            UShort value;
            if (c >= '1' && c <= '9') {
                value = static_cast<UShort>(c - '0');
            } else if (c == '0' || c == '.' || c == 'x' || c == 'X' || c == '_') {
                value = 0;
            } else if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '|' || c == '-' || c == '+') {
                continue;
            } else {
                return nullopt;
            }
            if (count == NUM_GRID_CELLS) {
                return nullopt;
            }
            board[count++] = value;
        }
        if (count != NUM_GRID_CELLS) {
            return nullopt;
        }
        return board;
    }

    string FormatBoard(const Board& board) {
        string text;
        text.reserve(NUM_GRID_CELLS);
        for (auto n : board) {
            text += n == 0 ? '.' : static_cast<char>('0' + n);
        }
        return text;
    }
}
