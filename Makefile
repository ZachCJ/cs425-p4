SHELL := /bin/bash
APP_NAME ?= myapp
# Default build type (debug, release, test)
BUILD ?= test

# Use native commands on Windows and POSIX commands elsewhere.
ifeq ($(OS),Windows_NT)
  MKDIR_P := powershell.exe -NoProfile -Command "& { param($$p) [void][System.IO.Directory]::CreateDirectory($$p) }"
  RM := del /q
  RMDIR := rmdir /s /q
  ASAN_RUN_PREFIX :=
  DEBUG_EXE := .\build\debug\myapp_d
  DEBUG_TEST_EXE := .\build\debug-test\myapp_td
else
  MKDIR_P := mkdir -p
  RM := rm -f
  RMDIR := rm -rf
  ASAN_RUN_PREFIX := ASAN_OPTIONS=detect_leaks=1
  DEBUG_EXE := ./build/debug/$(APP_NAME)_d
  DEBUG_TEST_EXE := ./build/debug-test/$(APP_NAME)_td
endif

# Set the directories for build and source files
TEST_DIR ?= tests
SRC_DIR ?= src
BUILD_BASE_DIR ?= build

# Recursively collect C files without relying on an external `find` executable.
# GNU Make wildcards do not recurse, so collect files at each directory level.
rwildcard = $(wildcard $(1)$(2)) $(foreach dir,$(wildcard $(1)*),$(call rwildcard,$(dir)/,$(2)))

# Flags for hardening and security
# https://best.openssf.org/Compiler-Hardening-Guides/Compiler-Options-Hardening-Guide-for-C-and-C++.html
CFLAGS ?= -Wall -Wextra -O2 -fPIE -MMD -MP
CFLAGS += -Wformat -Wformat=2 -Wconversion -Wsign-conversion -Wimplicit-fallthrough
CFLAGS += -fstack-protector-strong
CFLAGS += -Werror=format-security -Werror=implicit -Werror=incompatible-pointer-types -Werror=int-conversion

# For threading uncomment the next line
#LDFLAGS ?= -pthread

# Build configurations
ifeq ($(BUILD),release)
  BUILD_DIR := $(BUILD_BASE_DIR)/release
  TARGET ?= $(BUILD_DIR)/$(APP_NAME)
else ifeq ($(BUILD),debug)
  CFLAGS := -g -O0 -DDEBUG -fno-omit-frame-pointer
  ifneq ($(OS),Windows_NT)
    CFLAGS += -fsanitize=address
    LDFLAGS += -fsanitize=address
  endif
  BUILD_DIR := $(BUILD_BASE_DIR)/debug
  TARGET ?= $(BUILD_DIR)/$(APP_NAME)_d
else ifeq ($(BUILD),test)
  CFLAGS := -g -O0 -DTEST -fprofile-arcs -ftest-coverage
  LDFLAGS += -fprofile-arcs -ftest-coverage
  BUILD_DIR := $(BUILD_BASE_DIR)/tests
  TEST_TARGET ?= $(BUILD_DIR)/$(APP_NAME)_t
else ifeq ($(BUILD),debug-test)
  CFLAGS := -g -O0 -DDEBUG -DTEST -fno-omit-frame-pointer
  ifneq ($(OS),Windows_NT)
    CFLAGS += -fsanitize=address
    LDFLAGS += -fsanitize=address
  endif
  BUILD_DIR := $(BUILD_BASE_DIR)/debug-test
  TEST_TARGET ?= $(BUILD_DIR)/$(APP_NAME)_td
else
  $(error Invalid build type: $(BUILD))
endif

# Collect all source files and their object files
SRCS := $(call rwildcard,$(SRC_DIR)/,*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.c.o,$(SRCS))
DEPS := $(OBJS:.o=.d)
# Collect all the test source files and their object files
TEST_SRCS := $(call rwildcard,$(TEST_DIR)/,*.c)
TEST_OBJS := $(patsubst $(TEST_DIR)/%.c,$(BUILD_DIR)/%.c.o,$(TEST_SRCS))
TEST_DEPS := $(TEST_OBJS:.o=.d)

# Link the object files to create the final executable
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $@ $(LDFLAGS)

# Line the object files to create the test executable
$(TEST_TARGET): $(OBJS) $(TEST_OBJS)
	$(CC) $(CFLAGS) $(OBJS) $(TEST_OBJS) -o $@ $(LDFLAGS)

# Compile object files from source files
$(BUILD_DIR)/%.c.o: $(SRC_DIR)/%.c
	$(MKDIR_P) $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Compile object files from test source files
$(BUILD_DIR)/%.c.o: $(TEST_DIR)/%.c
	$(MKDIR_P) $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@


# Targets for running tests and cleaning up
.PHONY: release debug test debug-test all clean print check report report-txt leak leak-test
# These targets allow you to build in different modes without changing the BUILD variable
# You can run `make debug`, `make release`, etc.
# Each target will set the BUILD variable and call the main Makefile target
release:
	$(MAKE) BUILD=release
debug:
	$(MAKE) BUILD=debug
test:
	$(MAKE) BUILD=test
debug-test:
	$(MAKE) BUILD=debug-test

all:
	$(MAKE) BUILD=debug
	$(MAKE) BUILD=release
	$(MAKE) BUILD=test
	$(MAKE) BUILD=debug-test
	@echo "Builds completed."

_all-exe: debug release debug-test test

_all-text: test debug-test

leak:
	$(MAKE) BUILD=debug
	$(ASAN_RUN_PREFIX) $(DEBUG_EXE) p4-captures/day-in-the-life.pcap

leak-test:
	$(MAKE) BUILD=debug-test
	$(ASAN_RUN_PREFIX) $(DEBUG_TEST_EXE)

check: test
	./build/tests/$(APP_NAME)_t


report: test
	./build/tests/$(APP_NAME)_t
	$(MKDIR_P) ./build/report/html
	$(MKDIR_P) ./build/report/txt
	gcovr -r . --html --html-details --exclude-directories build/tests/harness --exclude '.*main\.c$$' --exclude '.*test\.c$$' -o ./build/report/html/coverage_report.html
	gcovr -r . --txt                 --exclude-directories build/tests/harness --exclude '.*main\.c$$' --exclude '.*test\.c$$'


help:
	@echo "Usage: make [target]"
	@echo "Available targets:"
	@echo "  all         - Builds debug, release, and test targets"
	@echo "  release     - Build the application in release mode (default)"
	@echo "  debug       - Build the application in debug mode"
	@echo "  test        - Build the unit tests"
	@echo "  check       - Run tests and check results"
	@echo "  report      - Generate HTML and TXT coverage report after running tests"
	@echo "  leak        - Check for memory leaks in executable debug mode"
	@echo "  leak-test   - Check for memory leaks in unit tests debug mode"
	@echo "  clean       - Remove build artifacts"
	@echo "  print       - Print build variables for MakeFile debugging"
	@echo "  help        - Show this help message"


clean:
	$(RMDIR) $(BUILD_BASE_DIR)
	$(RM) submission-report.md

# Print the build configuration and variables for debugging build issues
print:
	@echo "---- Build Configuration ----"
	@echo "Building in $(BUILD) mode"
	@echo "Build directory: $(BUILD_DIR)"
	@echo "CFLAGS: $(CFLAGS)"
	@echo "LDFLAGS: $(LDFLAGS)"
	@echo "---- Source Information ----"
	@echo "App Target: $(TARGET)"
	@echo "App source files: $(SRCS)"
	@echo "App object files: $(OBJS)"
	@echo "App dependencies: $(DEPS)"
	@echo "---- Test Information ----"
	@echo "Test target: $(TEST_TARGET)"
	@echo "Test source files: $(TEST_SRCS)"
	@echo "Test object files: $(TEST_OBJS)"
	@echo "Test Dependencies: $(TEST_DEPS)"


# Include the dependency files if they exist
# This allows for automatic dependency tracking
-include $(DEPS) $(TEST_DEPS)
