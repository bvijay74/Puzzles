// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  CameraDialog.cpp
//  SnapSudoku (Qt)
//

#include "CameraDialog.h"
#include "PuzzleScanner.h"

#include <QApplication>
#include <QCamera>
#include <QCameraDevice>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QPainter>
#include <QPainterPath>
#include <QPermissions>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVideoSink>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <cmath>

namespace {
    constexpr int kFinderEvery = 10;           // frames between two looks for the grid
    constexpr int kFinderWidth = 640;          // frames are shrunk to this for the look
    constexpr double kSteadyDistance = 0.02;   // corners moving less than this (of the frame) are still
    constexpr qint64 kSteadyMs = 500;          // still for this long: capture

    // The guide frame: a centred square filling most of the preview
    QRectF GuideRect(const QRectF& preview) {
        const qreal side = std::min(preview.width(), preview.height()) * 0.85;
        return QRectF(preview.center().x() - side / 2, preview.center().y() - side / 2, side, side);
    }
}

// --- CameraView -------------------------------------------------------------------

CameraView::CameraView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void CameraView::setFrame(const QVideoFrame& frame) {
    image_ = frame.toImage();
    message_.clear();
    update();
}

void CameraView::setGrid(const QPolygonF& normalisedGrid) {
    grid_ = normalisedGrid;
    update();
}

void CameraView::setMessage(const QString& message) {
    message_ = message;
    image_ = {};
    grid_.clear();
    update();
}

void CameraView::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), Qt::black);

    if (image_.isNull()) {
        painter.setPen(Qt::white);
        painter.drawText(rect().adjusted(24, 24, -24, -24), Qt::AlignCenter | Qt::TextWordWrap,
                         message_.isEmpty() ? tr("Starting the camera…") : message_);
        return;
    }

    // The frame, scaled to fit
    QSizeF size = image_.size();
    size.scale(this->size(), Qt::KeepAspectRatio);
    const QRectF preview(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size);
    painter.drawImage(preview, image_);

    // Dim everything outside the guide frame
    const QRectF guide = GuideRect(preview);
    QPainterPath outside;
    outside.addRect(preview);
    outside.addRoundedRect(guide, 8, 8);
    painter.fillPath(outside, QColor(0, 0, 0, 110));
    painter.setPen(QPen(Qt::white, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(guide, 8, 8);

    // The grid auto-capture is watching
    if (grid_.size() == 4) {
        QPolygonF mapped;
        for (const QPointF& p : grid_) {
            mapped << QPointF(preview.left() + p.x() * preview.width(), preview.top() + p.y() * preview.height());
        }
        painter.setPen(QPen(QColor(0x34, 0xc7, 0x59), 3));
        painter.drawPolygon(mapped);
    }

    QFont font = this->font();
    font.setPointSizeF(font.pointSizeF() * 1.2);
    font.setBold(true);
    painter.setFont(font);
    const QRectF hint(preview.left(), guide.bottom() + 4, preview.width(), preview.bottom() - guide.bottom() - 4);
    const QRectF hintArea = hint.height() >= 20 ? hint : QRectF(guide.left(), guide.bottom() - 36, guide.width(), 32);
    painter.setPen(Qt::white);
    painter.drawText(hintArea, Qt::AlignCenter, tr("Fill the frame with the puzzle"));
}

// --- CameraDialog -----------------------------------------------------------------

CameraDialog::CameraDialog(QWidget* parent) : QDialog(parent), sink_(new QVideoSink(this)) {
    setWindowTitle(tr("Scan Puzzle from Camera"));

    view_ = new CameraView;
    cameras_ = new QComboBox;
    for (const QCameraDevice& device : QMediaDevices::videoInputs()) {
        cameras_->addItem(device.description());
    }
    cameras_->setVisible(cameras_->count() > 1);   // e.g. the built-in camera and an iPhone (Continuity Camera)

    autoCapture_ = new QCheckBox(tr("Capture automatically when the puzzle is still"));
    autoCapture_->setChecked(true);
    hint_ = new QLabel(tr("Hold the puzzle flat and fill the frame with it, then press Capture."));
    hint_->setWordWrap(true);

    settingsButton_ = new QPushButton(tr("Open System Settings"));
    settingsButton_->setVisible(false);
    connect(settingsButton_, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral(
            "x-apple.systempreferences:com.apple.preference.security?Privacy_Camera")));
    });

    auto* cancel = new QPushButton(tr("Cancel"));
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    captureButton_ = new QPushButton(tr("Capture"));
    captureButton_->setDefault(true);
    captureButton_->setEnabled(false);
    connect(captureButton_, &QPushButton::clicked, this, &CameraDialog::capture);

    auto* top = new QHBoxLayout;
    top->addWidget(hint_, 1);
    top->addWidget(cameras_);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(autoCapture_);
    buttons->addStretch(1);
    buttons->addWidget(settingsButton_);
    buttons->addWidget(cancel);
    buttons->addWidget(captureButton_);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(view_, 1);
    layout->addLayout(buttons);
    resize(720, 640);

    session_.setVideoSink(sink_);
    connect(sink_, &QVideoSink::videoFrameChanged, this, &CameraDialog::onFrame);
    connect(cameras_, &QComboBox::currentIndexChanged, this, &CameraDialog::startCamera);
    connect(&finder_, &QFutureWatcher<std::optional<QPolygonF>>::finished, this, &CameraDialog::onGridFound);

    requestAccess();
}

CameraDialog::~CameraDialog() {
    finder_.waitForFinished();
}

void CameraDialog::requestAccess() {
    QCameraPermission permission;
    switch (qApp->checkPermission(permission)) {
        case Qt::PermissionStatus::Undetermined:
            // macOS asks the player once; the answer comes back here
            qApp->requestPermission(permission, this, [this](const QPermission& answer) {
                if (answer.status() == Qt::PermissionStatus::Granted) {
                    startCamera(cameras_->currentIndex());
                } else {
                    showDenied();
                }
            });
            return;
        case Qt::PermissionStatus::Denied:
            showDenied();
            return;
        case Qt::PermissionStatus::Granted:
            startCamera(cameras_->currentIndex());
            return;
    }
}

void CameraDialog::showDenied() {
    view_->setMessage(tr("SnapSudoku isn't allowed to use the camera.\n\n"
                         "To allow it, open System Settings › Privacy & Security › Camera, "
                         "turn on SnapSudoku, then choose From Camera… again."));
    settingsButton_->setVisible(true);
    captureButton_->setEnabled(false);
    autoCapture_->setEnabled(false);
}

void CameraDialog::startCamera(int deviceIndex) {
    const auto devices = QMediaDevices::videoInputs();
    if (devices.isEmpty() || deviceIndex < 0 || deviceIndex >= devices.size()) {
        view_->setMessage(tr("No camera was found."));
        captureButton_->setEnabled(false);
        return;
    }
    if (camera_) {
        camera_->stop();
        camera_->deleteLater();
    }
    lastFrame_ = {};
    lastGrid_.clear();
    steadySince_.invalidate();
    captureButton_->setEnabled(false);

    camera_ = new QCamera(devices[deviceIndex], this);
    connect(camera_, &QCamera::errorOccurred, this, [this](QCamera::Error error, const QString& text) {
        if (error != QCamera::NoError) {
            view_->setMessage(tr("The camera could not be started: %1").arg(text));
            captureButton_->setEnabled(false);
        }
    });
    session_.setCamera(camera_);
    camera_->start();
}

void CameraDialog::onFrame(const QVideoFrame& frame) {
    if (!frame.isValid()) {
        return;
    }
    lastFrame_ = frame;
    view_->setFrame(frame);
    captureButton_->setEnabled(true);

    // Auto-capture: look for the grid in a smaller copy of every 10th frame
    if (autoCapture_->isChecked() && ++frameCount_ % kFinderEvery == 0 && !finder_.isRunning()) {
        QImage small = frame.toImage();
        if (small.width() > kFinderWidth) {
            small = small.scaledToWidth(kFinderWidth, Qt::FastTransformation);
        }
        finderSize_ = small.size();
        finder_.setFuture(QtConcurrent::run([small] { return PuzzleScanner::findGrid(small); }));
    }
}

void CameraDialog::onGridFound() {
    if (!isVisible()) {
        return;   // already captured or cancelled
    }
    if (!autoCapture_->isChecked() || finderSize_.isEmpty()) {
        view_->setGrid({});
        return;
    }
    const auto found = finder_.result();
    if (!found || found->size() != 4) {
        lastGrid_.clear();
        steadySince_.invalidate();
        view_->setGrid({});
        return;
    }
    QPolygonF grid;
    for (const QPointF& p : *found) {
        grid << QPointF(p.x() / finderSize_.width(), p.y() / finderSize_.height());
    }
    view_->setGrid(grid);

    bool still = lastGrid_.size() == 4;
    for (int i = 0; still && i < 4; i++) {
        const QPointF move = grid[i] - lastGrid_[i];
        still = std::hypot(move.x(), move.y()) < kSteadyDistance;
    }
    lastGrid_ = grid;
    if (!still) {
        steadySince_.start();   // moved: start timing again
        return;
    }
    if (steadySince_.isValid() && steadySince_.elapsed() >= kSteadyMs) {
        capture();
    }
}

void CameraDialog::capture() {
    if (!lastFrame_.isValid() || !isVisible()) {
        return;
    }
    captured_ = lastFrame_.toImage();
    if (!captured_.isNull()) {
        accept();
    }
}

void CameraDialog::done(int result) {
    if (camera_) {
        camera_->stop();
    }
    QDialog::done(result);
}
