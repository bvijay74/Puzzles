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

#include "SudokuScannerCore/SudokuScanner.h"
#include "PuzzleScanner.h"

#include <QApplication>
#include <QCamera>
#include <QCameraDevice>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaDevices>
#include <QPainter>
#include <QPainterPath>
#include <QPermissions>
#include <QPushButton>
#include <QTimer>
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
    constexpr int kSide = 9;                   // cells per row and column
    constexpr int kTickMs = 1000;              // an all-sure reading is shown this long, then used

    // Digit colours on the reading square's white
    const QColor kSureColour(0x1e, 0x9e, 0x45), kUnsureColour(0xe0, 0x78, 0x00), kWrongColour(0xd7, 0x00, 0x15);

    // The guide frame: a centred square filling most of the preview
    QRectF GuideRect(const QRectF& preview) {
        const qreal side = std::min(preview.width(), preview.height()) * 0.85;
        return QRectF(preview.center().x() - side / 2, preview.center().y() - side / 2, side, side);
    }
}

// The scanner library's check, in the camera window's types
ReadingCheck CheckReading(const PuzzleScanner::ScanResult& result) {
    SudokuScanner::Board board{};
    std::array<float, SudokuScanner::kCells> confidence{};
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        board[i] = std::uint8_t(result.board[i]);
        confidence[i] = result.confidence[i];
    }
    const auto check = SudokuScanner::checkReading(board, confidence);
    ReadingCheck converted;
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        switch (check.cells[i]) {
        case SudokuScanner::Level::Empty: converted.cells[i] = ReadingLevel::Empty; break;
        case SudokuScanner::Level::Sure: converted.cells[i] = ReadingLevel::Sure; break;
        case SudokuScanner::Level::Unsure: converted.cells[i] = ReadingLevel::Unsure; break;
        case SudokuScanner::Level::Wrong: converted.cells[i] = ReadingLevel::Wrong; break;
        }
    }
    converted.allSure = check.allSure;
    return converted;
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

void CameraView::hideReading() {
    panel_ = Panel::None;
    tick_ = false;
    update();
}

void CameraView::showReading() {
    panel_ = Panel::Reading;
    tick_ = false;
    update();
}

void CameraView::showReadingResult(const std::optional<PuzzleScanner::ScanResult>& result) {
    panel_ = result ? Panel::Result : Panel::NotFound;
    if (result) {
        board_ = result->board;
        check_ = CheckReading(*result);
    }
    tick_ = false;
    update();
}

void CameraView::setTick(bool tick) {
    tick_ = tick;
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

    paintReading(painter, preview, guide);

    QFont font = this->font();
    font.setPointSizeF(font.pointSizeF() * 1.2);
    font.setBold(true);
    painter.setFont(font);
    const QRectF hint(preview.left(), guide.bottom() + 4, preview.width(), preview.bottom() - guide.bottom() - 4);
    const QRectF hintArea = hint.height() >= 20 ? hint : QRectF(guide.left(), guide.bottom() - 36, guide.width(), 32);
    painter.setPen(Qt::white);
    painter.drawText(hintArea, Qt::AlignCenter, tr("Fill the frame with the puzzle"));
}

// The reading square: beside the guide frame where there is room (a wide camera
// picture), otherwise over the guide frame's top right corner
void CameraView::paintReading(QPainter& painter, const QRectF& preview, const QRectF& guide) {
    if (panel_ == Panel::None) {
        return;
    }
    constexpr qreal kMargin = 12;
    const qreal room = preview.right() - guide.right() - 2 * kMargin;
    qreal side = std::min(guide.height() * 0.5, room);
    QRectF square;
    if (side >= 120) {
        square = QRectF(guide.right() + kMargin + (room - side) / 2, guide.top() + kMargin, side, side);
    } else {
        side = guide.width() * 0.42;
        square = QRectF(guide.right() - side - kMargin, guide.top() + kMargin, side, side);
    }
    painter.save();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 128));
    painter.drawRect(square);

    const qreal cell = side / kSide;
    if (panel_ == Panel::Result) {
        for (int k = 0; k <= kSide; k++) {   // thin cell lines, thick block lines
            painter.setPen(QPen(Qt::black, k % 3 == 0 ? 2.0 : 0.75));
            painter.drawLine(QPointF(square.left() + k * cell, square.top()), QPointF(square.left() + k * cell, square.bottom()));
            painter.drawLine(QPointF(square.left(), square.top() + k * cell), QPointF(square.right(), square.top() + k * cell));
        }
        QFont digits = font();
        digits.setPixelSize(std::max(8, int(cell * 0.7)));
        digits.setWeight(QFont::DemiBold);   // readable over the camera picture behind
        painter.setFont(digits);
        for (int i = 0; i < NUM_GRID_CELLS; i++) {
            const ReadingLevel level = check_.cells[i];
            if (level == ReadingLevel::Empty) {
                continue;
            }
            painter.setPen(level == ReadingLevel::Sure ? kSureColour : level == ReadingLevel::Unsure ? kUnsureColour : kWrongColour);
            const QRectF box(square.left() + (i % kSide) * cell, square.top() + (i / kSide) * cell, cell, cell);
            painter.drawText(box, Qt::AlignCenter, board_[i] ? QString::number(board_[i]) : QStringLiteral("?"));
        }
    } else {
        painter.setPen(QPen(Qt::black, 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(square);
        painter.setPen(panel_ == Panel::NotFound ? kWrongColour : QColor(Qt::black));
        painter.drawText(square.adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap,
                         panel_ == Panel::NotFound ? tr("No puzzle found") : tr("Reading…"));
    }

    if (tick_) {   // a green disc with a white tick, under the square
        const qreal disc = std::max(28.0, side * 0.2);
        QRectF circle(square.center().x() - disc / 2, square.bottom() + kMargin, disc, disc);
        if (circle.bottom() > preview.bottom()) {
            circle.moveBottom(square.bottom() - kMargin);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x34, 0xc7, 0x59));
        painter.drawEllipse(circle);
        QPainterPath check;
        check.moveTo(circle.left() + disc * 0.27, circle.top() + disc * 0.53);
        check.lineTo(circle.left() + disc * 0.43, circle.top() + disc * 0.68);
        check.lineTo(circle.left() + disc * 0.73, circle.top() + disc * 0.35);
        painter.setPen(QPen(Qt::white, disc * 0.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(check);
    }
    painter.restore();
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
    retakeButton_ = new QPushButton(tr("Retake"));
    retakeButton_->setVisible(false);
    connect(retakeButton_, &QPushButton::clicked, this, &CameraDialog::resumeLive);
    captureButton_ = new QPushButton(tr("Capture"));
    captureButton_->setDefault(true);
    captureButton_->setEnabled(false);
    connect(captureButton_, &QPushButton::clicked, this, [this] {
        if (frozen_) {
            captured_ = reading_;   // Use Puzzle
            accept();
        } else {
            capture();
        }
    });

    auto* top = new QHBoxLayout;
    top->addWidget(hint_, 1);
    top->addWidget(cameras_);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(autoCapture_);
    buttons->addStretch(1);
    buttons->addWidget(settingsButton_);
    buttons->addWidget(cancel);
    buttons->addWidget(retakeButton_);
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
    connect(&reader_, &QFutureWatcher<std::optional<PuzzleScanner::ScanResult>>::finished, this, &CameraDialog::onRead);
    connect(autoCapture_, &QCheckBox::toggled, this, [this](bool on) {
        if (!on) {
            view_->setGrid({});
        }
    });

    logDir_ = qEnvironmentVariable("SNAPSUDOKU_CAPTURE_DIR");
    if (!logDir_.isEmpty()) {
        QDir().mkpath(logDir_);
        for (const QString& name : QDir(logDir_).entryList({QStringLiteral("capture-*.png")})) {   // after earlier runs
            logCount_ = std::max(logCount_, name.section(u'-', 1, 1).section(u'.', 0, 0).toInt());
        }
    }

    requestAccess();
}

void CameraDialog::logReading(const std::optional<PuzzleScanner::ScanResult>& result) {
    if (logDir_.isEmpty()) {
        return;
    }
    QFile file(QDir(logDir_).filePath(QStringLiteral("captures.log")));
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return;
    }
    QTextStream out(&file);
    out << "capture-" << logCount_ << (readingAutomatic_ ? " auto " : " manual ") << reading_.width() << "x"
        << reading_.height() << " " << readTimer_.elapsed() << "ms ";
    if (!result) {
        out << "no puzzle\n";
        return;
    }
    result->gridImage.save(QDir(logDir_).filePath(QStringLiteral("capture-%1-grid.png").arg(logCount_)));
    const ReadingCheck check = CheckReading(*result);
    QString board, levels;
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        board += result->board[i] ? QChar(u'0' + result->board[i]) : QChar(u'.');
        const ReadingLevel level = check.cells[i];
        levels += level == ReadingLevel::Empty ? u'.' : level == ReadingLevel::Sure ? u'g' : level == ReadingLevel::Unsure ? u'o' : u'r';
    }
    out << (check.allSure ? "SURE " : "unsure ") << board << " " << levels << "\n";
}

CameraDialog::~CameraDialog() {
    finder_.waitForFinished();
    reader_.waitForFinished();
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
    if (frozen_ || done_) {
        return;   // the captured frame stays on show
    }
    lastFrame_ = frame;
    view_->setFrame(frame);
    captureButton_->setEnabled(true);

    // Auto-capture: look for the grid in a smaller copy of every 10th frame
    if (autoCapture_->isChecked() && !reader_.isRunning() && ++frameCount_ % kFinderEvery == 0 &&
        !finder_.isRunning()) {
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
    if (frozen_ || done_ || reader_.isRunning()) {
        return;   // a capture is being read or shown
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
        capture(true);
    }
}

// Read the last frame. Capture (automatic = false) freezes it for the player to
// use or retake; auto-capture keeps the camera live unless the reading is all sure.
void CameraDialog::capture(bool automatic) {
    if (!lastFrame_.isValid() || !isVisible() || reader_.isRunning() || done_) {
        return;
    }
    const QImage frame = lastFrame_.toImage();
    if (frame.isNull()) {
        return;
    }
    reading_ = frame;
    readingAutomatic_ = automatic;
    if (!automatic) {
        frozen_ = true;
        view_->setGrid({});
        captureButton_->setText(tr("Use Puzzle"));
        captureButton_->setEnabled(false);   // until it is read
        retakeButton_->setVisible(true);
        hint_->setText(tr("Check the numbers read against the picture, then press Use Puzzle, or Retake."));
    }
    view_->showReading();
    if (!logDir_.isEmpty()) {
        frame.save(QDir(logDir_).filePath(QStringLiteral("capture-%1.png").arg(++logCount_)));
    }
    readTimer_.start();
    reader_.setFuture(QtConcurrent::run([frame] { return PuzzleScanner::scanPuzzle(frame); }));
}

void CameraDialog::onRead() {
    if (!isVisible()) {
        return;
    }
    const auto result = reader_.result();
    logReading(result);
    view_->showReadingResult(result);
    if (frozen_) {
        captureButton_->setEnabled(result.has_value());
        view_->setTick(result && CheckReading(*result).allSure);
        return;
    }
    if (!readingAutomatic_) {
        return;   // Retake was pressed while it was read
    }
    if (result && CheckReading(*result).allSure) {
        // Show the tick (over the frame it was read from) for a moment, then use it
        done_ = true;
        view_->setFrame(QVideoFrame(reading_));
        view_->setGrid({});
        view_->setTick(true);
        captureButton_->setEnabled(false);
        QTimer::singleShot(kTickMs, this, [this] {
            if (isVisible()) {
                captured_ = reading_;
                accept();
            }
        });
        return;
    }
    steadySince_.start();   // not sure enough: look again once the puzzle has been still a while
}

void CameraDialog::resumeLive() {
    frozen_ = false;
    retakeButton_->setVisible(false);
    captureButton_->setText(tr("Capture"));
    captureButton_->setEnabled(lastFrame_.isValid());
    hint_->setText(tr("Hold the puzzle flat and fill the frame with it, then press Capture."));
    view_->hideReading();
    lastGrid_.clear();
    steadySince_.invalidate();
}

void CameraDialog::done(int result) {
    if (camera_) {
        camera_->stop();
    }
    QDialog::done(result);
}
