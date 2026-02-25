CFLAGS = -Wall -g

all:
	gcc $(CFLAGS) cache_read.c -o cache
