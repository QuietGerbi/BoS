CC      := gcc
CFLAGS  := -O2 -Wall -Wextra -pthread
LDFLAGS := -pthread

PREFIX  := 2-4-

TESTS   := $(wildcard test-*.c)
NAMES   := $(patsubst test-%.c,%,$(TESTS))
BINS    := $(addprefix $(PREFIX),$(NAMES))

SRCS    := $(TESTS) my_mutex.c my_spinlock.c
OBJS    := $(SRCS:.c=.o)
.INTERMEDIATE: $(OBJS)

all: $(BINS)

$(PREFIX)%: test-%.o my_mutex.o my_spinlock.o
	$(CC) $^ -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(BINS) $(OBJS)

.PHONY: all clean