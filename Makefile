CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -g
LDFLAGS = -lpthread

SERVEUR = tube_serveur_massil_zadoud
CLIENT = tube_client_massil_zadoud

all: $(SERVEUR) $(CLIENT)

$(SERVEUR): tube_serveur_massil_zadoud.c
	$(CC) $(CFLAGS) -o $(SERVEUR) tube_serveur_massil_zadoud.c $(LDFLAGS)

$(CLIENT): tube_client_massil_zadoud.c
	$(CC) $(CFLAGS) -o $(CLIENT) tube_client_massil_zadoud.c $(LDFLAGS)

clean:
	rm -f $(SERVEUR) $(CLIENT) tube_serveur tube_client archive_clients client_slots

.PHONY: all clean