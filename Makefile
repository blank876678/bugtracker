CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2

bugtracker: main.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

.PHONY: clean
clean:
	$(RM) bugtracker
