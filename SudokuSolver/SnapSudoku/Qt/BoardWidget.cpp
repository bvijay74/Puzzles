// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  BoardWidget.cpp
//  SnapSudoku (Qt)
//

#include "BoardWidget.h"
#include "BoardGeometry.h"
#include "BoardStyle.h"
#include "GameModel.h"
#include "Icons.h"
#include "RevealAnimation.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <ranges>

using namespace Cells;

BoardWidget::BoardWidget(GameModel* model, QWidget* parent)
    : QWidget(parent), model_(model), reveal_(new RevealAnimation(this)) {
    setFocusPolicy(Qt::StrongFocus);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    connect(reveal_, &RevealAnimation::frameChanged, this, qOverload<>(&QWidget::update));
    uncertain_.fill(-1);
    connect(model_, &GameModel::changed, this, [this] {
        finishReveal();   // the board changed again (undo, new game...): stop animating
        clearCheckedUncertainCells();
        validateNoteFocus();
        update();
    });
}

void BoardWidget::revealInOrder(const std::vector<int>& order) {
    reveal_->start(order);
}

void BoardWidget::finishReveal() {
    reveal_->finish();
}

bool BoardWidget::isRevealing() const {
    return reveal_->isRunning();
}

double BoardWidget::revealAlpha(int index) const {
    return reveal_->alpha(index);
}

bool BoardWidget::isMatchingNote(int index, int number) const {
    return boardStyle().isMatchingNote(index, number);
}

void BoardWidget::setUncertainCells(const std::vector<int>& cells) {
    uncertain_.fill(-1);
    for (int i : cells) {
        if (i >= 0 && i < kCount) {
            uncertain_[i] = model_->value(i);
        }
    }
    update();
}

void BoardWidget::clearCheckedUncertainCells() {
    const bool editing = model_->mode() == GameModel::Mode::Editing;
    for (int i = 0; i < kCount; i++) {
        if (uncertain_[i] >= 0 && (!editing || model_->value(i) != uncertain_[i])) {
            uncertain_[i] = -1;
        }
    }
}

void BoardWidget::setSelectedIndex(int index, int note) {
    selected_ = std::clamp(index, 0, kCount - 1);
    selectedNote_ = note;
    validateNoteFocus();
    update();
}

void BoardWidget::validateNoteFocus() {
    if (selectedNote_ != 0 && !model_->hasNote(selected_, selectedNote_)) {
        selectedNote_ = 0;
    }
}

void BoardWidget::setNotesMode(bool on) {
    if (notesMode_ != on) {
        if (on) {
            setEraseMode(false);   // Notes and Erase are never on together
        }
        notesMode_ = on;
        emit notesModeChanged(on);
        update();
    }
}

void BoardWidget::changeEvent(QEvent* event) {
    // Light/dark switch: redraw the eraser pointer in the new colours
    if (event->type() == QEvent::PaletteChange && eraseMode_) {
        setCursor(Icons::eraserCursor(palette()));
    }
    QWidget::changeEvent(event);
}

void BoardWidget::setEraseMode(bool on) {
    if (on && notesMode_) {
        return;   // no erasing (or eraser cursor) while entering notes
    }
    if (eraseMode_ != on) {
        eraseMode_ = on;
        if (on) {
            setCursor(Icons::eraserCursor(palette()));
        } else {
            unsetCursor();
        }
        emit eraseModeChanged(on);
    }
}

void BoardWidget::enterNumber(int number) {
    if (notesMode_ && model_->mode() == GameModel::Mode::Playing) {
        model_->toggleNote(selected_, number);
        selectedNote_ = model_->hasNote(selected_, number) ? number : 0;
    } else {
        model_->setValue(selected_, number);
        selectedNote_ = 0;
    }
    update();
}

void BoardWidget::deleteAtFocus() {
    if (selectedNote_ != 0) {
        // Remove just this note and move the focus to the next one in the cell
        const int erased = selectedNote_;
        if (model_->eraseNote(selected_, erased)) {
            const auto remaining = model_->notes(selected_);
            auto next = std::ranges::find_if(remaining, [erased](int n) { return n > erased; });
            selectedNote_ = next != remaining.end() ? *next : (remaining.empty() ? 0 : remaining.back());
        }
    } else if (!model_->eraseValue(selected_)) {
        model_->eraseNotes(selected_);
    }
    update();
}

void BoardWidget::tabForward() {
    const auto notes = model_->notes(selected_);
    auto next = std::ranges::find_if(notes, [this](int n) { return n > selectedNote_; });
    if (next != notes.end()) {
        selectedNote_ = *next;                       // next pencil note in this cell
    } else {
        setSelectedIndex((selected_ + 1) % kCount);  // next cell in the row (wrapping to the next row)
    }
    update();
}

void BoardWidget::tabBackward() {
    if (selectedNote_ != 0) {
        const auto notes = model_->notes(selected_);
        auto prev = std::ranges::find_if(notes | std::views::reverse, [this](int n) { return n < selectedNote_; });
        selectedNote_ = prev != (notes | std::views::reverse).end() ? *prev : 0;
    } else {
        const int index = (selected_ + kCount - 1) % kCount;
        const auto notes = model_->notes(index);
        setSelectedIndex(index, notes.empty() ? 0 : notes.back());
    }
    update();
}

BoardGeometry BoardWidget::boardGeometry() const {
    return BoardGeometry(size());
}

BoardStyle BoardWidget::boardStyle() const {
    return BoardStyle(*model_, BoardTheme::forPalette(palette()), selected_, selectedNote_);
}

int BoardWidget::noteAt(const BoardGeometry& geometry, int index, const QPointF& pos) const {
    if (model_->value(index) != 0) {
        return 0;
    }
    for (int n : model_->notes(index)) {
        if (geometry.noteRect(index, n).contains(pos)) {
            return n;
        }
    }
    return 0;
}

void BoardWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const BoardGeometry geometry = boardGeometry();
    const BoardStyle style = boardStyle();

    painter.fillRect(geometry.board(), style.theme().background);
    for (int i = 0; i < kCount; i++) {
        paintCell(painter, geometry, style, i);
    }
    paintGrid(painter, geometry, style.theme());

    // Scanned cells to check against the picture
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(style.theme().uncertainLine, 2.5));
    for (int i = 0; i < kCount; i++) {
        if (isUncertain(i)) {
            painter.drawRoundedRect(geometry.cellRect(i).adjusted(3.5, 3.5, -3.5, -3.5), 3, 3);
        }
    }

    // Selection outline (also shows keyboard focus)
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(style.theme().entryText, 2));
        painter.drawRect(geometry.cellRect(selected_).adjusted(1.5, 1.5, -1.5, -1.5));
    }
}

// The cell's highlight, then its number or, in an empty cell, its pencil notes
void BoardWidget::paintCell(QPainter& painter, const BoardGeometry& geometry, const BoardStyle& style, int index) const {
    const QRectF rect = geometry.cellRect(index);
    const CellStyle cell = style.cell(index, reveal_->alpha(index));
    if (cell.fill) {
        painter.fillRect(rect, *cell.fill);
    }

    const int value = model_->value(index);
    if (value == 0) {
        paintNotes(painter, geometry, style, index);
        return;
    }
    if (cell.text.alpha() == 0) {
        return;   // not revealed yet
    }
    QFont font = this->font();
    font.setPixelSize(int(geometry.cellSize() * 0.6));
    font.setBold(cell.bold);
    painter.setFont(font);
    painter.setPen(cell.text);
    painter.drawText(rect, Qt::AlignCenter, QString::number(value));
}

void BoardWidget::paintNotes(QPainter& painter, const BoardGeometry& geometry, const BoardStyle& style, int index) const {
    QFont font = this->font();
    font.setPixelSize(std::max(7, int(geometry.cellSize() * 0.24)));
    for (int n : model_->notes(index)) {
        const QRectF rect = geometry.noteRect(index, n);
        const NoteStyle note = style.note(index, n);
        if (note.badge) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(*note.badge);
            painter.drawRoundedRect(rect.adjusted(2, 2, -2, -2), 3, 3);
        }
        font.setBold(note.bold);
        painter.setFont(font);
        painter.setPen(note.text);
        painter.drawText(rect, Qt::AlignCenter, QString::number(n));
    }
}

// Thin lines between cells, thick lines between blocks and around the board
void BoardWidget::paintGrid(QPainter& painter, const BoardGeometry& geometry, const BoardTheme& theme) const {
    const QRectF board = geometry.board();
    const qreal cell = geometry.cellSize();
    painter.setBrush(Qt::NoBrush);
    for (int k = 0; k <= kSide; k++) {
        const bool thick = k % kBlockWidth == 0;
        painter.setPen(QPen(thick ? theme.thickLine : theme.thinLine, thick ? 2.5 : 1.0));
        const qreal x = board.left() + k * cell;
        const qreal y = board.top() + k * cell;
        painter.drawLine(QPointF(x, board.top()), QPointF(x, board.bottom()));
        painter.drawLine(QPointF(board.left(), y), QPointF(board.right(), y));
    }
}

void BoardWidget::mousePressEvent(QMouseEvent* event) {
    finishReveal();   // a click skips the Solve animation
    const BoardGeometry geometry = boardGeometry();
    const int index = geometry.indexAt(event->position());
    if (index < 0) {
        return;
    }
    const int note = noteAt(geometry, index, event->position());
    setSelectedIndex(index, note);
    setFocus();

    if (eraseMode_) {
        // Erase mode stays on until the Erase button is pressed again (or Esc)
        if (note != 0) {
            model_->eraseNote(index, note);
        } else if (!model_->eraseValue(index)) {
            model_->eraseNotes(index);
        }
    }
}

void BoardWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (eraseMode_) {
        mousePressEvent(event);   // in erase mode a double click is just two erasing clicks
        return;
    }
    const int index = boardGeometry().indexAt(event->position());
    if (index >= 0) {
        setSelectedIndex(index);
        model_->toggleNoteAndNumber(index);
    }
}

bool BoardWidget::event(QEvent* event) {
    // Shift pressed and released on its own toggles the selected cell between its
    // single pencil note and a number. Shift+Tab, Shift+click etc. don't count.
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (!key->isAutoRepeat()) {
            if (event->type() == QEvent::KeyPress) {
                shiftAlone_ = key->key() == Qt::Key_Shift;
            } else if (key->key() == Qt::Key_Shift && shiftAlone_) {
                shiftAlone_ = false;
                finishReveal();
                model_->toggleNoteAndNumber(selected_);
                return true;
            }
        }
    } else if (event->type() == QEvent::MouseButtonPress) {
        shiftAlone_ = false;
    }

    // Tab / Shift+Tab move within the board instead of to the next widget
    if (event->type() == QEvent::KeyPress) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Tab && !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
            tabForward();
            return true;
        }
        if (key->key() == Qt::Key_Backtab) {
            tabBackward();
            return true;
        }
    }
    return QWidget::event(event);
}

void BoardWidget::keyPressEvent(QKeyEvent* event) {
    finishReveal();   // so does a key press
    const int row = RowOf(selected_), column = ColumnOf(selected_);
    const int key = event->key();

    if (key >= Qt::Key_1 && key <= Qt::Key_9 && !(event->modifiers() & Qt::ControlModifier)) {
        enterNumber(key - Qt::Key_0);
        return;
    }
    // Arrows wrap around at the edges
    switch (key) {
        case Qt::Key_Left:  setSelectedIndex(IndexOf(row, (column + kSide - 1) % kSide)); return;
        case Qt::Key_Right: setSelectedIndex(IndexOf(row, (column + 1) % kSide)); return;
        case Qt::Key_Up:    setSelectedIndex(IndexOf((row + kSide - 1) % kSide, column)); return;
        case Qt::Key_Down:  setSelectedIndex(IndexOf((row + 1) % kSide, column)); return;
        case Qt::Key_0:
        case Qt::Key_Backspace:
        case Qt::Key_Delete: deleteAtFocus(); return;
        case Qt::Key_N:      setNotesMode(!notesMode_); return;
        case Qt::Key_Escape: setEraseMode(false); return;
        default: QWidget::keyPressEvent(event);
    }
}
