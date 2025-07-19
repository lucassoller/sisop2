#include <stdio.h>
#include <stdlib.h>
#include "interface.h"

int read_value(int *value) {
    int result_read;
    char clear_buffer;
    // Le os dados e ignora caracteres invalidos
    do {
        result_read = scanf("%d", value);


        // Garantir que o valor lido é um inteiro
        if (result_read == 0) {
            // Limpar buffer de entrada e ignorar números em conjunto com caracteres invalidos
            printf("Invalid character\n");

            while ((clear_buffer = getchar()) != '\n' && clear_buffer != ' ' && clear_buffer != EOF);
        } else if (*value <= 0) {
            printf("Negative value\n");
        }
    } while ((result_read != 1 && result_read != EOF) || *value <= 0);

    if (result_read == EOF)
        return 1;
    else
        return 0;
    
}