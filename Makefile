CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -O2
TARGET  := scheduler
SRCS    := src/main.c src/scheduler.c src/focus_mode.c
OBJS    := $(SRCS:src/%.c=build/%.o)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

build/%.o: src/%.c src/scheduler.h src/focus_mode.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

build:
	mkdir -p build

test: $(TARGET)
	./tests/run_tests.sh

clean:
	rm -rf build $(TARGET)
