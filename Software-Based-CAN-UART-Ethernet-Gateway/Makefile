CC=gcc
CFLAGS=-Wall -Wextra
LIBS=-lcjson

TARGET=gateway

all:
	$(CC) src/gateway.c -o $(TARGET) $(CFLAGS) $(LIBS)

clean:
	rm -f $(TARGET)
