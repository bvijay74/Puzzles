// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  MainWindow.cpp
//  SnapSudoku (Qt)
//

#include "MainWindow.h"
#include "BoardWidget.h"
#include "GameModel.h"
#include "Icons.h"
#ifdef SUDOKU_HAVE_CAMERA
#include "CameraDialog.h"
#endif

#include <QPushButton>
#include <QActionGroup>
#include <QStyleHints>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QImageReader>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QStandardPaths>
#include <QRandomGenerator>
#include <QSettings>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <utility>

using namespace SudokuAlgorithm;

namespace {
    constexpr Difficulty AllDifficulties[] = {Difficulty::Easy, Difficulty::Medium, Difficulty::Hard};

    QString DifficultyName(Difficulty d) {
        switch (d) {
            case Difficulty::Easy:   return QObject::tr("Easy");
            case Difficulty::Medium: return QObject::tr("Medium");
            case Difficulty::Hard:   return QObject::tr("Hard");
        }
        return {};
    }

    // Saved-game keys
    const QString kGivens     = QStringLiteral("savedGame/givens");
    const QString kValues     = QStringLiteral("savedGame/values");
    const QString kNotes      = QStringLiteral("savedGame/notes");
    const QString kSolution   = QStringLiteral("savedGame/solution");
    const QString kDifficulty = QStringLiteral("savedGame/difficulty");   // 0..2, or -1 for the player's own
    const QString kElapsed    = QStringLiteral("savedGame/elapsedMs");

    // View › Appearance: "light" or "dark"; no value means the app follows the system
    const QString kColorScheme = QStringLiteral("appearance/colorScheme");

    Qt::ColorScheme SavedColorScheme() {
        const QString scheme = QSettings().value(kColorScheme).toString();
        return scheme == QLatin1String("dark")  ? Qt::ColorScheme::Dark
             : scheme == QLatin1String("light") ? Qt::ColorScheme::Light
                                                : Qt::ColorScheme::Unknown;
    }

    QString NotesToString(const Board& notes) {
        QStringList parts;
        for (auto n : notes) {
            parts << QString::number(n);
        }
        return parts.join(',');
    }

    std::optional<Board> NotesFromString(const QString& text) {
        const auto parts = text.split(',');
        if (parts.size() != NUM_GRID_CELLS) {
            return std::nullopt;
        }
        Board notes{};
        for (int i = 0; i < NUM_GRID_CELLS; i++) {
            bool ok = false;
            notes[i] = static_cast<UShort>(parts[i].toUInt(&ok));
            if (!ok) {
                return std::nullopt;
            }
        }
        return notes;
    }

    // The local image file a drag carries, if any
    QString DroppedImageFile(const QMimeData* mime) {
        if (!mime || !mime->hasUrls() || mime->urls().size() != 1 || !mime->urls().front().isLocalFile()) {
            return {};
        }
        const QString path = mime->urls().front().toLocalFile();
        const QByteArray suffix = QFileInfo(path).suffix().toLower().toLatin1();
        return QImageReader::supportedImageFormats().contains(suffix) ? path : QString();
    }
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), model_(new GameModel(this)) {
    setWindowTitle(tr("SnapSudoku"));
    board_ = new BoardWidget(model_, this);
    clock_ = new QTimer(this);
    clock_->setInterval(1000);
    connect(clock_, &QTimer::timeout, this, &MainWindow::updateClock);

    // The light / dark choice from View › Appearance, if the player has made one
    if (const auto scheme = SavedColorScheme(); scheme != Qt::ColorScheme::Unknown) {
        QGuiApplication::styleHints()->setColorScheme(scheme);
    }

    createActions();
    createToolBar();

    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->addWidget(board_, 1);
    setCentralWidget(central);

    statusLabel_ = new QLabel;
    statusBar()->addWidget(statusLabel_, 1);
    resize(600, 700);

    connect(model_, &GameModel::changed, this, &MainWindow::refreshUi);
    connect(model_, &GameModel::solved, this, &MainWindow::onSolved);
    connect(board_, &BoardWidget::notesModeChanged, this, &MainWindow::refreshUi);
    connect(board_, &BoardWidget::eraseModeChanged, this, &MainWindow::refreshUi);
    connect(&scanner_, &QFutureWatcher<std::optional<PuzzleScanner::ScanResult>>::finished,
            this, &MainWindow::onScanFinished);

    // Puzzle generation runs on a worker thread so the window stays responsive
    connect(&generator_, &QFutureWatcher<GeneratedPuzzle>::finished, this, [this] {
        if (std::exchange(ignoreGenerated_, false)) {
            // The player has moved on: to a puzzle of their own, or to another difficulty
            if (const auto next = std::exchange(queuedDifficulty_, std::nullopt)) {
                newGame(*next);
            }
            return;
        }
        const auto generated = generator_.result();
        difficulty_ = generatingDifficulty_;
        assisted_ = false;
        model_->startGame(generated.puzzle, generated.solution);
        board_->setSelectedIndex(0);
        board_->setFocus();
        startClock(0);
    });

    // Relaunch: continue the unsolved game. First launch: a new puzzle of random difficulty.
    if (!restoreState()) {
        newGame(AllDifficulties[QRandomGenerator::global()->bounded(3)]);
    }
}

void MainWindow::createActions() {
    // Puzzle menu
    auto* puzzleMenu = menuBar()->addMenu(tr("&Puzzle"));
    auto* newMenu = puzzleMenu->addMenu(tr("New Puzzle"));
    for (auto d : AllDifficulties) {
        auto* a = newMenu->addAction(DifficultyName(d), this, [this, d] { newGame(d); });
        if (d == Difficulty::Medium) {
            a->setShortcut(QKeySequence::New);
        }
    }
    puzzleMenu->addAction(tr("Enter Your Own Puzzle"), this, &MainWindow::enterPuzzle);
    if (PuzzleScanner::kAvailable) {
        createScanActions();
        puzzleMenu->addMenu(scanMenu_);
    }
    puzzleMenu->addSeparator();
    puzzleMenu->addAction(tr("Copy Puzzle"), QKeySequence::Copy, this, &MainWindow::copyPuzzle);
    puzzleMenu->addAction(tr("Paste Puzzle"), QKeySequence::Paste, this, &MainWindow::pastePuzzle);

    // On macOS these two move into the application ("SnapSudoku") menu
    auto* about = puzzleMenu->addAction(tr("About SnapSudoku"), this, [this] {
        QMessageBox::about(this, tr("About SnapSudoku"),
            tr("<b>SnapSudoku</b><p>A Qt front end for the SudokuAlgorithm library.</p>"));
    });
    about->setMenuRole(QAction::AboutRole);
    auto* quit = puzzleMenu->addAction(tr("Quit"), QKeySequence::Quit, qApp, &QApplication::quit);
    quit->setMenuRole(QAction::QuitRole);

    // Play menu
    auto* play = menuBar()->addMenu(tr("&Play"));
    fillAction_ = play->addAction(tr("Fill All Candidates"), this, [this] { model_->fillCandidates(); });
    undoAction_ = play->addAction(tr("Undo"), QKeySequence::Undo, this, [this] {
        // Undoing the last move of a solved board (Solve, or the player's own)
        // brings the puzzle back into play, so the clock carries on from where it stopped
        if (model_->undo() && model_->mode() == GameModel::Mode::Playing &&
            !model_->isSolved() && !clock_->isActive()) {
            startClock(baseMs_);
        }
    });
    eraseAllAction_ = play->addAction(tr("Erase All"), this, &MainWindow::eraseAll);
    solveAction_ = play->addAction(tr("Solve"), this, &MainWindow::solve);

    // View menu: Appearance follows the system, or is fixed to light or dark
    auto* view = menuBar()->addMenu(tr("&View"));
    auto* appearance = view->addMenu(tr("Appearance"));
    auto* schemes = new QActionGroup(this);   // exclusive: one choice is ticked
    const Qt::ColorScheme saved = SavedColorScheme();
    const std::pair<QString, Qt::ColorScheme> choices[] = {
        {tr("System"), Qt::ColorScheme::Unknown},
        {tr("Light"),  Qt::ColorScheme::Light},
        {tr("Dark"),   Qt::ColorScheme::Dark},
    };
    for (const auto& [name, scheme] : choices) {
        auto* action = appearance->addAction(name, this, [this, scheme] { setColorScheme(scheme); });
        action->setCheckable(true);
        action->setChecked(scheme == saved);
        schemes->addAction(action);
    }
    if (scanDock_) {
        view->addSeparator();
        view->addAction(scanDock_->toggleViewAction());
    }

    // Toolbar-only actions
    newPuzzleAction_ = new QAction(tr("New Puzzle"), this);
    auto* newPuzzleMenu = new QMenu(this);
    for (auto d : AllDifficulties) {
        newPuzzleMenu->addAction(DifficultyName(d), this, [this, d] { newGame(d); });
    }
    newPuzzleMenu->addSeparator();
    newPuzzleMenu->addAction(tr("Enter Your Own Puzzle"), this, &MainWindow::enterPuzzle);
    newPuzzleAction_->setMenu(newPuzzleMenu);

    notesAction_ = new QAction(tr("Notes"), this);
    notesAction_->setCheckable(true);
    notesAction_->setToolTip(tr("Enter pencil notes instead of numbers (N)"));
    connect(notesAction_, &QAction::toggled, board_, &BoardWidget::setNotesMode);

    eraseAction_ = new QAction(tr("Erase"), this);
    eraseAction_->setCheckable(true);
    eraseAction_->setToolTip(tr("Erase mode: click numbers or notes to erase them; press again to stop"));
    connect(eraseAction_, &QAction::toggled, this, [this](bool on) {
        board_->setEraseMode(on);   // refused while Notes is on
        board_->setFocus();
        refreshUi();
    });

    startAction_ = new QAction(tr("Start"), this);
    startAction_->setToolTip(tr("Play the puzzle you entered"));
    connect(startAction_, &QAction::triggered, this, &MainWindow::startEnteredPuzzle);
    cancelAction_ = new QAction(tr("Cancel"), this);
    cancelAction_->setToolTip(tr("Go back to the game you were playing"));
    connect(cancelAction_, &QAction::triggered, this, &MainWindow::cancelEditing);

    undoAction_->setToolTip(tr("Undo the last change (⌘Z)"));
    solveAction_->setToolTip(tr("Fill in the solution"));
}

void MainWindow::createScanActions() {
    // The same three items in Puzzle › Scan Puzzle and under the toolbar's Scan button.
    // Two menus, because QAction::setMenu renames its menu after the action.
    QList<QAction*> sources;
#ifdef SUDOKU_HAVE_CAMERA
    sources << new QAction(tr("From Camera…"), this);
    connect(sources.back(), &QAction::triggered, this, &MainWindow::scanFromCamera);
    cameraCapture_ = [](QWidget* parent) -> std::optional<QImage> {
        CameraDialog dialog(parent);
        if (dialog.exec() != QDialog::Accepted) {
            return std::nullopt;
        }
        return dialog.capturedImage();
    };
    // Checking a camera scan: take the picture again (a misread, a blurred shot)
    retakeAction_ = new QAction(tr("Retake"), this);
    retakeAction_->setToolTip(tr("Take the picture again"));
    connect(retakeAction_, &QAction::triggered, this, &MainWindow::scanFromCamera);
#endif
    sources << new QAction(tr("From Clipboard"), this);
    connect(sources.back(), &QAction::triggered, this, &MainWindow::scanFromClipboard);
    sources << new QAction(tr("From Image File…"), this);
    connect(sources.back(), &QAction::triggered, this, &MainWindow::scanFromFile);

    scanMenu_ = new QMenu(tr("Scan Puzzle"), this);
    scanMenu_->addActions(sources);
    auto* toolbarMenu = new QMenu(this);
    toolbarMenu->addActions(sources);

    scanAction_ = new QAction(tr("Scan"), this);
    scanAction_->setToolTip(tr("Read a puzzle from the camera, a screenshot or an image file"));
    scanAction_->setMenu(toolbarMenu);

    // The straightened grid, beside the board, to check the numbers against
    scanPicture_ = new QLabel;
    scanPicture_->setAlignment(Qt::AlignCenter);
    scanPicture_->setMinimumSize(240, 240);
    scanDock_ = new QDockWidget(tr("Scanned Picture"), this);
    scanDock_->setObjectName(QStringLiteral("scannedPicture"));
    scanDock_->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable);
    scanDock_->setWidget(scanPicture_);
    addDockWidget(Qt::RightDockWidgetArea, scanDock_);
    scanDock_->hide();

    setAcceptDrops(true);
}

void MainWindow::createToolBar() {
    auto* bar = addToolBar(tr("Tools"));
    bar->setMovable(false);
    bar->setFloatable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    bar->setIconSize(QSize(24, 24));
    bar->setContextMenuPolicy(Qt::PreventContextMenu);

    bar->addAction(newPuzzleAction_);
    if (auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(newPuzzleAction_))) {
        button->setPopupMode(QToolButton::InstantPopup);
        // The menu arrow would overlap the label under the icon
        button->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0; }"));
    }
    if (scanAction_) {
        bar->addAction(scanAction_);
        if (auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(scanAction_))) {
            button->setPopupMode(QToolButton::InstantPopup);
            button->setStyleSheet(QStringLiteral("QToolButton::menu-indicator { image: none; width: 0; }"));
        }
    }
    bar->addAction(notesAction_);
    bar->addAction(eraseAction_);
    bar->addAction(undoAction_);
    bar->addAction(solveAction_);
    bar->addAction(startAction_);
    if (retakeAction_) {
        bar->addAction(retakeAction_);
    }
    bar->addAction(cancelAction_);

    auto* spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spacer);

    clockLabel_ = new QLabel;
    QFont f = clockLabel_->font();
    f.setPointSize(f.pointSize() + 6);
    f.setStyleHint(QFont::Monospace);
    clockLabel_->setFont(f);
    clockLabel_->setContentsMargins(0, 0, 8, 0);
    bar->addWidget(clockLabel_);

    for (auto* a : bar->actions()) {
        if (auto* w = bar->widgetForAction(a)) {
            w->setFocusPolicy(Qt::NoFocus);   // keep the keyboard on the board
        }
    }
    updateIcons();
}

void MainWindow::updateIcons() {
    const QPalette pal = palette();
    newPuzzleAction_->setIcon(Icons::icon(QStringLiteral("new-puzzle"), pal));
    notesAction_->setIcon(Icons::icon(QStringLiteral("notes"), pal));
    eraseAction_->setIcon(Icons::icon(QStringLiteral("eraser"), pal));
    undoAction_->setIcon(Icons::icon(QStringLiteral("undo"), pal));
    solveAction_->setIcon(Icons::icon(QStringLiteral("solve"), pal));
    startAction_->setIcon(Icons::icon(QStringLiteral("start"), pal));
    cancelAction_->setIcon(Icons::icon(QStringLiteral("cancel"), pal));
    if (retakeAction_) {
        retakeAction_->setIcon(Icons::icon(QStringLiteral("redo"), pal));
    }
    if (scanAction_) {
        scanAction_->setIcon(Icons::icon(QStringLiteral("scan"), pal));
    }

    // Toolbar buttons are drawn from one style sheet in every state. A rule for
    // :checked alone made a checked button use the style sheet's smaller box while
    // the others kept the native one, so toggling Notes or Erase shifted the toolbar.
    // Active Notes / Erase: blue icon (On state above), blue label and a light blue tint.
    const QColor blue = Icons::accent(pal);
    QColor tint = blue;
    tint.setAlpha(40);
    QColor hover = pal.color(QPalette::WindowText);
    hover.setAlpha(20);
    QColor pressed = hover;
    pressed.setAlpha(40);
    const QString style = QStringLiteral(
        "QToolBar QToolButton { border: none; border-radius: 6px; padding: 3px 5px; background: transparent; }"
        "QToolBar QToolButton:hover { background: %3; }"
        "QToolBar QToolButton:pressed { background: %4; }"
        "QToolBar QToolButton:checked { color: %1; background: %2; }")
        .arg(blue.name(), tint.name(QColor::HexArgb), hover.name(QColor::HexArgb), pressed.name(QColor::HexArgb));
    if (auto* bar = findChild<QToolBar*>()) {
        bar->setStyleSheet(style);
    }
}

void MainWindow::setColorScheme(Qt::ColorScheme scheme) {
    // Qt switches the palette (and on macOS the window appearance); the board,
    // icons and toolbar pick the new colours up from their PaletteChange events.
    // Unknown hands the choice back to the system.
    QGuiApplication::styleHints()->setColorScheme(scheme);
    QSettings settings;
    if (scheme == Qt::ColorScheme::Unknown) {
        settings.remove(kColorScheme);
    } else {
        settings.setValue(kColorScheme, scheme == Qt::ColorScheme::Dark ? QStringLiteral("dark") : QStringLiteral("light"));
    }
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::ThemeChange) {
        updateIcons();   // light/dark switch
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    saveState();
    QMainWindow::closeEvent(event);
}

// --- Saving and restoring -------------------------------------------------------

void MainWindow::saveState() const {
    QSettings settings;
    const bool unfinished = model_->mode() == GameModel::Mode::Playing && model_->solution() &&
                            !model_->isSolved() && !assisted_;
    if (!unfinished) {
        settings.remove(QStringLiteral("savedGame"));
        return;
    }
    settings.setValue(kGivens, QString::fromStdString(FormatBoard(model_->givens())));
    settings.setValue(kValues, QString::fromStdString(FormatBoard(model_->values())));
    settings.setValue(kNotes, NotesToString(model_->notesBoard()));
    settings.setValue(kSolution, QString::fromStdString(FormatBoard(*model_->solution())));
    settings.setValue(kDifficulty, difficulty_ ? static_cast<int>(*difficulty_) : -1);
    settings.setValue(kElapsed, elapsedMs());
}

bool MainWindow::restoreState() {
    QSettings settings;
    if (!settings.contains(kGivens)) {
        return false;
    }
    const auto givens   = ParseBoard(settings.value(kGivens).toString().toStdString());
    const auto values   = ParseBoard(settings.value(kValues).toString().toStdString());
    const auto solution = ParseBoard(settings.value(kSolution).toString().toStdString());
    const auto notes    = NotesFromString(settings.value(kNotes).toString());
    if (!givens || !values || !solution || !notes ||
        !model_->restoreGame(*givens, *values, *notes, *solution) || model_->isSolved()) {
        settings.remove(QStringLiteral("savedGame"));
        return false;
    }
    const int d = settings.value(kDifficulty, -1).toInt();
    difficulty_ = d >= 0 && d <= 2 ? std::optional(static_cast<Difficulty>(d)) : std::nullopt;
    assisted_ = false;
    board_->setSelectedIndex(0);
    board_->setFocus();
    startClock(settings.value(kElapsed, 0).toLongLong());
    refreshUi();
    statusBar()->showMessage(tr("Welcome back. Your game was restored."), 4000);
    return true;
}

// --- Puzzle actions -------------------------------------------------------------

void MainWindow::newGame(Difficulty difficulty) {
    scanWanted_ = false;   // a scan still being read is no longer wanted
    beforeEditing_.reset();
    scannedPuzzle_ = false;
    cameraScan_ = false;
    hideScanPicture();
    board_->setEraseMode(false);
    stopClock();
    statusLabel_->setText(tr("Generating a %1 puzzle…").arg(DifficultyName(difficulty).toLower()));

    if (generator_.isRunning()) {
        // One puzzle is generated at a time. The one under way is used if it has
        // the difficulty asked for; otherwise it is dropped and this one follows it.
        const bool same = difficulty == generatingDifficulty_;
        ignoreGenerated_ = !same;
        queuedDifficulty_ = same ? std::nullopt : std::optional(difficulty);
        return;
    }
    generatingDifficulty_ = difficulty;
    const auto seed = QRandomGenerator::global()->generate();
    generator_.setFuture(QtConcurrent::run([difficulty, seed] { return Generate(difficulty, seed); }));
}

void MainWindow::enterPuzzle() {
    beginEditing(Board{});
}

void MainWindow::beginEditing(const Board& board) {
    // Remember the game being left, for Cancel (but not an earlier puzzle being edited)
    if (model_->mode() != GameModel::Mode::Editing) {
        beforeEditing_ = GameBeforeEditing{model_->save(), difficulty_, elapsedMs(), clock_->isActive(),
                                           assisted_, generator_.isRunning() && !ignoreGenerated_};
    }
    ignoreGenerated_ = generator_.isRunning();   // a puzzle under way is dropped...
    queuedDifficulty_.reset();                   // ...and none follows it
    scanWanted_ = false;                         // a scan still being read is no longer wanted
    scannedPuzzle_ = false;
    cameraScan_ = false;
    hideScanPicture();
    stopClock();
    baseMs_ = 0;
    clockLabel_->clear();
    difficulty_.reset();
    board_->setNotesMode(false);
    board_->setEraseMode(false);
    board_->setUncertainCells({});
    model_->loadForEditing(board);
    board_->setSelectedIndex(0);
    board_->setFocus();
}

bool MainWindow::startEnteredPuzzle() {
    if (model_->mode() != GameModel::Mode::Editing) {
        return true;
    }
    const bool manySolutions = model_->hasManySolutions();
    if (auto error = model_->finishEditing(scannedPuzzle_)) {
        QMessageBox box(QMessageBox::Warning, tr("Can't use this puzzle"), *error, QMessageBox::Ok, this);
        if (scannedPuzzle_) {
            bool outlined = false;
            for (int i = 0; i < NUM_GRID_CELLS; i++) {
                outlined = outlined || board_->isUncertain(i);
            }
            box.setInformativeText(outlined
                ? tr("A number was probably misread. Compare the board with the picture, "
                     "starting with the cells outlined in orange.")
                : tr("A number was probably misread. Compare the board with the picture."));
        }
        box.exec();
        return false;
    }
    scannedPuzzle_ = false;
    cameraScan_ = false;
    beforeEditing_.reset();
    difficulty_.reset();
    assisted_ = false;
    startClock(0);
    refreshUi();
    const bool logical = SolveLogically(model_->givens()).has_value();
    statusBar()->showMessage(manySolutions ? tr("Puzzle accepted: it has more than one solution, and any correct one counts.")
                             : logical     ? tr("Puzzle accepted: solvable with logic alone.")
                                           : tr("Puzzle accepted: it needs techniques beyond the built-in solver."), 6000);
    return true;
}

void MainWindow::cancelEditing() {
    if (model_->mode() != GameModel::Mode::Editing || !beforeEditing_) {
        return;
    }
    const GameBeforeEditing before = *std::exchange(beforeEditing_, std::nullopt);
    scannedPuzzle_ = false;
    cameraScan_ = false;
    hideScanPicture();
    board_->setUncertainCells({});
    board_->setEraseMode(false);
    difficulty_ = before.difficulty;
    assisted_ = before.assisted;
    model_->restore(before.game);
    if (before.clockRunning) {
        startClock(before.elapsedMs);
    } else {
        baseMs_ = before.elapsedMs;
        updateClock();
    }
    if (before.generating) {
        // A new puzzle was on its way: it is wanted again, or made again if it was dropped
        if (generator_.isRunning()) {
            ignoreGenerated_ = false;
        } else {
            newGame(generatingDifficulty_);
            return;
        }
    }
    board_->setSelectedIndex(0);
    board_->setFocus();
    refreshUi();
}

void MainWindow::copyPuzzle() {
    const auto& board = model_->mode() == GameModel::Mode::Editing ? model_->values() : model_->givens();
    QApplication::clipboard()->setText(QString::fromStdString(FormatBoard(board)));
    statusBar()->showMessage(tr("Puzzle copied to the clipboard."), 3000);
}

void MainWindow::pastePuzzle() {
    // Text that reads as 81 cells is used as it is. Otherwise a picture on the
    // clipboard (a screenshot) is scanned. Text comes first because many apps
    // (spreadsheets, word processors) copy a picture of the text along with it.
    const auto board = ParseBoard(QApplication::clipboard()->text().toStdString());
    if (!board && PuzzleScanner::kAvailable) {
        if (const QMimeData* mime = QApplication::clipboard()->mimeData(); mime && mime->hasImage()) {
            scanFromClipboard();
            return;
        }
    }
    if (!board) {
        QMessageBox::information(this, tr("Paste Puzzle"),
            tr("The clipboard should hold 81 cells: digits, with 0, '.' or X for blanks."));
        return;
    }
    beginEditing(*board);
    startEnteredPuzzle();
}

// --- Scanning -------------------------------------------------------------------

void MainWindow::scanFromCamera() {
    if (!cameraCapture_) {
        return;
    }
    if (const auto picture = cameraCapture_(this)) {
        scanImage(*picture, true);
    }
}

void MainWindow::scanFromClipboard() {
    const QImage image = QApplication::clipboard()->image();
    if (image.isNull()) {
        QMessageBox box(QMessageBox::Information, tr("Scan Puzzle"),
            tr("There is no picture on the clipboard."), QMessageBox::Ok, this);
        box.setInformativeText(tr("To scan a puzzle on the screen, press ⌘⇧⌃4, select the puzzle, "
                                  "then choose Scan Puzzle › From Clipboard again."));
        box.exec();
        return;
    }
    scanImage(image);
}

void MainWindow::scanFromFile() {
    QStringList patterns;
    for (const QByteArray& format : QImageReader::supportedImageFormats()) {
        patterns << QStringLiteral("*.") + QString::fromLatin1(format);
    }
    const QString path = QFileDialog::getOpenFileName(this, tr("Scan Puzzle from Image File"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        tr("Images (%1)").arg(patterns.join(QLatin1Char(' '))));
    if (!path.isEmpty()) {
        scanFile(path);
    }
}

void MainWindow::scanFile(const QString& path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);   // phone photos: follow the EXIF orientation
    const QImage image = reader.read();
    if (image.isNull()) {
        QMessageBox::warning(this, tr("Scan Puzzle"),
            tr("“%1” could not be opened as a picture: %2").arg(QFileInfo(path).fileName(), reader.errorString()));
        return;
    }
    scanImage(image);
}

void MainWindow::scanImage(const QImage& image, bool fromCamera) {
    if (scanner_.isRunning() || image.isNull()) {
        return;
    }
    cameraScanPending_ = fromCamera;
    statusLabel_->setText(tr("Reading puzzle…"));
    QApplication::setOverrideCursor(Qt::BusyCursor);
    scanWanted_ = true;   // until the player starts another puzzle while it is read
    scanner_.setFuture(QtConcurrent::run([image] { return PuzzleScanner::scanPuzzle(image); }));
    refreshUi();
}

void MainWindow::onScanFinished() {
    QApplication::restoreOverrideCursor();
    if (!std::exchange(scanWanted_, false)) {
        refreshUi();   // the player started another puzzle meanwhile: leave it alone
        return;
    }
    const auto result = scanner_.result();
    if (!result) {
        refreshUi();
        QMessageBox box(QMessageBox::Warning, tr("No puzzle found"),
            tr("No puzzle found in the picture."), QMessageBox::Ok, this);
        box.setInformativeText(tr("Make sure the whole grid is in the picture, sharp and not too small, "
                                  "then try again. You can also type the puzzle in with Enter Your Own Puzzle."));
        box.exec();
        return;
    }

    // Editing mode, so the player checks the numbers against the picture before pressing Start
    beginEditing(result->board);
    scannedPuzzle_ = true;
    cameraScan_ = cameraScanPending_;
    std::vector<int> uncertain;
    for (int i = 0; i < NUM_GRID_CELLS; i++) {
        if (result->confidence[i] < PuzzleScanner::kUncertain) {
            uncertain.push_back(i);
        }
    }
    board_->setUncertainCells(uncertain);
    showScanPicture(result->gridImage);
    refreshUi();
}

void MainWindow::showScanPicture(const QImage& grid) {
    if (!scanDock_) {
        return;
    }
    constexpr int side = 360;
    scanPicture_->setPixmap(QPixmap::fromImage(grid.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    if (!scanDock_->isVisible() && !scanDock_->isFloating()) {
        resize(width() + side + 24, height());   // room for the picture, so the board keeps its size
    }
    scanDock_->show();
}

void MainWindow::hideScanPicture() {
    if (scanDock_ && scanDock_->isVisible()) {
        if (!scanDock_->isFloating()) {
            resize(std::max(600, width() - scanDock_->width()), height());
        }
        scanDock_->hide();
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    const QMimeData* mime = event->mimeData();
    if (PuzzleScanner::kAvailable && (!DroppedImageFile(mime).isEmpty() || mime->hasImage())) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QMimeData* mime = event->mimeData();
    if (const QString path = DroppedImageFile(mime); !path.isEmpty()) {
        event->acceptProposedAction();
        scanFile(path);
    } else if (mime->hasImage()) {
        event->acceptProposedAction();
        scanImage(qvariant_cast<QImage>(mime->imageData()));
    }
}

void MainWindow::eraseAll() {
    if (!model_->hasEntries()) {
        return;
    }
    QMessageBox box(QMessageBox::Question, tr("Erase All"),
        tr("Erase all your numbers and notes?"), QMessageBox::Cancel, this);
    box.setInformativeText(tr("This also clears the undo history."));
    auto* erase = box.addButton(tr("Erase All"), QMessageBox::DestructiveRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() == erase) {
        model_->eraseAll();
    }
}

void MainWindow::solve() {
    if (!startEnteredPuzzle()) {   // an entered puzzle is validated first
        return;
    }
    board_->setEraseMode(false);
    assisted_ = true;
    bool logical = false;
    std::vector<int> order;
    if (model_->solve(&logical, &order)) {
        board_->revealInOrder(order);   // numbers fade in in the order the solver found them
        stopClock();
        statusBar()->showMessage(logical ? tr("Solved by SudokuAlgorithm's logical solver.")
                                         : tr("Logical solver got stuck; filled in by backtracking."), 6000);
    }
}

void MainWindow::onSolved() {
    stopClock();
    updateClock();
    QSettings().remove(QStringLiteral("savedGame"));
    if (!assisted_) {
        QMessageBox::information(this, tr("Solved!"),
            tr("Well done! You solved it in %1.").arg(clockLabel_->text()));
    }
}

// --- Clock ----------------------------------------------------------------------

void MainWindow::startClock(qint64 baseMs) {
    baseMs_ = baseMs;
    running_.start();
    clock_->start();
    updateClock();
}

void MainWindow::stopClock() {
    if (clock_->isActive()) {
        baseMs_ += running_.elapsed();
        clock_->stop();
    }
}

qint64 MainWindow::elapsedMs() const {
    return baseMs_ + (clock_->isActive() ? running_.elapsed() : 0);
}

void MainWindow::updateClock() {
    const qint64 s = elapsedMs() / 1000;
    clockLabel_->setText(s >= 3600
        ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QLatin1Char('0')).arg(s % 60, 2, 10, QLatin1Char('0'))
        : QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0')));
}

// --- UI state -------------------------------------------------------------------

QString MainWindow::puzzleName() const {
    return difficulty_ ? tr("%1 puzzle").arg(DifficultyName(*difficulty_)) : tr("Your puzzle");
}

void MainWindow::refreshUi() {
    const bool editing = model_->mode() == GameModel::Mode::Editing;
    const bool playing = !editing && !model_->isSolved();

    undoAction_->setEnabled(model_->canUndo());
    eraseAllAction_->setEnabled(model_->hasEntries());
    fillAction_->setEnabled(playing);
    notesAction_->setEnabled(playing);
    eraseAction_->setEnabled(!model_->isSolved() && !board_->notesMode());   // no erasing while entering notes
    solveAction_->setEnabled(editing || playing);
    // Checking a scanned puzzle: only Start and Cancel, so the next step is clear
    const bool checkingScan = editing && scannedPuzzle_;
    startAction_->setVisible(editing);
    // Start only once the puzzle can be played: no clashing numbers, and one solution.
    // A scanned puzzle may have several (a flaw of the printed puzzle, not a misread).
    const auto& problem = model_->puzzleProblem();
    const bool scanWithManySolutions = editing && scannedPuzzle_ && model_->hasManySolutions();
    startAction_->setEnabled(editing && (!problem || scanWithManySolutions));
    startAction_->setToolTip(problem && !scanWithManySolutions ? *problem : tr("Play the puzzle you entered"));
    cancelAction_->setVisible(editing && beforeEditing_.has_value());
    for (QAction* action : {newPuzzleAction_, notesAction_, eraseAction_, undoAction_, solveAction_}) {
        action->setVisible(!checkingScan);
    }
    if (scanAction_) {
        scanAction_->setVisible(!checkingScan);
    }
    if (retakeAction_) {
        retakeAction_->setVisible(checkingScan && cameraScan_);
        retakeAction_->setEnabled(!scanner_.isRunning());
    }
    if (scanAction_) {
        scanAction_->setEnabled(!scanner_.isRunning());
        scanMenu_->setEnabled(!scanner_.isRunning());
    }

    {
        const QSignalBlocker block(notesAction_);
        notesAction_->setChecked(board_->notesMode());
    }
    {
        const QSignalBlocker block(eraseAction_);
        eraseAction_->setChecked(board_->eraseMode());
    }

    if (board_->eraseMode()) {
        statusLabel_->setText(tr("Erase mode: click numbers or notes to erase them. Press Erase again to stop."));
    } else if (scanWanted_) {   // a scan the player is waiting for
        statusLabel_->setText(tr("Reading puzzle…"));
    } else if (scanWithManySolutions) {
        statusLabel_->setText(tr("This puzzle has more than one solution. If a number was missed, add it; "
                                 "otherwise press Start: any correct solution counts."));
    } else if (editing && scannedPuzzle_ && problem) {
        statusLabel_->setText(tr("%1 A number was probably misread: compare the board with the picture.").arg(*problem));
    } else if (editing && scannedPuzzle_) {
        statusLabel_->setText(tr("Check the numbers against the picture, fix any mistakes, then press Start."));
    } else if (editing && problem && model_->hasEntries()) {
        statusLabel_->setText(tr("%1 Start is available once the puzzle has exactly one solution.").arg(*problem));
    } else if (editing) {
        statusLabel_->setText(tr("Type the puzzle's numbers, then press Start (or Solve)."));
    } else if (model_->isSolved()) {
        statusLabel_->setText(tr("%1 — solved").arg(puzzleName()));
    } else {
        statusLabel_->setText(tr("%1 — %n cell(s) left%2", nullptr, model_->emptyCount())
            .arg(puzzleName(), board_->notesMode() ? tr("  •  entering pencil notes") : QString()));
    }
}
