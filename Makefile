CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2

all: libfs.a test_fs

libfs.a: fs.o disk.o
	ar rcs $@ $^

fs.o: fs.c fs.h disk.h
disk.o: disk.c disk.h

test_fs: test_fs.c libfs.a
	$(CC) $(CFLAGS) -o $@ test_fs.c libfs.a

clean:
	rm -f *.o *.a test_fs week2.disk

.PHONY: all clean
