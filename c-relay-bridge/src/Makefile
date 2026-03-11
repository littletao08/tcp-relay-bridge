TARGET  = tcp-relay-bridge
SRCS    = main.c config.c relay.c
OBJS    = $(SRCS:.c=.o)

CC      ?= gcc
CFLAGS  ?= -Wall -Wextra -O2 -std=c11 -D_GNU_SOURCE
LDFLAGS ?= -lpthread -lcjson

$(TARGET): $(OBJS)
	$(CC) -o $@ $^ $(LDFLAGS)

%.o: %.c relay.h
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: clean
