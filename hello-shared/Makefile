# Cross-compiled C application + shared library for AArch64 Linux.
# Select the toolchain with:  make CROSS_COMPILE=aarch64-linux-gnu-

CROSS_COMPILE ?= aarch64-linux-gnu-
CC      := $(CROSS_COMPILE)gcc
CFLAGS  := -Wall -Wextra -O2
# -fPIC: position-independent code, required for objects that go into a shared library.
# -Wl,-rpath,'$$ORIGIN': at runtime the loader looks for libmessage.so next to the
# executable, with no absolute host path baked in.
LDFLAGS_LIB := -shared
LDFLAGS_EXE := -L. -lmessage -Wl,-rpath,'$$ORIGIN'

all: hello libmessage.so

# Shared library
message.o: message.c message.h
	$(CC) $(CFLAGS) -fPIC -c message.c -o message.o

libmessage.so: message.o
	$(CC) $(LDFLAGS_LIB) -o libmessage.so message.o

# Application: compiled against message.h, linked against the library by name (-lmessage)
main.o: main.c message.h
	$(CC) $(CFLAGS) -c main.c -o main.o

hello: main.o libmessage.so
	$(CC) -o hello main.o $(LDFLAGS_EXE)

clean:
	rm -f hello libmessage.so main.o message.o

.PHONY: all clean
