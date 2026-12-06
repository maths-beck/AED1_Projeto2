#ifndef RUBRO_NEGRA_H
#define RUBRO_NEGRA_H

#include "chave.h"
#include "offsets.h"
#include "metricas.h"
#include <stdbool.h>

/* Árvore rubro-negra caída à esquerda (LLRB), como vista em aula:
   1. as ligações vermelhas apontam somente para a esquerda;
   2. nenhum nó possui duas ligações vermelhas incidentes;
   3. todos os caminhos da raiz até um filho nulo têm a mesma distância negra.
   Cada nó guarda uma chave distinta e os offsets de todos os registros com
   essa chave. */
typedef struct rubro_negra_ RUBRO_NEGRA;

RUBRO_NEGRA *rubro_negra_criar(void);
void rubro_negra_apagar(RUBRO_NEGRA **arvore);

// Associa o offset à chave. Chave nova cria um nó vermelho (com cópia da
// chave) e pode causar rotações e inversões de cor; chave repetida só
// acrescenta o offset. Retorna false se faltar memória
bool rubro_negra_inserir(RUBRO_NEGRA *arvore, const CHAVE *chave, off_t offset);

// Offsets da chave, ou NULL se ela não estiver na árvore
const OFFSETS *rubro_negra_buscar(RUBRO_NEGRA *arvore, const CHAVE *chave);

// Altura: árvore vazia = 0, só a raiz = 1 (calculada percorrendo a árvore)
int rubro_negra_altura(const RUBRO_NEGRA *arvore);
long rubro_negra_quantidade_chaves(const RUBRO_NEGRA *arvore);
METRICAS rubro_negra_metricas(const RUBRO_NEGRA *arvore);

// Confere a ordenação e as três regras da LLRB, com raiz preta (depuração)
bool rubro_negra_verificar(const RUBRO_NEGRA *arvore);

/* Persistência: os nós são gravados em pré-ordem, cada um com um byte de
   flags (tem filho esquerdo / direito), a cor, a chave e os offsets.
   Ler na mesma ordem reconstrói exatamente a mesma árvore, sem reinserir. */
bool rubro_negra_salvar(const RUBRO_NEGRA *arvore, FILE *arquivo);

// Lê os 'quantidade_chaves' nós gravados por rubro_negra_salvar. NULL em caso de erro
RUBRO_NEGRA *rubro_negra_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves);

#endif
