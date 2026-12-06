#ifndef READER_H
#define READER_H

#include "item.h"
#include <stdbool.h>
#include <sys/types.h>

/* Leitor genérico de CSV: abre o arquivo, confere o cabeçalho e separa os
   campos de cada linha. A conversão dos campos em ITEM fica a cargo do
   leitor específico do domínio (ex.: reader_nasa). */

#define READER_MAX_LINHA 8192
#define READER_MAX_COLUNAS 128

typedef struct reader_ READER;

// Tipo dos valores de cada coluna (define o tipo da chave de um índice)
typedef enum {
    COLUNA_INT,
    COLUNA_REAL,
    COLUNA_BOOL,
    COLUNA_TEXTO
} TipoColuna;

// O que cada leitor específico precisa informar (ex.: LEITOR_NASA)
typedef struct {
    const char *nome;                  // nome usado em --reader
    char delimitador;                  // ',' ou ';'
    const char **colunas;              // cabeçalho esperado, na ordem
    const char **apelidos;             // nomes usados em --key e nas consultas
    const TipoColuna *tipos;           // tipo de cada coluna, na ordem
    int quantidade_colunas;
    void *(*converter)(char **campos); // devolve NULL se a linha for inválida
    const ITEM_OPS *ops;               // acesso aos campos dos dados convertidos
} LEITOR;

// Abre o arquivo com o leitor 'nome'. Retorna NULL em caso de erro
READER *reader_abrir(const char *nome, const char *caminho);

bool reader_erro(const READER *reader);
// Lê o próximo registro válido. Linhas inválidas são puladas com aviso
// no stderr. Retorna NULL no fim do arquivo
ITEM *reader_proximo(READER *reader);

// Offset em bytes (no arquivo) do início do último registro lido
off_t reader_offset(const READER *reader);

// Lê somente o registro que começa em 'offset' (posicionamento com fseeko).
// Retorna NULL se não houver um registro válido começando nesse offset
ITEM *reader_ler_em(READER *reader, off_t offset);

// Posição da coluna com esse apelido, ou -1 se não existir
int reader_procura_coluna(const READER *reader, const char *apelido);
TipoColuna reader_tipo_coluna(const READER *reader, int coluna);

// Cabeçalho e fim de linha ("\r\n" ou "\n") originais, para a saída
const char *reader_nome(const READER *reader); // nome do leitor (--reader)
const char *reader_cabecalho(const READER *reader);
const char *reader_fim_de_linha(const READER *reader);

long reader_linhas_puladas(const READER *reader);

void reader_fechar(READER **reader);

#endif
