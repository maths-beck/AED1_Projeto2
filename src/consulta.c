#include "consulta.h"
#include "reader.h"
#include "indice.h"
#include "offsets.h"
#include "persistencia.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    Indice *indice;
    METADADOS_INDICE meta;
} INDICE_ABERTO;

// Instante atual em ms (relógio monotônico, resolução de nanossegundos).
// Os tempos são impressos com 6 casas: uma busca em árvore leva cerca de 1 µs
static double agora_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static int compara_offsets(const void *a, const void *b) {
    off_t x = *(const off_t *)a, y = *(const off_t *)b;
    return (x > y) - (x < y);
}

// Remove os valores repetidos de um vetor ordenado. Retorna quantos sobraram
static long remove_repetidos(off_t *v, long n) {
    long unicos = 0;
    for (long i = 0; i < n; i++) {
        if (unicos == 0 || v[i] != v[unicos - 1]) {
            v[unicos++] = v[i];
        }
    }
    return unicos;
}

static INDICE_ABERTO *procura_indice(INDICE_ABERTO *abertos, int n, const char *coluna) {
    for (int i = 0; i < n; i++) {
        if (strcmp(abertos[i].meta.coluna, coluna) == 0) {
            return &abertos[i];
        }
    }
    return NULL;
}

/* Separa uma linha "KEY|coluna|valor". Os leitores descartam os espaços nas
   pontas dos campos do CSV, então o valor da consulta é tratado do mesmo jeito
   (ex.: "       (2020 AY1)" em asteroid_fullname vira "(2020 AY1)") */
static bool separa_consulta(char *linha, char **coluna, char **valor) {
    char *barra, *fim;
    linha[strcspn(linha, "\r\n")] = '\0';
    if (strncmp(linha, "KEY|", 4) != 0) {
        return false;
    }
    *coluna = linha + 4;
    barra = strchr(*coluna, '|');
    if (barra == NULL || barra == *coluna) {
        return false;
    }
    *barra = '\0';
    *valor = barra + 1;
    while (**valor == ' ') {
        (*valor)++;
    }
    fim = *valor + strlen(*valor);
    while (fim > *valor && fim[-1] == ' ') {
        *--fim = '\0';
    }
    return true;
}

bool consulta_executar(const ARGS *args) {
    bool sucesso = false;
    READER *reader = NULL;
    INDICE_ABERTO *abertos = NULL;
    FILE *consultas = NULL, *saida = NULL;
    char *linha = NULL;
    size_t tam_linha = 0;
    long numero_linha = 0, query_keys = 0, matched = 0, unicos = 0, escritos = 0;
    long long comparacoes = 0;
    OFFSETS encontrados;
    double inicio, t0;
    double load_ms = 0, search_ms = 0, dedup_ms = 0, fetch_ms = 0, write_ms = 0;

    inicio = agora_ms();
    offsets_iniciar(&encontrados);

    // O reader fornece o cabeçalho da saída e lê os registros pelo offset
    reader = reader_abrir(args->reader, args->input_path);
    if (reader == NULL) {
        goto fim;
    }

    // Carrega e valida os índices
    abertos = calloc(args->index_count, sizeof(INDICE_ABERTO));
    if (abertos == NULL) {
        fprintf(stderr, "Erro: memoria insuficiente.\n");
        goto fim;
    }
    t0 = agora_ms();
    for (int i = 0; i < args->index_count; i++) {
        INDICE_ABERTO *atual = &abertos[i];

        atual->indice = persistencia_carregar(args->index_paths[i], &atual->meta);
        if (atual->indice == NULL ||
            !persistencia_compativel(&atual->meta, reader, args->input_path)) {
            goto fim; // as duas funções já explicam o motivo no stderr
        }
        if (procura_indice(abertos, i, atual->meta.coluna) != NULL) {
            fprintf(stderr, "Erro: dois --index sobre a coluna '%s'.\n", atual->meta.coluna);
            goto fim;
        }
    }
    load_ms = agora_ms() - t0;

    // Consultas, uma linha por vez
    consultas = fopen(args->query_path, "r");
    if (consultas == NULL) {
        fprintf(stderr, "Erro: nao foi possivel abrir '%s'.\n", args->query_path);
        goto fim;
    }
    while (getline(&linha, &tam_linha, consultas) != -1) {
        char *coluna, *valor;
        INDICE_ABERTO *alvo;
        CHAVE chave;
        const OFFSETS *achados;

        numero_linha++;
        if (linha[strspn(linha, " \t\r\n")] == '\0') {
            continue; // linha em branco
        }
        if (!separa_consulta(linha, &coluna, &valor)) {
            fprintf(stderr, "Erro: %s:%ld: esperado KEY|coluna|valor.\n", args->query_path, numero_linha);
            goto fim;
        }
        alvo = procura_indice(abertos, args->index_count, coluna);
        if (alvo == NULL) {
            fprintf(stderr, "Erro: %s:%ld: nenhum --index para a coluna '%s'.\n",
                    args->query_path, numero_linha, coluna);
            goto fim;
        }
        query_keys++;

        if (!chave_de_texto(valor, alvo->meta.tipo_chave, &chave)) {
            continue;
        }

        t0 = agora_ms();
        achados = indice_buscar(alvo->indice, &chave);
        search_ms += agora_ms() - t0;

        if (achados == NULL) {
            continue; // chave inexistente
        }
        t0 = agora_ms();
        for (long k = 0; k < achados->quantidade; k++) {
            if (!offsets_adicionar(&encontrados, achados->valores[k])) {
                fprintf(stderr, "Erro: memoria insuficiente.\n");
                goto fim;
            }
        }
        dedup_ms += agora_ms() - t0;
    }
    if (ferror(consultas)) {
        fprintf(stderr, "Erro ao ler '%s'.\n", args->query_path);
        goto fim;
    }

    // União: ordena os offsets e remove os repetidos
    matched = encontrados.quantidade;
    t0 = agora_ms();
    if (matched > 0) {
        qsort(encontrados.valores, matched, sizeof(off_t), compara_offsets);
    }
    unicos = remove_repetidos(encontrados.valores, matched);
    dedup_ms += agora_ms() - t0;

    // Saída: cabeçalho e depois cada registro, lido pelo offset
    t0 = agora_ms();
    if (!persistencia_criar_pastas(args->output_path) ||
        (saida = fopen(args->output_path, "w")) == NULL) {
        fprintf(stderr, "Erro: nao foi possivel criar '%s'.\n", args->output_path);
        goto fim;
    }
    fprintf(saida, "%s%s", reader_cabecalho(reader), reader_fim_de_linha(reader));
    write_ms += agora_ms() - t0;

    for (long i = 0; i < unicos; i++) {
        ITEM *item;
        t0 = agora_ms();
        item = reader_ler_em(reader, encontrados.valores[i]); // fseeko + 1 linha
        fetch_ms += agora_ms() - t0;
        if (item == NULL) {
            fprintf(stderr, "Erro: nenhum registro no offset %lld.\n", (long long)encontrados.valores[i]);
            goto fim;
        }
        t0 = agora_ms();
        item_escrever(item, reader_fim_de_linha(reader), saida);
        write_ms += agora_ms() - t0;
        item_apagar(&item); // um registro por vez na memória
        escritos++;
    }
    t0 = agora_ms();
    if (fclose(saida) != 0) {
        saida = NULL;
        fprintf(stderr, "Erro ao gravar '%s'.\n", args->output_path);
        goto fim;
    }
    saida = NULL;
    write_ms += agora_ms() - t0;

    // Métricas
    for (int i = 0; i < args->index_count; i++) {
        comparacoes += indice_metricas(abertos[i].indice).comparacoes_busca;
    }
    printf("STATUS=OK\n");
    printf("INDEX_COUNT=%d\n", args->index_count);
    printf("QUERY_KEYS=%ld\n", query_keys);
    printf("SEARCH_COMPARISONS=%lld\n", comparacoes);
    printf("MATCHED_OFFSETS=%ld\n", matched);   // com repetições
    printf("OUTPUT_RECORDS=%ld\n", escritos);   // únicos
    printf("LOAD_INDEX_MS=%.6f\n", load_ms);
    printf("SEARCH_MS=%.6f\n", search_ms);
    printf("DEDUP_MS=%.6f\n", dedup_ms);
    printf("FETCH_MS=%.6f\n", fetch_ms);
    printf("WRITE_MS=%.6f\n", write_ms);
    printf("TOTAL_MS=%.6f\n", agora_ms() - inicio);
    sucesso = true;

fim:
    if (saida != NULL) {          // falhou no meio
        fclose(saida);
        remove(args->output_path);
    }
    if (consultas != NULL) {
        fclose(consultas);
    }
    free(linha);
    offsets_liberar(&encontrados);
    if (abertos != NULL) {
        for (int i = 0; i < args->index_count; i++) {
            indice_destruir(abertos[i].indice); // aceita NULL
        }
        free(abertos);
    }
    reader_fechar(&reader);
    return sucesso;
}
