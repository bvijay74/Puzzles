// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  CameraDialog.h
//  SnapSudoku (Qt)
//
//  Scan Puzzle › From Camera…: a live preview with a square guide frame.
//  Capture (or, with auto-capture on, holding the puzzle still for half a
//  second) takes the last frame and reads it; the digits read are drawn in a
//  square beside the guide, green when sure, orange when unsure and red when
//  wrong (unread or clashing). With auto-capture, a reading that is all green
//  shows a tick for a second and is used; any other keeps the camera looking.
//  Capture freezes the frame until the player chooses Use Puzzle or Retake.
//  The caller reads the frame with capturedImage() after exec() returns Accepted.
//
//  The frames are drawn by CameraView itself rather than a QVideoWidget,
//  because on macOS widgets can't reliably be drawn on top of a video widget.
//

#pragma once

#include <QDialog>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QImage>
#include <QMediaCaptureSession>
#include <QPolygonF>
#include <QVideoFrame>

#include <array>
#include <optional>

#include "PuzzleScanner.h"

class QCamera;
class QCheckBox;
class QComboBox;
class QLabel;
class QPainter;
class QPushButton;
class QVideoSink;

// How sure the reading of each cell is, for the colours of its digit
enum class ReadingLevel { Empty, Sure, Unsure, Wrong };
struct ReadingCheck {
    std::array<ReadingLevel, NUM_GRID_CELLS> cells{};
    bool allSure = false;   // every digit sure, none clashing, and the puzzle has exactly one solution
};
// Wrong: ink no digit was read from, or a digit clashing with another
ReadingCheck CheckReading(const PuzzleScanner::ScanResult& result);

// Draws the camera frames, the guide frame, the grid found by auto-capture and
// the digits read from the captured frame
class CameraView : public QWidget {
    Q_OBJECT

public:
    explicit CameraView(QWidget* parent = nullptr);

    void setFrame(const QVideoFrame& frame);
    // Corners of the grid found in the frame, normalised to 0..1; empty for none
    void setGrid(const QPolygonF& normalisedGrid);
    void setMessage(const QString& message);   // shown instead of the preview

    // The square beside the guide frame: hidden, "Reading…", "No puzzle found" or the
    // digits read; the tick below it marks a reading that is all sure
    void hideReading();
    void showReading();
    void showReadingResult(const std::optional<PuzzleScanner::ScanResult>& result);
    void setTick(bool tick);

    QSize sizeHint() const override { return {640, 480}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    enum class Panel { None, Reading, NotFound, Result };
    void paintReading(QPainter& painter, const QRectF& preview, const QRectF& guide);

    QImage image_;
    QPolygonF grid_;
    QString message_;
    Panel panel_ = Panel::None;
    SudokuAlgorithm::Board board_{};
    ReadingCheck check_;
    bool tick_ = false;
};

class CameraDialog : public QDialog {
    Q_OBJECT

public:
    explicit CameraDialog(QWidget* parent = nullptr);
    ~CameraDialog() override;

    QImage capturedImage() const { return captured_; }

    void done(int result) override;

private:
    void requestAccess();
    void showDenied();
    void startCamera(int deviceIndex);
    void onFrame(const QVideoFrame& frame);
    void onGridFound();
    void capture(bool automatic = false);
    void onRead();
    void resumeLive();   // back to the live picture after a frozen capture


    CameraView* view_;
    QComboBox* cameras_;
    QCheckBox* autoCapture_;
    QLabel* hint_;
    QPushButton* captureButton_;   // Capture, or Use Puzzle while a capture is frozen
    QPushButton* retakeButton_;
    QPushButton* settingsButton_;

    QMediaCaptureSession session_;
    QCamera* camera_ = nullptr;
    QVideoSink* sink_;
    QVideoFrame lastFrame_;
    QImage captured_;

    // Reading a captured frame, off the UI thread
    QFutureWatcher<std::optional<PuzzleScanner::ScanResult>> reader_;
    QImage reading_;           // the frame being read or last read
    bool readingAutomatic_ = false;
    bool frozen_ = false;      // the preview shows the captured frame, waiting for the player
    bool done_ = false;        // an all-sure reading is being shown before it's used

    // Capture log, for debugging the scanner: with SNAPSUDOKU_CAPTURE_DIR set, every
    // frame read is saved there (capture-N.png), with the straightened grid
    // (capture-N-grid.png) and a line in captures.log saying what was read
    QString logDir_;
    int logCount_ = 0;
    QElapsedTimer readTimer_;
    void logReading(const std::optional<PuzzleScanner::ScanResult>& result);

    // Auto-capture: the grid is looked for in every 10th frame, off the UI thread
    int frameCount_ = 0;
    QFutureWatcher<std::optional<QPolygonF>> finder_;
    QSizeF finderSize_;
    QPolygonF lastGrid_;           // normalised; empty when no grid was found
    QElapsedTimer steadySince_;    // started when the grid stopped moving
};
