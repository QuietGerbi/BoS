CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -g -pthread

TARGET = proxy
SRC = main.c proxy.c cache.c
HEADERS = proxy.h constants.h cache.h

all: $(TARGET)

$(TARGET): $(SRC) $(HEADERS)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean
