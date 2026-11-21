CC = gcc
CPPFLAGS = -D_GNU_SOURCE -I.
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
LDLIBS = -pthread
CORE = parallel.c timsort.c

.PHONY: all clean experiment
all: lab3
lab3: main.c $(CORE) parallel.h timsort.h
	$(CC) $(CPPFLAGS) $(CFLAGS) main.c $(CORE) -o $@ $(LDLIBS)
experiment: experiment.c $(CORE) parallel.h timsort.h
	$(CC) $(CPPFLAGS) $(CFLAGS) experiment.c $(CORE) -o $@ $(LDLIBS)
clean:
	rm -f lab3 experiment
