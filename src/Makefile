out: client storage coordinator

CC = gcc
CFLAGS = -Wall -Wextra

client: client.o net_utils.o
	$(CC) $(CFLAGS) $^ -o $@

storage: storage.o net_utils.o
	$(CC) $(CFLAGS) $^ -o $@

coordinator: coordinator.o net_utils.o
	$(CC) $(CFLAGS) $^ -o $@

%.o: %.c 
	$(CC) $(CFLAGS) -c $< -o $@

coordinator.o storage.o client.o net_utils.o: net_utils.h

.PHONY: out clean 

clean: 
	rm -f *.o client storage coordinator
