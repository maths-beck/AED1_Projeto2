#ifndef PERSISTENCIA_H
#define PERSISTENCIA_H

#include "indice.h"
#include "reader.h"
#include <stdbool.h>

/* Arquivo de índice (binário), nesta ordem:
     1. número mágico "AED1IDX" e versão do formato;
     2. tipo da árvore, tipo da chave, leitor (--reader) e coluna (--key);
     3. identificação do arquivo de dados: caminho, tamanho em bytes, data
        de modificação e linha de cabeçalho do CSV;
     4. --limit, registros lidos e indexados, chaves distintas e altura;
     5. os nós em pré-ordem, gravados pela própria árvore (flags de filhos,
        altura na AVL, cor na rubro-negra, chave e offsets);
     6. marcador de fim "FIMIDX", que detecta um arquivo truncado.
   Nenhum ponteiro é gravado: a topologia sai das flags e da ordem dos nós. */

#define PERSISTENCIA_MAX_NOME 256

typedef struct {
    TipoArvore arvore;
    TipoColuna tipo_chave;
    char reader[64];                          // --reader usado na indexação
    char coluna[64];                          // --key
    char arquivo_dados[PERSISTENCIA_MAX_NOME]; // --input
    long long tamanho_dados;                  // em bytes
    long long modificacao_segundos;           // data de modificação do CSV
    long long modificacao_nanos;
    char cabecalho[READER_MAX_LINHA];         // primeira linha do CSV
    long long limite;                         // --limit (0 = toda a base)
    long long registros_lidos;
    long long registros_indexados;            // lidos menos os com chave ausente
    long long quantidade_chaves;              // nós da árvore
    int altura;
} METADADOS_INDICE;

// Cria as pastas do caminho de um arquivo que ainda vai ser gravado
// (ex.: "indices/ano.avl.idx" cria "indices/"). Pastas existentes são mantidas
bool persistencia_criar_pastas(const char *caminho);

// Preenche caminho, tamanho e data de modificação do arquivo de dados.
// Retorna false se o arquivo não existir
bool persistencia_identificar_dados(const char *caminho, METADADOS_INDICE *meta);

// Grava o índice completo. A quantidade de chaves e a altura são tiradas
// do próprio índice (e atualizadas em 'meta')
bool persistencia_salvar(const char *caminho, METADADOS_INDICE *meta, const Indice *indice);

// Lê o cabeçalho para 'meta' e reconstrói a árvore. Retorna NULL, com
// mensagem no stderr, se o arquivo não for um índice válido e completo
Indice *persistencia_carregar(const char *caminho, METADADOS_INDICE *meta);

// Confere se o índice foi construído sobre este arquivo de dados, com este
// leitor. Retorna false, com o motivo no stderr, se não foi (ou se o arquivo
// mudou depois da indexação: nesse caso o índice precisa ser reconstruído)
bool persistencia_compativel(const METADADOS_INDICE *meta, const READER *reader, const char *caminho_dados);

#endif
