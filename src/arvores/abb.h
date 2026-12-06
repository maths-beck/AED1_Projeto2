#ifndef ABB_H
#define ABB_H

#include "chave.h"
#include "offsets.h"
#include "metricas.h"
#include <stdbool.h>

/* Árvore binária de busca sem balanceamento. Cada nó guarda uma chave
   distinta e os offsets de todos os registros com essa chave.
   Todas as operações são iterativas: com chaves chegando em ordem, a ABB
   vira uma lista e a recursão estouraria a pilha. */
typedef struct abb_ ABB;

ABB *abb_criar(void);
void abb_apagar(ABB **abb);

// Associa o offset à chave. Chave nova cria um nó (com cópia da chave);
// chave repetida só acrescenta o offset. Retorna false se faltar memória
bool abb_inserir(ABB *abb, const CHAVE *chave, off_t offset);

// Offsets da chave, ou NULL se ela não estiver na árvore
const OFFSETS *abb_buscar(ABB *abb, const CHAVE *chave);

// Altura: árvore vazia = 0, só a raiz = 1
int abb_altura(const ABB *abb);
long abb_quantidade_chaves(const ABB *abb);
METRICAS abb_metricas(const ABB *abb);

// Confere a ordenação e a altura guardada (depuração)
bool abb_verificar(const ABB *abb);

/* Persistência: os nós são gravados em pré-ordem, cada um com um byte de
   flags (tem filho esquerdo / direito), a chave e os offsets. Ler na mesma
   ordem reconstrói exatamente a mesma árvore, sem reinserir. */
bool abb_salvar(const ABB *abb, FILE *arquivo);

// Lê os 'quantidade_chaves' nós gravados por abb_salvar. NULL em caso de erro
ABB *abb_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves);

#endif
