#ifndef INDICE_H
#define INDICE_H

#include "chave.h"
#include "offsets.h"
#include "metricas.h"
#include <stdbool.h>

typedef enum {
    ARVORE_ABB,
    ARVORE_AVL,
    ARVORE_RUBRO_NEGRA
} TipoArvore;

/* Índice genérico: chave -> offsets, guardado na árvore escolhida em --tree.
   main.c usa só estas operações e não conhece a árvore concreta. */
typedef struct Indice Indice;

Indice *indice_criar(TipoArvore tipo);

bool indice_inserir(Indice *indice, const CHAVE *chave, off_t offset);

// Offsets da chave, ou NULL se ela não estiver no índice
const OFFSETS *indice_buscar(Indice *indice, const CHAVE *chave);

int indice_altura(const Indice *indice);
long indice_quantidade_chaves(const Indice *indice);
METRICAS indice_metricas(const Indice *indice);
bool indice_verificar(const Indice *indice);
TipoArvore indice_tipo(const Indice *indice);

void indice_destruir(Indice *indice);

#endif
