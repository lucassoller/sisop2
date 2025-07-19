#ifndef AGGREGATE_H
#define AGGREGATE_H

#include <stdint.h>
#include <pthread.h>

// Estrutura da tabela de soma agregada
typedef struct {
    uint32_t num_reqs;    // Quantidade de requisições
    uint32_t total_sum;   // Valor total da soma
} aggregate_table;

// Inicializa a tabela de soma agregada e suas estruturas de sincronização
void init_aggregate_table(void);

// Limpa recursos da tabela
void cleanup_aggregate_table(void);

// Escritor: Adiciona um valor à soma (retorna a nova soma)
void write_aggregate(uint32_t value);

// Escritor: Adiciona um valor à soma (retorna a nova soma)
void write_aggregate2(uint32_t num_reqs, uint32_t total_sum);

// Leitor: Lê os valores atuais (bloqueia até haver atualização)
void read_aggregate(uint32_t *num_reqs, uint32_t *total_sum);

#endif