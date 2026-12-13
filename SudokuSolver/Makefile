# Makefile for SudokuSolver (macOS / clang, C++23)
#
#   make                 Build everything (debug by default)
#   make CONFIG=release  Optimised build
#   make run-solver      Build and run the interactive solver
#   make run-euler PUZZLES=path/to/sudoku.txt
#                        Build and run the Project Euler #96 batch solver
#   make clean           Remove build output for the current CONFIG
#   make distclean       Remove all build output
#
# Output goes to build/<CONFIG>/ (already ignored by .gitignore).

CONFIG ?= debug

# The code uses C++23 library features (e.g. std::views::enumerate) that Apple's
# SDK libc++ does not ship yet, so prefer Homebrew LLVM (`brew install llvm`)
# and link against its libc++. Override with `make LLVM_PREFIX=` to use the
# system clang++, or `make LLVM_PREFIX=/path/to/llvm` for another install.
LLVM_PREFIX ?= $(firstword $(wildcard /opt/homebrew/opt/llvm /usr/local/opt/llvm))

ifneq ($(LLVM_PREFIX),)
  CXX     := $(LLVM_PREFIX)/bin/clang++
  LDFLAGS += -L$(LLVM_PREFIX)/lib/c++ -Wl,-rpath,$(LLVM_PREFIX)/lib/c++
else ifeq ($(origin CXX),default)
  CXX     := clang++
endif

CXXSTD   := -std=gnu++23
WARNINGS := -Wall -Wextra -Wpedantic
DEPFLAGS  = -MMD -MP

# Matches the Xcode projects' deployment target (std::print needs a recent libc++).
MACOSX_DEPLOYMENT_TARGET ?= 15.6
export MACOSX_DEPLOYMENT_TARGET

ifeq ($(CONFIG),release)
  OPTFLAGS := -O2 -DNDEBUG
else ifeq ($(CONFIG),debug)
  OPTFLAGS := -O0 -g -DDEBUG
else
  $(error CONFIG must be 'debug' or 'release', got '$(CONFIG)')
endif

BUILD_DIR := build/$(CONFIG)
OBJ_DIR   := $(BUILD_DIR)/obj

ALGO_DIR  := SudokuAlgorithm
CPPFLAGS  += -I$(ALGO_DIR)
CXXFLAGS  += $(CXXSTD) $(WARNINGS) $(OPTFLAGS)

# --- SudokuAlgorithm static library -------------------------------------------
ALGO_SRCS := $(wildcard $(ALGO_DIR)/*.cpp)
ALGO_OBJS := $(ALGO_SRCS:%.cpp=$(OBJ_DIR)/%.o)
ALGO_LIB  := $(BUILD_DIR)/libSudokuAlgorithm.a

# --- Executables ---------------------------------------------------------------
SOLVER_SRCS := SudokuSolver/SudokuSolver.cpp
SOLVER_OBJS := $(SOLVER_SRCS:%.cpp=$(OBJ_DIR)/%.o)
SOLVER_BIN  := $(BUILD_DIR)/SudokuSolver

EULER_SRCS := SudokuEulerProject/SudokuEulerProject.cpp
EULER_OBJS := $(EULER_SRCS:%.cpp=$(OBJ_DIR)/%.o)
EULER_BIN  := $(BUILD_DIR)/SudokuEulerProject

# Puzzle file for the Euler runner (https://projecteuler.net/problem=96)
PUZZLES ?= sudoku.txt

ALL_OBJS := $(ALGO_OBJS) $(SOLVER_OBJS) $(EULER_OBJS)

.PHONY: all algorithm solver euler run-solver run-euler clean distclean

all: solver euler

algorithm: $(ALGO_LIB)
solver: $(SOLVER_BIN)
euler: $(EULER_BIN)

$(ALGO_LIB): $(ALGO_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(SOLVER_BIN): $(SOLVER_OBJS) $(ALGO_LIB)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

$(EULER_BIN): $(EULER_OBJS) $(ALGO_LIB)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

run-solver: $(SOLVER_BIN)
	./$(SOLVER_BIN)

run-euler: $(EULER_BIN)
	@test -f "$(PUZZLES)" || { echo "Puzzle file '$(PUZZLES)' not found. Download it from https://projecteuler.net/problem=96 and pass PUZZLES=<path>."; exit 1; }
	./$(EULER_BIN) "$(PUZZLES)"

clean:
	rm -rf $(BUILD_DIR)

distclean:
	rm -rf build

-include $(ALL_OBJS:.o=.d)
