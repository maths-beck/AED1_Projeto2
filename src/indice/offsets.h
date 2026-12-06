#ifndef OFFSETS_H
#define OFFSETS_H

#include <stdbool.h>
#include <stdio.h>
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

// Grava a quantidade (int64) seguida dos offsets (int64 cada)
bool offsets_salvar(FILE *arquivo, const OFFSETS *offsets);

// Lê uma coleção gravada por offsets_salvar (aloca o tamanho exato)
bool offsets_carregar(FILE *arquivo, OFFSETS *offsets);

#endif
