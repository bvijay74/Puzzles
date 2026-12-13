// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  RevealAnimation.h
//  SnapSudoku (Qt)
//
//  Solve's fade-in: the numbers of the given cells appear one after another.
//  A new number starts fading in every kStagger ms, and each takes kFade ms
//  to become fully opaque.
//

#pragma once

#include <QObject>

#include <array>
#include <vector>

class QVariantAnimation;

class RevealAnimation : public QObject {
    Q_OBJECT

public:
    static constexpr int kStagger = 70;
    static constexpr int kFade = 300;

    explicit RevealAnimation(QObject* parent = nullptr);

    void start(const std::vector<int>& order);   // cells in the order their numbers appear
    void finish();                               // show every number at once
    bool isRunning() const;
    double alpha(int index) const;               // opacity of a cell's number (1 when not being revealed)

signals:
    void frameChanged();   // the opacities changed: repaint

private:
    QVariantAnimation* animation_;   // its value is the time in ms since the reveal started
    std::array<int, 81> startMs_;    // when each cell starts fading in (-1 = not revealed)
};
