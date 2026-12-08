#ifndef CONSULTA_H
#define CONSULTA_H

#include "cli.h"
#include <stdbool.h>

/* Modo search: carrega os índices de --index, confere se foram construídos
   sobre o arquivo de --input, busca as chaves de --query (união dos
   resultados, sem registros repetidos) e grava os registros encontrados em
   --output, lidos um por vez pelo offset. Imprime as métricas NOME=VALOR.
   Retorna false, com o motivo no stderr, em caso de erro */
bool consulta_executar(const ARGS *args);

#endif
