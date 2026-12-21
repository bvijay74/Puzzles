// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  PuzzleScanner_apple.mm
//  SnapSudoku (Qt)
//
//  Scan Puzzle on macOS: the SudokuScanner library (Apple Vision, in the
//  ComputerVision repository) given Qt pictures, its results turned back into
//  Qt types.
//
//  SudokuScanner is under the PolyForm Noncommercial License 1.0.0; linking it
//  with this GPL code is allowed by the additional permission in
//  LICENSE-EXCEPTION.md at the repository root.
//

#include "PuzzleScanner.h"

#include "SudokuScannerCore/SudokuScanner.h"

#include <QPolygonF>

namespace {
    // toCGImage() handles only some formats; the CGImage keeps the converted data alive
    SudokuScanner::CGImagePtr ToCGImage(const QImage& image) {
        return SudokuScanner::CGImagePtr(image.convertToFormat(QImage::Format_ARGB32_Premultiplied).toCGImage());
    }

    // Draw the CGImage into a bitmap context that writes straight into a QImage
    QImage FromCGImage(CGImageRef cgImage) {
        const int width = int(CGImageGetWidth(cgImage)), height = int(CGImageGetHeight(cgImage));
        QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        const uint32_t info = static_cast<uint32_t>(kCGImageAlphaPremultipliedFirst) |
                              static_cast<uint32_t>(kCGBitmapByteOrder32Host);
        CGContextRef context = CGBitmapContextCreate(image.bits(), width, height, 8,
                                                     image.bytesPerLine(), space, info);
        if (context) {
            CGContextDrawImage(context, CGRectMake(0, 0, width, height), cgImage);
            CGContextRelease(context);
        }
        CGColorSpaceRelease(space);
        return image;
    }
}

namespace PuzzleScanner {
    std::optional<ScanResult> scanPuzzle(const QImage& image) {
        if (image.isNull()) {
            return std::nullopt;
        }
        const auto source = ToCGImage(image);
        if (!source) {
            return std::nullopt;
        }
        const auto scan = SudokuScanner::scanPuzzle(source.get());
        if (!scan) {
            return std::nullopt;
        }
        ScanResult result;
        for (int i = 0; i < NUM_GRID_CELLS; i++) {
            result.board[i] = scan->board[i];
            result.confidence[i] = scan->confidence[i];
        }
        if (scan->gridImage) {
            result.gridImage = FromCGImage(scan->gridImage.get());
        }
        return result;
    }

    std::optional<QPolygonF> findGrid(const QImage& image) {
        if (image.isNull()) {
            return std::nullopt;
        }
        const auto source = ToCGImage(image);
        if (!source) {
            return std::nullopt;
        }
        const auto corners = SudokuScanner::findGrid(source.get());
        if (!corners) {
            return std::nullopt;
        }
        QPolygonF polygon;
        for (const CGPoint& p : *corners) {
            polygon << QPointF(p.x, p.y);
        }
        return polygon;
    }
}
