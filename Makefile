# Convenience targets. The watch build itself is `pebble build`.
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O1
CORE_SRC := $(wildcard src/c/core/*.c)
CORE_HDR := $(wildcard src/c/core/*.h)
TESTS := $(patsubst tests/%.c,tests/bin/%,$(wildcard tests/test_*.c))

.PHONY: test build clean

test: $(TESTS)
	@for t in $(TESTS); do $$t || exit 1; done
	@if command -v node >/dev/null; then for t in tests/js/test_*.js; do node $$t || exit 1; done; fi

tests/bin/%: tests/%.c tests/test_util.h $(CORE_SRC) $(CORE_HDR)
	@mkdir -p tests/bin
	$(CC) $(CFLAGS) -o $@ $< $(CORE_SRC) -lm

build:
	pebble build

clean:
	rm -rf tests/bin
	pebble clean
