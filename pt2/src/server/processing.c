#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <arpa/inet.h>
#include "packet.h"
#include "utils.h"
#include "server.h"

// Mutex para proteger o histórico de clientes
static pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;

// Estrutura para rastrear clientes
typedef struct {
    char addr[INET_ADDRSTRLEN];
    uint32_t last_seqn;
} client_history;

#define MAX_CLIENTS 100
static client_history clients[MAX_CLIENTS];
static int num_clients = 0;

// Função para encontrar ou criar histórico do cliente
static client_history* get_client_history(const char* client_addr) {
    for (int i = 0; i < num_clients; i++) {
        if (strcmp(clients[i].addr, client_addr) == 0) {
            return &clients[i];
        }
    }
    
    if (num_clients < MAX_CLIENTS) {
        strcpy(clients[num_clients].addr, client_addr);
        clients[num_clients].last_seqn = 0;
        return &clients[num_clients++];
    }
    
    return NULL;
}

void handle_request(int sock, struct sockaddr_in *client_addr, socklen_t addr_len, packet *pkt) {
    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &(client_addr->sin_addr), client_ip, INET_ADDRSTRLEN);
    
    char timestamp[26];
    get_timestamp(timestamp, sizeof(timestamp));

    pthread_mutex_lock(&state_mutex);
    
    client_history *history = get_client_history(client_ip);
    if (!history) {
        printf("%s ERROR: Character limit\n", timestamp);
        pthread_mutex_unlock(&state_mutex);
        return;
    }

    if (pkt->seqn <= history->last_seqn) {
        uint32_t num_reqs, total_sum;
        read_aggregate(&num_reqs, &total_sum);
        
        packet response;
        response.type = PACKET_REQ_ACK;
        response.seqn = pkt->seqn;
        response.data.ack.seqn = pkt->seqn;
        response.data.ack.num_reqs = num_reqs;
        response.data.ack.total_sum = total_sum;
        
        printf("%s client %s DUP!! id_req %d value %d num_reqs %d total_sum %d\n",
               timestamp, client_ip, pkt->seqn, pkt->data.req.value,
               num_reqs, total_sum);
        
        pthread_mutex_unlock(&state_mutex);
        sendto(sock, &response, sizeof(packet), 0,
               (struct sockaddr *)client_addr, addr_len);
        return;
    }

    history->last_seqn = pkt->seqn;
    pthread_mutex_unlock(&state_mutex);

    // Process locally after replication
    write_aggregate(pkt->data.req.value);
    
    // Replicate raw request after processing
    replicate_request(pkt, client_addr);

    
    uint32_t num_reqs, total_sum;
    read_aggregate(&num_reqs, &total_sum);

    packet response;
    response.type = PACKET_REQ_ACK;
    response.seqn = pkt->seqn;
    response.data.ack.seqn = pkt->seqn;
    response.data.ack.num_reqs = num_reqs;
    response.data.ack.total_sum = total_sum;

    printf("%s client %s id_req %d value %d num_reqs %d total_sum %d\n",
           timestamp, client_ip, pkt->seqn, pkt->data.req.value,
           num_reqs, total_sum);

    sendto(sock, &response, sizeof(packet), 0,
           (struct sockaddr *)client_addr, addr_len);
}