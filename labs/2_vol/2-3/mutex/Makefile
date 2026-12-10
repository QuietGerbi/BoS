TARGET = test

SRCS = test.c linked_list_mutex.c
OBJS = $(SRCS:.c=.o)

CC = gcc
RM = rm -f

CFLAGS = -g -Wall -Wextra -std=c11 -D_GNU_SOURCE
CPPFLAGS = -I.
LDLIBS = -pthread

.PHONY: all clean rebuild

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) $(LDLIBS) -o $@

%.o: %.c linked_list.h
	$(CC) $(CFLAGS) $(CPPFLAGS) -c $< -o $@

clean:
	$(RM) $(OBJS) $(TARGET)

rebuild: clean all