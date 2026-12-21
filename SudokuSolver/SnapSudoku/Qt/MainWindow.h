// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  MainWindow.h
//  SnapSudoku (Qt)
//

#pragma once

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QMainWindow>

#include <functional>
#include <optional>

#include "GameModel.h"
#include "Puzzle.h"
#include "PuzzleScanner.h"

class BoardWidget;
class QAction;
class QDockWidget;
class QLabel;
class QMenu;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    // Takes a picture with the camera (the camera dialog); nullopt if the player
    // cancels. Tests stand in for the camera with their own.
    using CameraCapture = std::function<std::optional<QImage>(QWidget* parent)>;
    void setCameraCapture(CameraCapture capture) { cameraCapture_ = std::move(capture); }

    // Save an unsolved game (or forget a finished one) so the next launch resumes it
    void saveState() const;

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;   // an image file or picture dropped on the window is scanned
    void dropEvent(QDropEvent* event) override;

private:
    void createActions();
    void createToolBar();
    void createScanActions();   // Scan Puzzle (macOS only)
    void updateIcons();
    void setColorScheme(Qt::ColorScheme scheme);   // View › Appearance: Unknown follows the system
    bool restoreState();

    void newGame(SudokuAlgorithm::Difficulty difficulty);
    void enterPuzzle();
    void beginEditing(const SudokuAlgorithm::Board& board);   // editing mode with these numbers
    bool startEnteredPuzzle();
    void cancelEditing();   // back to the game before the puzzle was scanned or entered
    void copyPuzzle();
    void pastePuzzle();

    // Scan Puzzle: the picture is read on a worker thread, then opens in editing mode
    void scanFromCamera();
    void scanFromClipboard();
    void scanFromFile();
    void scanFile(const QString& path);
    void scanImage(const QImage& image, bool fromCamera = false);
    void onScanFinished();
    void showScanPicture(const QImage& grid);
    void hideScanPicture();
    void eraseAll();
    void solve();
    void onSolved();
    void refreshUi();

    void startClock(qint64 baseMs);
    void stopClock();
    qint64 elapsedMs() const;
    void updateClock();
    QString puzzleName() const;

    GameModel* model_;
    BoardWidget* board_;
    QFutureWatcher<SudokuAlgorithm::GeneratedPuzzle> generator_;
    std::optional<SudokuAlgorithm::Difficulty> difficulty_;   // empty = the player's own puzzle
    SudokuAlgorithm::Difficulty generatingDifficulty_{};   // of the puzzle being generated
    bool ignoreGenerated_ = false;   // the player moved on while a puzzle was being generated
    std::optional<SudokuAlgorithm::Difficulty> queuedDifficulty_;   // generate this one next

    QFutureWatcher<std::optional<PuzzleScanner::ScanResult>> scanner_;
    bool scannedPuzzle_ = false;     // the puzzle being edited came from a scan
    bool scanWanted_ = false;        // a scan is being read and the player hasn't moved on since
    bool cameraScan_ = false;        // ...and that scan was a camera picture (Retake takes another)
    bool cameraScanPending_ = false; // the scan being read is a camera picture
    CameraCapture cameraCapture_;    // empty where there is no camera support
    QMenu* scanMenu_ = nullptr;      // these stay null where scanning isn't available
    QAction* scanAction_ = nullptr;  // toolbar button
    QDockWidget* scanDock_ = nullptr;
    QLabel* scanPicture_ = nullptr;

    QAction* newPuzzleAction_;
    QAction* notesAction_;
    QAction* eraseAction_;
    QAction* undoAction_;
    QAction* solveAction_;
    QAction* startAction_;
    QAction* cancelAction_;
    QAction* retakeAction_ = nullptr;   // camera scans only
    QAction* fillAction_;
    QAction* eraseAllAction_;
    QLabel* statusLabel_;
    QLabel* clockLabel_;

    QTimer* clock_;
    QElapsedTimer running_;
    qint64 baseMs_ = 0;       // time accumulated before the clock was last started
    bool assisted_ = false;   // Solve was used, so no "well done"

    // The game before editing began, for Cancel
    struct GameBeforeEditing {
        GameModel::SavedGame game;
        std::optional<SudokuAlgorithm::Difficulty> difficulty;
        qint64 elapsedMs = 0;
        bool clockRunning = false;
        bool assisted = false;
        bool generating = false;   // a new puzzle was being generated
    };
    std::optional<GameBeforeEditing> beforeEditing_;
};
