# SnapSudoku, Qt 6 Widgets version: a front end for the SudokuAlgorithm library

qt_standard_project_setup()

# Game logic and widgets, shared by the app and the GUI tests
qt_add_library(SnapSudokuQtCore STATIC
    GameModel.cpp GameModel.h
    BoardWidget.cpp BoardWidget.h
    BoardGeometry.h
    BoardStyle.cpp BoardStyle.h
    RevealAnimation.cpp RevealAnimation.h
    MainWindow.cpp MainWindow.h
    Icons.cpp Icons.h
    PuzzleScanner.h
)

# Scan Puzzle: OCR with Apple Vision on macOS, from the SudokuScanner library in the
# ComputerVision repository: the External/ComputerVision submodule, or a clone next to
# this repository (~/…/Projects/ComputerVision beside ~/…/Projects/Puzzles). Without
# it, or on other platforms, a stub finds nothing and the app hides Scan Puzzle.
set(_scanner_submodule "${CMAKE_SOURCE_DIR}/External/ComputerVision/SudokuScanner/iOS_macOS")
set(_scanner_sibling "${CMAKE_SOURCE_DIR}/../../ComputerVision/SudokuScanner/iOS_macOS")
if(EXISTS "${_scanner_submodule}/CMakeLists.txt")
    set(_scanner_default "${_scanner_submodule}")
else()
    set(_scanner_default "${_scanner_sibling}")
endif()
set(SUDOKU_SCANNER_DIR "${_scanner_default}" CACHE PATH "SudokuScanner/iOS_macOS folder of the ComputerVision repository")

if(APPLE AND EXISTS "${SUDOKU_SCANNER_DIR}/CMakeLists.txt")
    add_subdirectory("${SUDOKU_SCANNER_DIR}" "${CMAKE_BINARY_DIR}/SudokuScanner")
    target_sources(SnapSudokuQtCore PRIVATE PuzzleScanner_apple.mm)
    target_link_libraries(SnapSudokuQtCore PRIVATE SudokuScanner::Core)
    target_compile_definitions(SnapSudokuQtCore PUBLIC SUDOKU_HAVE_SCANNER)
    # The camera window needs Qt Multimedia; without it, From Camera… is left out
    if(TARGET Qt6::Multimedia)
        target_sources(SnapSudokuQtCore PRIVATE CameraDialog.cpp CameraDialog.h)
        target_compile_definitions(SnapSudokuQtCore PUBLIC SUDOKU_HAVE_CAMERA)
        target_link_libraries(SnapSudokuQtCore PUBLIC Qt6::Multimedia)
    endif()
else()
    if(APPLE)
        message(STATUS "SudokuScanner not found at ${SUDOKU_SCANNER_DIR}: Scan Puzzle left out "
                       "(git submodule update --init, or set SUDOKU_SCANNER_DIR)")
    endif()
    target_sources(SnapSudokuQtCore PRIVATE PuzzleScanner_stub.cpp)
endif()

qt_add_resources(SnapSudokuQtCore "icons"
    PREFIX "/"
    FILES
        icons/eraser.svg
        icons/new-puzzle.svg
        icons/notes.svg
        icons/solve.svg
        icons/undo.svg
        icons/scan.svg
        icons/start.svg
        icons/cancel.svg
        icons/redo.svg
        icons/app-icon.png
)

target_include_directories(SnapSudokuQtCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SnapSudokuQtCore PUBLIC
    SudokuAlgorithm::SudokuAlgorithm
    Qt6::Widgets
    Qt6::Concurrent
    Qt6::Svg
)

# The app icon. icons/app-icon.png is the one source: it is the window icon on
# Windows and Linux, and on macOS the build turns it into SnapSudoku.icns
# (padded to Apple's icon grid) whenever it changes.
set(SNAPSUDOKU_ICNS "")
if(APPLE)
    set(SNAPSUDOKU_ICNS ${CMAKE_CURRENT_BINARY_DIR}/SnapSudoku.icns)
    add_custom_command(
        OUTPUT ${SNAPSUDOKU_ICNS}
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/icons/make-icns.sh
                ${CMAKE_CURRENT_SOURCE_DIR}/icons/app-icon.png ${SNAPSUDOKU_ICNS}
        DEPENDS icons/app-icon.png icons/make-icns.sh
        COMMENT "Making SnapSudoku.icns from icons/app-icon.png"
        VERBATIM
    )
    set_source_files_properties(${SNAPSUDOKU_ICNS} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources" GENERATED TRUE)
endif()

qt_add_executable(SnapSudokuQt MACOSX_BUNDLE main.cpp ${SNAPSUDOKU_ICNS})

set_target_properties(SnapSudokuQt PROPERTIES
    OUTPUT_NAME "SnapSudoku"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.example.snapsudoku"
    MACOSX_BUNDLE_BUNDLE_NAME "SnapSudoku"
    MACOSX_BUNDLE_ICON_FILE "SnapSudoku.icns"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    # Our own Info.plist, for the camera usage description (NSCameraUsageDescription).
    # With that key Qt also links its camera permission plugin.
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
)

target_link_libraries(SnapSudokuQt PRIVATE SnapSudokuQtCore)

# GUI behaviour tests (run headless with QT_QPA_PLATFORM=offscreen)
if(SUDOKU_BUILD_TESTS)
    find_package(Qt6 QUIET COMPONENTS Test)
    if(Qt6Test_FOUND)
        qt_add_executable(GuiTests Tests/GuiTests.cpp)
        target_link_libraries(GuiTests PRIVATE SnapSudokuQtCore Qt6::Test)
        # Pictures of real puzzles for the scanner tests (kept with the scanner)
        target_compile_definitions(GuiTests PRIVATE
            SUDOKU_SCAN_SAMPLES="${SUDOKU_SCANNER_DIR}/Tests/SudokuScannerTests/Resources/scan-samples")
        add_test(NAME GuiTests COMMAND GuiTests)
        set_tests_properties(GuiTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()
