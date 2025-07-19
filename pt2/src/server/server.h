#ifndef SERVER_H
#define SERVER_H

#include <arpa/inet.h>
#include "packet.h"
#include <pthread.h>
#include <ifaddrs.h>

#define THREAD_POOL_SIZE 4
#define MAX_SECONDARY_SERVERS 5

// Server state enum
typedef enum {
    STATE_PRIMARY,
    STATE_SECONDARY,
    STATE_ELECTION
} server_state_t;

// External declarations
extern server_state_t server_state;
extern struct sockaddr_in server_addr;
extern pthread_t heartbeat_tid;
extern pthread_t threads[THREAD_POOL_SIZE];
extern time_t last_heartbeat;
extern time_t election_start;
extern int server_socket;
extern int server_port;

// Global variables for secondary servers
extern struct sockaddr_in secondary_servers[MAX_SECONDARY_SERVERS];
extern int num_secondary_servers;

// Function declarations
void handle_request(int sock, struct sockaddr_in *client_addr, socklen_t addr_len, packet *pkt);
void handle_discovery_client(int sock, struct sockaddr_in *client_addr, socklen_t addr_len);
void handle_discovery_secundary_server(int sock, struct sockaddr_in *client_addr, socklen_t addr_len);
void init_aggregate_table(void);
void cleanup_aggregate_table(void);
void write_aggregate(uint32_t value);
void write_aggregate2(uint32_t num_reqs, uint32_t total_sum);
void read_aggregate(uint32_t *num_reqs, uint32_t *total_sum);
void replicate_request(packet *pkt, struct sockaddr_in *client_addr);
void *monitor_primary_thread(void *arg);
void *heartbeat_thread(void *arg);
void *worker_thread(void *arg);
void start_election(void);
void become_primary(void);
int is_own_packet(struct sockaddr_in *addr);

#endif