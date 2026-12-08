#include "chave.h"
#include "reader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* Gera os arquivos de consulta dos experimentos (experimentos/consultas/).
   Em cada arquivo (ou em cada coluna, na busca complexa), as chaves seguem
   proporções exatas: 80% existentes, sorteadas sem reposição entre os valores
   distintos da coluna; 10% inexistentes, distintas entre si; 10% repetidas,
   cópias de chaves existentes do mesmo sorteio. A ordem final é embaralhada.
   A semente fixa faz o programa gerar sempre os mesmos arquivos. */

#define SEMENTE 2026
#define PASTA "experimentos/consultas"
#define P_INEXISTENTE 10   // porcentagem de chaves inexistentes
#define P_REPETIDA 10      // porcentagem de chaves repetidas (o resto é existente)

typedef struct {
    const char *nome;         // --reader
    const char *arquivo;
    const char *simples;      // coluna da busca simples
    const char *complexa[2];  // a primeira recebe 90% das chaves, a segunda 10%
} DATASET;

static const DATASET DATASETS[] = {
    {"nasa", "dados/asteroids.csv", "asteroid_designation", {"asteroid_designation", "year"}},
    {"imoveis", "dados/imoveis.csv", "municipio", {"rip_imovel", "municipio"}},
};
static const int N_SIMPLES[] = {1, 10, 100, 1000};
static const int N_COMPLEXA[] = {10, 100, 1000};

#define TAM(v) ((int)(sizeof(v) / sizeof((v)[0])))

typedef struct {
    char **v;
    long n, cap;
} LISTA;

static void lista_adicionar(LISTA *l, char *s) {
    if (l->n == l->cap) {
        l->cap = l->cap ? 2 * l->cap : 1024;
        l->v = realloc(l->v, l->cap * sizeof(char *));
        if (l->v == NULL) {
            fprintf(stderr, "Erro: memoria insuficiente.\n");
            exit(EXIT_FAILURE);
        }
    }
    l->v[l->n++] = s;
}

static void lista_liberar(LISTA *l) {
    for (long i = 0; i < l->n; i++) {
        free(l->v[i]);
    }
    free(l->v);
    l->v = NULL;
    l->n = l->cap = 0;
}

static int compara_str(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static char *copia(const char *s) {
    char *c = malloc(strlen(s) + 1);
    if (c == NULL) {
        fprintf(stderr, "Erro: memoria insuficiente.\n");
        exit(EXIT_FAILURE);
    }
    return strcpy(c, s);
}

// Texto da chave do jeito que a consulta vai escrever (KEY|coluna|texto)
static char *chave_para_texto(const CHAVE *c) {
    char buf[64];
    switch (c->tipo) {
        case COLUNA_INT:   snprintf(buf, sizeof buf, "%lld", c->valor.inteiro); break;
        case COLUNA_REAL:  snprintf(buf, sizeof buf, "%.17g", c->valor.real); break;
        case COLUNA_BOOL:  snprintf(buf, sizeof buf, "%s", c->valor.booleano ? "true" : "false"); break;
        case COLUNA_TEXTO: return copia(c->valor.texto);
    }
    return copia(buf);
}

// Lê o csv um registro por vez e devolve a lista ordenada de valores distintos da coluna
// Só a coluna fica na memória, nao o registro inteiro.
static LISTA valores_distintos(const DATASET *ds, const char *coluna, int *eh_inteira) {
    LISTA l = {0};
    READER *r = reader_abrir(ds->nome, ds->arquivo);
    ITEM *item;
    int pos;
    TipoColuna tipo;

    if (r == NULL) {
        exit(EXIT_FAILURE);
    }
    pos = reader_procura_coluna(r, coluna);
    if (pos < 0) {
        fprintf(stderr, "Erro: coluna '%s' nao existe em %s.\n", coluna, ds->arquivo);
        exit(EXIT_FAILURE);
    }
    tipo = reader_tipo_coluna(r, pos);
    *eh_inteira = (tipo == COLUNA_INT);

    while ((item = reader_proximo(r)) != NULL) {
        CHAVE c;
        if (chave_de_item(item, coluna, tipo, &c)) {   // false = valor ausente
            lista_adicionar(&l, chave_para_texto(&c));
        }
        item_apagar(&item);
    }
    reader_fechar(&r);

    qsort(l.v, l.n, sizeof(char *), compara_str);
    long unicos = 0;
    for (long i = 0; i < l.n; i++) {
        if (unicos > 0 && strcmp(l.v[i], l.v[unicos - 1]) == 0) {
            free(l.v[i]);
        } else {
            l.v[unicos++] = l.v[i];
        }
    }
    l.n = unicos;
    return l;
}

static int existe(const LISTA *l, const char *s) {
    return bsearch(&s, l->v, l->n, sizeof(char *), compara_str) != NULL;
}

// Chave que não aparece no csv, válida para o tipo da coluna
static char *inexistente(const LISTA *existentes, int eh_inteira) {
    char buf[64];
    do {
        if (eh_inteira) {
            snprintf(buf, sizeof buf, "%d", rand());
        } else {
            snprintf(buf, sizeof buf, "NAO_EXISTE_%d", rand() % 1000000);
        }
    } while (existe(existentes, buf));
    return copia(buf);
}

// Embaralha v[0..n-1] (Fisher-Yates)
static void embaralha(char **v, long n) {
    for (long i = n - 1; i > 0; i--) {
        long j = rand() % (i + 1);
        char *t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
}

// Confere se a chave já foi sorteada a partir da posição 'inicio' da lista
static int ja_sorteada(const LISTA *l, long inicio, const char *s) {
    for (long i = inicio; i < l->n; i++) {
        if (strcmp(l->v[i], s) == 0) {
            return 1;
        }
    }
    return 0;
}

// Acrescenta n chaves à lista: existentes, inexistentes e repetidas nas
// proporções definidas no início do arquivo, em ordem embaralhada
static void sorteia(LISTA *saida, const LISTA *existentes, int eh_inteira, int n) {
    long inicio = saida->n;
    int n_inexistentes = (n * P_INEXISTENTE + 50) / 100; // arredondado
    int n_repetidas = (n * P_REPETIDA + 50) / 100;
    int n_existentes = n - n_inexistentes - n_repetidas;
    long *posicoes;

    if (n_existentes > existentes->n) {
        fprintf(stderr, "Erro: a coluna tem so %ld valores distintos (pedidos %d).\n",
                existentes->n, n_existentes);
        exit(EXIT_FAILURE);
    }

    // existentes sem reposição: Fisher-Yates parcial sobre as posições
    posicoes = malloc(existentes->n * sizeof(long));
    if (posicoes == NULL) {
        fprintf(stderr, "Erro: memoria insuficiente.\n");
        exit(EXIT_FAILURE);
    }
    for (long i = 0; i < existentes->n; i++) {
        posicoes[i] = i;
    }
    for (int i = 0; i < n_existentes; i++) {
        long j = i + rand() % (existentes->n - i);
        long t = posicoes[i];
        posicoes[i] = posicoes[j];
        posicoes[j] = t;
        lista_adicionar(saida, copia(existentes->v[posicoes[i]]));
    }
    free(posicoes);

    for (int i = 0; i < n_inexistentes; i++) {
        char *chave = inexistente(existentes, eh_inteira);
        while (ja_sorteada(saida, inicio, chave)) {
            free(chave);
            chave = inexistente(existentes, eh_inteira);
        }
        lista_adicionar(saida, chave);
    }

    // repetidas: cópias das existentes sorteadas acima
    for (int i = 0; i < n_repetidas; i++) {
        lista_adicionar(saida, copia(saida->v[inicio + rand() % n_existentes]));
    }

    embaralha(saida->v + inicio, saida->n - inicio);
}

// Grava "KEY|coluna|chave"; colunas[i] diz a coluna da linha i
static void grava(const char *nome, const LISTA *chaves, const char **colunas) {
    char caminho[256];
    FILE *f;
    snprintf(caminho, sizeof caminho, "%s/%s", PASTA, nome);
    f = fopen(caminho, "w");
    if (f == NULL) {
        fprintf(stderr, "Erro: nao foi possivel criar '%s'.\n", caminho);
        exit(EXIT_FAILURE);
    }
    for (long i = 0; i < chaves->n; i++) {
        fprintf(f, "KEY|%s|%s\n", colunas[i], chaves->v[i]);
    }
    fclose(f);
}

int main(void) {
    srand(SEMENTE);
    mkdir("experimentos", 0755); // pastas que já existem não são erro
    mkdir(PASTA, 0755);

    for (int d = 0; d < TAM(DATASETS); d++) {
        const DATASET *ds = &DATASETS[d];
        const char *c1 = ds->complexa[0], *c2 = ds->complexa[1];
        int int_s, int1, int2;
        LISTA simples = valores_distintos(ds, ds->simples, &int_s);
        LISTA col1 = valores_distintos(ds, c1, &int1);
        LISTA col2 = valores_distintos(ds, c2, &int2);
        char nome[128];
        const char *colunas[1000];

        printf("%s: %ld valores em %s, %ld em %s, %ld em %s\n", ds->nome,
               simples.n, ds->simples, col1.n, c1, col2.n, c2);

        for (int k = 0; k < TAM(N_SIMPLES); k++) {
            LISTA chaves = {0};
            sorteia(&chaves, &simples, int_s, N_SIMPLES[k]);
            for (long i = 0; i < chaves.n; i++) {
                colunas[i] = ds->simples;
            }
            snprintf(nome, sizeof nome, "simples_%s_%d.txt", ds->nome, N_SIMPLES[k]);
            grava(nome, &chaves, colunas);
            lista_liberar(&chaves);
        }

        for (int k = 0; k < TAM(N_COMPLEXA); k++) {
            int n = N_COMPLEXA[k];
            int n2 = n / 10 > 0 ? n / 10 : 1;
            LISTA chaves = {0};
            sorteia(&chaves, &col1, int1, n - n2);
            sorteia(&chaves, &col2, int2, n2);
            for (long i = 0; i < chaves.n; i++) {
                colunas[i] = i < n - n2 ? c1 : c2;
            }
            // embaralha as linhas das duas colunas juntas (Fisher-Yates)
            for (long i = chaves.n - 1; i > 0; i--) {
                long j = rand() % (i + 1);          // sorteia j em [0, i]
                char *tc = chaves.v[i];
                const char *tcol = colunas[i];
                chaves.v[i] = chaves.v[j];
                chaves.v[j] = tc;
                colunas[i] = colunas[j];
                colunas[j] = tcol;
            }
            snprintf(nome, sizeof nome, "complexa_%s_%d.txt", ds->nome, n);
            grava(nome, &chaves, colunas);
            lista_liberar(&chaves);
        }
        lista_liberar(&simples);
        lista_liberar(&col1);
        lista_liberar(&col2);
    }
    printf("Consultas geradas em %s/ (semente %d)\n", PASTA, SEMENTE);
    return EXIT_SUCCESS;
}
