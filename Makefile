CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g -Iinclude -O2
LDFLAGS =

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build

SOURCES = $(filter-out $(SRC_DIR)/main.c, $(wildcard $(SRC_DIR)/*.c))
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
TARGET = ncs

# Dependencies
DEPS = $(INC_DIR)/ncs.h

.PHONY: all clean

all: $(BUILD_DIR) $(TARGET)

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
