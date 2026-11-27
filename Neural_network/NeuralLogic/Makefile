CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lm

all: neuronne_logic

neuronne_logic: neuronne_logic.c
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

clean:
	rm -f neuronne_logic weight.txt

.PHONY: all clean
