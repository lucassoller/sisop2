#include "utils.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/time.h> 
#include <errno.h>
#include <time.h>

void die(const char *message) {
    perror(message);
    exit(1);
}

void get_timestamp(char *buffer, size_t size) {
    time_t now;
    struct tm *tm_info;

    time(&now);
    tm_info = localtime(&now);
    strftime(buffer, size, "%Y-%m-%d %H:%M:%S", tm_info);
}

int create_udp_socket(void) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == -1) {
        die("Failed to create socket");
    }

    // Adicionado para poder escutar na mesma porta (necessário para ter dois servidores na mesma máquina)
    int opt = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("Failed to set SO_REUSEADDR");
        close(sock);
        exit(EXIT_FAILURE);
    }
    return sock;
}

int enable_broadcast(int sock) {
    int broadcast = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast)) == -1) {
        die("Failed to set broadcast option");
    }
    return 0;
}

void set_socket_timeout(int sock, int seconds) {
    struct timeval tv;
    tv.tv_sec = seconds;
    tv.tv_usec = 0;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0) {
        die("Failed to set socket timeout");
    }
}