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
// SudokuEulerProject.cpp
// SudokuEulerProject
//

#include <expected>
#include <format>
#include <fstream>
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

int main(int argc, char* argv[]) {
    try {
        if (argc > 1) {
            string row_str;
            vector<UShort> row_nums[GRID_WIDTH];
            ifstream puzzle_stream;

            puzzle_stream.open(argv[1]);
            UShort puzzle_count = 0;
            UShort success_count = 0;
            UShort line_count = 0;
            while (getline(puzzle_stream, row_str)) {
                if (row_str.compare(0, 4, "Grid") == 0) {
                    puzzle_count++;
                    println("PUZZLE: {}", puzzle_count);
                    continue;
                }

                if (auto parsed = ParseRow(row_str); parsed) {
                    row_nums[line_count] = move(*parsed);
                } else {
                    println("{}", parsed.error());
                    return EXIT_FAILURE;
                }
                if (++line_count == GRID_WIDTH) {
                    line_count = 0;

                    Grid grid;

                    for (UShort i = 0; i < GRID_WIDTH; i++) {
                        for (UShort j = 0; j < GRID_WIDTH; j++) {
                            grid.UpdateCell(i, j, row_nums[i][j]);
                        }

                        row_nums[i].clear();
                    }

                    grid.DisplayGrid();

                    if (grid.Solve()) {
                        println("\nSolution Successful!");
                        grid.DisplayGrid();
                        println("");
                        success_count++;
                    }
                    else {
                        println("\nSolution incomplete!");
                        grid.DisplayGrid();
                        println("");
                    }
                }
            }

            println("{}/{} completed successfully!", success_count, puzzle_count);

            return EXIT_SUCCESS;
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
