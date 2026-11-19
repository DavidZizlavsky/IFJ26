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

IC26INT ?= ./ic26int-linux-x86_64

# Format: .in:.out:.scala:.ifjcode
EXAMPLES = \
	examples/basic/factorial.in:examples/basic/factorial.out:examples/basic/factorial.scala:examples/factorial.ifjcode \
	examples/basic/strings.in:examples/basic/strings.out:examples/basic/strings.scala:examples/basic/strings.ifjcode \
	examples/extensions/funexp.in:examples/extensions/funexp.out:examples/extensions/funexp.scala:examples/extensions/funexp.ifjcode \
	examples/extensions/boolthen.in:examples/extensions/boolthen.out:examples/extensions/boolthen.scala:examples/extensions/boolthen.ifjcode \
	examples/extensions/control.in:examples/extensions/control.out:examples/extensions/control.scala:examples/extensions/control.ifjcode \
	examples/extensions/valmem.in:examples/extensions/valmem.out:examples/extensions/valmem.scala:examples/extensions/valmem.ifjcode \
	examples/extensions/lambdas.in:examples/extensions/lambdas.out:examples/extensions/lambdas.scala:examples/extensions/lambdas.ifjcode \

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

examples: ifj26
	@failed=0; \
	for test in $(EXAMPLES); do \
		set -- $$(echo "$$test" | tr ':' ' '); \
		in="$$1"; out="$$2"; src="$$3"; \
		./ifj26 < "$$src" > output.txt; \
		rc=$$?; \
		if [ $$rc -ne 0 ]; then \
			echo "FAIL $$src: ifj26 skončil s kódem $$rc"; failed=$$((failed + 1)); continue; \
		fi; \
		$(IC26INT) output.txt < "$$in" > output_run.txt; \
		rc=$$?; \
		if [ $$rc -ne 0 ]; then \
			echo "FAIL $$src: interpret skončil s kódem $$rc"; failed=$$((failed + 1)); continue; \
		fi; \
		if diff output_run.txt "$$out" > output_diff.txt; then \
			echo "OK   $$src"; \
		else \
			echo "FAIL $$src: výstup se liší (< skutečný, > očekávaný)"; \
			head -n 20 output_diff.txt; failed=$$((failed + 1)); \
		fi; \
	done; \
	rm -f output_diff.txt; \
	if [ $$failed -ne 0 ]; then echo "EXAMPLES: $$failed FAILED"; exit 1; fi; \
	echo "EXAMPLES: OK"

clean:
	rm -rf ifj26 tests/bin/* output.txt output_run.txt output_diff.txt

.PHONY: clean unit unit-valgrind format format-check examples
.PRECIOUS: tests/bin/%