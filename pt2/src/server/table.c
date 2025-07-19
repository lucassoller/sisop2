#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "table.h"
#include "utils.h"

// Tabela de soma agregada
static aggregate_table table = {0, 0};

// bloqueio de leitura e escrita
static pthread_rwlock_t rwlock = PTHREAD_RWLOCK_INITIALIZER;

void init_aggregate_table(void) {
    table.num_reqs = 0;
    table.total_sum = 0;
    pthread_rwlock_init(&rwlock, NULL);
}

void cleanup_aggregate_table(void) {
    pthread_rwlock_destroy(&rwlock);
}

void write_aggregate(uint32_t value) {
    // Adquire bloqueio de escrita
    pthread_rwlock_wrlock(&rwlock);
    
    // Atualiza a tabela
    table.num_reqs++;
    table.total_sum += value;
    
    // Libera bloqueio de escrita
    pthread_rwlock_unlock(&rwlock);
}

void write_aggregate2(uint32_t num_reqs, uint32_t total_sum) {
    // Adquire bloqueio de escrita
    pthread_rwlock_wrlock(&rwlock);
    
    // Atualiza a tabela
    table.num_reqs = num_reqs;
    table.total_sum = total_sum;
    
    // Libera bloqueio de escrita
    pthread_rwlock_unlock(&rwlock);
}

void read_aggregate(uint32_t *num_reqs, uint32_t *total_sum) {
    // Adquire bloqueio de leitura
    pthread_rwlock_rdlock(&rwlock);
    
    // Lê os dados
    *num_reqs = table.num_reqs;
    *total_sum = table.total_sum;
    
    // Libera bloqueio de leitura
    pthread_rwlock_unlock(&rwlock);
}