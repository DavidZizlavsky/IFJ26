# Project: IFJ26
# Author: David Žižlavský

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra
SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)

LIB_SRCS = $(filter-out src/main.c,$(SRCS))
UNIT_SRCS = $(wildcard tests/unit/test_*.c)
UNIT_NAMES = $(UNIT_SRCS:tests/unit/%.c=%)

FORMAT_FILES = $(SRCS) $(HEADERS) $(wildcard tests/unit/*.c tests/unit/*.h)

CLANG_FORMAT ?= clang-format

ifj26: $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) $(SRCS) -o ifj26

unit: $(UNIT_NAMES:%=run-%)
	@echo "UNIT TESTS: OK"

unit-valgrind: $(UNIT_NAMES:%=run-valgrind-%)
	@echo "UNIT TESTS AND VALGRIND: OK"

run-%: tests/bin/%
	@tests/bin/$*

run-valgrind-%: tests/bin/%
	@valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 -q tests/bin/$*

tests/bin/%: tests/unit/%.c tests/unit/test.h $(LIB_SRCS) $(HEADERS) | tests/bin
	@$(CC) $(CFLAGS) -g -Isrc $< $(LIB_SRCS) -o $@

tests/bin:
	mkdir -p tests/bin

format:
	@$(CLANG_FORMAT) -i $(FORMAT_FILES)

format-check:
	@$(CLANG_FORMAT) --dry-run --Werror $(FORMAT_FILES)
	@echo "Format: OK"

clean:
	rm -rf ifj26 tests/bin/*

.PHONY: clean unit format format-check
.PRECIOUS: tests/bin/%