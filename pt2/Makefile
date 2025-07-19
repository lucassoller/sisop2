CC = gcc
CFLAGS = -Wall -Wextra -pthread
INCLUDES = -Isrc/utils -Isrc/common -Isrc/server -Isrc/client

# Directories
BIN_DIR = bin
OBJ_DIR = obj
SERVER_SRC = src/server
CLIENT_SRC = src/client
COMMON_SRC = src/common
UTILS_SRC = src/utils

# Object files
SERVER_OBJS = $(OBJ_DIR)/server.o \
              $(OBJ_DIR)/discover.o \
              $(OBJ_DIR)/processing.o \
              $(OBJ_DIR)/table.o

CLIENT_OBJS = $(OBJ_DIR)/client.o \
              $(OBJ_DIR)/client_interface.o

UTILS_OBJS = $(OBJ_DIR)/utils.o

# Executables
SERVER = $(BIN_DIR)/servidor
CLIENT = $(BIN_DIR)/cliente

all: dirs $(SERVER) $(CLIENT)

dirs:
	mkdir -p $(BIN_DIR) $(OBJ_DIR)

$(SERVER): $(SERVER_OBJS) $(UTILS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

$(CLIENT): $(CLIENT_OBJS) $(UTILS_OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Server object files
$(OBJ_DIR)/server.o: $(SERVER_SRC)/server.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBJ_DIR)/discover.o: $(SERVER_SRC)/discover.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBJ_DIR)/processing.o: $(SERVER_SRC)/processing.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBJ_DIR)/table.o: $(SERVER_SRC)/table.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Client object files
$(OBJ_DIR)/client.o: $(CLIENT_SRC)/client.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(OBJ_DIR)/client_interface.o: $(CLIENT_SRC)/interface.c $(CLIENT_SRC)/interface.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Utils object files
$(OBJ_DIR)/utils.o: $(UTILS_SRC)/utils.c 
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)

.PHONY: all clean dirs