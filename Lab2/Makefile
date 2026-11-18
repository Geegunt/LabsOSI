CC = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror

.PHONY: all clean pdf
all: parent child
parent: parent.c ipc.c ipc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) parent.c ipc.c -o $@
child: child.c ipc.c ipc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) child.c ipc.c -o $@
pdf:
	mkdir -p output/pdf
	cd docs && tectonic -o ../output/pdf lab2.tex
clean:
	rm -f parent child
