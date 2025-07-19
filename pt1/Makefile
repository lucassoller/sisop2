CC = gcc
CFLAGS = -Wall -Wextra

all: servidor cliente

servidor: servidor.c header.h
	$(CC) $(CFLAGS) -o $@ $< -lpthread  # $@ = servidor, $< = servidor.c

cliente: cliente.c header.h
	$(CC) $(CFLAGS) -o $@ $< -lpthread

clean:
	rm -f servidor cliente
