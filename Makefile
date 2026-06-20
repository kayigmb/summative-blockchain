CC=gcc
#
# OPENSSL=/opt/homebrew/opt/openssl@3
#
# CFLAGS=-Wall -Wextra -Iinclude -I$(OPENSSL)/include
#
# LIBS=-L$(OPENSSL)/lib -lssl -lcrypto

CFLAGS = -Wall
LIBS = -lssl -lcrypto

SRC=src/main.c src/cli.c src/blockchain.c src/account.c src/utxo.c \
src/fraud.c src/mempool.c src/storage.c src/crypto.c \
src/transaction.c src/insurance.c

TARGET=healthchain

all:
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LIBS)

run: all
	./$(TARGET)

clean:
	rm -f $(TARGET)
