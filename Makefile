CFLAGS += -Wall -Wextra -O2 

SRC = lambda.c

game: $(SRC)
	$(CC) $(CFLAGS) $(SRC) $(LDFLAGS) -o lambda
