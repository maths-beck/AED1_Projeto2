/* Roda os experimentos e grava os dados brutos de cada repetição em
   experimentos/dados/ (construcao.csv, busca.csv e ambiente.txt).
   Deve ser executado na raiz do projeto, depois de make e de ./gerar_consultas.
   A ordem das três árvores é sorteada a cada repetição; na busca, confere que
   as três exportaram exatamente o mesmo arquivo. Nenhuma estatística é
   calculada aqui: média, desvio padrão e teste t são feitos sobre os CSVs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define SEMENTE 2026        // sorteio da ordem das árvores
#define REPS_PADRAO 10
#define BASE "experimentos"
#define MAX_METRICAS 32
#define MAX_CMD 2048

#define TAM(v) ((int)(sizeof(v) / sizeof((v)[0])))

static const char *ARVORES[] = {"abb", "avl", "rubro_negra"};

typedef struct {
    const char *nome;            // --reader
    const char *input;
    long tamanhos[4];            // --limit (0 = base inteira)
    const char *chaves[2];       // colunas dos índices construídos
    const char *simples[2];      // índices da busca simples (NULL = fim)
    const char *complexa[2];     // índices da busca complexa
} DATASET;

static const DATASET DATASETS[] = {
    {"nasa", "dados/asteroids.csv",
     {10000, 20000, 40000, 0},
     {"year", "asteroid_designation"},
     {"asteroid_designation", NULL},
     {"asteroid_designation", "year"}},
    {"imoveis", "dados/imoveis.csv",
     {100000, 200000, 400000, 0},
     {"municipio", "rip_imovel"},
     {"municipio", NULL},
     {"rip_imovel", "municipio"}},
};
static const int N_SIMPLES[] = {1, 10, 100, 1000};
static const int N_COMPLEXA[] = {10, 100, 1000};

static const char *CAMPOS_CONSTRUCAO[] = { "INPUT_RECORDS", "INDEXED_RECORDS", "DISTINCT_KEYS", "TREE_HEIGHT",
    "INSERT_COMPARISONS", "ROTATIONS", "RECOLORS", "READ_MS", "BUILD_MS", "SAVE_INDEX_MS", "TOTAL_MS"};
static const char *CAMPOS_BUSCA[] = {"INDEX_COUNT", "QUERY_KEYS", "SEARCH_COMPARISONS", "MATCHED_OFFSETS",
    "OUTPUT_RECORDS", "LOAD_INDEX_MS", "SEARCH_MS", "DEDUP_MS", "FETCH_MS", "WRITE_MS", "TOTAL_MS"};

// Métricas NOME=VALOR de uma execução
typedef struct {
    char nome[MAX_METRICAS][64];
    char valor[MAX_METRICAS][64];
    int n;
} METRICAS_SAIDA;

static const char *metrica(const METRICAS_SAIDA *m, const char *nome) {
    for (int i = 0; i < m->n; i++) {
        if (strcmp(m->nome[i], nome) == 0) {
            return m->valor[i];
        }
    }
    return "";
}

// Executa o comando com popen e guarda as linhas NOME=VALOR.
// Encerra o programa se ./trabalho não terminar com STATUS=OK
static void roda(const char *cmd, METRICAS_SAIDA *m) {
    char linha[256];
    FILE *p = popen(cmd, "r");
    if (p == NULL) {
        perror("popen");
        exit(EXIT_FAILURE);
    }
    m->n = 0;
    while (fgets(linha, sizeof linha, p) != NULL) {
        char *igual = strchr(linha, '=');
        char *valor;
        size_t tn, tv;
        if (igual == NULL || m->n == MAX_METRICAS) {
            continue;   // linha que não é NOME=VALOR
        }
        *igual = '\0';
        valor = igual + 1;
        valor[strcspn(valor, "\r\n")] = '\0';
        tn = strlen(linha);
        tv = strlen(valor);
        if (tn >= sizeof m->nome[0] || tv >= sizeof m->valor[0]) {
            continue;
        }
        memcpy(m->nome[m->n], linha, tn + 1);
        memcpy(m->valor[m->n], valor, tv + 1);
        m->n++;
    }
    if (pclose(p) != 0 || strcmp(metrica(m, "STATUS"), "OK") != 0) {
        fprintf(stderr, "FALHOU: %s\n", cmd);
        exit(EXIT_FAILURE);
    }
}

// Sorteia a ordem das três árvores
static void embaralha(const char **v, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        const char *t = v[i];
        v[i] = v[j];
        v[j] = t;
    }
}

// se os dois arquivos têm exatamente os mesmos bytes
static int arquivos_iguais(const char *a, const char *b) {
    FILE *fa = fopen(a, "rb"), *fb = fopen(b, "rb");
    char ba[65536], bb[65536];
    size_t na, nb;
    int iguais = (fa != NULL && fb != NULL);
    while (iguais) {
        na = fread(ba, 1, sizeof ba, fa);
        nb = fread(bb, 1, sizeof bb, fb);
        if (na != nb || memcmp(ba, bb, na) != 0) {
            iguais = 0;
        } else if (na == 0) {
            break;
        }
    }
    if (fa) fclose(fa);
    if (fb) fclose(fb);
    return iguais;
}

static void caminho_indice(char *dest, size_t tam, const char *ds, const char *chave, long limit, const char *arvore) {
    snprintf(dest, tam, BASE "/indices/%s_%s_%ld_%s.idx", ds, chave, limit, arvore);
}

static void escreve_campos(FILE *csv, const METRICAS_SAIDA *m, const char **campos, int n) {
    for (int i = 0; i < n; i++) {
        fprintf(csv, ",%s", metrica(m, campos[i]));
    }
    fprintf(csv, "\n");
}

// Copia a saída de um comando do sistema para o arquivo de ambiente
static void anota(FILE *f, const char *rotulo, const char *cmd) {
    char linha[512];
    FILE *p = popen(cmd, "r");
    fprintf(f, "%s: ", rotulo);
    if (p != NULL) {
        while (fgets(linha, sizeof linha, p) != NULL) {
            fputs(linha, f);
        }
        pclose(p);
    }
}

static void registra_ambiente(int reps) {
    FILE *f = fopen(BASE "/dados/ambiente.txt", "w");
    if (f == NULL) {
        perror(BASE "/dados/ambiente.txt");
        exit(EXIT_FAILURE);
    }
    anota(f, "sistema", "uname -srvmo");
    anota(f, "cpu", "lscpu | grep 'Model name' | sed 's/.*: *//'");
    anota(f, "memoria", "free -h | awk '/Mem/{print $2}'");
    anota(f, "disco", "df -hT . | awk 'NR==2{print $2, $3}'");
    anota(f, "compilador", "gcc --version | head -1");
    anota(f, "flags", "grep '^CFLAGS' Makefile");
    fprintf(f, "repeticoes: %d\nsemente da ordem: %d\n", reps, SEMENTE);
    fclose(f);
}

static void construcao(FILE *csv, int reps) {
    char cmd[MAX_CMD], idx[256];
    METRICAS_SAIDA m;

    fprintf(csv, "dataset,chave,limit,rep,posicao,arvore");
    for (int i = 0; i < TAM(CAMPOS_CONSTRUCAO); i++) {
        fprintf(csv, ",%s", CAMPOS_CONSTRUCAO[i]);
    }
    fprintf(csv, "\n");

    for (int d = 0; d < TAM(DATASETS); d++) {
        const DATASET *ds = &DATASETS[d];
        for (int c = 0; c < TAM(ds->chaves); c++) {
            for (int t = 0; t < TAM(ds->tamanhos); t++) {
                for (int rep = 1; rep <= reps; rep++) {
                    const char *ordem[] = {"abb", "avl", "rubro_negra"};
                    embaralha(ordem, 3);
                    for (int pos = 0; pos < 3; pos++) {
                        caminho_indice(idx, sizeof idx, ds->nome, ds->chaves[c],
                                       ds->tamanhos[t], ordem[pos]);
                        snprintf(cmd, sizeof cmd,
                                 "./trabalho --mode index --reader %s --input %s --tree %s "
                                 "--key %s --index %s --limit %ld",
                                 ds->nome, ds->input, ordem[pos], ds->chaves[c], idx,
                                 ds->tamanhos[t]);
                        roda(cmd, &m);
                        fprintf(csv, "%s,%s,%ld,%d,%d,%s", ds->nome, ds->chaves[c],
                                ds->tamanhos[t], rep, pos + 1, ordem[pos]);
                        escreve_campos(csv, &m, CAMPOS_CONSTRUCAO, TAM(CAMPOS_CONSTRUCAO));
                    }
                }
                fflush(csv);
                printf("construcao %s %s limit=%ld ok\n", ds->nome, ds->chaves[c],
                       ds->tamanhos[t]);
                fflush(stdout);
            }
        }
    }
}

// Roda uma configuração de busca (tipo + n chaves) reps vezes
static int busca_config(FILE *csv, const DATASET *ds, const char *tipo,
                        const char *const *colunas, int n, int reps) {
    char cmd[MAX_CMD], consulta[256], saida[3][256], idx[256];
    METRICAS_SAIDA m;
    int divergencias = 0;

    snprintf(consulta, sizeof consulta, BASE "/consultas/%s_%s_%d.txt", tipo, ds->nome, n);
    for (int rep = 1; rep <= reps; rep++) {
        const char *ordem[] = {"abb", "avl", "rubro_negra"};
        embaralha(ordem, 3);
        for (int pos = 0; pos < 3; pos++) {
            int a;   // posição da árvore em ARVORES, para achar a saída depois
            for (a = 0; strcmp(ARVORES[a], ordem[pos]) != 0; a++) {
            }
            snprintf(saida[a], sizeof saida[a], BASE "/resultados/%s_%s_%d_%s.csv",
                     tipo, ds->nome, n, ordem[pos]);
            int k = snprintf(cmd, sizeof cmd, "./trabalho --mode search --reader %s --input %s",
                             ds->nome, ds->input);
            for (int c = 0; c < 2 && colunas[c] != NULL; c++) {
                caminho_indice(idx, sizeof idx, ds->nome, colunas[c], 0, ordem[pos]);
                k += snprintf(cmd + k, sizeof cmd - k, " --index %s", idx);
            }
            snprintf(cmd + k, sizeof cmd - k, " --query %s --output %s", consulta, saida[a]);
            roda(cmd, &m);
            fprintf(csv, "%s,%s,%d,%d,%d,%s", ds->nome, tipo, n, rep, pos + 1, ordem[pos]);
            escreve_campos(csv, &m, CAMPOS_BUSCA, TAM(CAMPOS_BUSCA));
        }
        // as três árvores precisam exportar exatamente o mesmo arquivo
        if (!arquivos_iguais(saida[0], saida[1]) || !arquivos_iguais(saida[1], saida[2])) {
            printf("  SAIDAS DIFERENTES: %s %s n=%d rep=%d\n", tipo, ds->nome, n, rep);
            divergencias++;
        }
    }
    fflush(csv);
    printf("busca %s %s n=%d ok\n", tipo, ds->nome, n);
    fflush(stdout);
    return divergencias;
}

static int busca(FILE *csv, int reps) {
    int divergencias = 0;
    fprintf(csv, "dataset,tipo,n_chaves,rep,posicao,arvore");
    for (int i = 0; i < TAM(CAMPOS_BUSCA); i++) {
        fprintf(csv, ",%s", CAMPOS_BUSCA[i]);
    }
    fprintf(csv, "\n");

    for (int d = 0; d < TAM(DATASETS); d++) {
        const DATASET *ds = &DATASETS[d];
        for (int k = 0; k < TAM(N_SIMPLES); k++) {
            divergencias += busca_config(csv, ds, "simples", ds->simples, N_SIMPLES[k], reps);
        }
        for (int k = 0; k < TAM(N_COMPLEXA); k++) {
            divergencias += busca_config(csv, ds, "complexa", ds->complexa, N_COMPLEXA[k], reps);
        }
    }
    return divergencias;
}

static FILE *abre_csv(const char *caminho) {
    FILE *f = fopen(caminho, "w");
    if (f == NULL) {
        perror(caminho);
        exit(EXIT_FAILURE);
    }
    return f;
}

int main(int argc, char *argv[]) {
    int reps = argc > 1 ? atoi(argv[1]) : REPS_PADRAO;
    FILE *csv;
    int divergencias;

    if (reps <= 0) {
        fprintf(stderr, "Uso: %s [repeticoes]\n", argv[0]);
        return EXIT_FAILURE;
    }
    srand(SEMENTE);
    mkdir(BASE, 0755);   // pastas que já existem não são erro
    mkdir(BASE "/indices", 0755);
    mkdir(BASE "/resultados", 0755);
    mkdir(BASE "/dados", 0755);
    registra_ambiente(reps);

    csv = abre_csv(BASE "/dados/construcao.csv");
    construcao(csv, reps);   // termina com os índices da base inteira (limit 0)
    fclose(csv);

    csv = abre_csv(BASE "/dados/busca.csv");
    divergencias = busca(csv, reps);
    fclose(csv);

    // o resultado da validação fica registrado junto com o ambiente
    csv = fopen(BASE "/dados/ambiente.txt", "a");
    if (divergencias == 0) {
        printf("saidas iguais nas tres arvores\n");
        if (csv != NULL) {
            fprintf(csv, "validacao: saidas da busca identicas nas tres arvores em todas as repeticoes\n");
        }
    } else {
        printf("ATENCAO: %d configuracoes com saidas diferentes\n", divergencias);
        if (csv != NULL) {
            fprintf(csv, "validacao: %d configuracoes com saidas diferentes\n", divergencias);
        }
    }
    if (csv != NULL) {
        fclose(csv);
    }
    return divergencias == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
