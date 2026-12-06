#include "abb.h"
#include "binario.h"
#include <stdlib.h>

// Flags gravadas antes de cada nó no arquivo de índice
#define TEM_ESQ 1
#define TEM_DIR 2

typedef struct no_ NO;

struct no_ {
    CHAVE chave;
    OFFSETS offsets;
    NO *esq;
    NO *dir;
};

struct abb_ {
    NO *raiz;
    long quantidade_chaves;
    int altura;          // atualizada a cada nó criado (profundidade do novo nó)
    METRICAS metricas;
};

// Toda comparação de chaves passa por aqui para ser contada
static int compara(long long *contador, const CHAVE *a, const CHAVE *b) {
    (*contador)++;
    return chave_comparar(a, b);
}

static NO *no_criar(const CHAVE *chave, off_t offset) {
    NO *novo = malloc(sizeof(NO));

    if (novo == NULL) {
        return NULL;
    }
    offsets_iniciar(&novo->offsets);
    if (!chave_copiar(chave, &novo->chave)) {
        free(novo);
        return NULL;
    }
    if (!offsets_adicionar(&novo->offsets, offset)) {
        chave_liberar(&novo->chave);
        free(novo);
        return NULL;
    }
    novo->esq = NULL;
    novo->dir = NULL;
    return novo;
}

static void no_apagar(NO *no) {
    chave_liberar(&no->chave);
    offsets_liberar(&no->offsets);
    free(no);
}

ABB *abb_criar(void) {
    ABB *abb = calloc(1, sizeof(ABB)); // raiz NULL, contadores em 0
    return abb;
}

/* Libera os nós com uma pilha explícita (do tamanho da quantidade de nós),
   em vez de recursão. */
void abb_apagar(ABB **abb) {
    NO **pilha;
    long topo = 0;

    if (abb == NULL || *abb == NULL) {
        return;
    }
    if ((*abb)->raiz != NULL) {
        pilha = malloc((*abb)->quantidade_chaves * sizeof(NO *));
        if (pilha != NULL) {
            pilha[topo++] = (*abb)->raiz;
            while (topo > 0) {
                NO *no = pilha[--topo];
                if (no->esq != NULL) pilha[topo++] = no->esq;
                if (no->dir != NULL) pilha[topo++] = no->dir;
                no_apagar(no);
            }
            free(pilha);
        }
    }
    free(*abb);
    *abb = NULL;
}

/* Desce a partir da raiz guardando o endereço do ponteiro que será
   preenchido (a raiz ou o esq/dir de um nó). Assim o novo nó é ligado
   sem precisar lembrar do pai. */
bool abb_inserir(ABB *abb, const CHAVE *chave, off_t offset) {
    NO **atual;
    int profundidade = 1;

    if (abb == NULL || chave == NULL) {
        return false;
    }
    atual = &abb->raiz;
    while (*atual != NULL) {
        int c = compara(&abb->metricas.comparacoes_insercao, chave, &(*atual)->chave);

        if (c == 0) {
            // chave repetida: o nó já existe, só guarda mais um offset
            return offsets_adicionar(&(*atual)->offsets, offset);
        }
        atual = (c < 0) ? &(*atual)->esq : &(*atual)->dir;
        profundidade++;
    }

    *atual = no_criar(chave, offset);
    if (*atual == NULL) {
        return false;
    }
    abb->quantidade_chaves++;
    if (profundidade > abb->altura) {
        abb->altura = profundidade;
    }
    return true;
}

const OFFSETS *abb_buscar(ABB *abb, const CHAVE *chave) {
    NO *atual;

    if (abb == NULL || chave == NULL) {
        return NULL;
    }
    atual = abb->raiz;
    while (atual != NULL) {
        int c = compara(&abb->metricas.comparacoes_busca, chave, &atual->chave);

        if (c == 0) {
            return &atual->offsets;
        }
        atual = (c < 0) ? atual->esq : atual->dir;
    }
    return NULL;
}

int abb_altura(const ABB *abb) {
    return abb == NULL ? 0 : abb->altura;
}

long abb_quantidade_chaves(const ABB *abb) {
    return abb == NULL ? 0 : abb->quantidade_chaves;
}

METRICAS abb_metricas(const ABB *abb) {
    METRICAS vazio = {0, 0, 0, 0};
    return abb == NULL ? vazio : abb->metricas;
}

/* Percurso em ordem com pilha explícita: as chaves precisam sair em ordem
   estritamente crescente. A profundidade de cada nó é guardada numa segunda
   pilha, para conferir a altura. */
bool abb_verificar(const ABB *abb) {
    const NO **pilha;
    int *profundidades;
    const NO *atual;
    const NO *anterior = NULL;
    long topo = 0, contados = 0;
    int profundidade = 1, maior = 0;
    bool ok = true;

    if (abb == NULL) {
        return false;
    }
    if (abb->raiz == NULL) {
        return abb->altura == 0 && abb->quantidade_chaves == 0;
    }
    pilha = malloc(abb->quantidade_chaves * sizeof(NO *));
    profundidades = malloc(abb->quantidade_chaves * sizeof(int));
    if (pilha == NULL || profundidades == NULL) {
        free(pilha);
        free(profundidades);
        return false;
    }

    atual = abb->raiz;
    while (ok && (atual != NULL || topo > 0)) {
        while (atual != NULL) {
            if (topo == abb->quantidade_chaves) {
                ok = false; // mais nós do que o contador diz
                break;
            }
            pilha[topo] = atual;
            profundidades[topo++] = profundidade;
            atual = atual->esq;
            profundidade++;
        }
        if (!ok) {
            break;
        }
        atual = pilha[--topo];
        profundidade = profundidades[topo];
        if (profundidade > maior) {
            maior = profundidade;
        }
        if (anterior != NULL && chave_comparar(&anterior->chave, &atual->chave) >= 0) {
            ok = false;
        }
        if (atual->offsets.quantidade < 1) {
            ok = false;
        }
        contados++;
        anterior = atual;
        atual = atual->dir;
        profundidade++;
    }

    free(pilha);
    free(profundidades);
    return ok && contados == abb->quantidade_chaves && maior == abb->altura;
}

/* Pré-ordem com pilha explícita: grava o nó e empilha primeiro o filho
   direito, depois o esquerdo (assim o esquerdo é gravado antes). */
bool abb_salvar(const ABB *abb, FILE *arquivo) {
    const NO **pilha;
    long topo = 0;
    bool ok = true;

    if (abb == NULL || arquivo == NULL) {
        return false;
    }
    if (abb->raiz == NULL) {
        return true;
    }
    pilha = malloc(abb->quantidade_chaves * sizeof(NO *));
    if (pilha == NULL) {
        return false;
    }
    pilha[topo++] = abb->raiz;
    while (ok && topo > 0) {
        const NO *no = pilha[--topo];
        uint8_t flags = (no->esq != NULL ? TEM_ESQ : 0) | (no->dir != NULL ? TEM_DIR : 0);

        ok = bin_escreve_byte(arquivo, flags) &&
             chave_salvar(arquivo, &no->chave) &&
             offsets_salvar(arquivo, &no->offsets);
        if (no->dir != NULL) pilha[topo++] = no->dir;
        if (no->esq != NULL) pilha[topo++] = no->esq;
    }
    free(pilha);
    return ok;
}

// Lê um nó (flags, chave e offsets), com os filhos ainda NULL
static NO *carregar_no(FILE *arquivo, TipoColuna tipo, uint8_t *flags) {
    NO *no = malloc(sizeof(NO));

    if (no == NULL) {
        return NULL;
    }
    no->esq = NULL;
    no->dir = NULL;
    offsets_iniciar(&no->offsets);
    if (!bin_le_byte(arquivo, flags) || *flags > (TEM_ESQ | TEM_DIR)) {
        free(no);
        return NULL;
    }
    if (!chave_carregar(arquivo, tipo, &no->chave)) {
        free(no);
        return NULL;
    }
    if (!offsets_carregar(arquivo, &no->offsets)) {
        chave_liberar(&no->chave);
        free(no);
        return NULL;
    }
    return no;
}

/* Reconstrução iterativa da pré-ordem. A pilha guarda os "lugares vazios"
   (o endereço do ponteiro raiz, esq ou dir) que ainda vão receber um nó, na
   ordem em que aparecem no arquivo, e a profundidade de cada um (para a
   altura). Cada nó lido ocupa o lugar do topo e, conforme as flags,
   empilha os lugares dos seus filhos. Os nós já ficam ligados à árvore,
   então em caso de erro abb_apagar libera tudo o que foi lido. */
ABB *abb_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves) {
    ABB *abb;
    NO ***lugares;
    int *profundidades;
    long topo = 0;
    bool ok = true;

    if (arquivo == NULL || quantidade_chaves < 0) {
        return NULL;
    }
    abb = abb_criar();
    if (abb == NULL || quantidade_chaves == 0) {
        return abb;
    }
    // no máximo quantidade_chaves + 1 lugares pendentes ao mesmo tempo
    lugares = malloc((quantidade_chaves + 1) * sizeof(NO **));
    profundidades = malloc((quantidade_chaves + 1) * sizeof(int));
    if (lugares == NULL || profundidades == NULL) {
        free(lugares);
        free(profundidades);
        abb_apagar(&abb);
        return NULL;
    }

    lugares[topo] = &abb->raiz;
    profundidades[topo++] = 1;
    while (ok && topo > 0) {
        NO **lugar = lugares[--topo];
        int profundidade = profundidades[topo];
        uint8_t flags;

        if (abb->quantidade_chaves == quantidade_chaves) {
            ok = false; // o arquivo tem mais nós do que o cabeçalho diz
            break;
        }
        *lugar = carregar_no(arquivo, tipo, &flags);
        if (*lugar == NULL) {
            ok = false;
            break;
        }
        abb->quantidade_chaves++;
        if (profundidade > abb->altura) {
            abb->altura = profundidade;
        }
        if (flags & TEM_DIR) {
            lugares[topo] = &(*lugar)->dir;
            profundidades[topo++] = profundidade + 1;
        }
        if (flags & TEM_ESQ) {
            lugares[topo] = &(*lugar)->esq;
            profundidades[topo++] = profundidade + 1;
        }
    }
    free(lugares);
    free(profundidades);

    if (!ok || abb->quantidade_chaves != quantidade_chaves) {
        abb_apagar(&abb);
        return NULL;
    }
    return abb;
}
