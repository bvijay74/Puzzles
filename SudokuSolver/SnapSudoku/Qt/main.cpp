// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  main.cpp
//  SnapSudoku (Qt)
//

#include <QApplication>
#include <QIcon>
#include <QSettings>

#include "MainWindow.h"

namespace {
    // The app used to be called "Sudoku". Carry its saved game and window layout
    // over the first time SnapSudoku runs; the old settings are left untouched.
    void CopyOldSettings() {
        // Without fallbacks, allKeys() lists only this app's own keys: on macOS
        // the fallbacks include the system-wide preferences, which are never empty
        QSettings settings;
        settings.setFallbacksEnabled(false);
        if (!settings.allKeys().isEmpty()) {
            return;
        }
        QSettings old(QApplication::organizationName(), QStringLiteral("Sudoku"));
        old.setFallbacksEnabled(false);
        for (const QString& key : old.allKeys()) {
            settings.setValue(key, old.value(key));
        }
    }
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("SudokuSolver");
    QApplication::setApplicationName("SnapSudoku");
#ifndef Q_OS_MACOS
    // macOS takes the icon from the bundle's SnapSudoku.icns
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app-icon.png")));
#endif
    CopyOldSettings();

    MainWindow window;
    window.show();

    // ⌘Q quits without closing the window first, so save here too
    QObject::connect(&app, &QApplication::aboutToQuit, &window, &MainWindow::saveState);

    return app.exec();
}
