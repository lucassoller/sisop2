#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include "packet.h"
#include "utils.h"
#include "interface.h"

typedef struct {
    int sock;
    struct sockaddr_in server_addr;
} thread_params;


pthread_mutex_t sync_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t sync_cond = PTHREAD_COND_INITIALIZER;
int ready = 0;
int value = 0; // Valor_compartilhado
int is_eof = 0;
int server_found = 0;
int port = 0;
static pthread_mutex_t discovery_mutex = PTHREAD_MUTEX_INITIALIZER;

// Função auxiliar para enviar requisição e aguardar resposta
int send_with_retry(int sock, packet *pkt, struct sockaddr_in *server_addr) {
    char timestamp[26];
    int tries = 0;
    
    while (tries < MAX_RETRIES) {
        // Check server availability before each attempt
        pthread_mutex_lock(&discovery_mutex);
    
        if (!server_found) {
            printf("[Client] No primary server found, retrying...\n");
            pthread_mutex_unlock(&discovery_mutex);
            tries++;
            usleep(TIMEOUT_MS * 1000);
            continue;
        }
        pthread_mutex_unlock(&discovery_mutex);

        get_timestamp(timestamp, sizeof(timestamp));
        printf("%s Attempt %d sending request %d value %d\n", 
               timestamp, tries + 1, pkt->seqn, pkt->data.req.value);

        if (sendto(sock, pkt, sizeof(packet), 0,
                   (struct sockaddr *)server_addr, sizeof(*server_addr)) < 0) {
            tries++;
            continue;
        }

        packet response;
        struct sockaddr_in resp_addr;
        socklen_t resp_len = sizeof(resp_addr);
        
        if (recvfrom(sock, &response, sizeof(packet), 0,
                     (struct sockaddr *)&resp_addr, &resp_len) > 0) {
            switch(response.type) {
                case PACKET_REQ_ACK:
                    if (response.seqn == pkt->seqn) {
                        get_timestamp(timestamp, sizeof(timestamp));
                        printf("%s server %s id_req %d value %d num_reqs %d total_sum %d\n",
                               timestamp, 
                               inet_ntoa(server_addr->sin_addr),
                               response.data.ack.seqn,
                               pkt->data.req.value,
                               response.data.ack.num_reqs,
                               response.data.ack.total_sum);
                        return 1;
                    }
                    break;
                    
                case PACKET_COORDINATOR:
                    tries++;
                    continue;
            }
        }

        tries++;
        usleep(TIMEOUT_MS * 1000);
    }
    return 0;
}

int discover_server(int sock, int port, struct sockaddr_in *server_addr) {
    server_found = 0;
    struct sockaddr_in broadcast_addr;
    memset(&broadcast_addr, 0, sizeof(broadcast_addr));
    broadcast_addr.sin_family = AF_INET;
    broadcast_addr.sin_port = htons(port);
    broadcast_addr.sin_addr.s_addr = INADDR_BROADCAST;

    // Criar pacote de descoberta
    packet pkt;
    pkt.type = PACKET_CLIENT_DESC;
    pkt.seqn = 0;

    char timestamp[26];
    get_timestamp(timestamp, sizeof(timestamp));

    // Configurar timeout para receber resposta
    set_socket_timeout(sock, 1);  // 1 segundo de timeout

    // Tentar descobrir o servidor (até 3 tentativas)
    for (int i = 0; i < 3; i++) {
        get_timestamp(timestamp, sizeof(timestamp));

        // Enviar pacote de descoberta
        if (sendto(sock, &pkt, sizeof(packet), 0,
                   (struct sockaddr *)&broadcast_addr, sizeof(broadcast_addr)) < 0) {
            //perror("Erro ao enviar pacote de descoberta");
            continue;
        }

        // Aguardar resposta
        socklen_t server_len = sizeof(*server_addr);
        packet response;

        if (recvfrom(sock, &response, sizeof(packet), 0,
                     (struct sockaddr *)server_addr, &server_len) > 0) {
            if (response.type == PACKET_CLIENT_DESC_ACK) {
                server_found = 1;
                get_timestamp(timestamp, sizeof(timestamp));
                printf("%s server_addr %s\n", 
                       timestamp, 
                       inet_ntoa(server_addr->sin_addr));
                return 1;
            }
        }
        
        sleep(1);  // Aguarda 1 segundo antes de tentar novamente
    }

    return 0;
}

void *process_requests(void *args) {
    thread_params *params = (thread_params *)args;
    int sock = params->sock;
    struct sockaddr_in *server_addr = &params->server_addr;
    uint32_t seq_num = 1;
    
    packet pkt;

    memset(&pkt, 0, sizeof(packet));

    while(1){

        // Controle da sincronização
        pthread_mutex_lock(&sync_mutex);
        while (!ready) {
            pthread_cond_wait(&sync_cond, &sync_mutex);
        }
        
        // Se chegar ao fim do arquivo encerra a execução
        if (is_eof == 1) {
            pthread_mutex_unlock(&sync_mutex);
            break;
        }

        // Criação do pacote    
        pkt.type = PACKET_REQ;
        pkt.seqn = seq_num;
        pkt.data.req.value = value;
        
        // Libera a outra thread
        ready = 0; 
        pthread_cond_signal(&sync_cond);
        pthread_mutex_unlock(&sync_mutex);
        
        // Tentar enviar com retry
        if (send_with_retry(sock, &pkt, server_addr)) {
            seq_num++; // Incrementa apenas em caso de sucesso
        } else {
            char timestamp[26];
            get_timestamp(timestamp, sizeof(timestamp));
            printf("%s Failed to send request %d after %d attempts\n", 
                timestamp, seq_num, MAX_RETRIES);
            memset(server_addr, 0, sizeof(server_addr));

		    if (!discover_server(sock, port, server_addr)) {
		        fprintf(stderr, "Failed to discover server\n");
		        close(sock);
		    }else{
				// Tentar enviar com retry
		        if (send_with_retry(sock, &pkt, server_addr)) {
		            seq_num++; // Incrementa apenas em caso de sucesso
		        }
			}
        }
    }

    return NULL;
}

void *read_value_thread() {
    int new_value;
    int read_status = 0;
    
    while (1) {
        
        read_status = read_value(&new_value);

        //Controle da sincronização
        pthread_mutex_lock(&sync_mutex);
        while (ready) {
            pthread_cond_wait(&sync_cond, &sync_mutex);
        }
        
    
        value = new_value;
        is_eof = read_status;
        // Libera a outra thread
        ready = 1;
        pthread_cond_signal(&sync_cond);
        pthread_mutex_unlock(&sync_mutex);
        
        if (is_eof == 1) {
            break;
        }
    }
    return NULL;

}

int main(int argc, char *argv[]) {
    pthread_t request_thread, read_thread;
    thread_params params;
    struct sockaddr_in server_addr;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return 1;
    }

    port = atoi(argv[1]);
    params.sock = create_udp_socket();
    if (params.sock < 0) {
        fprintf(stderr, "Failed to create socket\n");
        return 1;
    }

    if (enable_broadcast(params.sock) < 0) {
        fprintf(stderr, "Failed to enable broadcast\n");
        close(params.sock);
        return 1;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    if (!discover_server(params.sock, port, &server_addr)) {
        fprintf(stderr, "Failed to discover server\n");
        close(params.sock);
        return 1;
    }

    params.server_addr = server_addr;

    if (pthread_create(&request_thread, NULL, process_requests, &params) != 0) {
        fprintf(stderr, "Failed to create request thread\n");
        close(params.sock);
        return 1;
    }

    if (pthread_create(&read_thread, NULL, read_value_thread, NULL) != 0) {
        fprintf(stderr, "Failed to create read thread\n");
        pthread_cancel(request_thread);
        close(params.sock);
        return 1;
    }

    pthread_join(request_thread, NULL);
    pthread_join(read_thread, NULL);

    // Cleanup
    close(params.sock);
    pthread_mutex_destroy(&sync_mutex);
    pthread_mutex_destroy(&discovery_mutex);
    pthread_cond_destroy(&sync_cond);

    return 0;
}