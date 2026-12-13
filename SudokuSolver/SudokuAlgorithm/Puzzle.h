// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.


//
//  Puzzle.h
//  SudokuAlgorithm
//
//  Board-level helpers for games built on the library: validation,
//  solution counting and puzzle generation.
//

#ifndef Puzzle_h
#define Puzzle_h

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "SudokuAlgorithm.h"

namespace SudokuAlgorithm {
    enum class Difficulty { Easy, Medium, Hard };

    struct GeneratedPuzzle {
        Board puzzle{};    // givens, 0 = empty
        Board solution{};  // the unique solution
    };

    // Indices (row*9 + column) of filled cells that clash with another
    // filled cell in the same row, column or block
    [[nodiscard]] std::vector<UShort> FindConflicts(const Board& board);

    // True when every cell is filled and there are no conflicts
    [[nodiscard]] bool IsSolved(const Board& board);

    // Count solutions by backtracking, stopping once `limit` is reached.
    // Returns 0 for a board whose givens already conflict.
    [[nodiscard]] unsigned CountSolutions(const Board& board, unsigned limit = 2);

    // Solve by backtracking (always succeeds for a valid, solvable board)
    [[nodiscard]] std::optional<Board> SolveByBacktracking(const Board& board);

    // Solve with the human-style techniques in Grid::Solve (no guessing).
    // Returns nothing if the techniques get stuck or the givens conflict.
    // The optional callback is passed on to Grid to follow the solving steps.
    [[nodiscard]] std::optional<Board> SolveLogically(const Board& board, SolveCallback callback = {});

    // Generate a puzzle with a unique solution that Grid::Solve can solve.
    // The same seed always produces the same puzzle.
    [[nodiscard]] GeneratedPuzzle Generate(Difficulty difficulty, std::uint32_t seed);

    // Parse 81 characters of digits, with 0 or '.' or 'X' for empty cells;
    // whitespace and '|' / '-' separators are ignored
    [[nodiscard]] std::optional<Board> ParseBoard(std::string_view text);

    // 81-character string of digits with '.' for empty cells
    [[nodiscard]] std::string FormatBoard(const Board& board);
}

#endif /* Puzzle_h */
