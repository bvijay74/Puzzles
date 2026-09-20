// Copyright 2018 Vijayakumar Balakrishnan
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
// http ://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

//
//  SudokuSolver.cpp
//  SudokuSolver
//

#include <expected>
#include <format>
#include <iostream>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "Grid.h"

using namespace std;

using namespace SudokuAlgorithm;

// Parse a row of GRID_WIDTH numbers from a line of input, or an error message explaining why it failed
expected<vector<UShort>, string> ParseRow(string_view row_str);

int main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
    string row_str;
    vector<UShort> row_nums[GRID_WIDTH];

    println("Enter the numbers row-wise.");
    println("Enter X for blank cells.");
    println("For example:");
    println("X 3 1 6 X 7 X X X");
    println("6 X X 8 X X 2 5 7");
    println("8 X X X 9 X 6 X 3");
    println("4 X X X X X 8 3 2");
    println("X 1 X X 6 9 X X X");
    println("7 X 3 2 4 X X X 6");
    println("9 X 2 4 X 1 X 7 8");
    println("X 8 5 X X X X X 9");
    println("3 X 4 X X X X 6 1\n");

    for (UShort i=0; i<GRID_WIDTH; i++) {
		getline(cin, row_str);
        if (auto parsed = ParseRow(row_str); parsed) {
            row_nums[i] = move(*parsed);
        } else {
            println("{}", parsed.error());
            return EXIT_FAILURE;
        }
    }

    try {
        Grid grid;

        for (UShort i=0; i<GRID_WIDTH; i++) {
            for (UShort j=0; j<GRID_WIDTH; j++) {
                grid.UpdateCell(i, j, row_nums[i][j]);
            }
        }

        if (grid.Solve()) {
            println("\nSolution Successful!");
            grid.DisplayGrid();
        } else {
            println("\nSolution incomplete!");
            grid.DisplayGrid();
            return EXIT_FAILURE;
        }
    }
    catch (const runtime_error& e) {
        println("{}", e.what());
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

// Parse a row of GRID_WIDTH numbers from a line of input, or an error message explaining why it failed
expected<vector<UShort>, string> ParseRow(string_view row_str) {
	vector<UShort> row_nums;

	for (auto c : row_str) {
		if (isdigit(c)) {
			row_nums.push_back(static_cast<UShort>(c - '0'));
		}
		else if (isalpha(c)) {
			if (c == 'x' || c == 'X') {
				row_nums.push_back(0);
			}
		}
	}

	if (row_nums.size() != GRID_WIDTH) {
		return unexpected(format("Invalid input! Expected {} numbers, got {}.", GRID_WIDTH, row_nums.size()));
	}

	return row_nums;
}
