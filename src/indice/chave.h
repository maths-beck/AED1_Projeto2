#ifndef CHAVE_H
#define CHAVE_H

#include "item.h"
#include "reader.h"
#include <stdbool.h>
#include <stdio.h>

/* Chave de um índice: o valor de uma coluna, com o tipo dessa coluna
   (TipoColuna, definido pelo leitor). A mesma comparação é usada pelas três
   árvores, então todas ordenam as chaves da mesma forma.

   Quem monta a chave com chave_de_item ou chave_de_texto só "empresta" o
   texto (aponta para o item ou para a linha da consulta). Quando a árvore
   cria um nó, guarda a sua própria cópia com chave_copiar. */
typedef struct {
    TipoColuna tipo;
    union {
        long long inteiro;
        double real;
        bool booleano;
        const char *texto;
    } valor;
} CHAVE;

// Lê a coluna 'coluna' do item. Retorna false se o valor estiver ausente
// (nesse caso o registro não é indexado)
bool chave_de_item(const ITEM *item, const char *coluna, TipoColuna tipo, CHAVE *chave);

// Converte o texto de uma consulta (ex.: "2028", "true", "MONITOR").
// Retorna false se o texto não for um valor válido para o tipo
bool chave_de_texto(const char *texto, TipoColuna tipo, CHAVE *chave);

// < 0 se a vem antes de b, 0 se são iguais, > 0 se a vem depois.
// As duas chaves precisam ser do mesmo tipo
int chave_comparar(const CHAVE *a, const CHAVE *b);

// Cópia que é dona do próprio texto (liberar com chave_liberar)
bool chave_copiar(const CHAVE *origem, CHAVE *destino);
void chave_liberar(CHAVE *chave);

// Grava o valor da chave no arquivo de índice (o tipo fica no cabeçalho)
bool chave_salvar(FILE *arquivo, const CHAVE *chave);

// Lê uma chave do tipo 'tipo'. A chave lida é dona do próprio texto
// (liberar com chave_liberar)
bool chave_carregar(FILE *arquivo, TipoColuna tipo, CHAVE *chave);

// Imprime a chave na saída padrão (depuração)
void chave_imprimir(const CHAVE *chave);

#endif
