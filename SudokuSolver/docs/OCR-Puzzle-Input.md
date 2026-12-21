# Design: entering a puzzle from an image, the screen or the camera (OCR)

Status: **implemented for macOS** (the Qt version). Other platforms build a stub and hide Scan Puzzle. Differences from the text below: Scan Puzzle has its own **Scan** toolbar button rather than an entry in the New Puzzle menu, and the camera window's auto-capture is on by default.

**The scanner has moved** to SudokuScanner in the ComputerVision repo (`SudokuScanner/iOS_macOS/`), Qt-free so that Swift apps can use it too: `PuzzleScanner.mm` became `SudokuScanner.mm` (with `GreyImage` in place of greyscale `QImage`s; readings unchanged), its samples moved to `Tests/SudokuScannerTests/Resources/scan-samples/`, and the Qt game keeps `PuzzleScanner.h` over a small adapter, `PuzzleScanner_apple.mm`. File names below are those of the first version.

## Goal

Today, a puzzle from a newspaper, a puzzle book or a website has to be typed in with **Enter Your Own Puzzle**, or pasted as 81 characters. Instead, the player should be able to show the app a picture of the puzzle and have the givens read automatically. The picture can be a photo, a screenshot, an image file or a live camera frame. Add a menu option Puzzle > Scan and a Scan toolbar button. Scan puzzles from camera, image in the clipboard and from an image file. Provide these three options in the menu and in toolbar. Clipboard allows puzzle to be scanned from a screenshot. If the puzzle cannot be read from the image, then show an error message.

Reading a printed Sudoku takes four steps:

1. Find the grid in the picture.
2. Straighten it, because photos are tilted and taken at an angle.
3. Split it into 81 cells.
4. Read the single printed digit in each cell that isn't empty.

The scanned puzzle opens in the existing editing mode. There the player checks it against the picture and fixes any mistakes before pressing **Start**, so a misread digit is cheap to correct. The existing checks in `GameModel::finishEditing` (clashing numbers, no solution, more than one solution) catch most misreads automatically.

## Approach: Apple Vision + Qt Multimedia

This works only on macOS and needs no new dependencies.

- **Apple Vision and Core Image** ship with macOS, so nothing has to be installed:
  - `VNDetectRectanglesRequest` finds the grid.
  - `CIPerspectiveCorrection` straightens it.
  - `VNRecognizeTextRequest` reads the digits.

  They are called from one Objective-C++ (`.mm`) file, built with the same Apple clang toolchain as the rest of the project.
- **Qt Multimedia** runs the camera: `QCamera`, `QMediaCaptureSession` and `QVideoSink`. It is already in the Qt kit (`~/Qt/6.12.1/macos`).
- **Alternative, not recommended:** OpenCV + Tesseract would also run on Windows and Linux. But it adds two large Homebrew dependencies, and Tesseract is poor at reading single isolated digits.

## Design

### 1. OCR engine: `SnapSudoku/Qt/PuzzleScanner.h` + `PuzzleScanner.mm` (new)

```cpp
struct ScanResult {
    SudokuAlgorithm::Board board{};         // digits read, 0 = empty
    std::array<float, 81> confidence{};     // per cell; < 0.5 is shown as uncertain
    QImage gridImage;                       // the straightened grid, shown for comparison
};
std::optional<ScanResult> scanPuzzle(const QImage& image);   // nullopt = no puzzle found
```

`scanPuzzle` works in these steps:

1. **Convert** the image with `QImage::toCGImage()`.
2. **Find the grid** with `VNDetectRectanglesRequest`. It takes the largest roughly square rectangle that meets these settings:
   - aspect ratio 0.8–1.0
   - at least 30% of the picture
   - corners up to 30° off square

   If no rectangle is found, it uses the whole image. That suits a screenshot cropped to the grid.
3. **Straighten** the grid with `CIPerspectiveCorrection` onto a square of about 900×900 px. Then turn it greyscale and raise the contrast a little.
4. **Read the whole grid at once** with `VNRecognizeTextRequest`. It runs at level `.accurate`, with language correction off.
   - Each recognised string gives a box for each character (`boundingBoxForRange:`). Only the characters `1`–`9` are kept, and each goes in the cell under the centre of its box.
   - A string like "53" that runs across two cells is split character by character. If Vision returns one box for the whole string, it is divided evenly by character.
   - Digits shorter than about 25% of the cell height are ignored, so printed pencil marks are not taken as givens.
5. **Check for ink.** The straightened grid is drawn into a greyscale `QImage`. For each cell, the share of dark pixels is measured inside the cell, inset 12% from its edges to leave out the grid lines. Below about 1.5% the cell is empty.
6. **Read unclear cells again.** This covers cells that have ink but no digit, and cells whose digit has confidence below 0.5.
   - The cell is cropped (inset 12%), padded with white, and read on its own.
   - This catches single digits that the whole-grid pass misses.
   - Because of the ink check, only a few cells ever need this slower step.
7. **Mark what still can't be read.** A cell that has ink but still no digit gets confidence 0, so the player is asked to check it.
8. **Give up** if fewer than 10 digits were read: "No puzzle found".

More details:

- **Getting the straightened grid back into Qt:** draw the `CGImage` into a `CGBitmapContext` that writes directly into a `QImage` with `Format_ARGB32_Premultiplied`.
- **Compiling:** build `PuzzleScanner.mm` with ARC (`-fobjc-arc`).
- **Threading:** the scan runs on a worker thread through `QtConcurrent::run` + `QFutureWatcher`, as puzzle generation already does in `MainWindow::newGame`. The status bar shows "Reading puzzle…" and a busy cursor while it runs.

### 2. Ways to load a picture (`MainWindow`)

A new **Puzzle › Scan Puzzle** submenu, also in the toolbar's **New Puzzle** menu, offers:

| Item | Source |
| --- | --- |
| **From Image File…** | `QFileDialog` limited to `QImageReader::supportedImageFormats()`. The Qt kit's image plugins handle png, jpeg, heic (`qmacheif`), tiff and webp. PDF would need QtPdf and is not supported. |
| **From Clipboard** | `QClipboard::image()`. This is the way to scan a puzzle that is on screen: ⌘⇧⌃4 copies part of the screen to the clipboard, then choose this item. |
| **From Camera…** | The camera window (section 3). |
| Drag and drop | Drop an image file onto the window (`dragEnterEvent` / `dropEvent`). |

**Paste Puzzle** (⌘V) checks for an image on the clipboard first. If there is one it scans it; otherwise it reads the clipboard as text, as it does today.

### 3. Camera window: `SnapSudoku/Qt/CameraDialog.h/.cpp` (new)

- **Live preview:** `QCamera` → `QMediaCaptureSession` → `QVideoSink`.
  - A small `CameraView` widget draws each frame (`QVideoFrame::toImage()`) itself, along with the guide frame.
  - On macOS, widgets can't reliably be drawn on top of a `QVideoWidget`. Drawing the frames ourselves keeps the guide simple, and only QtMultimedia is needed, not QtMultimediaWidgets.
- **Camera picker:** shown when `QMediaDevices::videoInputs()` lists more than one camera, such as the built-in camera and an iPhone used as a Continuity Camera.
- **Guide:** a square frame with the hint "Fill the frame with the puzzle".
- **Capture:** takes the last frame received and scans it.
- **Optional auto-capture:** run the rectangle detector on every 10th preview frame, and capture once the grid has stayed still for 0.5 s.
- **Camera permission:**
  - **Info.plist:** add `NSCameraUsageDescription` to a custom `SnapSudoku/Qt/Info.plist.in`, set through the `MACOSX_BUNDLE_INFO_PLIST` property. Base it on the keys the build generates today: bundle id `com.example.snapsudoku`, `CFBundleIconFile` `SnapSudoku.icns`, `LSMinimumSystemVersion` 15.6, `NSPrincipalClass` `NSApplication`.
  - **Plugin:** Qt automatically links its built-in camera permission plugin, `qdarwincamerapermission` from `plugins/permissions`, when the Info.plist has that key.
  - **Asking:** request access with `QCameraPermission` and `qApp->requestPermission(...)`.
  - **If denied:** explain how to allow it in System Settings › Privacy & Security › Camera.

### 4. Check before playing (`GameModel`, `MainWindow`, `BoardWidget`)

- **Loading:** a new `GameModel::loadForEditing(const Board&)` calls `startEditing()` and sets the scanned values without adding undo steps. **Paste Puzzle** uses it too.
- **No automatic start:** after a scan the game stays in editing mode.
- **Picture beside the board:** a side panel (a `QLabel` in a splitter or dock) shows `ScanResult::gridImage`, so each cell can be compared.
- **Uncertain cells** get an orange outline (`BoardWidget::setUncertainCells`). The outline goes away when the player edits that cell.
- **Status line:** "Check the numbers against the picture, fix any mistakes, then press Start."
- **Start** runs the existing checks in `finishEditing()` through `MainWindow::startEnteredPuzzle`. If the puzzle has no solution or more than one, the message adds that a digit was probably misread and points to the outlined cells.

### 5. Build changes

- **Root `CMakeLists.txt`:**
  - Add `Multimedia` to `OPTIONAL_COMPONENTS` in both the normal Qt lookup and the `~/Qt` fallback.
  - Call `enable_language(OBJCXX)` on Apple.
- **`SnapSudoku/Qt/CMakeLists.txt`, on Apple:**
  - Add `PuzzleScanner.mm` to `SnapSudokuQtCore`.
  - Link `-framework Vision -framework CoreImage -framework CoreGraphics -framework Foundation`.
- **`SnapSudoku/Qt/CMakeLists.txt`, other platforms:**
  - Build `PuzzleScanner_stub.cpp` instead, which returns `nullopt`.
  - The Scan Puzzle menu is hidden.
- **Camera code:** add `CameraDialog` and define `SUDOKU_HAVE_CAMERA` only when `Qt6::Multimedia` is found. Without it, the From Camera… item is left out.
- **Info.plist:** use `Info.plist.in` for the bundle.

### 6. Tests (`SnapSudoku/Qt/Tests/GuiTests.cpp`)

- **Test images:** the test makes its own puzzle images, so no copyrighted puzzle photos are needed.
  - It draws the sample puzzle with `BoardWidget::grab()`.
  - It also draws a tilted copy on a larger background with `QTransform::quadToQuad`.
- **`scanRenderedBoard`:** scanning each image gives exactly the sample `Board`.
- **Blank image:** scanning it returns `nullopt`, and the app shows "No puzzle found".
- **Real photos (optional):** one or two of the player's own phone photos in `SnapSudoku/Qt/Tests/images/`, embedded with `qt_add_resources`.
- **Other platforms:** the scan tests run on Apple only and are skipped with `QSKIP` elsewhere.

## Files involved

- **New:**
  - `SnapSudoku/Qt/PuzzleScanner.h`
  - `SnapSudoku/Qt/PuzzleScanner.mm`
  - `SnapSudoku/Qt/PuzzleScanner_stub.cpp`
  - `SnapSudoku/Qt/CameraDialog.h/.cpp`
  - `SnapSudoku/Qt/Info.plist.in`
  - `SnapSudoku/Qt/icons/scan.svg`
- **Changed:**
  - `SnapSudoku/Qt/MainWindow.h/.cpp`: menus, paste, drag and drop, the picture panel
  - `SnapSudoku/Qt/GameModel.h/.cpp`: `loadForEditing`
  - `SnapSudoku/Qt/BoardWidget.h/.cpp`: outlines for uncertain cells
  - `CMakeLists.txt` and `SnapSudoku/Qt/CMakeLists.txt`
  - `SnapSudoku/Qt/Tests/GuiTests.cpp`
  - `README.md` (repository root)
- **Reused:**
  - `GameModel::startEditing` and `GameModel::finishEditing`
  - `MainWindow::startEnteredPuzzle`
  - the `QtConcurrent` + `QFutureWatcher` pattern from `MainWindow::newGame`
  - `Icons::icon`

## Effort and risks

- **Size:** about 300 lines for the scanner, 150 for the camera window and 100 for the interface changes, plus tests. A medium-sized feature, roughly 2–3 working sessions.
- **Expected accuracy:**
  - **Clean screenshots and puzzle books:** close to perfect.
  - **Newspaper photos:** usually 0–3 misread cells. Typical causes are 1 read as 7, faint digits that get missed, and shadows or creases. The check step and the uniqueness test are there for this.
- **Pencil marks:** pencil marks or handwritten numbers already on the paper may be read as givens. They will show up during the check.
- **macOS only:** another platform would need a portable OCR engine.

## How to verify

- **Automated:** `cmake --build build/cmake && ctest --test-dir build/cmake`. The scan tests should pass on both the straight and the tilted image.
- **Screen:** copy a Sudoku shown on a website with ⌘⇧⌃4, then choose **Scan Puzzle › From Clipboard**. The digits should match, and **Start** should begin the game.
- **Camera or photo:** scan a newspaper or book puzzle with **From Camera…**, or AirDrop a photo and use **From Image File…**. Compare with the picture panel, fix any misreads, then press **Start**.
- **Camera access:** deny it and check that the message explains how to allow it.
