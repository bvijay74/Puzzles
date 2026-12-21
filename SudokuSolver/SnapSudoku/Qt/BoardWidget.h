// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  BoardWidget.h
//  SnapSudoku (Qt)
//
//  Paints the 9x9 board and turns mouse/keyboard input into GameModel actions.
//
//  Keyboard: 1-9 enter a number (or a pencil note in Notes mode), arrows move,
//  Tab / Shift+Tab step through the cell's pencil notes and then to the
//  next / previous cell, Delete / Backspace remove the focused number or
//  note, N toggles Notes mode, Esc leaves Erase mode. Shift on its own (or a
//  double click) turns a cell's only pencil note into its number and back.
//
//  The widget handles input and selection. It hands the rest to helpers:
//  BoardGeometry (where cells and notes are), BoardStyle (their colours)
//  and RevealAnimation (Solve's fade-in).
//

#pragma once

#include <QWidget>

#include <array>
#include <vector>

class BoardGeometry;
class BoardStyle;
struct BoardTheme;
class GameModel;
class QPainter;
class RevealAnimation;

class BoardWidget : public QWidget {
    Q_OBJECT

public:
    explicit BoardWidget(GameModel* model, QWidget* parent = nullptr);

    int selectedIndex() const { return selected_; }
    void setSelectedIndex(int index, int note = 0);

    bool notesMode() const { return notesMode_; }
    void setNotesMode(bool on);

    // Erase mode: every click on a number or note erases it, until the mode is switched off.
    // It can't be turned on while Notes mode is on, and turning Notes on ends it.
    bool eraseMode() const { return eraseMode_; }
    void setEraseMode(bool on);

    // Fade the numbers of the given cells in one after another (used by Solve).
    // Any click, key press or other change to the game shows them all at once.
    void revealInOrder(const std::vector<int>& order);
    void finishReveal();
    bool isRevealing() const;
    // Opacity of a cell's number during the reveal (1 when not being revealed)
    double revealAlpha(int index) const;

    // A pencil note in a cell sharing a row, column or block with the selected cell,
    // matching one of the selected cell's notes: drawn in blue (clashing notes stay red)
    bool isMatchingNote(int index, int number) const;

    // Scanned cells the player should check against the picture: drawn with an
    // orange outline until the player changes that cell or the game starts
    void setUncertainCells(const std::vector<int>& cells);
    bool isUncertain(int index) const { return uncertain_[index] >= 0; }

    QSize sizeHint() const override { return {540, 540}; }
    QSize minimumSizeHint() const override { return {270, 270}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return width; }

signals:
    void notesModeChanged(bool on);
    void eraseModeChanged(bool on);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    BoardGeometry boardGeometry() const;   // for the widget's current size
    BoardStyle boardStyle() const;         // for the current palette and selection
    int noteAt(const BoardGeometry& geometry, int index, const QPointF& pos) const;   // note number under pos, or 0

    void paintCell(QPainter& painter, const BoardGeometry& geometry, const BoardStyle& style, int index) const;
    void paintNotes(QPainter& painter, const BoardGeometry& geometry, const BoardStyle& style, int index) const;
    void paintGrid(QPainter& painter, const BoardGeometry& geometry, const BoardTheme& theme) const;

    void enterNumber(int number);
    void deleteAtFocus();
    void tabForward();
    void tabBackward();
    void validateNoteFocus();
    void clearCheckedUncertainCells();   // the player changed them, or the game started

    GameModel* model_;
    int selected_ = 0;
    int selectedNote_ = 0;      // focused pencil note in the selected cell (0 = the cell itself)
    bool notesMode_ = false;
    bool eraseMode_ = false;
    bool shiftAlone_ = false;   // Shift is down and no other key or click has happened since

    RevealAnimation* reveal_;
    std::array<int, 81> uncertain_;   // the cell's value when it was marked uncertain, or -1
};
