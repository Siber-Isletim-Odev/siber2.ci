# MSYS2 UCRT64 (Windows) ve Linux/macOS icin ortak Makefile.
CC ?= gcc
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -pthread
LDLIBS += -pthread

ifeq ($(OS),Windows_NT)
BIN := simulasyon.exe
else
BIN := simulasyon
endif

SRC := $(wildcard src/*.c src/common/*.c)
OBJ := $(SRC:.c=.o)

.PHONY: all clean experiments
all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c src/system.h src/common/utils.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

experiments: $(BIN)
	sh scripts/deneyler.sh

clean:
	rm -f $(OBJ) simulasyon simulasyon.exe
