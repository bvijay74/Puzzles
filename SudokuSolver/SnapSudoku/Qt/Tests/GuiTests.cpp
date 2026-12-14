// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  GuiTests.cpp
//  SnapSudoku (Qt)
//
//  Behaviour tests for the game model, the board's keyboard/mouse handling
//  and the main window's save/restore. Set SUDOKU_SCREENSHOTS=<dir> to also
//  save screenshots of the window.
//

#include <QApplication>
#include <QClipboard>
#include <QMessageBox>
#include <QPainter>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QTransform>
#include <QTest>
#include <QToolBar>
#include <QToolButton>
#include <QMenu>
#include <QMenuBar>
#include <QLabel>
#include <QPalette>
#include <QStyleHints>

#include "BoardStyle.h"
#include "BoardWidget.h"
#include "GameModel.h"
#include "MainWindow.h"
#include "PuzzleScanner.h"

using namespace SudokuAlgorithm;

namespace {
    // Sample puzzle from the console solver
    Board SamplePuzzle() {
        return *ParseBoard(
            "X 3 1 6 X 7 X X X  6 X X 8 X X 2 5 7  8 X X X 9 X 6 X 3"
            "4 X X X X X 8 3 2  X 1 X X 6 9 X X X  7 X 3 2 4 X X X 6"
            "9 X 2 4 X 1 X 7 8  X 8 5 X X X X X 9  3 X 4 X X X X 6 1");
    }
}

class GuiTests : public QObject {
    Q_OBJECT

private:
    QTemporaryDir settingsDir_;

    void start(GameModel& model) {
        auto puzzle = SamplePuzzle();
        model.startGame(puzzle, *SolveByBacktracking(puzzle));
    }

    void shoot(QWidget& w, const char* name) {
        const QString dir = qEnvironmentVariable("SUDOKU_SCREENSHOTS");
        if (!dir.isEmpty()) {
            w.grab().save(dir + "/" + name + ".png");
        }
    }

    // The sample puzzle as the app draws it: a picture to scan with no copyright issues
    QImage renderedSample() {
        GameModel model;
        model.startGame(SamplePuzzle(), *SolveByBacktracking(SamplePuzzle()));
        BoardWidget board(&model);
        board.resize(540, 540);
        return board.grab().toImage();
    }

    // The same picture, tilted and in perspective on a larger grey background (like a photo)
    QImage tiltedSample() {
        const QImage flat = renderedSample();
        QImage photo(1000, 900, QImage::Format_ARGB32_Premultiplied);
        photo.fill(QColor(0x8a, 0x84, 0x7a));
        QTransform transform;
        const QPolygonF from({QPointF(0, 0), QPointF(flat.width(), 0),
                              QPointF(flat.width(), flat.height()), QPointF(0, flat.height())});
        const QPolygonF to({QPointF(170, 110), QPointF(800, 70), QPointF(850, 780), QPointF(120, 820)});
        if (!QTransform::quadToQuad(from, to, transform)) {
            return {};
        }
        QPainter painter(&photo);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.setTransform(transform);
        painter.drawImage(0, 0, flat);
        return photo;
    }

    static QMenu* findMenu(QWidget& window, const QString& title) {
        for (auto* menu : window.findChildren<QMenu*>()) {
            if (menu->title() == title) {
                return menu;
            }
        }
        return nullptr;
    }

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName("SnapSudokuQtTests");
        QCoreApplication::setApplicationName("GuiTests");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir_.path());
    }

    void numbersDoNotClearOtherNotes() {
        GameModel model;
        start(model);
        model.toggleNote(4, 2);           // note 2 in r1c5
        model.setValue(0, 2);             // place 2 in r1c1 (same row)
        QVERIFY(model.hasNote(4, 2));     // not auto-removed...
        QVERIFY(model.isNoteConflict(4, 2));   // ...but flagged as a clash
        model.setValue(1 * 9 + 1, 2);     // r2c2 is in r1c1's block: duplicate 2
        QVERIFY(model.isConflict(0));
        QVERIFY(model.isConflict(10));
    }

    void fillCandidatesReplacesNotesKeepsNumbers() {
        GameModel model;
        start(model);
        model.setValue(0, 5);
        model.toggleNote(4, 7);           // 7 is already in row 1: not a candidate
        model.fillCandidates();
        QCOMPARE(model.value(0), 5);
        QVERIFY(!model.hasNote(4, 7));
        QVERIFY(model.hasNote(4, 2));
        for (int i = 0; i < 81; i++) {
            for (int n : model.notes(i)) {
                QVERIFY(!model.isNoteConflict(i, n));
            }
        }
    }

    void undoStepsAndEraseAll() {
        GameModel model;
        start(model);
        model.setValue(0, 5);
        model.setValue(0, 4);
        model.toggleNote(4, 2);
        QVERIFY(model.undo());
        QVERIFY(!model.hasNote(4, 2));
        QVERIFY(model.undo());
        QCOMPARE(model.value(0), 5);
        QVERIFY(model.undo());
        QCOMPARE(model.value(0), 0);
        QVERIFY(!model.canUndo());

        model.setValue(0, 5);
        model.toggleNote(4, 2);
        model.eraseAll();
        QCOMPARE(model.values(), model.givens());
        QVERIFY(!model.hasEntries());
        QVERIFY(!model.canUndo());
    }

    void solveRevealsCellsInOrder() {
        GameModel model;
        start(model);
        const int correct = 0, wrong = 4;          // r1c1 is 2 and r1c5 is 5 in the solution
        model.setValue(correct, model.solution()->at(correct));
        model.setValue(wrong, model.solution()->at(wrong) % 9 + 1);

        std::vector<int> order;
        bool logical = false;
        QVERIFY(model.solve(&logical, &order));
        QVERIFY(logical);
        QVERIFY(model.isSolved());

        // Every empty or wrong cell exactly once; givens and correct entries are left alone
        std::vector<int> sorted = order;
        std::ranges::sort(sorted);
        QVERIFY(std::ranges::adjacent_find(sorted) == sorted.end());
        int expected = 0;
        for (int i = 0; i < 81; i++) {
            const bool shouldReveal = !model.isGiven(i) && i != correct;
            expected += shouldReveal;
            QCOMPARE(std::ranges::binary_search(sorted, i), shouldReveal);
        }
        QCOMPARE(int(order.size()), expected);

        BoardWidget board(&model);
        board.resize(450, 450);
        board.revealInOrder(order);
        QVERIFY(board.isRevealing());
        QCOMPARE(board.revealAlpha(order.back()), 0.0);   // the last number has not started
        QCOMPARE(board.revealAlpha(correct), 1.0);
        QTRY_VERIFY(board.revealAlpha(order.front()) > 0.0);
        QVERIFY(board.revealAlpha(order.back()) < 1.0);    // ...one after another
        shoot(board, "reveal");

        board.finishReveal();
        QVERIFY(!board.isRevealing());
        for (int i : order) {
            QCOMPARE(board.revealAlpha(i), 1.0);
        }

        // Undo while revealing stops the animation
        board.revealInOrder(order);
        QVERIFY(model.undo());
        QVERIFY(!board.isRevealing());

        // Left alone, the reveal ends by itself
        QVERIFY(model.solve(nullptr, &order));
        board.revealInOrder(order);
        QTRY_VERIFY_WITH_TIMEOUT(!board.isRevealing(), 10000);
        QCOMPARE(board.revealAlpha(order.back()), 1.0);
    }

    void matchingNotesInPeersAreHighlighted() {
        GameModel model;
        start(model);
        BoardWidget board(&model);
        // Sample row 1: "X 3 1 6 X 7 X X X" -> r1c1 (0), r1c5 (4), r1c7 (6) are empty
        model.toggleNote(0, 2);
        model.toggleNote(0, 4);
        model.toggleNote(4, 2);     // same row, same note: blue
        model.toggleNote(4, 5);     // same row, different note: unchanged
        model.toggleNote(4, 4);     // same note, but column 5 already has a 4: stays red
        model.toggleNote(40, 2);    // r5c5: not a peer of r1c1
        board.setSelectedIndex(0);
        board.resize(450, 450);
        shoot(board, "matching-notes");

        QVERIFY(board.isMatchingNote(4, 2));
        QVERIFY(!board.isMatchingNote(4, 5));
        QCOMPARE(board.isMatchingNote(4, 4), !model.isNoteConflict(4, 4));   // red notes keep their colour
        QVERIFY(model.isNoteConflict(4, 4));   // column 5 has a 4 (r6c5), so this one stays red
        QVERIFY(!board.isMatchingNote(40, 2));
        QVERIFY(!board.isMatchingNote(0, 2));   // the selected cell itself

        // Selecting a cell with a number (or no notes) highlights nothing
        board.setSelectedIndex(1);
        QVERIFY(!board.isMatchingNote(4, 2));
    }

    void boardStyleColours() {
        GameModel model;
        start(model);
        const BoardTheme theme = BoardTheme::forPalette(QPalette(Qt::white));
        // Sample row 1: "X 3 1 6 X 7 X X X"
        model.setValue(6, 3);       // r1c7: clashes with the given 3 in r1c2
        model.toggleNote(0, 2);
        model.toggleNote(0, 3);     // 3 is already in row 1: red
        model.toggleNote(4, 2);     // same note as r1c1, in its row: blue
        model.toggleNote(4, 5);     // not in r1c1: plain

        const BoardStyle style(model, theme, 0, 2);   // r1c1 selected, its note 2 focused
        QCOMPARE(*style.cell(0).fill, theme.selectedFill);
        QCOMPARE(*style.cell(6).fill, theme.conflictFill);
        QCOMPARE(style.cell(6).text, theme.conflictText);
        QCOMPARE(*style.cell(1).fill, theme.conflictFill);   // the given 3 clashes too...
        QVERIFY(style.cell(1).bold);                          // ...and stays bold
        QCOMPARE(*style.cell(4).fill, theme.peerFill);
        QVERIFY(!style.cell(80).fill);                         // r9c9 is not a peer of r1c1

        const NoteStyle focused = style.note(0, 2);
        QCOMPARE(*focused.badge, theme.entryText);
        QCOMPARE(focused.text, theme.background);
        QCOMPARE(style.note(0, 3).text, theme.conflictText);
        QVERIFY(!style.note(0, 3).badge);
        QCOMPARE(style.note(4, 2).text, theme.entryText);
        QVERIFY(style.note(4, 2).bold);
        QCOMPARE(style.note(4, 5).text, theme.noteText);
        QVERIFY(!style.note(4, 5).bold);

        // Same number as the selected cell: r1c3 and r5c2 are both a given 1
        const BoardStyle sameNumber(model, theme, 2, 0);
        QCOMPARE(*sameNumber.cell(37).fill, theme.sameFill);
        QCOMPARE(sameNumber.cell(37).text, theme.givenText);
        // ...unless Solve hasn't revealed it yet
        QVERIFY(!sameNumber.cell(37, 0.0).fill);
        QCOMPARE(sameNumber.cell(37, 0.0).text.alpha(), 0);
        QVERIFY(qAbs(sameNumber.cell(37, 0.5).text.alphaF() - 0.5) < 0.01);
    }

    void shiftAndDoubleClickToggleSingleNote() {
        GameModel model;
        start(model);
        BoardWidget board(&model);
        board.resize(450, 450);
        board.show();
        QVERIFY(QTest::qWaitForWindowExposed(&board));

        // r1c1 is empty in the sample; give it one pencil note
        model.toggleNote(0, 5);
        board.setSelectedIndex(0);

        // Shift on its own: note -> number -> note, one undo step each
        QTest::keyClick(&board, Qt::Key_Shift);
        QCOMPARE(model.value(0), 5);
        QVERIFY(!model.hasNotes(0));
        QTest::keyClick(&board, Qt::Key_Shift);
        QCOMPARE(model.value(0), 0);
        QVERIFY(model.hasNote(0, 5));
        QVERIFY(model.undo());
        QCOMPARE(model.value(0), 5);
        QVERIFY(model.undo());
        QCOMPARE(model.value(0), 0);

        // Shift+Tab is not a toggle
        QTest::keyClick(&board, Qt::Key_Backtab, Qt::ShiftModifier);
        board.setSelectedIndex(0);
        QTest::keyPress(&board, Qt::Key_Shift);
        QTest::keyClick(&board, Qt::Key_Backtab, Qt::ShiftModifier);
        QTest::keyRelease(&board, Qt::Key_Shift);
        QCOMPARE(model.value(0), 0);

        // Two notes: nothing to toggle
        model.toggleNote(0, 6);
        QVERIFY(!model.toggleNoteAndNumber(0));
        model.toggleNote(0, 6);

        // Double click does the same
        const QPoint centre(450 / 18, 450 / 18);   // middle of r1c1 (board fills the widget)
        QTest::mouseDClick(&board, Qt::LeftButton, {}, centre);
        QCOMPARE(model.value(0), 5);
        QTest::mouseDClick(&board, Qt::LeftButton, {}, centre);
        QVERIFY(model.hasNote(0, 5));

        // Givens never toggle
        QVERIFY(!model.toggleNoteAndNumber(1));
    }

    void keyboardTabAndDelete() {
        GameModel model;
        start(model);
        BoardWidget board(&model);
        board.resize(450, 450);
        board.show();
        QVERIFY(QTest::qWaitForWindowExposed(&board));

        // Notes mode: enter notes 2, 4, 9 in r1c1
        board.setSelectedIndex(0);
        QTest::keyClick(&board, Qt::Key_N);
        QVERIFY(board.notesMode());
        QTest::keyClick(&board, Qt::Key_2);
        QTest::keyClick(&board, Qt::Key_4);
        QTest::keyClick(&board, Qt::Key_9);
        QCOMPARE(model.notes(0), (std::vector<int>{2, 4, 9}));
        shoot(board, "board-notes");

        // Tab from the cell walks its notes, then moves to the next cell
        board.setSelectedIndex(0);
        QTest::keyClick(&board, Qt::Key_Tab);   // -> note 2
        QTest::keyClick(&board, Qt::Key_Tab);   // -> note 4
        QTest::keyClick(&board, Qt::Key_Delete);
        QCOMPARE(model.notes(0), (std::vector<int>{2, 9}));   // only note 4 removed
        QTest::keyClick(&board, Qt::Key_Tab);   // focus moved to 9 after delete -> next cell
        QCOMPARE(board.selectedIndex(), 1);
        QTest::keyClick(&board, Qt::Key_Tab);   // r1c2 is a given without notes -> r1c3
        QCOMPARE(board.selectedIndex(), 2);
        QTest::keyClick(&board, Qt::Key_Backtab);
        QTest::keyClick(&board, Qt::Key_Backtab);   // back into r1c1, on its last note
        QCOMPARE(board.selectedIndex(), 0);
        QTest::keyClick(&board, Qt::Key_Delete);
        QCOMPARE(model.notes(0), (std::vector<int>{2}));

        // Number mode: place, change, delete
        QTest::keyClick(&board, Qt::Key_N);
        board.setSelectedIndex(4);
        QTest::keyClick(&board, Qt::Key_5);
        QTest::keyClick(&board, Qt::Key_8);
        QCOMPARE(model.value(4), 8);
        QTest::keyClick(&board, Qt::Key_Delete);
        QCOMPARE(model.value(4), 0);

        // Tab at the end of a row wraps to the next row
        board.setSelectedIndex(8);
        QTest::keyClick(&board, Qt::Key_Tab);
        QCOMPARE(board.selectedIndex(), 9);
    }

    void eraseModeStaysOnUntilToggled() {
        GameModel model;
        start(model);
        model.setValue(0, 5);
        model.setValue(4, 2);
        BoardWidget board(&model);
        board.resize(450, 450);
        board.show();
        QVERIFY(QTest::qWaitForWindowExposed(&board));
        const qreal cell = (450 - 8) / 9.0;
        auto centre = [&](int i) { return QPoint(int(4 + (i % 9 + 0.5) * cell), int(4 + (i / 9 + 0.5) * cell)); };

        board.setEraseMode(true);
        QCOMPARE(board.cursor().shape(), Qt::BitmapCursor);
        QTest::mouseClick(&board, Qt::LeftButton, {}, centre(1));   // a given: nothing erased
        QVERIFY(board.eraseMode());
        QTest::mouseClick(&board, Qt::LeftButton, {}, centre(0));
        QCOMPARE(model.value(0), 0);
        QVERIFY(board.eraseMode());                                   // stays on after erasing
        QTest::mouseClick(&board, Qt::LeftButton, {}, centre(4));
        QCOMPARE(model.value(4), 0);                                  // keeps erasing
        board.setEraseMode(false);                                    // Erase pressed again
        QCOMPARE(board.cursor().shape(), Qt::ArrowCursor);
        model.setValue(4, 2);
        QTest::mouseClick(&board, Qt::LeftButton, {}, centre(4));
        QCOMPARE(model.value(4), 2);                                  // normal click does not erase
    }

    void notesModeBlocksErase() {
        GameModel model;
        start(model);
        BoardWidget board(&model);
        board.setNotesMode(true);
        board.setEraseMode(true);                   // refused while entering notes
        QVERIFY(!board.eraseMode());
        QCOMPARE(board.cursor().shape(), Qt::ArrowCursor);

        board.setNotesMode(false);
        board.setEraseMode(true);
        QVERIFY(board.eraseMode());
        board.setNotesMode(true);                   // Notes ends Erase
        QVERIFY(board.notesMode());
        QVERIFY(!board.eraseMode());
        QCOMPARE(board.cursor().shape(), Qt::ArrowCursor);
    }

    void loadForEditingFillsWithoutUndo() {
        GameModel model;
        start(model);
        model.setValue(0, 5);
        QVERIFY(model.loadForEditing(SamplePuzzle()));
        QCOMPARE(model.mode(), GameModel::Mode::Editing);
        QCOMPARE(model.values(), SamplePuzzle());
        QVERIFY(!model.canUndo());
        QVERIFY(!model.solution());
        QVERIFY(!model.finishEditing());            // a valid puzzle starts as usual
        QCOMPARE(model.mode(), GameModel::Mode::Playing);
        QCOMPARE(model.givens(), SamplePuzzle());

        Board bad = SamplePuzzle();
        bad[0] = 10;
        QVERIFY(!model.loadForEditing(bad));        // refused, nothing changed
        QCOMPARE(model.mode(), GameModel::Mode::Playing);
    }

    void uncertainCellsClearWhenEdited() {
        GameModel model;
        QVERIFY(model.loadForEditing(SamplePuzzle()));
        BoardWidget board(&model);
        board.resize(450, 450);
        board.setUncertainCells({0, 1, 2});         // r1c1 is empty, r1c2 and r1c3 hold 3 and 1
        QVERIFY(board.isUncertain(0) && board.isUncertain(1) && board.isUncertain(2));
        shoot(board, "uncertain-cells");

        model.setValue(1, 8);                       // the player corrects r1c2
        QVERIFY(!board.isUncertain(1));
        QVERIFY(board.isUncertain(0) && board.isUncertain(2));
        model.setValue(5, 7);                       // another cell: no change
        QVERIFY(board.isUncertain(2));

        model.setValue(1, 3);
        QVERIFY(!model.finishEditing());            // the game starts: no outlines left
        QVERIFY(!board.isUncertain(0) && !board.isUncertain(2));
    }

    void scanMenuOnlyWhereAvailable() {
        QSettings().clear();
        MainWindow window;
        QMenu* scan = findMenu(window, QStringLiteral("Scan Puzzle"));
        QCOMPARE(scan != nullptr, PuzzleScanner::kAvailable);
        if (!scan) {
            QVERIFY(!window.acceptDrops());
            return;
        }
        QStringList items;
        for (auto* a : scan->actions()) {
            items << a->text();
        }
        QVERIFY(items.contains(QStringLiteral("From Clipboard")));
        QVERIFY(items.contains(QStringLiteral("From Image File…")));
        QVERIFY(window.acceptDrops());
    }

    void scanRenderedBoard() {
        if (!PuzzleScanner::kAvailable) {
            QSKIP("Scanning needs Apple Vision (macOS only)");
        }
        const QImage flat = renderedSample();
        const QImage tilted = tiltedSample();
        QVERIFY(!tilted.isNull());
        const QString dir = qEnvironmentVariable("SUDOKU_SCREENSHOTS");
        if (!dir.isEmpty()) {
            tilted.save(dir + "/scan-tilted-input.png");
        }
        for (const auto& [name, image] : {std::pair("flat", flat), std::pair("tilted", tilted)}) {
            const auto result = PuzzleScanner::scanPuzzle(image);
            QVERIFY2(result.has_value(), name);
            if (result->board != SamplePuzzle()) {
                qWarning() << name << "read" << QString::fromStdString(FormatBoard(result->board));
            }
            QCOMPARE(result->board, SamplePuzzle());
            QCOMPARE(result->gridImage.size(), QSize(900, 900));
            if (!dir.isEmpty()) {
                result->gridImage.save(dir + "/scan-" + name + "-grid.png");
            }
        }
    }

    void scanBlankImageFindsNoPuzzle() {
        if (!PuzzleScanner::kAvailable) {
            QSKIP("Scanning needs Apple Vision (macOS only)");
        }
        QImage blank(800, 600, QImage::Format_ARGB32_Premultiplied);
        blank.fill(Qt::white);
        QVERIFY(!PuzzleScanner::scanPuzzle(blank));

        // The app says so: Scan Puzzle › From Clipboard with a blank picture
        QSettings().clear();
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* model = window.findChild<GameModel*>();
        QTRY_VERIFY_WITH_TIMEOUT(model->solution().has_value(), 10000);
        QApplication::clipboard()->setImage(blank);

        QString shown;
        QTimer closer;
        connect(&closer, &QTimer::timeout, this, [&] {
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                shown = box->text();
                box->accept();
            }
        });
        closer.start(50);
        QMenu* scan = findMenu(window, QStringLiteral("Scan Puzzle"));
        QVERIFY(scan);
        for (auto* a : scan->actions()) {
            if (a->text() == QStringLiteral("From Clipboard")) {
                a->trigger();
            }
        }
        QTRY_VERIFY_WITH_TIMEOUT(!shown.isEmpty(), 20000);
        QVERIFY(shown.contains(QStringLiteral("No puzzle found")));
        QCOMPARE(model->mode(), GameModel::Mode::Playing);   // the game was left alone
    }

    void toolbarButtonsKeepTheirPlaceWhenToggled() {
        QSettings().clear();
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* model = window.findChild<GameModel*>();
        QTRY_VERIFY_WITH_TIMEOUT(model->solution().has_value(), 10000);
        auto* bar = window.findChild<QToolBar*>();
        auto action = [&](const QString& text) {
            for (auto* a : bar->actions()) {
                if (a->text() == text) {
                    return a;
                }
            }
            return static_cast<QAction*>(nullptr);
        };
        QAction* notes = action("Notes");
        QAction* erase = action("Erase");
        auto geometries = [&] {
            QList<QRect> list;
            for (auto* a : bar->actions()) {
                if (auto* w = bar->widgetForAction(a); w && w->isVisible()) {
                    list << w->geometry();
                }
            }
            return list;
        };

        const auto before = geometries();
        notes->trigger();
        QApplication::processEvents();
        QVERIFY(notes->isChecked());
        QCOMPARE(geometries(), before);              // nothing moves or resizes
        QVERIFY(!erase->isEnabled());                // no Erase while entering notes

        notes->trigger();
        erase->trigger();
        QApplication::processEvents();
        QVERIFY(erase->isChecked());
        QCOMPARE(geometries(), before);
        notes->trigger();                            // Notes switches Erase off
        QVERIFY(notes->isChecked());
        QVERIFY(!erase->isChecked());
        shoot(window, "toolbar-notes-on");
    }

    void appearanceMenuSetsAndRemembersScheme() {
        QSettings().clear();
        MainWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        // View › Appearance holds System / Light / Dark, with System ticked to begin with
        QMenu* appearance = nullptr;
        for (auto* menu : window.menuBar()->findChildren<QMenu*>()) {
            if (menu->title() == QStringLiteral("Appearance")) {
                appearance = menu;
            }
        }
        QVERIFY(appearance);
        const auto choices = appearance->actions();
        QCOMPARE(choices.size(), 3);
        QCOMPARE(choices[0]->text(), QStringLiteral("System"));
        QCOMPARE(choices[1]->text(), QStringLiteral("Light"));
        QCOMPARE(choices[2]->text(), QStringLiteral("Dark"));
        QVERIFY(choices[0]->isChecked());

        const bool realPlatform = QGuiApplication::platformName() != QLatin1String("offscreen");   // offscreen has no colour schemes
        choices[2]->trigger();
        QVERIFY(choices[2]->isChecked() && !choices[0]->isChecked());
        QCOMPARE(QSettings().value("appearance/colorScheme").toString(), QStringLiteral("dark"));
        if (realPlatform) {
            QCOMPARE(QGuiApplication::styleHints()->colorScheme(), Qt::ColorScheme::Dark);
        }

        choices[1]->trigger();
        QCOMPARE(QSettings().value("appearance/colorScheme").toString(), QStringLiteral("light"));

        // A new window (the next launch) ticks the saved choice
        {
            MainWindow next;
            QMenu* nextAppearance = nullptr;
            for (auto* menu : next.menuBar()->findChildren<QMenu*>()) {
                if (menu->title() == QStringLiteral("Appearance")) {
                    nextAppearance = menu;
                }
            }
            QVERIFY(nextAppearance);
            QVERIFY(nextAppearance->actions()[1]->isChecked());
        }

        // System forgets the choice and hands the scheme back to the OS
        choices[0]->trigger();
        QVERIFY(!QSettings().contains("appearance/colorScheme"));
        QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Unknown);   // leave other tests alone
    }

    void undoAfterSolveRestartsClock() {
        QSettings().clear();
        MainWindow window;
        auto* model = window.findChild<GameModel*>();
        QTRY_VERIFY_WITH_TIMEOUT(model->solution().has_value(), 10000);
        auto* bar = window.findChild<QToolBar*>();
        auto* clock = bar->findChild<QLabel*>();
        QVERIFY(clock);
        auto action = [&](const QString& text) {
            for (auto* a : bar->actions()) {
                if (a->text() == text) {
                    return a;
                }
            }
            return static_cast<QAction*>(nullptr);
        };

        action("Solve")->trigger();
        QVERIFY(model->isSolved());
        const QString stopped = clock->text();
        QTest::qWait(1200);
        QCOMPARE(clock->text(), stopped);            // clock stopped on Solve

        action("Undo")->trigger();
        QVERIFY(!model->isSolved());
        QTRY_VERIFY_WITH_TIMEOUT(clock->text() != stopped, 3000);   // running again
    }

    void windowSavesAndRestores() {
        QSettings().clear();
        Board savedValues{};
        {
            MainWindow window;
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            auto* model = window.findChild<GameModel*>();
            QTRY_VERIFY_WITH_TIMEOUT(model->solution().has_value(), 10000);   // random first puzzle

            // Menus as specified (Sudoku app menu items are moved there by Qt on macOS)
            QStringList menus;
            for (auto* a : window.menuBar()->actions()) {
                menus << a->text().remove('&');
            }
            QCOMPARE(menus, (QStringList{"Puzzle", "Play", "View"}));
            QStringList tools;
            for (auto* a : window.findChild<QToolBar*>()->actions()) {
                if (!a->text().isEmpty() && a->isVisible()) {
                    tools << a->text();
                }
            }
            const QStringList expectedTools = PuzzleScanner::kAvailable
                ? QStringList{"New Puzzle", "Scan", "Notes", "Erase", "Undo", "Solve"}
                : QStringList{"New Puzzle", "Notes", "Erase", "Undo", "Solve"};
            QCOMPARE(tools, expectedTools);

            int empty = 0;
            while (model->value(empty) != 0) {
                empty++;
            }
            model->setValue(empty, (*model->solution())[empty]);
            model->toggleNote(empty + 1 < 81 && model->value(empty + 1) == 0 ? empty + 1 : empty, 3);
            savedValues = model->values();
            shoot(window, "window-light");
            auto* bar = window.findChild<QToolBar*>();
            auto* board = window.findChild<BoardWidget*>();
            auto check = [&](const QString& text, bool on) {
                for (auto* action : bar->actions()) {
                    if (action->text() == text) {
                        action->setChecked(on);
                    }
                }
            };
            check("Erase", true);
            QVERIFY(board->eraseMode());
            shoot(window, "window-erase-on");
            check("Notes", true);                 // Notes switches Erase off
            QVERIFY(board->notesMode());
            QVERIFY(!board->eraseMode());
            shoot(window, "window-notes-on");
            check("Notes", false);
            window.close();
        }
        {
            MainWindow window;
            auto* model = window.findChild<GameModel*>();
            QCOMPARE(model->values(), savedValues);   // restored, not regenerated
        }
    }
};

QTEST_MAIN(GuiTests)
#include "GuiTests.moc"
