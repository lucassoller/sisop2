#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h> 
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

// Error handling function
void die(const char *message);

// Time functions
void get_timestamp(char *buffer, size_t size);

// Network functions
int create_udp_socket(void);
int enable_broadcast(int sock);
void set_socket_timeout(int sock, int seconds);

#endif