#ifndef CLI_H
#define CLI_H

#include <stdbool.h>

#define CLI_MAX_INDICES 16
#define CLI_MAX_CAMINHO 256

typedef enum {
    MODO_INDEX,
    MODO_SEARCH
} Modo;

typedef struct {
    Modo mode;
    char reader[64];
    char input_path[CLI_MAX_CAMINHO];
    char tree[32];                                         // só no modo index
    char key[64];                                          // só no modo index
    char index_paths[CLI_MAX_INDICES][CLI_MAX_CAMINHO];    // --index pode se repetir no modo search
    int index_count;
    char query_path[CLI_MAX_CAMINHO];                      // só no modo search
    char output_path[CLI_MAX_CAMINHO];                     // só no modo search
    long limit;                                            // 0 = toda a base
} ARGS;

// Lê os argumentos e confere os obrigatórios de cada modo.
// Retorna false, com o motivo no stderr, se algo estiver faltando ou inválido
bool parse_cli_args(int argc, char *argv[], ARGS *args);

// Mostra no stderr como executar o programa
void cli_uso(const char *programa);

#endif
