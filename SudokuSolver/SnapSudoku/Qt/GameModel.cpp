// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  GameModel.cpp
//  SnapSudoku (Qt)
//

#include "GameModel.h"
#include "Segment.h"

#include <algorithm>
#include <bit>

using namespace SudokuAlgorithm;

namespace {
    // Cells are numbered 0-80 row by row; blocks 0-8 the same way
    constexpr int RowOf(int cell)    { return cell / GRID_WIDTH; }
    constexpr int ColumnOf(int cell) { return cell % GRID_WIDTH; }
    constexpr int BlockOf(int cell)  { return (RowOf(cell) / BLOCK_WIDTH) * BLOCK_WIDTH + ColumnOf(cell) / BLOCK_WIDTH; }

    // True if the two cells share a row, a column or a 3x3 block, so the same
    // number cannot appear in both (a cell is also in the same unit as itself)
    bool SameUnit(int cell, int otherCell) {
        return RowOf(cell) == RowOf(otherCell) ||
               ColumnOf(cell) == ColumnOf(otherCell) ||
               BlockOf(cell) == BlockOf(otherCell);
    }

    constexpr UShort NoteBit(int number) {
        return static_cast<UShort>(1u << number);
    }

    bool ValidNumber(int number) {
        return number >= 1 && number <= NUM_BASE;
    }
}

GameModel::GameModel(QObject* parent) : QObject(parent) {}

void GameModel::startGame(const Board& puzzle, const Board& solution) {
    mode_ = Mode::Playing;
    givens_ = puzzle;
    values_ = puzzle;
    notes_ = {};
    solution_ = solution;
    history_.clear();
    wasSolved_ = false;
    update();
}

bool GameModel::restoreGame(const Board& givens, const Board& values, const Board& notes, const Board& solution) {
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        if (givens[i] > NUM_BASE || values[i] > NUM_BASE || solution[i] < 1 || solution[i] > NUM_BASE ||
            (givens[i] != 0 && (values[i] != givens[i] || givens[i] != solution[i])) ||
            (notes[i] & ~0x3FE) != 0) {
            return false;
        }
    }
    if (!IsSolved(solution)) {
        return false;
    }
    mode_ = Mode::Playing;
    givens_ = givens;
    values_ = values;
    notes_ = notes;
    solution_ = solution;
    history_.clear();
    wasSolved_ = IsSolved(values_);
    update();
    return true;
}

void GameModel::startEditing() {
    mode_ = Mode::Editing;
    givens_ = {};
    values_ = {};
    notes_ = {};
    solution_.reset();
    history_.clear();
    wasSolved_ = false;
    update();
}

bool GameModel::loadForEditing(const Board& board) {
    if (std::ranges::any_of(board, [](UShort n) { return n > NUM_BASE; })) {
        return false;
    }
    startEditing();
    values_ = board;
    update();
    return true;
}

GameModel::SavedGame GameModel::save() const {
    return {mode_, givens_, values_, notes_, solution_, history_};
}

void GameModel::restore(const SavedGame& game) {
    mode_ = game.mode;
    givens_ = game.givens;
    values_ = game.values;
    notes_ = game.notes;
    solution_ = game.solution;
    history_ = game.history;
    wasSolved_ = isSolved();   // a game that was already solved doesn't announce it again
    update();
}

std::optional<QString> GameModel::finishEditing(bool allowManySolutions) {
    if (mode_ != Mode::Editing) {
        return std::nullopt;
    }
    if (puzzleProblem_ && !(allowManySolutions && manySolutions_)) {
        return puzzleProblem_;
    }
    auto solution = SolveByBacktracking(values_);
    startGame(values_, *solution);
    return std::nullopt;
}

std::vector<int> GameModel::notes(int index) const {
    std::vector<int> list;
    for (int n = 1; n <= NUM_BASE; n++) {
        if (hasNote(index, n)) {
            list.push_back(n);
        }
    }
    return list;
}

bool GameModel::peerHasValue(int index, int number) const {
    for (int j = 0; j < NUM_GRID_CELLS; j++) {
        if (j != index && values_[j] == number && SameUnit(index, j)) {
            return true;
        }
    }
    return false;
}

bool GameModel::isNoteConflict(int index, int number) const {
    return hasNote(index, number) && peerHasValue(index, number);
}

bool GameModel::isSolved() const {
    return mode_ == Mode::Playing && IsSolved(values_);
}

int GameModel::emptyCount() const {
    return static_cast<int>(std::ranges::count(values_, UShort{0}));
}

bool GameModel::hasEntries() const {
    return values_ != givens_ || std::ranges::any_of(notes_, [](UShort n) { return n != 0; });
}

void GameModel::pushHistory() {
    history_.push_back({values_, notes_});
}

void GameModel::setValue(int index, int number) {
    if (index < 0 || isGiven(index) || !ValidNumber(number) || values_[index] == number) {
        return;
    }
    pushHistory();
    values_[index] = static_cast<UShort>(number);
    notes_[index] = 0;   // only this cell: other cells' notes are left for the player
    update();
}

void GameModel::toggleNote(int index, int number) {
    if (index < 0 || mode_ != Mode::Playing || values_[index] != 0 || !ValidNumber(number)) {
        return;
    }
    pushHistory();
    notes_[index] ^= NoteBit(number);
    update();
}

bool GameModel::toggleNoteAndNumber(int index) {
    if (index < 0 || mode_ != Mode::Playing || isGiven(index)) {
        return false;
    }
    if (values_[index] == 0 && std::popcount(notes_[index]) == 1) {
        // The only pencil note becomes the cell's number
        pushHistory();
        values_[index] = static_cast<UShort>(std::countr_zero(notes_[index]));
        notes_[index] = 0;
    } else if (values_[index] != 0 && notes_[index] == 0) {
        // ...and back to a pencil note
        pushHistory();
        notes_[index] = NoteBit(values_[index]);
        values_[index] = 0;
    } else {
        return false;
    }
    update();
    return true;
}

bool GameModel::eraseValue(int index) {
    if (index < 0 || isGiven(index) || values_[index] == 0) {
        return false;
    }
    pushHistory();
    values_[index] = 0;
    update();
    return true;
}

bool GameModel::eraseNote(int index, int number) {
    if (index < 0 || !ValidNumber(number) || !hasNote(index, number)) {
        return false;
    }
    pushHistory();
    notes_[index] &= static_cast<UShort>(~NoteBit(number));
    update();
    return true;
}

bool GameModel::eraseNotes(int index) {
    if (index < 0 || notes_[index] == 0) {
        return false;
    }
    pushHistory();
    notes_[index] = 0;
    update();
    return true;
}

void GameModel::fillCandidates() {
    if (mode_ != Mode::Playing) {
        return;
    }
    Board candidates{};
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        if (values_[i] != 0) {
            continue;   // placed numbers are kept as they are
        }
        for (int n = 1; n <= NUM_BASE; n++) {
            if (!peerHasValue(i, n)) {
                candidates[i] |= NoteBit(n);
            }
        }
    }
    if (candidates == notes_) {
        return;
    }
    pushHistory();
    notes_ = candidates;   // replaces whatever notes the player had
    update();
}

void GameModel::eraseAll() {
    values_ = givens_;
    notes_ = {};
    history_.clear();
    update();
}

bool GameModel::undo() {
    if (history_.empty()) {
        return false;
    }
    values_ = history_.back().values;
    notes_ = history_.back().notes;
    history_.pop_back();
    update();
    return true;
}

bool GameModel::solve(bool* logical, std::vector<int>* revealOrder) {
    if (mode_ != Mode::Playing || !solution_) {
        return false;
    }
    // Show off the library's human-style solver on the original givens, recording
    // the order in which it fills the cells through Grid's solve callback
    Board known = givens_;
    std::vector<int> order;
    auto record = [&](const Segment& segment) {
        for (UShort k = 0; k < GRID_WIDTH; k++) {
            auto cell = segment.GetCell(k);
            const int i = cell->GetRow() * GRID_WIDTH + cell->GetColumn();
            if (!cell->IsEmpty() && known[i] == 0) {
                known[i] = cell->GetNumber();
                order.push_back(i);
            }
        }
    };
    auto byLogic = SolveLogically(givens_, record);
    if (logical) {
        *logical = byLogic.has_value();
    }
    const Board result = byLogic.value_or(*solution_);
    if (revealOrder) {
        // Cells the solver did not report (backtracking fallback) come last
        for (int i = 0; i < NUM_GRID_CELLS; i++) {
            if (known[i] == 0) {
                order.push_back(i);
            }
        }
        // Numbers the player already got right stay as they are
        revealOrder->clear();
        for (int i : order) {
            if (values_[i] != result[i]) {
                revealOrder->push_back(i);
            }
        }
    }
    pushHistory();
    values_ = result;
    notes_ = {};
    update();
    return true;
}

void GameModel::update() {
    conflicts_ = {};
    const auto clashes = FindConflicts(values_);
    for (auto i : clashes) {
        conflicts_[i] = true;
    }
    puzzleProblem_.reset();
    manySolutions_ = false;
    if (mode_ == Mode::Editing) {
        if (!clashes.empty()) {
            puzzleProblem_ = tr("The puzzle has clashing numbers (shown in red).");
        } else {
            switch (CountSolutions(values_, 2)) {
                case 0: puzzleProblem_ = tr("This puzzle has no solution."); break;
                case 1: break;
                default:
                    puzzleProblem_ = tr("This puzzle has more than one solution. Add more numbers.");
                    manySolutions_ = true;
                    break;
            }
        }
    }
    emit changed();
    bool nowSolved = isSolved();
    if (nowSolved && !wasSolved_) {
        emit solved();
    }
    wasSolved_ = nowSolved;
}
