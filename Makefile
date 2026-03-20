CC ?= gcc
CXX ?= g++
CFLAGS_BASE = -Wall -Wextra -std=c11 -Iinclude

# Default build includes debug info (and thus audit features via !NDEBUG)
# Does NOT include libooz (use CMake for compression support)
CFLAGS ?= $(CFLAGS_BASE) -g -O2
LDFLAGS ?=

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build

# Source files (excluding ooz wrapper when libooz is not available)
SOURCES = $(filter-out $(SRC_DIR)/main.c $(SRC_DIR)/ncs_compress_ooz.c, $(wildcard $(SRC_DIR)/*.c))
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
TARGET = ncs

# Dependencies
DEPS = $(INC_DIR)/ncs.h $(INC_DIR)/ncs_compress.h $(INC_DIR)/ncs_stream.h

.PHONY: all clean debug release help

all: $(BUILD_DIR) $(TARGET)

# Debug build - includes audit features
debug: CFLAGS = $(CFLAGS_BASE) -g -O0 -DDEBUG
debug: clean $(BUILD_DIR) $(TARGET)

# Release build - no debug info, no audit features, optimized
release: CFLAGS = $(CFLAGS_BASE) -O3 -DNDEBUG
release: clean $(BUILD_DIR) $(TARGET)

help:
	@echo "NCS Parser Build System"
	@echo ""
	@echo "Targets:"
	@echo "  all      - Build with debug info (default)"
	@echo "  debug    - Build with full debug, audit features enabled"
	@echo "  release  - Optimized build, no debug info, no audit features"
	@echo "  clean    - Remove build artifacts"
	@echo ""
	@echo "Compression Support:"
	@echo "  The Makefile builds without Oodle compression support."
	@echo "  For compression support, use CMake instead:"
	@echo ""
	@echo "    mkdir build && cd build"
	@echo "    cmake .. -DCMAKE_BUILD_TYPE=Release"
	@echo "    cmake --build ."
	@echo ""
	@echo "  CMake will automatically fetch and build libooz."
	@echo "  To disable compression: cmake .. -DNCS_USE_LIBOOZ=OFF"

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(OBJECTS) $(BUILD_DIR)/main.o
	$(CC) $(OBJECTS) $(BUILD_DIR)/main.o -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

run: $(TARGET)
	./$(TARGET)
