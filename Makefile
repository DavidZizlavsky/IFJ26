# Project: IFJ26
# Author: David Žižlavský

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra
SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)

LIB_SRCS = $(filter-out src/main.c,$(SRCS))
UNIT_SRCS = $(wildcard tests/unit/test_*.c)
UNIT_NAMES = $(UNIT_SRCS:tests/unit/%.c=%)

ifj26: $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) $(SRCS) -o ifj26

unit: $(UNIT_NAMES:%=run-%)

run-%: tests/bin/%
	@tests/bin/$*

tests/bin/%: tests/unit/%.c tests/unit/test.h $(LIB_SRCS) $(HEADERS) | tests/bin
	@$(CC) $(CFLAGS) -Isrc $< $(LIB_SRCS) -o $@

tests/bin:
	mkdir -p tests/bin

clean:
	rm -rf ifj26 tests/bin/*

.PHONY: clean unit
.PRECIOUS: tests/bin/%