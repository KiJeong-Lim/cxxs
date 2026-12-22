# Builds for Linux/macOS terminals (or MSYS2 on Windows) and the host tests of the IO
# layer. Dev-C++ users can keep their own project; nothing here is needed for it.
#   make         build/cxxs, using the terminal backend (src/cscratch_posix.c)
#   make test    build and run tests/io_test, tests/lcd_test, tests/board_test, tests/puzzle_test
#                and tests/cover_test
#   make clean

CC ?= cc
CXX ?= c++
CFLAGS ?= -std=c11 -O2 -Wall -Wextra
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
BUILD := build

HEADERS := $(wildcard src/*.h src/*.hpp)
PROGRAM_OBJECTS := $(patsubst src/%,$(BUILD)/program/%.o,$(wildcard src/*.c src/*.cpp))
IO_TEST_OBJECTS := $(addprefix $(BUILD)/fake/,io.cpp.o cscratch.c.o io_test.cpp.o fake_os.c.o)
LCD_TEST_OBJECTS := $(addprefix $(BUILD)/fake/,io.cpp.o cscratch.c.o lcd_test.cpp.o fake_os.c.o)
BOARD_TEST_OBJECTS := $(addprefix $(BUILD)/board/,io.cpp.o cscratch.c.o cscratch_board.c.o board_test.cpp.o fake_board.c.o)
PUZZLE_TEST_OBJECTS := $(filter-out $(BUILD)/program/main.cpp.o,$(PROGRAM_OBJECTS)) $(BUILD)/tests/puzzle_test.cpp.o
COVER_TEST_OBJECTS := $(filter-out $(BUILD)/program/main.cpp.o,$(PROGRAM_OBJECTS)) $(addprefix $(BUILD)/tests/,cover_test.cpp.o fake_new.cpp.o)

.PHONY: all test clean

all: $(BUILD)/cxxs

test: $(BUILD)/io_test $(BUILD)/lcd_test $(BUILD)/board_test $(BUILD)/puzzle_test $(BUILD)/cover_test
	$(BUILD)/io_test
	$(BUILD)/lcd_test
	$(BUILD)/board_test
	$(BUILD)/puzzle_test
	$(BUILD)/cover_test

$(BUILD)/cxxs: $(PROGRAM_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/io_test: $(IO_TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/lcd_test: $(LCD_TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/board_test: $(BOARD_TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/puzzle_test: $(PUZZLE_TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/cover_test: $(COVER_TEST_OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD)/program/%.c.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/program/%.cpp.o: src/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# puzzle_test and cover_test: the program without main.cpp, and the test. cover_test also
# has an operator new that can fail, in tests/fake_new.cpp.
$(BUILD)/tests/%.cpp.o: tests/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -Isrc -c $< -o $@

# io_test and lcd_test: SCRATCH_FAKE_OS replaces the console with the scripted one in
# tests/fake_os.c.
$(BUILD)/fake/%.c.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DSCRATCH_FAKE_OS -c $< -o $@

$(BUILD)/fake/%.cpp.o: src/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -DSCRATCH_FAKE_OS -c $< -o $@

$(BUILD)/fake/%.c.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DSCRATCH_FAKE_OS -Isrc -c $< -o $@

$(BUILD)/fake/%.cpp.o: tests/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -DSCRATCH_FAKE_OS -Isrc -c $< -o $@

# board_test: the board backend, built as for a board, with the board functions from
# tests/fake_board.c.
$(BUILD)/board/%.c.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DSCRATCH_BOARD -c $< -o $@

$(BUILD)/board/%.cpp.o: src/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -DSCRATCH_BOARD -c $< -o $@

$(BUILD)/board/%.c.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -DSCRATCH_BOARD -Isrc -c $< -o $@

$(BUILD)/board/%.cpp.o: tests/%.cpp $(HEADERS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -DSCRATCH_BOARD -Isrc -c $< -o $@

clean:
	rm -rf $(BUILD)
