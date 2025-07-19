#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <stdbool.h>
#include <time.h>
#include "packet.h"
#include "utils.h"
#include "server.h"
#include "table.h"

#define MAX_QUEUE_SIZE 100

// Request queue structure
typedef struct {
    packet pkt;
    struct sockaddr_in client_addr;
    socklen_t addr_len;
} request_task;

// Global variables
server_state_t server_state = STATE_SECONDARY;
struct sockaddr_in server_addr;
pthread_t heartbeat_tid;
pthread_t threads[THREAD_POOL_SIZE];
time_t last_heartbeat = 0;
time_t election_start = 0;
int server_socket;
int server_port;

// Secondary servers
struct sockaddr_in secondary_servers[MAX_SECONDARY_SERVERS];
int num_secondary_servers = 0;

// Request queue variables
static request_task request_queue[MAX_QUEUE_SIZE];
static int queue_start = 0;
static int queue_end = 0;
static int queue_size = 0;

// Synchronization primitives
static pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t queue_not_empty = PTHREAD_COND_INITIALIZER;
static pthread_cond_t queue_not_full = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t state_mutex = PTHREAD_MUTEX_INITIALIZER;

char own_ip[INET_ADDRSTRLEN];  


// Function declarations
int discover_primary_server(int sock, int port, struct sockaddr_in *server_addr);
void handle_discovery_secundary_server(int sock, struct sockaddr_in *client_addr, socklen_t addr_len);

// Função para adicionar tarefa à fila
void enqueue_request(packet *pkt, struct sockaddr_in *client_addr, socklen_t addr_len) {
    pthread_mutex_lock(&queue_mutex);
    
    while (queue_size >= MAX_QUEUE_SIZE) {
        pthread_cond_wait(&queue_not_full, &queue_mutex);
    }
    
    request_task task;
    memcpy(&task.pkt, pkt, sizeof(packet));
    memcpy(&task.client_addr, client_addr, sizeof(struct sockaddr_in));
    task.addr_len = addr_len;
    
    request_queue[queue_end] = task;
    queue_end = (queue_end + 1) % MAX_QUEUE_SIZE;
    queue_size++;
    
    pthread_cond_signal(&queue_not_empty);
    pthread_mutex_unlock(&queue_mutex);
}

// Função para retirar tarefa da fila
request_task dequeue_request() {
    pthread_mutex_lock(&queue_mutex);
    
    while (queue_size == 0) {
        pthread_cond_wait(&queue_not_empty, &queue_mutex);
    }
    
    request_task task = request_queue[queue_start];
    queue_start = (queue_start + 1) % MAX_QUEUE_SIZE;
    queue_size--;
    
    pthread_cond_signal(&queue_not_full);
    pthread_mutex_unlock(&queue_mutex);
    
    return task;
}

void replicate_request(packet *pkt, struct sockaddr_in *client_addr) {
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(server_port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;
    
    uint32_t num_reqs, total_sum;
    read_aggregate(&num_reqs, &total_sum);

    packet rep_pkt;
    rep_pkt.type = PACKET_REPL;
    rep_pkt.seqn = pkt->seqn;
    rep_pkt.data.repl.num_reqs = num_reqs;
    rep_pkt.data.repl.total_sum = total_sum;
    rep_pkt.data.repl.value = pkt->data.req.value;
    rep_pkt.data.repl.client_addr = *client_addr;

    sendto(server_socket, &rep_pkt, sizeof(packet), 0,
           (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));
}

void *heartbeat_thread(void *arg) {
    while(1) {
        packet heartbeat;
        heartbeat.type = PACKET_HEARTBEAT;
        heartbeat.seqn = 0;
        
        // Broadcast heartbeat
        struct sockaddr_in broadcast_addr;
        memset(&broadcast_addr, 0, sizeof(broadcast_addr));
        broadcast_addr.sin_family = AF_INET;
        broadcast_addr.sin_port = htons(server_port);
        broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;
        
        sendto(server_socket, &heartbeat, sizeof(packet), 0,
               (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));
        
        usleep(HEARTBEAT_INTERVAL * 1000); // Convert to microseconds
    }
    return NULL;
}

// Modificar a função become_primary para garantir uma transição completa
void become_primary() {
    char timestamp[26];
    get_timestamp(timestamp, sizeof(timestamp));

    // Ensure we have the correct server address
    struct sockaddr_in tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.sin_family = AF_INET;
    tmp.sin_addr.s_addr = inet_addr("8.8.8.8");  // Use Google DNS to get real interface
    tmp.sin_port = htons(53);
    
    int temp_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (temp_sock < 0) {
        die("Failed to create temporary socket");
    }
    
    // Connect to get the correct local address
    if (connect(temp_sock, (struct sockaddr*)&tmp, sizeof(tmp)) < 0) {
        close(temp_sock);
        die("Failed to connect temporary socket");
    }
    
    // Get the local address
    struct sockaddr_in actual_addr;
    socklen_t len = sizeof(actual_addr);
    if (getsockname(temp_sock, (struct sockaddr*)&actual_addr, &len) < 0) {
        close(temp_sock);
        die("Failed to get socket name");
    }
    close(temp_sock);

    // Update the server address with the correct IP
    memcpy(&server_addr, &actual_addr, sizeof(struct sockaddr_in));
    server_addr.sin_port = htons(server_port);  // Restore correct port
    
    // Update own_ip for consistency
    inet_ntop(AF_INET, &server_addr.sin_addr, own_ip, INET_ADDRSTRLEN);

    // Mudar estado para primário
    pthread_mutex_lock(&state_mutex);
    server_state = STATE_PRIMARY;
    pthread_mutex_unlock(&state_mutex);    

    // Limpa servidores secundários antigos
    num_secondary_servers = 0;
        
    // Create thread pool
    for (int i = 0; i < THREAD_POOL_SIZE; i++) {
        if (pthread_create(&threads[i], NULL, worker_thread, NULL) != 0) {
            die("Failed to create worker thread");
        }
        pthread_detach(threads[i]);
    }
    
    // Start heartbeat
    if (pthread_create(&heartbeat_tid, NULL, heartbeat_thread, NULL) != 0) {
        die("Failed to create heartbeat thread");
    }
    pthread_detach(heartbeat_tid);

    // Announce as coordinator
    packet coord_pkt;
    coord_pkt.type = PACKET_COORDINATOR;
    coord_pkt.seqn = 0;
    
    // Use the newly obtained correct address
    memcpy(&coord_pkt.data.coordinator.leader_addr, &server_addr, sizeof(struct sockaddr_in));

    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(server_port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;
    
    // Send coordinator announcement multiple times to ensure delivery
    for (int i = 0; i < 3; i++) {
        sendto(server_socket, &coord_pkt, sizeof(packet), 0,
               (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));

        usleep(100000); // 100ms between sends
    }

}

void *monitor_primary_thread(void *arg) {
    while(1) {
        time_t now = time(NULL);
        
        pthread_mutex_lock(&state_mutex);
        server_state_t current_state = server_state;
        pthread_mutex_unlock(&state_mutex);
        
        if(current_state == STATE_ELECTION) {
            if(now - election_start > ELECTION_TIMEOUT/1000) {
                char timestamp[26];
                get_timestamp(timestamp, sizeof(timestamp));
                printf("%s This is now the primary server\n", timestamp);		
                become_primary();
                return NULL; // Exit monitor thread
            }
        } else if(current_state == STATE_SECONDARY) {
            if(now - last_heartbeat > HEARTBEAT_TIMEOUT/1000) {
                char timestamp[26];
                get_timestamp(timestamp, sizeof(timestamp));
                
                pthread_mutex_lock(&state_mutex);
                server_state = STATE_ELECTION;
                election_start = now;
                pthread_mutex_unlock(&state_mutex);
                
                start_election();
            }
        }
        usleep(100000); // 100ms sleep
    }
    return NULL;
}

void* worker_thread(void *arg __attribute__((unused))) {
    while (1) {
        request_task task = dequeue_request();

        // Processar requisição
        switch (task.pkt.type)
        {
        case PACKET_REPL:
        break;
        case PACKET_CLIENT_DESC:
            handle_discovery_client(server_socket, &task.client_addr, task.addr_len);
        break;
        
        case PACKET_REQ:
            
            handle_request(server_socket, &task.client_addr, task.addr_len, &task.pkt);
        break;

        case PACKET_SERVER_DESC:      
            handle_discovery_secundary_server(server_socket, &task.client_addr, task.addr_len);
        break;
        }
        }
    return NULL;
}

void start_election() {
    
    packet election_pkt;
    election_pkt.type = PACKET_ELECTION;
    election_pkt.seqn = 0;
    memcpy(&election_pkt.data.election.candidate_addr, &server_addr, sizeof(struct sockaddr_in));

    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(server_port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;
    
    // Send election message multiple times to ensure delivery
    for (int i = 0; i < 3; i++) {
        sendto(server_socket, &election_pkt, sizeof(packet), 0,
               (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr));
        usleep(100000); // 100ms between sends
    }
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        exit(1);
    }

    // Initialize socket and address
    int port = atoi(argv[1]);
    server_port = port;

    server_socket = create_udp_socket();
    enable_broadcast(server_socket);
    
    // Simplificar a inicialização do endereço
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        die("Failed to bind socket");
    }

    // Obter IP real após o bind
    struct sockaddr_in tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.sin_family = AF_INET;
    tmp.sin_addr.s_addr = inet_addr("8.8.8.8");
    tmp.sin_port = htons(53);
    
    if (connect(server_socket, (struct sockaddr*)&tmp, sizeof(tmp)) < 0) {
        die("Failed to connect");
    }
    
    socklen_t len = sizeof(server_addr);
    if (getsockname(server_socket, (struct sockaddr*)&server_addr, &len) < 0) {
        die("Failed to get socket name");
    }

    inet_ntop(AF_INET, &server_addr.sin_addr, own_ip, INET_ADDRSTRLEN);

    // Restaurar socket para modo não conectado
    tmp.sin_family = AF_UNSPEC;
    connect(server_socket, (struct sockaddr*)&tmp, sizeof(tmp));

    // Thread handlers
    pthread_t heartbeat_tid = 0, monitor_tid = 0;
    pthread_t threads[THREAD_POOL_SIZE];

    // Discover primary once
    bool is_primary = !discover_primary_server(server_socket, port, &server_addr);
    server_state = is_primary ? STATE_PRIMARY : STATE_SECONDARY;
    if (!is_primary) {
        /*char current_leader_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &server_addr.sin_addr, current_leader_ip, INET_ADDRSTRLEN);

        if (strcmp(own_ip, current_leader_ip) > 0) {
            printf("[BULLY] IP %s > %s → Iniciando eleição...\n", own_ip, current_leader_ip);
            char timestamp[26];
            get_timestamp(timestamp, sizeof(timestamp));

            pthread_mutex_lock(&state_mutex);
            server_state = STATE_ELECTION;
            election_start = time(NULL);
            pthread_mutex_unlock(&state_mutex);
            start_election();
        } else {*/
            last_heartbeat = time(NULL);  // Só atualiza se vai respeitar o líder
        //}
    }

    if(is_primary) {
        
        // Create thread pool
        for (int i = 0; i < THREAD_POOL_SIZE; i++) {
            if (pthread_create(&threads[i], NULL, worker_thread, NULL) != 0) {
                die("Failed to create worker thread");
            }
            pthread_detach(threads[i]);
        }
        
        // Start heartbeat thread
        if (pthread_create(&heartbeat_tid, NULL, heartbeat_thread, NULL) != 0) {
            die("Failed to create heartbeat thread");
        }

        // Initialize primary server
        init_aggregate_table();
        char timestamp[26];
        get_timestamp(timestamp, sizeof(timestamp));
        printf("%s This is now the primary server\n", timestamp);
        printf("%s num_reqs 0 total_sum 0\n", timestamp);

        // Main secondary loop
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        packet pkt;
        
        // Get own IP address
        struct sockaddr_in own_addr;
        socklen_t addr_len = sizeof(own_addr);
        if (getsockname(server_socket, (struct sockaddr *)&own_addr, &addr_len) < 0) {
            die("Failed to get own address");
        }
        inet_ntop(AF_INET, &own_addr.sin_addr, own_ip, INET_ADDRSTRLEN);

        while (1) {
            ssize_t received = recvfrom(server_socket, &pkt, sizeof(packet), 0,
                                      (struct sockaddr *)&client_addr, &client_len); 

            if (received < 0) continue;
            enqueue_request(&pkt, &client_addr, client_len);
        }
    } else {
        //Iniciando servidor secundario
        init_aggregate_table();
        char timestamp[26];
        get_timestamp(timestamp, sizeof(timestamp));
        printf("%s This is now a secondary server\n", timestamp);
        
        // Start heartbeat monitor
        if (pthread_create(&monitor_tid, NULL, monitor_primary_thread, NULL) != 0) {
            die("Failed to create monitor thread");
        }

        // Main secondary loop
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        packet pkt;

        while (1) {
            ssize_t received = recvfrom(server_socket, &pkt, sizeof(packet), 0,
                                      (struct sockaddr *)&client_addr, &client_len);

            if (received < 0) {
                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    printf("[ERROR] Receive failed: %s\n", strerror(errno));
                }
                continue;
            }

            get_timestamp(timestamp, sizeof(timestamp));
            char sender_ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &client_addr.sin_addr, sender_ip, INET_ADDRSTRLEN);

            pthread_mutex_lock(&state_mutex);
            switch(pkt.type) {
                case PACKET_REPL:
                    uint32_t num_reqs, total_sum;
                    num_reqs = pkt.data.repl.num_reqs;
                    total_sum = pkt.data.repl.total_sum;
                    write_aggregate2(num_reqs, total_sum);

                    char timestamp[26];
                	get_timestamp(timestamp, sizeof(timestamp));
                    printf("%s State updated: num_reqs %d total_sum %d\n", timestamp, num_reqs, total_sum);
                    break;

                case PACKET_HEARTBEAT:
                    last_heartbeat = time(NULL);
                    break;

                case PACKET_ELECTION: {
                    // Usar o IP global que já foi obtido corretamente no início
                    
                    // Ignorar pacotes próprios
                    if (ntohl(own_ip) == ntohl(sender_ip))  {
                        break;
                    }
                    
                    if (ntohl(own_ip) > ntohl(sender_ip))  {
                        
                        // Enviar ELECTION_OK para o remetente
                        packet response;
                        response.type = PACKET_ELECTION_OK;
                        response.seqn = pkt.seqn;
                        response.data.election_ok.responder_addr = server_addr;
                        
                        sendto(server_socket, &response, sizeof(packet), 0,
                               (struct sockaddr *)&client_addr, sizeof(client_addr));
                        
                        // Iniciar própria eleição
                        server_state = STATE_ELECTION;
                        election_start = time(NULL);
                        start_election();
                    } else {
                        server_state = STATE_ELECTION;
                        election_start = time(NULL);
                        last_heartbeat = time(NULL);
                    }
                    break;
                }

                case PACKET_ELECTION_OK:
                    server_state = STATE_SECONDARY;
                    break;

                case PACKET_COORDINATOR: {
                    char coord_ip[INET_ADDRSTRLEN];
                    inet_ntop(AF_INET, &pkt.data.coordinator.leader_addr.sin_addr, 
                              coord_ip, INET_ADDRSTRLEN);
                    char timestamp[26];
                	get_timestamp(timestamp, sizeof(timestamp));
                              
                    printf("%s New primary server announced at %s\n", timestamp, coord_ip);
                    
                     if (ntohl(own_ip) != ntohl(coord_ip)) {
                        server_state = STATE_SECONDARY;
                        last_heartbeat = time(NULL);
                    }
                    break;
                }

                default:
                    break;
            }
            pthread_mutex_unlock(&state_mutex);
            fflush(stdout);

            // Verificar mudança de estado
            pthread_mutex_lock(&state_mutex);
            server_state_t current_state = server_state;
            pthread_mutex_unlock(&state_mutex);

            if (current_state == STATE_PRIMARY) {
                break;
            }
        }

        // Se tornou primário, reiniciar operação como servidor primário
        if (server_state == STATE_PRIMARY) {
            
            // Main loop do servidor primário
            struct sockaddr_in client_addr;
            socklen_t client_len = sizeof(client_addr);
            packet pkt;

            while (1) {
                ssize_t received = recvfrom(server_socket, &pkt, sizeof(packet), 0,
                                          (struct sockaddr *)&client_addr, &client_len);

                if (received < 0) continue;

                // Se recebeu pacote de eleição sendo primário, responder imediatamente
                if (pkt.type == PACKET_ELECTION) {
                    packet response;
                    response.type = PACKET_ELECTION_OK;
                    response.seqn = pkt.seqn;
                    response.data.election_ok.responder_addr = server_addr;
                    
                    sendto(server_socket, &response, sizeof(packet), 0,
                           (struct sockaddr *)&client_addr, sizeof(client_addr));
                    continue;
                }

                enqueue_request(&pkt, &client_addr, client_len);
            }
        }
    }

    // Cleanup
    cleanup_aggregate_table();
    close(server_socket);
    
    if (heartbeat_tid) {
        pthread_cancel(heartbeat_tid);
        pthread_join(heartbeat_tid, NULL);
    }
    
    if (monitor_tid) {
        pthread_cancel(monitor_tid);
        pthread_join(monitor_tid, NULL);
    }

    pthread_mutex_destroy(&state_mutex);
    pthread_mutex_destroy(&queue_mutex);
    pthread_cond_destroy(&queue_not_empty);
    pthread_cond_destroy(&queue_not_full);
    
    return 0;
}