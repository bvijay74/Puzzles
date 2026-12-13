// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  BoardGeometry.h
//  SnapSudoku (Qt)
//
//  Cell numbering, and where the board, its cells and their pencil notes sit
//  inside the board widget.
//

#pragma once

#include <QPointF>
#include <QRectF>
#include <QSizeF>

#include <algorithm>

// Cells are numbered 0-80 row by row; blocks 0-8 the same way
namespace Cells {
    constexpr int kSide = 9;        // cells per row and column
    constexpr int kBlockWidth = 3;  // cells per side of a 3x3 block
    constexpr int kCount = kSide * kSide;

    constexpr int RowOf(int cell)    { return cell / kSide; }
    constexpr int ColumnOf(int cell) { return cell % kSide; }
    constexpr int IndexOf(int row, int column) { return row * kSide + column; }
    constexpr int BlockOf(int cell)  { return (RowOf(cell) / kBlockWidth) * kBlockWidth + ColumnOf(cell) / kBlockWidth; }

    // True if the two cells share a row, a column or a 3x3 block, so the same
    // number cannot appear in both (a cell is also in the same unit as itself)
    constexpr bool SameUnit(int cell, int otherCell) {
        return RowOf(cell) == RowOf(otherCell) ||
               ColumnOf(cell) == ColumnOf(otherCell) ||
               BlockOf(cell) == BlockOf(otherCell);
    }
}

// The board is the largest square that fits the widget, less a small margin, centred
class BoardGeometry {
public:
    explicit BoardGeometry(const QSizeF& widgetSize) {
        const qreal side = std::min(widgetSize.width(), widgetSize.height()) - 2 * kMargin;
        board_ = {(widgetSize.width() - side) / 2.0, (widgetSize.height() - side) / 2.0, side, side};
    }

    QRectF board() const { return board_; }
    qreal cellSize() const { return board_.width() / Cells::kSide; }

    QRectF cellRect(int index) const {
        const qreal cell = cellSize();
        return {board_.left() + Cells::ColumnOf(index) * cell, board_.top() + Cells::RowOf(index) * cell, cell, cell};
    }

    // Pencil notes 1-9 sit in a 3x3 grid inside the cell, 1 at the top left
    QRectF noteRect(int index, int number) const {
        const QRectF cell = cellRect(index);
        const qreal sub = cell.width() / Cells::kBlockWidth;
        return {cell.left() + ((number - 1) % Cells::kBlockWidth) * sub,
                cell.top() + ((number - 1) / Cells::kBlockWidth) * sub, sub, sub};
    }

    // Cell under a point, or -1 outside the board
    int indexAt(const QPointF& pos) const {
        if (!board_.contains(pos)) {
            return -1;
        }
        const int column = std::min(Cells::kSide - 1, int((pos.x() - board_.left()) / cellSize()));
        const int row = std::min(Cells::kSide - 1, int((pos.y() - board_.top()) / cellSize()));
        return Cells::IndexOf(row, column);
    }

private:
    static constexpr qreal kMargin = 4;   // keeps the thick outer lines inside the widget
    QRectF board_;
};
