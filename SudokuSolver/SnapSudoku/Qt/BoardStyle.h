// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  BoardStyle.h
//  SnapSudoku (Qt)
//
//  Decides how each cell and pencil note looks: fills, text colours and bold.
//  It paints nothing, so the colour rules can be tested without a widget.
//

#pragma once

#include <QColor>

#include <optional>

class GameModel;
class QPalette;

// The board's colours in the light or the dark palette
struct BoardTheme {
    QColor background;
    QColor peerFill;       // cells sharing a row, column or block with the selected cell
    QColor sameFill;       // cells with the same number as the selected cell
    QColor selectedFill;
    QColor conflictFill;   // cells whose number clashes
    QColor givenText;
    QColor entryText;      // the player's numbers, matching notes and the selection outline
    QColor conflictText;
    QColor noteText;
    QColor thinLine;       // between cells
    QColor thickLine;      // between blocks
    QColor uncertainLine;  // outline of a scanned cell the player should check

    static BoardTheme forPalette(const QPalette& palette);
};

struct CellStyle {
    std::optional<QColor> fill;   // background, when the cell is highlighted
    QColor text;                  // the number's colour, with the reveal opacity applied
    bool bold = false;            // givens are bold
};

struct NoteStyle {
    std::optional<QColor> badge;  // rounded box behind the focused note
    QColor text;
    bool bold = false;
};

class BoardStyle {
public:
    // selectedNote is the focused pencil note in the selected cell (0 = none)
    BoardStyle(const GameModel& model, const BoardTheme& theme, int selected, int selectedNote);

    const BoardTheme& theme() const { return theme_; }

    // revealAlpha is the cell's opacity during Solve's fade-in (1 otherwise)
    CellStyle cell(int index, double revealAlpha = 1.0) const;
    NoteStyle note(int index, int number) const;

    // A note in a peer of the selected cell that the selected cell also has:
    // drawn in blue (clashing notes stay red)
    bool isMatchingNote(int index, int number) const;

private:
    const GameModel& model_;
    BoardTheme theme_;
    int selected_;
    int selectedNote_;
};
