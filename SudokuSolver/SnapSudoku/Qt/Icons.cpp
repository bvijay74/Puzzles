// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  Icons.cpp
//  SnapSudoku (Qt)
//

#include "Icons.h"

#include <QFile>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace {
    QByteArray LoadSvg(const QString& name) {
        QFile file(QStringLiteral(":/icons/%1.svg").arg(name));
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    // Render the SVG with `currentColor` replaced (and optionally a different stroke width)
    void Render(QPainter& painter, QByteArray svg, const QColor& color, const QRectF& target,
                const QByteArray& strokeWidth = {}) {
        svg.replace("currentColor", color.name().toLatin1());
        if (!strokeWidth.isEmpty()) {
            svg.replace("stroke-width=\"1.75\"", "stroke-width=\"" + strokeWidth + "\"");
        }
        QSvgRenderer renderer(svg);
        renderer.render(&painter, target);
    }

    QPixmap Pixmap(const QByteArray& svg, const QColor& color, int size, qreal dpr) {
        QPixmap pixmap(QSize(size, size) * dpr);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        Render(painter, svg, color, QRectF(0, 0, size, size));
        return pixmap;
    }
}

namespace Icons {
    QColor accent(const QPalette& palette) {
        return palette.color(QPalette::Window).lightness() < 128 ? QColor(0x8a, 0xb4, 0xf8) : QColor(0x1a, 0x5f, 0xd0);
    }

    QIcon icon(const QString& name, const QPalette& palette) {
        const QByteArray svg = LoadSvg(name);
        QIcon icon;
        for (int size : {16, 24, 32}) {
            for (qreal dpr : {1.0, 2.0}) {
                icon.addPixmap(Pixmap(svg, palette.color(QPalette::Active, QPalette::ButtonText), size, dpr), QIcon::Normal);
                icon.addPixmap(Pixmap(svg, palette.color(QPalette::Disabled, QPalette::ButtonText), size, dpr), QIcon::Disabled);
                icon.addPixmap(Pixmap(svg, accent(palette), size, dpr), QIcon::Normal, QIcon::On);
                icon.addPixmap(Pixmap(svg, accent(palette), size, dpr), QIcon::Active, QIcon::On);
            }
        }
        return icon;
    }

    QCursor eraserCursor(const QPalette& palette) {
        constexpr int size = 32;
        constexpr qreal dpr = 2.0;
        const QByteArray svg = LoadSvg(QStringLiteral("eraser"));

        QPixmap pixmap(QSize(size, size) * dpr);
        pixmap.setDevicePixelRatio(dpr);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        // The eraser in the scheme's text colour, over a halo of the opposite colour so it
        // still shows over a highlighted or shaded cell
        const bool dark = palette.color(QPalette::Window).lightness() < 128;
        Render(painter, svg, dark ? Qt::black : Qt::white, QRectF(0, 0, size, size), "4");
        Render(painter, svg, dark ? Qt::white : Qt::black, QRectF(0, 0, size, size), "1.75");
        painter.end();

        // Hot spot at the rubber tip (bottom-left of the eraser)
        return QCursor(pixmap, 8, 25);
    }
}
