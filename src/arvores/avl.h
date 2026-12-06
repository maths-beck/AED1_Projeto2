#ifndef AVL_H
#define AVL_H

#include "chave.h"
#include "offsets.h"
#include "metricas.h"
#include <stdbool.h>

/* Árvore AVL: ABB que mantém |FB| <= 1 em todos os nós por meio de rotações.
   Cada nó guarda uma chave distinta e os offsets de todos os registros com
   essa chave. Baseada na AVL vista em aula (atividade-01-avl-completa). */
typedef struct avl_ AVL;

AVL *avl_criar(void);
void avl_apagar(AVL **avl);

// Associa o offset à chave. Chave nova cria um nó (com cópia da chave) e
// pode causar rotações; chave repetida só acrescenta o offset.
// Retorna false se faltar memória
bool avl_inserir(AVL *avl, const CHAVE *chave, off_t offset);

// Offsets da chave, ou NULL se ela não estiver na árvore
const OFFSETS *avl_buscar(AVL *avl, const CHAVE *chave);

// Altura: árvore vazia = 0, só a raiz = 1
int avl_altura(const AVL *avl);
long avl_quantidade_chaves(const AVL *avl);
METRICAS avl_metricas(const AVL *avl);

// Confere a ordenação, as alturas guardadas e os fatores de balanceamento (depuração)
bool avl_verificar(const AVL *avl);

/* Persistência: os nós são gravados em pré-ordem, cada um com um byte de
   flags (tem filho esquerdo / direito), a altura, a chave e os offsets.
   Ler na mesma ordem reconstrói exatamente a mesma árvore, sem reinserir. */
bool avl_salvar(const AVL *avl, FILE *arquivo);

// Lê os 'quantidade_chaves' nós gravados por avl_salvar. NULL em caso de erro
AVL *avl_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves);

#endif
