#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>
#include <netinet/in.h>  // Added for struct sockaddr_in

// Packet types
#define PACKET_CLIENT_DESC     1  // Discovery packet of client
#define PACKET_CLIENT_DESC_ACK 2  // Discovery acknowledgment to client
#define PACKET_REQ      3  // Request packet
#define PACKET_REQ_ACK  4  // Request acknowledgment

#define PACKET_SERVER_DESC     5  // Discovery packet of secundary server
#define PACKET_SERVER_DESC_ACK 6  // Discovery acknowledgment to server
#define PACKET_REPL_ACK 7  // Secondary server replication acknowledgment

#define PACKET_REPL 9  // Packet to replicate request

#define PACKET_HEARTBEAT 10
#define HEARTBEAT_INTERVAL 1000  // ms
#define HEARTBEAT_TIMEOUT 3000   // ms

#define PACKET_ELECTION 11     // Start election
#define PACKET_ELECTION_OK 12  // Response from higher ID
#define PACKET_COORDINATOR 13  // New leader announcement

#define ELECTION_TIMEOUT 2000  // 2 seconds

// Network settings
#define DEFAULT_PORT    8080
#define BROADCAST_ADDR  "255.255.255.255"
#define MAX_PAYLOAD_SIZE 1024
#define MAX_RETRIES     5     // Número máximo de tentativas de reenvio
#define TIMEOUT_MS      1000  // Timeout em milisegundos

// Client table structure
typedef struct {
    char address[16];     // IPv4 address string
    uint32_t last_req;    // Last processed request number
    uint32_t last_sum;    // Last sum sent to this client
} client_entry;

// Aggregate sum structure
typedef struct {
    uint32_t num_reqs;    // Total number of requests
    uint32_t total_sum;   // Aggregate sum
} aggregate_data;

// Request structure
struct requisicao {
    uint32_t value;       // Request value
};

// Acknowledgment structure
struct requisicao_ack {
    uint32_t seqn;        // Número de sequência sendo confirmado
    uint32_t num_reqs;    // Número total de requisições processadas
    uint32_t total_sum;   // Soma total até o momento
};

struct requisicao_repl {
	uint32_t num_reqs;    // Número total de requisições processadas
    uint32_t total_sum;   // Soma total até o momento
    uint32_t value;       // Request value
    struct sockaddr_in client_addr;  // Client address for replication
};

struct requisicao_repl_ack {
    uint32_t seqn;        // Sequence number being acknowledged
    uint32_t server_id;   // ID of secondary server
};

struct election_data {
    struct sockaddr_in candidate_addr;
};

struct election_ok_data {
    struct sockaddr_in responder_addr;
};

struct coordinator_data {
    struct sockaddr_in leader_addr;
};

typedef struct __packet {
    uint16_t type;        // Tipo do pacote
    uint32_t seqn;        // Número de sequência
    union {
        struct requisicao req;
        struct requisicao_ack ack;
        struct requisicao_repl repl;  // replication data
        struct requisicao_repl_ack repl_ack; 
        struct election_data election;
        struct coordinator_data coordinator;
        struct election_ok_data election_ok;
    } data;
} packet;

#endif