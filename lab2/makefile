# Lab2 myshell — POSIX/Linux 构建
CC      = gcc
CFLAGS  = -Wall -Wextra -std=gnu11 -D_GNU_SOURCE
LDFLAGS =

OBJS = myshell.o utility.o

.PHONY: all clean

all: myshell

myshell: $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS)

myshell.o: myshell.c myshell.h
utility.o: utility.c myshell.h

clean:
	rm -f $(OBJS) myshell
