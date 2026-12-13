// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  RevealAnimation.cpp
//  SnapSudoku (Qt)
//

#include "RevealAnimation.h"

#include <QVariantAnimation>

#include <algorithm>

RevealAnimation::RevealAnimation(QObject* parent)
    : QObject(parent), animation_(new QVariantAnimation(this)) {
    startMs_.fill(-1);
    connect(animation_, &QVariantAnimation::valueChanged, this, &RevealAnimation::frameChanged);
    connect(animation_, &QVariantAnimation::finished, this, [this] {
        startMs_.fill(-1);
        emit frameChanged();
    });
}

void RevealAnimation::start(const std::vector<int>& order) {
    animation_->stop();
    startMs_.fill(-1);
    if (order.empty()) {
        return;
    }
    int startMs = 0;
    for (int index : order) {
        startMs_[index] = startMs;
        startMs += kStagger;
    }
    // Runs until the last number, which starts kStagger ms before startMs, has faded in
    const int durationMs = startMs - kStagger + kFade;
    animation_->setStartValue(0);
    animation_->setEndValue(durationMs);
    animation_->setDuration(durationMs);
    animation_->start();
    emit frameChanged();
}

void RevealAnimation::finish() {
    if (animation_->state() != QAbstractAnimation::Stopped) {
        animation_->stop();
    }
    startMs_.fill(-1);
    emit frameChanged();
}

bool RevealAnimation::isRunning() const {
    return animation_->state() == QAbstractAnimation::Running;
}

double RevealAnimation::alpha(int index) const {
    if (!isRunning() || startMs_[index] < 0) {
        return 1.0;
    }
    const int elapsedMs = animation_->currentValue().toInt() - startMs_[index];
    return std::clamp(elapsedMs / double(kFade), 0.0, 1.0);
}
