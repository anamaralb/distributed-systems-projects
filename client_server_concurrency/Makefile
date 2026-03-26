CC = gcc
CFLAGS = -Wall -Wextra -pthread -std=c99 -D_GNU_SOURCE
LDFLAGS = -pthread

# Targets
all: server client

server: server.o stub.o
	$(CC) $(LDFLAGS) -o server server.o stub.o

client: client.o stub.o
	$(CC) $(LDFLAGS) -o client client.o stub.o

server.o: server.c stub.h
	$(CC) $(CFLAGS) -c server.c

client.o: client.c stub.h
	$(CC) $(CFLAGS) -c client.c

stub.o: stub.c stub.h
	$(CC) $(CFLAGS) -c stub.c

clean:
	rm -f *.o server client server_output.txt