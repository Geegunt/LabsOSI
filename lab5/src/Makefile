CC = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror

.PHONY: all clean
all: libfirst.so libsecond.so program1 program2

libfirst.so: first.c interface.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared first.c -o $@ -lm
libsecond.so: second.c interface.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared second.c -o $@ -lm
program1: program1.c commands.c commands.h interface.h libfirst.so
	$(CC) $(CPPFLAGS) $(CFLAGS) program1.c commands.c -L. -lfirst -Wl,-rpath,'$$ORIGIN' -o $@ -lm
program2: program2.c commands.c commands.h
	$(CC) $(CPPFLAGS) $(CFLAGS) program2.c commands.c -o $@ -ldl -lm
clean:
	rm -f program1 program2 libfirst.so libsecond.so
