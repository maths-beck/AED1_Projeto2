#ifndef OFFSETS_H
#define OFFSETS_H

#include <stdbool.h>
#include <sys/types.h>

/* Coleção de offsets (posições em bytes dos registros no arquivo de dados).
   Cada nó das árvores guarda uma: todos os registros com a mesma chave.
   Vetor dinâmico que dobra de tamanho quando enche. */
typedef struct {
    off_t *valores;
    long quantidade;
    long capacidade;
} OFFSETS;

// Começa vazia (sem alocar nada)
void offsets_iniciar(OFFSETS *offsets);

// Acrescenta no final. Retorna false se faltar memória
bool offsets_adicionar(OFFSETS *offsets, off_t offset);

void offsets_liberar(OFFSETS *offsets);

#endif
