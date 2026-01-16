CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g -Iinclude -O2
LDFLAGS =

SRC_DIR = src
INC_DIR = include
BUILD_DIR = build

SOURCES = $(filter-out $(SRC_DIR)/main.c $(SRC_DIR)/ncs_analyze_dir.c $(SRC_DIR)/test_tag_x.c $(SRC_DIR)/analyze_formula_variants.c $(SRC_DIR)/check_string_index.c $(SRC_DIR)/debug_lookup_mapping.c $(SRC_DIR)/dump_lookup_table.c $(SRC_DIR)/test_hash_algorithm.c $(SRC_DIR)/verify_formula.c, $(wildcard $(SRC_DIR)/*.c))
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)
TARGET = ncs
ANALYZE_DIR_TARGET = ncs_analyze_dir
TEST_TAG_X_TARGET = test_tag_x

# Dependencies
DEPS = $(INC_DIR)/ncs.h

.PHONY: all clean

all: $(BUILD_DIR) $(TARGET) $(ANALYZE_DIR_TARGET) $(TEST_TAG_X_TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(OBJECTS) $(BUILD_DIR)/main.o
	$(CC) $(OBJECTS) $(BUILD_DIR)/main.o -o $@ $(LDFLAGS)

$(ANALYZE_DIR_TARGET): $(OBJECTS) $(BUILD_DIR)/ncs_analyze_dir.o
	$(CC) $(OBJECTS) $(BUILD_DIR)/ncs_analyze_dir.o -o $@ $(LDFLAGS)

$(TEST_TAG_X_TARGET): $(OBJECTS) $(BUILD_DIR)/test_tag_x.o
	$(CC) $(OBJECTS) $(BUILD_DIR)/test_tag_x.o -o $@ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET) $(ANALYZE_DIR_TARGET) $(TEST_TAG_X_TARGET)

run: $(TARGET)
	./$(TARGET)
