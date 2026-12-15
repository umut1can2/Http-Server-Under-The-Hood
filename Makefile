CC          = clang
INCLUDE_DIR = inc
SOURCE_DIR  = src
OBJECTS_DIR = build

CFLAGS      = -Wall -Wextra -Werror -std=c17 -I$(INCLUDE_DIR)
TARGET      = http_server

ALL_SRCS    := $(wildcard $(SOURCE_DIR)/*.c)
OBJECTS     := $(patsubst $(SOURCE_DIR)/%.c, $(OBJECTS_DIR)/%.o, $(ALL_SRCS))

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $@

$(OBJECTS_DIR)/%.o: $(SOURCE_DIR)/%.c | $(OBJECTS_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJECTS_DIR):
	mkdir -p $(OBJECTS_DIR)

run: all
	./$(TARGET)

clean:
	rm -rf $(OBJECTS_DIR) $(TARGET)
