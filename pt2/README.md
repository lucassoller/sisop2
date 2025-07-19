
## Estrutura do Projeto

- `client.c`: Código fonte do cliente.
- `interface.c`: Código para tratamendo das entradas do usuário.
- `server.c`: Código fonte do servidor.
- `discover.c`: Código fonte para descoberta de servidor.
- `processing.c`: Código fonte para processar as requisições do cliente.
- `table.c`: Tabela responsável por armazenar o número digitado, o número de requisições e a soma total.
- `packet.h`: Cabeçalho com definições de pacotes.
- `utils.h`: Cabeçalho com funções utilitárias.
- `rand_number_generator.c`: Código para geração de números aleatórios.
- `Makefile`: Script para compilar o programa.

## Compilação

Para compilar o programa, siga os passos abaixo:

1. Abra um terminal e navegue até o diretório do projeto.
2. Execute o comando `make` para compilar o programa e criar as pastas necessárias.

```sh
make
```

Para excluir os objetos e arquivos binários após alterações nos arquivos:

1. Abra um terminal e navegue até o diretório do projeto.
2. Execute o comando `make clean` para excluir arquivos.
2. Execute o comando `make` para recompilar.

```sh
make clean
make
```

## Execução

### Cliente

Para executar o programa cliente use o comando abaixo:
```sh
./bin/cliente <port>
```
### Servidor

Para executar o servidor, use o comando abaixo:

```sh
./bin/servidor <port>
```