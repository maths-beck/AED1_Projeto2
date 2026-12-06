#ifndef INDICE_H
#define INDICE_H

#include "chave.h"
#include "offsets.h"
#include "metricas.h"
#include <stdbool.h>
#include <stdio.h>

typedef enum {
    ARVORE_ABB,
    ARVORE_AVL,
    ARVORE_RUBRO_NEGRA
} TipoArvore;

/* Índice genérico: chave -> offsets, guardado na árvore escolhida em --tree.
   main.c usa só estas operações e não conhece a árvore concreta. */
typedef struct Indice Indice;

Indice *indice_criar(TipoArvore tipo);

// Reconstrói a árvore gravada por indice_salvar (NULL em caso de erro).
// O tipo da árvore, o tipo da chave e a quantidade de chaves vêm do
// cabeçalho do arquivo de índice (persistencia.c)
Indice *indice_carregar(TipoArvore tipo, TipoColuna tipo_chave, long quantidade_chaves, FILE *arquivo);

bool indice_inserir(Indice *indice, const CHAVE *chave, off_t offset);

// Offsets da chave, ou NULL se ela não estiver no índice
const OFFSETS *indice_buscar(Indice *indice, const CHAVE *chave);

int indice_altura(const Indice *indice);
long indice_quantidade_chaves(const Indice *indice);
METRICAS indice_metricas(const Indice *indice);
bool indice_verificar(const Indice *indice);

// Grava os nós da árvore em pré-ordem (o cabeçalho é gravado por persistencia.c)
bool indice_salvar(const Indice *indice, FILE *arquivo);
TipoArvore indice_tipo(const Indice *indice);

void indice_destruir(Indice *indice);

#endif
