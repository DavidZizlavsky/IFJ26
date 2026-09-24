# Project: IFJ26
# Author: David Žižlavský

CC = gcc
CFLAGS = -std=c11 -Wall -Wextra
SRCS = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)

ifj26: $(SRCS) $(HEADERS)
	$(CC) $(CFLAGS) $(SRCS) -o ifj26

clean:
	rm -f ifj26

.PHONY: clean