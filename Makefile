# Convenience targets. The watch build itself is `pebble build`.
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O1

.PHONY: test build clean

test: tests/bin/test_clock_math
	tests/bin/test_clock_math

tests/bin/test_clock_math: tests/test_clock_math.c src/c/core/clock_math.c src/c/core/clock_math.h
	mkdir -p tests/bin
	$(CC) $(CFLAGS) -o $@ tests/test_clock_math.c src/c/core/clock_math.c

build:
	pebble build

clean:
	rm -rf tests/bin
	pebble clean
