CC      ?= cc
CFLAGS  ?= -std=c99 -O2 -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wcast-align -Werror
INCLUDES = -Iinclude
BUILD    = build

.PHONY: all test example sanitize clean

all: test example

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_bitwire: tests/test_bitwire.c include/bitwire.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCLUDES) $< -o $@

$(BUILD)/sensor_packet: examples/sensor_packet.c include/bitwire.h | $(BUILD)
	$(CC) $(CFLAGS) $(INCLUDES) $< -o $@

test: $(BUILD)/test_bitwire
	./$(BUILD)/test_bitwire

example: $(BUILD)/sensor_packet
	./$(BUILD)/sensor_packet

# Undefined-behaviour + address sanitizer run (gcc or clang on Linux/macOS)
sanitize: | $(BUILD)
	$(CC) -std=c99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
	    $(INCLUDES) tests/test_bitwire.c -o $(BUILD)/test_san
	./$(BUILD)/test_san

clean:
	rm -rf $(BUILD)
