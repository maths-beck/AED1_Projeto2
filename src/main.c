#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cli.h"
#include "reader.h"
#include "indice.h"
#include "persistencia.h"

// Nomes aceitos em --tree (também impressos em TREE=)
static const struct { const char *nome; TipoArvore tipo; } ARVORES[] = {
    {"abb", ARVORE_ABB},
    {"avl", ARVORE_AVL},
    {"rubro_negra", ARVORE_RUBRO_NEGRA},
};

static double agora_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

// Converte a string do CLI para o tipo da árvore. Retorna false se inválida.
static bool mapear_tipo_arvore(const char *nome, TipoArvore *tipo) {
    for (size_t i = 0; i < sizeof(ARVORES) / sizeof(ARVORES[0]); i++) {
        if (nome != NULL && strcmp(nome, ARVORES[i].nome) == 0) {
            *tipo = ARVORES[i].tipo;
            return true;
        }
    }
    return false;
}

static const char *nome_arvore(TipoArvore tipo) {
    for (size_t i = 0; i < sizeof(ARVORES) / sizeof(ARVORES[0]); i++) {
        if (ARVORES[i].tipo == tipo) {
            return ARVORES[i].nome;
        }
    }
    return "?";
}

/* Modo index: lê o CSV um registro por vez, insere chave -> offset na árvore
   escolhida e grava o índice. Os tempos são medidos separadamente:
     READ_MS  leitura e conversão dos registros (reader_proximo + chave)
     BUILD_MS só as inserções na árvore
     SAVE_INDEX_MS gravação do arquivo de índice */
static bool executa_indexacao(const ARGS *args) {
    bool sucesso = false;
    READER *reader = NULL;
    Indice *indice = NULL;
    ITEM *item_atual = NULL;
    METADADOS_INDICE meta;
    TipoArvore tipo_arvore;
    TipoColuna tipo_chave;
    METRICAS metricas;
    double inicio, t0, read_ms = 0.0, build_ms = 0.0, save_ms;

    inicio = agora_ms();
    if (!mapear_tipo_arvore(args->tree, &tipo_arvore)) {
        fprintf(stderr, "Erro: --tree invalido '%s' (use abb, avl ou rubro_negra)\n", args->tree);
        goto fim;
    }

    reader = reader_abrir(args->reader, args->input_path);
    if (reader == NULL) {
        goto fim;
    }
    if (reader_procura_coluna(reader, args->key) < 0) {
        fprintf(stderr, "Erro: --key '%s' nao e uma coluna do reader %s\n", args->key, args->reader);
        goto fim;
    }
    tipo_chave = reader_tipo_coluna(reader, reader_procura_coluna(reader, args->key));

    indice = indice_criar(tipo_arvore);
    if (indice == NULL) {
        fprintf(stderr, "Erro ao criar a arvore.\n");
        goto fim;
    }

    // Metadados que vão para o arquivo de índice
    memset(&meta, 0, sizeof(meta));
    if (!persistencia_identificar_dados(args->input_path, &meta)) {
        fprintf(stderr, "Erro ao consultar '%s'.\n", args->input_path);
        goto fim;
    }
    strcpy(meta.reader, args->reader);
    strcpy(meta.coluna, args->key);
    strcpy(meta.cabecalho, reader_cabecalho(reader));
    meta.tipo_chave = tipo_chave;
    meta.limite = args->limit;

    // Construção: um registro por vez; o item é liberado logo depois de usado
    while (args->limit == 0 || meta.registros_lidos < args->limit) {
        CHAVE chave;

        t0 = agora_ms();
        item_atual = reader_proximo(reader);
        if (item_atual == NULL) {
            read_ms += agora_ms() - t0;
            break;
        }
        meta.registros_lidos++;
        if (!chave_de_item(item_atual, args->key, tipo_chave, &chave)) {
            read_ms += agora_ms() - t0;
            item_apagar(&item_atual); // chave ausente: o registro não é indexado
            continue;
        }
        read_ms += agora_ms() - t0;

        t0 = agora_ms();
        if (!indice_inserir(indice, &chave, reader_offset(reader))) {
            fprintf(stderr, "Erro: memoria insuficiente ao inserir na arvore.\n");
            goto fim;
        }
        build_ms += agora_ms() - t0;
        meta.registros_indexados++;
        item_apagar(&item_atual);
    }
    if (reader_erro(reader)) {
        fprintf(stderr, "Erro ao ler '%s'.\n", args->input_path);
        goto fim;
    }

    // Gravação do índice
    t0 = agora_ms();
    if (!persistencia_salvar(args->index_paths[0], &meta, indice)) {
        goto fim;
    }
    save_ms = agora_ms() - t0;

    metricas = indice_metricas(indice);
    printf("STATUS=OK\n");
    printf("TREE=%s\n", nome_arvore(tipo_arvore));
    printf("KEY=%s\n", args->key);
    printf("INPUT_RECORDS=%lld\n", meta.registros_lidos);
    printf("INDEXED_RECORDS=%lld\n", meta.registros_indexados);
    printf("DISTINCT_KEYS=%lld\n", meta.quantidade_chaves);
    printf("TREE_HEIGHT=%d\n", meta.altura);
    printf("INSERT_COMPARISONS=%lld\n", metricas.comparacoes_insercao);
    printf("ROTATIONS=%lld\n", metricas.rotacoes);
    printf("RECOLORS=%lld\n", metricas.recoloracoes);
    printf("READ_MS=%.3f\n", read_ms);
    printf("BUILD_MS=%.3f\n", build_ms);
    printf("SAVE_INDEX_MS=%.3f\n", save_ms);
    printf("TOTAL_MS=%.3f\n", agora_ms() - inicio);
    sucesso = true;

fim:
    item_apagar(&item_atual);
    indice_destruir(indice);
    reader_fechar(&reader);
    return sucesso;
}

/* Modo search (P4): carregar os índices de args->index_paths com
   persistencia_carregar, conferir cada um com persistencia_compativel,
   executar as consultas de args->query_path e gravar os registros em
   args->output_path. */
static bool executa_busca(const ARGS *args) {
    (void)args;
    fprintf(stderr, "Erro: --mode search ainda nao implementado.\n");
    return false;
}

int main(int argc, char *argv[]) {
    ARGS args;
    bool sucesso;

    if (!parse_cli_args(argc, argv, &args)) {
        cli_uso(argv[0]);
        printf("STATUS=ERROR\n");
        return EXIT_FAILURE;
    }

    if (args.mode == MODO_INDEX) {
        sucesso = executa_indexacao(&args);
    } else {
        sucesso = executa_busca(&args);
    }

    if (!sucesso) {
        printf("STATUS=ERROR\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
