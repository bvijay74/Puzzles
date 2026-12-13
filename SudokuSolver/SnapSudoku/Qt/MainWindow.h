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

#include <optional>

#include "Puzzle.h"

class BoardWidget;
class GameModel;
class QAction;
class QLabel;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    // Save an unsolved game (or forget a finished one) so the next launch resumes it
    void saveState() const;

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void createActions();
    void createToolBar();
    void updateIcons();
    void setColorScheme(Qt::ColorScheme scheme);   // View › Appearance: Unknown follows the system
    bool restoreState();

    void newGame(SudokuAlgorithm::Difficulty difficulty);
    void enterPuzzle();
    bool startEnteredPuzzle();
    void copyPuzzle();
    void pastePuzzle();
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

    QAction* newPuzzleAction_;
    QAction* notesAction_;
    QAction* eraseAction_;
    QAction* undoAction_;
    QAction* solveAction_;
    QAction* startAction_;
    QAction* fillAction_;
    QAction* eraseAllAction_;
    QLabel* statusLabel_;
    QLabel* clockLabel_;

    QTimer* clock_;
    QElapsedTimer running_;
    qint64 baseMs_ = 0;       // time accumulated before the clock was last started
    bool assisted_ = false;   // Solve was used, so no "well done"
};
