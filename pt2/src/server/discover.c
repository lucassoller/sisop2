#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "packet.h"
#include "utils.h"
#include "server.h"

static struct sockaddr_in own_addr;

void init_own_addr(int sock) {
    socklen_t len = sizeof(own_addr);
    if (getsockname(sock, (struct sockaddr *)&own_addr, &len) < 0) {
        die("Failed to get own address");
    }
}

int is_own_packet(struct sockaddr_in *addr) {
    char addr1[INET_ADDRSTRLEN], addr2[INET_ADDRSTRLEN];
    
    inet_ntop(AF_INET, &own_addr.sin_addr, addr1, INET_ADDRSTRLEN);
    inet_ntop(AF_INET, &addr->sin_addr, addr2, INET_ADDRSTRLEN);
    
    return strcmp(addr1, addr2) == 0;
}

void handle_discovery_client(int sock, struct sockaddr_in *client_addr, socklen_t addr_len) {
    packet response;
    response.type = PACKET_CLIENT_DESC_ACK;
    response.seqn = 0;

    // Enviar resposta ao cliente
    sendto(sock, &response, sizeof(packet), 0,
           (struct sockaddr *)client_addr, addr_len);
    
    char timestamp[26];
    get_timestamp(timestamp, sizeof(timestamp));
}

void handle_discovery_secundary_server(int sock, struct sockaddr_in *client_addr, socklen_t addr_len) {
    if (is_own_packet(client_addr)) {
        return;
    }
    if (num_secondary_servers >= MAX_SECONDARY_SERVERS) {
        return;
    }

    // Check if IP already exists
    char new_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr->sin_addr, new_ip, INET_ADDRSTRLEN);
    
    for (int i = 0; i < num_secondary_servers; i++) {
        char existing_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &secondary_servers[i].sin_addr, existing_ip, INET_ADDRSTRLEN);
        
        if (strcmp(new_ip, existing_ip) == 0) {
            return;
        }
    }

    // Add new secondary server
    memcpy(&secondary_servers[num_secondary_servers], client_addr, sizeof(struct sockaddr_in));
    
    char timestamp[26];
    get_timestamp(timestamp, sizeof(timestamp));
    printf("%s Found a secondary server at %s\n", timestamp, new_ip);
    
    num_secondary_servers++;

    packet response;
    response.type = PACKET_SERVER_DESC_ACK;
    response.seqn = num_secondary_servers;
    
    sendto(sock, &response, sizeof(packet), 0,
           (struct sockaddr *)client_addr, addr_len);
}


int discover_primary_server(int sock, int port, struct sockaddr_in *server_addr) {
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;

    packet pkt;
    pkt.type = PACKET_SERVER_DESC;
    pkt.seqn = 0;
    
    struct sockaddr_in remote_addr;
    socklen_t remote_len = sizeof(remote_addr);
    packet response;

    for (int i = 0; i < 3; i++) {
        printf("Try %d/3\n", i + 1);
        
        sendto(sock, &pkt, sizeof(packet), 0,
               (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));

        // Wait for response with timeout
        fd_set readfds;
        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        sleep(1);

        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);

        if (select(sock + 1, &readfds, NULL, NULL, &tv) > 0) {
            if (recvfrom(sock, &response, sizeof(packet), 0,
                        (struct sockaddr *)&remote_addr, &remote_len) > 0) {
                
                if (response.type == PACKET_SERVER_DESC_ACK) {
                    memcpy(server_addr, &remote_addr, sizeof(struct sockaddr_in));
                    char timestamp[26];
    				get_timestamp(timestamp, sizeof(timestamp));
                    printf("%s Found the primary server at %s\n", timestamp, 
                           inet_ntoa(remote_addr.sin_addr));
                    return 1;
                }
            }
        }
    }
    
    printf("No primary server found\n");
    return 0;
}