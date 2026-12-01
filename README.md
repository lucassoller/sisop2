# Trabalho Prático - Sistemas Operacionais II (INF01151) - UFRGS

Sistema cliente-servidor concorrente desenvolvido em **C** utilizando **Sockets UDP** e **POSIX Threads (`pthreads`)** para a disciplina de **Sistemas Operacionais II** (INF01151) do Instituto de Informática da **UFRGS** (2025/1).

## Sobre o Projeto

A aplicação implementa um serviço distribuído de soma acumulada sobre UDP, com descoberta automática do servidor via *broadcast*, controle de concorrência e tolerância a falhas na comunicação (detecção de duplicatas e retransmissão por *timeout*).

### Principais Funcionalidades

- **Descoberta Automática:** O cliente envia pacotes de descoberta (`DESC`) em *broadcast* e aguarda a confirmação (`DESC_ACK`) do servidor.
- **Processamento Concorrente:** O servidor cria uma *thread* dedicada para cada requisição (`REQ`) recebida, garantindo exclusão mútua no acesso à tabela de clientes e ao somatório global por meio de `pthread_mutex_t`.
- **Confiabilidade sobre UDP:**
  - Controle de número de sequência por cliente para identificar e ignorar requisições duplicadas (`DUP!!`) sem reprocessar a soma.
  - Retransmissão automática no cliente caso o `REQ_ACK` não seja recebido dentro do tempo limite (*timeout* de 10 ms).
- **Interface Assíncrona de Logs:** Thread exclusiva no servidor sincronizada via variáveis de condição (`pthread_cond_t`) para exibição ordenada das operações com *timestamp*.

## Estrutura dos Arquivos

- `Header.h`: Definições do protocolo de aplicação (tipos de pacotes `DESC`, `DESC_ACK`, `REQ`, `REQ_ACK` e structs de mensagens), estruturas de controle de clientes e buffer de logs.
- `Servidor.c`: Implementação do servidor UDP multi-thread (subserviços de descoberta, processamento de requisições e interface de logs).
- `Cliente.c`: Implementação do cliente UDP (descoberta via broadcast, envio de valores com retransmissão e leitura da entrada padrão).

## Como Compilar e Executar

### Compilação

Em um ambiente Linux com `gcc` e suporte a `pthread`:

```bash
gcc Servidor.c -o servidor -lpthread
gcc Cliente.c -o cliente -lpthread
