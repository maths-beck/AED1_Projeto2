#include "avl.h"
#include "binario.h"
#include <stdlib.h>

// Flags gravadas antes de cada nó no arquivo de índice
#define TEM_ESQ 1
#define TEM_DIR 2

typedef struct no_ NO;

struct no_ {
    CHAVE chave;
    OFFSETS offsets;
    int altura;
    NO *esq;
    NO *dir;
};

struct avl_ {
    NO *raiz;
    long quantidade_chaves;
    METRICAS metricas;
};

// Toda comparação de chaves passa por aqui para ser contada
static int compara(long long *contador, const CHAVE *a, const CHAVE *b) {
    (*contador)++;
    return chave_comparar(a, b);
}

static int maximo(int a, int b) {
    return a > b ? a : b;
}

/* Nesta disciplina: NULL tem altura 0 e folha tem altura 1. */
static int altura_no(const NO *no) {
    return no == NULL ? 0 : no->altura;
}

static int fator_balanceamento(const NO *no) {
    if (no == NULL)
        return 0;

    return altura_no(no->esq) - altura_no(no->dir);
}

static void atualizar_altura(NO *no) {
    if (no != NULL)
        no->altura = 1 + maximo(altura_no(no->esq), altura_no(no->dir));
}

static NO *no_criar(const CHAVE *chave, off_t offset) {
    NO *novo = (NO *) malloc(sizeof(NO));

    if (novo == NULL)
        return NULL;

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
    novo->altura = 1;
    novo->esq = NULL;
    novo->dir = NULL;

    return novo;
}

static NO *rotacao_direita(AVL *avl, NO *a) {
    NO *b = a->esq;
    NO *t2 = b->dir;

    b->dir = a;
    a->esq = t2;

    atualizar_altura(a);
    atualizar_altura(b);

    avl->metricas.rotacoes++;
    return b;
}

static NO *rotacao_esquerda(AVL *avl, NO *a) {
    NO *b = a->dir;
    NO *t2 = b->esq;

    b->esq = a;
    a->dir = t2;

    atualizar_altura(a);
    atualizar_altura(b);

    avl->metricas.rotacoes++;
    return b;
}

/* Esquerda/direita: primeiro gira o filho esquerdo para a esquerda.
   São duas rotações elementares, e as duas são contadas. */
static NO *rotacao_esquerda_direita(AVL *avl, NO *a) {
    a->esq = rotacao_esquerda(avl, a->esq);
    return rotacao_direita(avl, a);
}

/* Direita/esquerda: primeiro gira o filho direito para a direita. */
static NO *rotacao_direita_esquerda(AVL *avl, NO *a) {
    a->dir = rotacao_direita(avl, a->dir);
    return rotacao_esquerda(avl, a);
}

static NO *rebalancear(AVL *avl, NO *a) {
    int fb_a;

    if (a == NULL)
        return NULL;

    atualizar_altura(a);
    fb_a = fator_balanceamento(a);

    if (fb_a == 2) {
        // sinais compatíveis -> rotação simples; diferentes -> dupla
        if (fator_balanceamento(a->esq) >= 0)
            return rotacao_direita(avl, a);

        return rotacao_esquerda_direita(avl, a);
    }

    if (fb_a == -2) {
        if (fator_balanceamento(a->dir) <= 0)
            return rotacao_esquerda(avl, a);

        return rotacao_direita_esquerda(avl, a);
    }

    return a;
}

/* 'criou' indica se um nó novo foi criado: só então a altura pode ter
   mudado e o caminho de volta precisa ser rebalanceado. Chave repetida só
   acrescenta o offset. 'erro' indica falta de memória. */
static NO *inserir_no(AVL *avl, NO *raiz, const CHAVE *chave, off_t offset,
                      bool *criou, bool *erro) {
    int c;

    if (raiz == NULL) {
        NO *novo = no_criar(chave, offset);
        *criou = novo != NULL;
        *erro = novo == NULL;
        return novo;
    }

    c = compara(&avl->metricas.comparacoes_insercao, chave, &raiz->chave);
    if (c < 0)
        raiz->esq = inserir_no(avl, raiz->esq, chave, offset, criou, erro);
    else if (c > 0)
        raiz->dir = inserir_no(avl, raiz->dir, chave, offset, criou, erro);
    else {
        *criou = false;
        *erro = !offsets_adicionar(&raiz->offsets, offset);
        return raiz;
    }

    if (!*criou)
        return raiz;

    return rebalancear(avl, raiz);
}

static const OFFSETS *buscar_no(AVL *avl, const NO *raiz, const CHAVE *chave) {
    int c;

    if (raiz == NULL)
        return NULL;

    c = compara(&avl->metricas.comparacoes_busca, chave, &raiz->chave);
    if (c == 0)
        return &raiz->offsets;

    if (c < 0)
        return buscar_no(avl, raiz->esq, chave);

    return buscar_no(avl, raiz->dir, chave);
}

static void apagar_no(NO *raiz) {
    if (raiz == NULL)
        return;

    apagar_no(raiz->esq);
    apagar_no(raiz->dir);
    chave_liberar(&raiz->chave);
    offsets_liberar(&raiz->offsets);
    free(raiz);
}

AVL *avl_criar(void) {
    AVL *avl = (AVL *) calloc(1, sizeof(AVL)); // raiz NULL, contadores em 0
    return avl;
}

void avl_apagar(AVL **avl) {
    if (avl == NULL || *avl == NULL)
        return;

    apagar_no((*avl)->raiz);
    free(*avl);
    *avl = NULL;
}

bool avl_inserir(AVL *avl, const CHAVE *chave, off_t offset) {
    bool criou = false;
    bool erro = false;

    if (avl == NULL || chave == NULL)
        return false;

    avl->raiz = inserir_no(avl, avl->raiz, chave, offset, &criou, &erro);

    if (criou)
        avl->quantidade_chaves++;

    return !erro;
}

const OFFSETS *avl_buscar(AVL *avl, const CHAVE *chave) {
    if (avl == NULL || chave == NULL)
        return NULL;

    return buscar_no(avl, avl->raiz, chave);
}

int avl_altura(const AVL *avl) {
    return avl == NULL ? 0 : altura_no(avl->raiz);
}

long avl_quantidade_chaves(const AVL *avl) {
    return avl == NULL ? 0 : avl->quantidade_chaves;
}

METRICAS avl_metricas(const AVL *avl) {
    METRICAS vazio = {0, 0, 0, 0};
    return avl == NULL ? vazio : avl->metricas;
}

/* Confere a subárvore: chaves entre 'menor' e 'maior' (exclusivos, NULL =
   sem limite), altura guardada igual à recalculada e |FB| <= 1.
   Retorna a altura recalculada, ou -1 se algo estiver errado. */
static int verificar_no(const NO *raiz, const CHAVE *menor, const CHAVE *maior, long *contados) {
    int he, hd;

    if (raiz == NULL)
        return 0;

    if ((menor != NULL && chave_comparar(&raiz->chave, menor) <= 0) ||
        (maior != NULL && chave_comparar(&raiz->chave, maior) >= 0) ||
        raiz->offsets.quantidade < 1)
        return -1;

    he = verificar_no(raiz->esq, menor, &raiz->chave, contados);
    hd = verificar_no(raiz->dir, &raiz->chave, maior, contados);
    if (he < 0 || hd < 0 || he - hd > 1 || hd - he > 1 || raiz->altura != 1 + maximo(he, hd))
        return -1;

    (*contados)++;
    return raiz->altura;
}

bool avl_verificar(const AVL *avl) {
    long contados = 0;

    if (avl == NULL)
        return false;

    return verificar_no(avl->raiz, NULL, NULL, &contados) >= 0 &&
           contados == avl->quantidade_chaves;
}

static bool salvar_no(const NO *raiz, FILE *arquivo) {
    uint8_t flags;

    if (raiz == NULL)
        return true;

    flags = (raiz->esq != NULL ? TEM_ESQ : 0) | (raiz->dir != NULL ? TEM_DIR : 0);
    return bin_escreve_byte(arquivo, flags) &&
           bin_escreve_int32(arquivo, raiz->altura) &&
           chave_salvar(arquivo, &raiz->chave) &&
           offsets_salvar(arquivo, &raiz->offsets) &&
           salvar_no(raiz->esq, arquivo) &&
           salvar_no(raiz->dir, arquivo);
}

bool avl_salvar(const AVL *avl, FILE *arquivo) {
    if (avl == NULL || arquivo == NULL)
        return false;

    return salvar_no(avl->raiz, arquivo);
}

/* Lê um nó e, conforme as flags, as subárvores esquerda e direita (mesma
   ordem da gravação). 'restantes' conta os nós que o cabeçalho ainda
   permite ler. Em caso de erro, o que já foi lido continua ligado ao nó
   devolvido, para ser liberado por quem chamou. */
static NO *carregar_no(FILE *arquivo, TipoColuna tipo, long *restantes, bool *erro) {
    NO *no;
    uint8_t flags;
    int32_t altura;

    if (*restantes == 0 || !bin_le_byte(arquivo, &flags) || flags > (TEM_ESQ | TEM_DIR) ||
        !bin_le_int32(arquivo, &altura) || altura < 1) {
        *erro = true;
        return NULL;
    }
    no = (NO *) malloc(sizeof(NO));
    if (no == NULL) {
        *erro = true;
        return NULL;
    }
    offsets_iniciar(&no->offsets);
    no->esq = NULL;
    no->dir = NULL;
    if (!chave_carregar(arquivo, tipo, &no->chave)) {
        free(no);
        *erro = true;
        return NULL;
    }
    if (!offsets_carregar(arquivo, &no->offsets)) {
        chave_liberar(&no->chave);
        free(no);
        *erro = true;
        return NULL;
    }
    no->altura = altura;
    (*restantes)--;

    if (flags & TEM_ESQ)
        no->esq = carregar_no(arquivo, tipo, restantes, erro);
    if (!*erro && (flags & TEM_DIR))
        no->dir = carregar_no(arquivo, tipo, restantes, erro);

    return no;
}

AVL *avl_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves) {
    AVL *avl;
    long restantes = quantidade_chaves;
    bool erro = false;

    if (arquivo == NULL || quantidade_chaves < 0)
        return NULL;

    avl = avl_criar();
    if (avl == NULL || quantidade_chaves == 0)
        return avl;

    avl->raiz = carregar_no(arquivo, tipo, &restantes, &erro);
    avl->quantidade_chaves = quantidade_chaves - restantes;
    if (erro || restantes != 0) {
        avl_apagar(&avl);
        return NULL;
    }
    return avl;
}
