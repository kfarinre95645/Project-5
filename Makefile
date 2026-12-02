CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2

all: libfs.a test_fs demo

libfs.a: fs.o disk.o
	ar rcs $@ $^

fs.o: fs.c fs.h disk.h
disk.o: disk.c disk.h

test_fs: test_fs.c libfs.a
	$(CC) $(CFLAGS) -o $@ test_fs.c libfs.a

clean:
	rm -f *.o *.a test_fs demo test_final week2.disk demo.disk final.disk

.PHONY: all clean

demo: demo.c libfs.a
	$(CC) $(CFLAGS) -o $@ demo.c libfs.a

check: all
	./test_fs
	./test_fs read
	./demo write
	./demo read
	./test_fs final

.PHONY: check
