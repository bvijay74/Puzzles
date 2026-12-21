// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  GameModel.h
//  SnapSudoku (Qt)
//
//  Game state on top of SudokuAlgorithm: givens, the player's numbers,
//  pencil notes, undo history and the solution.
//

#pragma once

#include <QObject>
#include <QString>

#include <optional>
#include <vector>

#include "Puzzle.h"

class GameModel : public QObject {
    Q_OBJECT

public:
    enum class Mode { Playing, Editing };

    explicit GameModel(QObject* parent = nullptr);

    // Start a game from a generated (or entered) puzzle
    void startGame(const SudokuAlgorithm::Board& puzzle, const SudokuAlgorithm::Board& solution);
    // Resume a saved game; returns false if the saved data is inconsistent
    bool restoreGame(const SudokuAlgorithm::Board& givens, const SudokuAlgorithm::Board& values,
                     const SudokuAlgorithm::Board& notes, const SudokuAlgorithm::Board& solution);

    // Editing mode: the player types in a puzzle from a newspaper/book
    void startEditing();
    // Editing mode with these numbers already filled in (a pasted or scanned puzzle).
    // No undo steps are added. False (and nothing changes) if a value is not 0-9.
    bool loadForEditing(const SudokuAlgorithm::Board& board);
    // Validate the typed-in puzzle and start playing it; returns an error message on failure
    // A scanned puzzle may be allowed several solutions (the printed puzzle's own flaw,
    // not a misread): any rule-valid filled grid counts as solved.
    std::optional<QString> finishEditing(bool allowManySolutions = false);
    // While editing: why the puzzle can't be played yet (clashing numbers, no solution,
    // more than one), or nothing when Start would work. Kept up to date on every change.
    const std::optional<QString>& puzzleProblem() const { return puzzleProblem_; }
    // True when the only problem is that the puzzle has more than one solution
    bool hasManySolutions() const { return manySolutions_; }

    // The whole game, undo history included: taken before editing a scanned or
    // entered puzzle, and put back if the player cancels it
    struct SavedGame;
    SavedGame save() const;
    void restore(const SavedGame& game);

    Mode mode() const { return mode_; }
    bool isGiven(int index) const { return givens_[index] != 0; }
    int value(int index) const { return values_[index]; }
    bool hasNote(int index, int number) const { return notes_[index] & (1u << number); }
    bool hasNotes(int index) const { return notes_[index] != 0; }
    // Pencil notes of a cell in ascending order
    std::vector<int> notes(int index) const;
    // A number that clashes with the same number elsewhere in its row, column or block
    bool isConflict(int index) const { return conflicts_[index]; }
    // A pencil note for a number already placed in the cell's row, column or block
    bool isNoteConflict(int index, int number) const;
    bool isSolved() const;
    int emptyCount() const;
    bool hasEntries() const;   // anything the player entered beyond the givens

    const SudokuAlgorithm::Board& givens() const { return givens_; }
    const SudokuAlgorithm::Board& values() const { return values_; }
    const SudokuAlgorithm::Board& notesBoard() const { return notes_; }
    const std::optional<SudokuAlgorithm::Board>& solution() const { return solution_; }

    // Player actions; each one is a single undo step. Givens cannot be changed.
    void setValue(int index, int number);         // place or change a number (clears the cell's notes)
    void toggleNote(int index, int number);       // add/remove a pencil note in an empty cell
    // A cell whose only pencil note is n gets the number n, and a number the
    // player placed turns back into a single pencil note. False if neither applies.
    bool toggleNoteAndNumber(int index);
    bool eraseValue(int index);
    bool eraseNote(int index, int number);
    bool eraseNotes(int index);
    void fillCandidates();                        // replace all notes with every possible candidate
    void eraseAll();                              // back to the givens, history cleared
    bool undo();
    bool canUndo() const { return !history_.empty(); }

    // Fill the whole board; `logical` tells whether Grid::Solve managed it without guessing.
    // `revealOrder` receives the cells that changed, in the order the solver filled them.
    bool solve(bool* logical = nullptr, std::vector<int>* revealOrder = nullptr);

signals:
    void changed();
    void solved();

private:
    struct Snapshot {
        SudokuAlgorithm::Board values;
        SudokuAlgorithm::Board notes;
    };

public:
    struct SavedGame {
        Mode mode = Mode::Playing;
        SudokuAlgorithm::Board givens{};
        SudokuAlgorithm::Board values{};
        SudokuAlgorithm::Board notes{};
        std::optional<SudokuAlgorithm::Board> solution;
        std::vector<Snapshot> history;
    };

private:

    void pushHistory();
    void update();                  // recompute conflicts, emit signals
    bool peerHasValue(int index, int number) const;

    Mode mode_ = Mode::Playing;
    SudokuAlgorithm::Board givens_{};
    SudokuAlgorithm::Board values_{};
    SudokuAlgorithm::Board notes_{};       // bit n set => pencil note n
    std::optional<SudokuAlgorithm::Board> solution_;
    std::array<bool, NUM_GRID_CELLS> conflicts_{};
    std::optional<QString> puzzleProblem_;
    bool manySolutions_ = false;
    std::vector<Snapshot> history_;
    bool wasSolved_ = false;
};
