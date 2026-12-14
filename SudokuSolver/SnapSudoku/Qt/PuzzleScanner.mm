// SPDX-License-Identifier: GPL-3.0-only
// Copyright 2026 Vijayakumar Balakrishnan
//
// This program is free software: you can redistribute it and/or modify it under
// the terms of the GNU General Public License version 3 as published by the Free
// Software Foundation. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
// file or <https://www.gnu.org/licenses/>.

//
//  PuzzleScanner.mm
//  SnapSudoku (Qt)
//
//  macOS OCR with Apple Vision and Core Image (built with ARC):
//    1. find the grid           VNDetectRectanglesRequest
//    2. straighten it           CIPerspectiveCorrection onto a 900 x 900 square
//    3. read the whole grid     VNRecognizeTextRequest; each digit goes in the cell under its centre
//    4. check each cell for ink, so empty cells stay empty
//    5. read unclear cells again on their own
//

#include "PuzzleScanner.h"

#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>

#include <QPainter>
#include <QRectF>

#include <algorithm>
#include <cmath>
#include <memory>
#include <type_traits>
#include <vector>

namespace {
    constexpr int kSide = 9;                  // cells per row and column
    constexpr int kGridPixels = 900;          // side of the straightened grid
    constexpr double kCellInset = 0.12;       // part of a cell left out at each edge (grid lines)
    constexpr double kMinInk = 0.015;         // share of dark pixels below which a cell is empty
    constexpr double kMinDigitHeight = 0.25;  // shorter digits (of a cell's height) are pencil marks
    constexpr int kMinDigits = 10;            // fewer digits read: no puzzle found

    // --- Core Graphics images --------------------------------------------------

    struct CGImageRelease_ {
        void operator()(CGImageRef image) const { CGImageRelease(image); }
    };
    using CGImagePtr = std::unique_ptr<std::remove_pointer_t<CGImageRef>, CGImageRelease_>;

    // toCGImage() handles only some formats; the CGImage keeps the converted data alive
    CGImagePtr ToCGImage(const QImage& image) {
        return CGImagePtr(image.convertToFormat(QImage::Format_ARGB32_Premultiplied).toCGImage());
    }

    // Draw the CGImage into a bitmap context that writes straight into a QImage
    QImage FromCGImage(CGImageRef cgImage, int width, int height) {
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

    CIContext* SharedContext() {
        static CIContext* context = [CIContext contextWithOptions:nil];   // thread-safe
        return context;
    }

    // --- 1. Find the grid ---------------------------------------------------------

    // Corners in Core Image coordinates (pixels, origin at the bottom left)
    struct Corners {
        CGPoint topLeft, topRight, bottomRight, bottomLeft;
    };

    double Area(const Corners& c) {   // shoelace formula
        const CGPoint p[] = {c.topLeft, c.topRight, c.bottomRight, c.bottomLeft};
        double sum = 0;
        for (int i = 0; i < 4; i++) {
            const CGPoint& a = p[i];
            const CGPoint& b = p[(i + 1) % 4];
            sum += a.x * b.y - b.x * a.y;
        }
        return std::abs(sum) / 2;
    }

    // The largest roughly square rectangle, if any
    std::optional<Corners> FindGridCorners(CGImageRef image) {
        const double width = CGImageGetWidth(image);
        const double height = CGImageGetHeight(image);

        VNDetectRectanglesRequest* request = [[VNDetectRectanglesRequest alloc] init];
        request.minimumAspectRatio = 0.8f;
        request.maximumAspectRatio = 1.0f;
        request.minimumSize = 0.3f;              // of the picture's shorter side
        request.quadratureTolerance = 30.0f;     // degrees off square
        request.minimumConfidence = 0.5f;
        request.maximumObservations = 16;

        VNImageRequestHandler* handler = [[VNImageRequestHandler alloc] initWithCGImage:image options:@{}];
        NSError* error = nil;
        if (![handler performRequests:@[request] error:&error]) {
            return std::nullopt;
        }

        std::optional<Corners> best;
        double bestArea = 0;
        for (VNRectangleObservation* rectangle in request.results) {
            auto pixels = [&](CGPoint p) { return CGPointMake(p.x * width, p.y * height); };
            const Corners corners{pixels(rectangle.topLeft), pixels(rectangle.topRight),
                                  pixels(rectangle.bottomRight), pixels(rectangle.bottomLeft)};
            const double area = Area(corners);
            if (area > bestArea) {
                bestArea = area;
                best = corners;
            }
        }
        // "At least 30% of the picture": smaller ones are a single box or a block
        if (best && bestArea < 0.3 * 0.3 * width * height) {
            return std::nullopt;
        }
        return best;
    }

    // --- 2. Straighten it --------------------------------------------------------

    // The grid as a kGridPixels square, greyscale with a little more contrast.
    // Without corners the whole picture is used (a screenshot cropped to the grid).
    CGImagePtr Straighten(CGImageRef image, const std::optional<Corners>& corners) {
        CIImage* grid = [CIImage imageWithCGImage:image];
        if (corners) {
            CIFilter* perspective = [CIFilter filterWithName:@"CIPerspectiveCorrection"];
            [perspective setValue:grid forKey:kCIInputImageKey];
            [perspective setValue:[CIVector vectorWithCGPoint:corners->topLeft] forKey:@"inputTopLeft"];
            [perspective setValue:[CIVector vectorWithCGPoint:corners->topRight] forKey:@"inputTopRight"];
            [perspective setValue:[CIVector vectorWithCGPoint:corners->bottomRight] forKey:@"inputBottomRight"];
            [perspective setValue:[CIVector vectorWithCGPoint:corners->bottomLeft] forKey:@"inputBottomLeft"];
            grid = perspective.outputImage;
        }
        if (!grid) {
            return nullptr;
        }
        const CGRect extent = grid.extent;
        if (CGRectIsEmpty(extent) || CGRectIsInfinite(extent)) {
            return nullptr;
        }
        grid = [grid imageByApplyingTransform:CGAffineTransformMakeTranslation(-extent.origin.x, -extent.origin.y)];
        grid = [grid imageByApplyingTransform:CGAffineTransformMakeScale(kGridPixels / extent.size.width,
                                                                          kGridPixels / extent.size.height)];

        CIFilter* tone = [CIFilter filterWithName:@"CIColorControls"];
        [tone setValue:grid forKey:kCIInputImageKey];
        [tone setValue:@0.0 forKey:kCIInputSaturationKey];
        [tone setValue:@1.15 forKey:kCIInputContrastKey];
        grid = tone.outputImage;

        // Soft or transparent edges go over white, not black
        const CGRect square = CGRectMake(0, 0, kGridPixels, kGridPixels);
        CIImage* white = [[CIImage imageWithColor:[CIColor colorWithRed:1 green:1 blue:1]] imageByCroppingToRect:square];
        grid = [grid imageByCompositingOverImage:white];

        return CGImagePtr([SharedContext() createCGImage:grid fromRect:square]);
    }

    // --- 3. Read digits ---------------------------------------------------------

    struct Reading {
        int digit;
        float confidence;
        QRectF box;   // normalised to the image, origin at the top left
    };

    // Every digit 1-9 Vision reads in the image, each with its own box
    std::vector<Reading> ReadDigits(CGImageRef image) {
        VNRecognizeTextRequest* request = [[VNRecognizeTextRequest alloc] init];
        request.recognitionLevel = VNRequestTextRecognitionLevelAccurate;
        request.usesLanguageCorrection = NO;

        VNImageRequestHandler* handler = [[VNImageRequestHandler alloc] initWithCGImage:image options:@{}];
        NSError* error = nil;
        if (![handler performRequests:@[request] error:&error]) {
            return {};
        }

        std::vector<Reading> readings;
        for (VNRecognizedTextObservation* observation in request.results) {
            VNRecognizedText* text = [observation topCandidates:1].firstObject;
            if (!text) {
                continue;
            }
            NSString* string = text.string;
            const NSUInteger length = string.length;
            const CGRect whole = observation.boundingBox;
            for (NSUInteger i = 0; i < length; i++) {
                const unichar c = [string characterAtIndex:i];
                if (c < '1' || c > '9') {
                    continue;
                }
                // A string like "53" can run across two cells: take each character's own box.
                // If Vision only has the whole string's box, divide it evenly by character.
                CGRect box = whole;
                NSError* boxError = nil;
                VNRectangleObservation* own = [text boundingBoxForRange:NSMakeRange(i, 1) error:&boxError];
                if (own && (length == 1 || own.boundingBox.size.width < 0.9 * whole.size.width)) {
                    box = own.boundingBox;
                } else if (length > 1) {
                    box.size.width = whole.size.width / length;
                    box.origin.x = whole.origin.x + i * box.size.width;
                }
                readings.push_back({c - '0', text.confidence,
                                    QRectF(box.origin.x, 1.0 - box.origin.y - box.size.height,
                                           box.size.width, box.size.height)});
            }
        }
        return readings;
    }

    // --- 4. Ink in a cell -----------------------------------------------------

    QRect CellRect(int index, double inset) {
        const double cell = double(kGridPixels) / kSide;
        const double x = (index % kSide) * cell, y = (index / kSide) * cell;
        return QRectF(x + inset * cell, y + inset * cell, cell * (1 - 2 * inset), cell * (1 - 2 * inset)).toRect();
    }

    // Greyscale with dark ink on a light background, whichever way round the picture was
    // (a dark-mode screenshot has light digits on a dark background)
    QImage DarkOnLight(const QImage& grid) {
        QImage grey = grid.convertToFormat(QImage::Format_Grayscale8);
        qint64 sum = 0;
        for (int y = 0; y < grey.height(); y++) {
            const uchar* line = grey.constScanLine(y);
            for (int x = 0; x < grey.width(); x++) {
                sum += line[x];
            }
        }
        if (sum < qint64(128) * grey.width() * grey.height()) {
            grey.invertPixels();
        }
        return grey;
    }

    // Share of dark pixels inside the cell. "Dark" is relative to the cell's own
    // paper colour, so shadows and coloured cell backgrounds don't count as ink.
    double InkShare(const QImage& grey, int index) {
        const QRect rect = CellRect(index, kCellInset);
        std::vector<uchar> pixels;
        pixels.reserve(rect.width() * rect.height());
        for (int y = rect.top(); y <= rect.bottom(); y++) {
            const uchar* line = grey.constScanLine(y);
            for (int x = rect.left(); x <= rect.right(); x++) {
                pixels.push_back(line[x]);
            }
        }
        if (pixels.empty()) {
            return 0;
        }
        auto paperIt = pixels.begin() + pixels.size() * 9 / 10;   // 90th percentile: the paper
        std::nth_element(pixels.begin(), paperIt, pixels.end());
        const int threshold = int(*paperIt * 0.6);
        const auto dark = std::ranges::count_if(pixels, [threshold](uchar v) { return v < threshold; });
        return double(dark) / pixels.size();
    }

    // --- 5. Read one cell on its own --------------------------------------------

    // Vision misses some isolated single digits in the whole grid; on their own,
    // with white space around them, it reads them
    std::optional<std::pair<int, float>> ReadCell(const QImage& grey, int index) {
        const QRect rect = CellRect(index, kCellInset);
        const int pad = rect.width();
        QImage padded(rect.width() + 2 * pad, rect.height() + 2 * pad, QImage::Format_ARGB32_Premultiplied);
        padded.fill(Qt::white);
        {
            QPainter painter(&padded);
            painter.drawImage(pad, pad, grey.copy(rect));
        }
        const auto image = ToCGImage(padded);
        if (!image) {
            return std::nullopt;
        }
        const double cellPixels = double(kGridPixels) / kSide;
        std::vector<Reading> digits;
        for (const auto& reading : ReadDigits(image.get())) {
            if (reading.box.height() * padded.height() >= kMinDigitHeight * cellPixels) {
                digits.push_back(reading);
            }
        }
        if (digits.size() != 1) {
            return std::nullopt;   // nothing, or more than one digit: not a given
        }
        return std::pair(digits.front().digit, digits.front().confidence);
    }
}

namespace PuzzleScanner {
    std::optional<ScanResult> scanPuzzle(const QImage& image) {
        if (image.isNull()) {
            return std::nullopt;
        }
        @autoreleasepool {
            const auto source = ToCGImage(image);
            if (!source) {
                return std::nullopt;
            }
            const auto straight = Straighten(source.get(), FindGridCorners(source.get()));
            if (!straight) {
                return std::nullopt;
            }

            ScanResult result;
            result.gridImage = FromCGImage(straight.get(), kGridPixels, kGridPixels);
            const QImage grey = DarkOnLight(result.gridImage);

            // Whole grid at once: each digit goes in the cell under the centre of its box
            std::array<float, NUM_GRID_CELLS> found;
            found.fill(-1.0f);
            for (const auto& reading : ReadDigits(straight.get())) {
                if (reading.box.height() * kSide < kMinDigitHeight) {
                    continue;   // a pencil mark
                }
                const QPointF centre = reading.box.center();
                const int column = std::clamp(int(centre.x() * kSide), 0, kSide - 1);
                const int row = std::clamp(int(centre.y() * kSide), 0, kSide - 1);
                const int index = row * kSide + column;
                if (reading.confidence > found[index]) {
                    result.board[index] = static_cast<UShort>(reading.digit);
                    found[index] = reading.confidence;
                }
            }

            int digits = 0;
            for (int i = 0; i < NUM_GRID_CELLS; i++) {
                if (InkShare(grey, i) < kMinInk) {
                    result.board[i] = 0;   // empty, whatever Vision thought it saw
                    result.confidence[i] = 1.0f;
                    continue;
                }
                // Ink but no digit, or an unsure one: read the cell on its own
                if (result.board[i] == 0 || found[i] < kUncertain) {
                    if (const auto cell = ReadCell(grey, i);
                        cell && (result.board[i] == 0 || cell->second >= found[i])) {
                        result.board[i] = static_cast<UShort>(cell->first);
                        found[i] = cell->second;
                    }
                }
                // Still nothing: the player is asked to check it
                result.confidence[i] = result.board[i] == 0 ? 0.0f : std::clamp(found[i], 0.0f, 1.0f);
                digits += result.board[i] != 0;
            }

            if (digits < kMinDigits) {
                return std::nullopt;
            }
            return result;
        }
    }

    std::optional<QPolygonF> findGrid(const QImage& image) {
        if (image.isNull()) {
            return std::nullopt;
        }
        @autoreleasepool {
            const auto source = ToCGImage(image);
            if (!source) {
                return std::nullopt;
            }
            const auto corners = FindGridCorners(source.get());
            if (!corners) {
                return std::nullopt;
            }
            const double height = image.height();
            auto flip = [height](CGPoint p) { return QPointF(p.x, height - p.y); };
            return QPolygonF({flip(corners->topLeft), flip(corners->topRight),
                              flip(corners->bottomRight), flip(corners->bottomLeft)});
        }
    }
}
