// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Icons.h
//  SnapSudoku (Qt)
//
//  Toolbar icons drawn from the outline SVGs in icons/, tinted to the
//  current palette so they follow light and dark mode.
//

#pragma once

#include <QCursor>
#include <QIcon>
#include <QPalette>
#include <QString>

namespace Icons {
    // Blue used for active tools and the player's numbers (lighter in dark mode)
    QColor accent(const QPalette& palette);

    // name is the SVG's base name in icons/ (e.g. "undo").
    // Checked (On) toggle buttons show the icon in the accent colour.
    QIcon icon(const QString& name, const QPalette& palette);

    // Eraser pointer used while the Erase tool is active: dark on a light scheme, white on a dark one
    QCursor eraserCursor(const QPalette& palette);
}
