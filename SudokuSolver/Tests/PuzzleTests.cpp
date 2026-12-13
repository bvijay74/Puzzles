// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2018-2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.


//
//  PuzzleTests.cpp
//  Minimal self-checking tests for the SudokuAlgorithm library
//

#include <algorithm>
#include <cstdlib>
#include <print>
#include <thread>
#include <vector>

#include "Grid.h"
#include "Puzzle.h"

using namespace SudokuAlgorithm;

namespace {
    int failures = 0;

    void Check(bool condition, const char* what) {
        if (!condition) {
            std::println("FAIL: {}", what);
            failures++;
        }
    }
}

int main() {
    // Sample puzzle from the console solver's prompt
    auto puzzle = ParseBoard(
        "X 3 1 6 X 7 X X X"
        "6 X X 8 X X 2 5 7"
        "8 X X X 9 X 6 X 3"
        "4 X X X X X 8 3 2"
        "X 1 X X 6 9 X X X"
        "7 X 3 2 4 X X X 6"
        "9 X 2 4 X 1 X 7 8"
        "X 8 5 X X X X X 9"
        "3 X 4 X X X X 6 1");
    Check(puzzle.has_value(), "ParseBoard parses the sample");

    if (puzzle) {
        Check(FindConflicts(*puzzle).empty(), "sample has no conflicts");
        Check(CountSolutions(*puzzle) == 1, "sample has a unique solution");

        auto logical = SolveLogically(*puzzle);
        auto brute = SolveByBacktracking(*puzzle);
        Check(logical.has_value(), "Grid::Solve solves the sample");
        Check(brute.has_value() && IsSolved(*brute), "backtracking solves the sample");
        Check(logical && brute && *logical == *brute, "both solvers agree");

        // The solve callback reports every segment in which a step succeeded
        int calls = 0;
        Board seen = *puzzle;   // numbers visible in the reported segments
        auto watched = SolveLogically(*puzzle, [&](const Segment& segment) {
            calls++;
            for (UShort k = 0; k < GRID_WIDTH; k++) {
                auto cell = segment.GetCell(k);
                if (!cell->IsEmpty()) {
                    seen[cell->GetRow() * GRID_WIDTH + cell->GetColumn()] = cell->GetNumber();
                }
            }
        });
        Check(calls > 0, "solve callback is called");
        Check(watched == logical, "callback does not change the solution");
        Check(logical && seen == *logical, "every solved cell is in a reported segment");

        Grid grid(*puzzle);   // the callback is optional
        Check(grid.Solve() && grid.GetBoard() == *logical, "Grid without a callback solves");

        auto bad = *puzzle;
        bad[4] = 3;   // second 3 in row 0
        Check(FindConflicts(bad).size() == 2, "duplicate in a row is reported");
        Check(CountSolutions(bad) == 0, "conflicting board has no solutions");
    }

    Check(!ParseBoard("123").has_value(), "short input is rejected");
    Check(CountSolutions(Board{}, 2) == 2, "empty board has many solutions");

    // Grids built on several threads at once keep their cell coordinates
    // (this used to rely on a shared static counter in Cell).
    std::vector<std::thread> threads;
    std::vector<int> ok(8, 0);
    for (int t=0; t<8; t++) {
        threads.emplace_back([t, &ok] {
            auto generated = Generate(Difficulty::Medium, static_cast<std::uint32_t>(t + 1));
            ok[t] = CountSolutions(generated.puzzle) == 1 &&
                    SolveLogically(generated.puzzle) == generated.solution;
        });
    }
    for (auto& th : threads) {
        th.join();
    }
    for (int t=0; t<8; t++) {
        Check(ok[t] == 1, "generated puzzle is unique and logically solvable");
    }

    for (auto difficulty : {Difficulty::Easy, Difficulty::Medium, Difficulty::Hard}) {
        auto generated = Generate(difficulty, 42);
        auto givens = std::ranges::count_if(generated.puzzle, [](UShort n) { return n != 0; });
        std::println("difficulty {} -> {} givens: {}", static_cast<int>(difficulty), givens, FormatBoard(generated.puzzle));
        Check(Generate(difficulty, 42).puzzle == generated.puzzle, "generation is deterministic per seed");
    }

    if (failures == 0) {
        std::println("All tests passed");
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
