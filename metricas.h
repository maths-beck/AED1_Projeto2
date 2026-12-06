#ifndef METRICAS_H
#define METRICAS_H

/* Contadores de operações de uma árvore, impressos como NOME=VALOR.
   Para uma estrutura em que a operação não se aplica, ficam em 0
   (rotações na ABB, alterações de cor na ABB e na AVL). */
typedef struct {
    long long comparacoes_insercao; // chamadas a chave_comparar durante as inserções
    long long comparacoes_busca;    // chamadas a chave_comparar durante as buscas
    long long rotacoes;             // rotações elementares (a dupla conta 2)
    long long recoloracoes;         // mudanças efetivas de cor de um nó
} METRICAS;

#endif
