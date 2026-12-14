// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  BoardStyle.cpp
//  SnapSudoku (Qt)
//

#include "BoardStyle.h"
#include "BoardGeometry.h"
#include "GameModel.h"

#include <QPalette>

BoardTheme BoardTheme::forPalette(const QPalette& palette) {
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    BoardTheme theme;
    theme.background   = dark ? QColor(0x1e, 0x1f, 0x22) : QColor(Qt::white);
    theme.peerFill     = dark ? QColor(0x2b, 0x2f, 0x38) : QColor(0xe8, 0xee, 0xf7);
    theme.sameFill     = dark ? QColor(0x34, 0x4a, 0x6b) : QColor(0xc7, 0xd8, 0xf0);
    theme.selectedFill = dark ? QColor(0x3d, 0x6b, 0xb3) : QColor(0xa8, 0xc7, 0xfa);
    theme.conflictFill = dark ? QColor(0x5c, 0x26, 0x26) : QColor(0xfb, 0xd5, 0xd5);
    theme.givenText    = dark ? QColor(0xe6, 0xe6, 0xe6) : QColor(0x20, 0x20, 0x20);
    theme.entryText    = dark ? QColor(0x8a, 0xb4, 0xf8) : QColor(0x1a, 0x5f, 0xd0);
    theme.conflictText = dark ? QColor(0xff, 0x8a, 0x80) : QColor(0xc6, 0x28, 0x28);
    theme.noteText     = dark ? QColor(0xa8, 0xa8, 0xa8) : QColor(0x55, 0x55, 0x55);
    theme.thinLine     = dark ? QColor(0x55, 0x55, 0x55) : QColor(0xbb, 0xbb, 0xbb);
    theme.thickLine    = dark ? QColor(0xcc, 0xcc, 0xcc) : QColor(0x30, 0x30, 0x30);
    theme.uncertainLine = dark ? QColor(0xff, 0xa7, 0x40) : QColor(0xe6, 0x7e, 0x00);
    return theme;
}

BoardStyle::BoardStyle(const GameModel& model, const BoardTheme& theme, int selected, int selectedNote)
    : model_(model), theme_(theme), selected_(selected), selectedNote_(selectedNote) {}

CellStyle BoardStyle::cell(int index, double revealAlpha) const {
    CellStyle style;
    const int value = model_.value(index);
    const int selectedValue = model_.value(selected_);

    // Highlight, most important first. A number still hidden by the reveal
    // doesn't get the same-number fill, so it can't give its position away.
    if (index == selected_) {
        style.fill = theme_.selectedFill;
    } else if (model_.isConflict(index)) {
        style.fill = theme_.conflictFill;
    } else if (selectedValue != 0 && value == selectedValue && revealAlpha > 0.0) {
        style.fill = theme_.sameFill;
    } else if (Cells::SameUnit(index, selected_)) {
        style.fill = theme_.peerFill;
    }

    style.bold = model_.isGiven(index);
    style.text = model_.isConflict(index) ? theme_.conflictText
               : model_.isGiven(index)    ? theme_.givenText
                                          : theme_.entryText;
    style.text.setAlphaF(float(style.text.alphaF() * revealAlpha));
    return style;
}

NoteStyle BoardStyle::note(int index, int number) const {
    NoteStyle style;
    const bool focused = index == selected_ && number == selectedNote_;
    const bool clash = model_.isNoteConflict(index, number);
    const bool matching = isMatchingNote(index, number);

    if (focused) {
        // Light text on a solid box, red when the note clashes
        style.badge = clash ? theme_.conflictText : theme_.entryText;
        style.text = theme_.background;
    } else {
        style.text = clash ? theme_.conflictText : matching ? theme_.entryText : theme_.noteText;
    }
    style.bold = focused || clash || matching;
    return style;
}

bool BoardStyle::isMatchingNote(int index, int number) const {
    return index != selected_ && Cells::SameUnit(index, selected_) && model_.value(selected_) == 0 &&
           model_.hasNote(selected_, number) && model_.hasNote(index, number) &&
           !model_.isNoteConflict(index, number);   // red (clashing) notes keep their colour
}
