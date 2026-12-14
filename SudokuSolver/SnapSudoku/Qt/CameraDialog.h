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
//  second) takes the last frame; the caller reads it with capturedImage()
//  after exec() returns Accepted.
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

#include <optional>

class QCamera;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QVideoSink;

// Draws the camera frames, the guide frame and the grid found by auto-capture
class CameraView : public QWidget {
    Q_OBJECT

public:
    explicit CameraView(QWidget* parent = nullptr);

    void setFrame(const QVideoFrame& frame);
    // Corners of the grid found in the frame, normalised to 0..1; empty for none
    void setGrid(const QPolygonF& normalisedGrid);
    void setMessage(const QString& message);   // shown instead of the preview

    QSize sizeHint() const override { return {640, 480}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QImage image_;
    QPolygonF grid_;
    QString message_;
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
    void capture();

    CameraView* view_;
    QComboBox* cameras_;
    QCheckBox* autoCapture_;
    QLabel* hint_;
    QPushButton* captureButton_;
    QPushButton* settingsButton_;

    QMediaCaptureSession session_;
    QCamera* camera_ = nullptr;
    QVideoSink* sink_;
    QVideoFrame lastFrame_;
    QImage captured_;

    // Auto-capture: the grid is looked for in every 10th frame, off the UI thread
    int frameCount_ = 0;
    QFutureWatcher<std::optional<QPolygonF>> finder_;
    QSizeF finderSize_;
    QPolygonF lastGrid_;           // normalised; empty when no grid was found
    QElapsedTimer steadySince_;    // started when the grid stopped moving
};
