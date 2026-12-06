#include "rubro_negra.h"
#include "binario.h"
#include <stdlib.h>

// Flags gravadas antes de cada nó no arquivo de índice
#define TEM_ESQ 1
#define TEM_DIR 2

/* A cor fica no nó e representa a ligação que chega do pai a ele
   (vermelho(h->esq) = a ligação de h ao filho esquerdo é vermelha).
   Filhos nulos são considerados pretos. */
typedef enum { PRETO, VERMELHO } Cor;

typedef struct no_ NO;

struct no_ {
    CHAVE chave;
    OFFSETS offsets;
    Cor cor;
    NO *esq;
    NO *dir;
};

struct rubro_negra_ {
    NO *raiz;
    long quantidade_chaves;
    METRICAS metricas;
};

// Toda comparação de chaves passa por aqui para ser contada
static int compara(long long *contador, const CHAVE *a, const CHAVE *b) {
    (*contador)++;
    return chave_comparar(a, b);
}

static bool vermelho(const NO *no) {
    return no != NULL && no->cor == VERMELHO;
}

// Toda troca de cor passa por aqui: só conta se a cor mudou de fato
static void muda_cor(RUBRO_NEGRA *arvore, NO *no, Cor cor) {
    if (no->cor != cor) {
        no->cor = cor;
        arvore->metricas.recoloracoes++;
    }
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
    novo->cor = VERMELHO; // todo nó novo entra com ligação vermelha
    novo->esq = NULL;
    novo->dir = NULL;
    return novo;
}

/* Rotação à esquerda: a ligação vermelha à direita passa para a esquerda.
   O novo topo recebe a cor do antigo topo; o antigo topo fica vermelho. */
static NO *rot_esq(RUBRO_NEGRA *arvore, NO *h) {
    NO *x = h->dir;

    h->dir = x->esq;
    x->esq = h;
    muda_cor(arvore, x, h->cor);
    muda_cor(arvore, h, VERMELHO);
    arvore->metricas.rotacoes++;
    return x;
}

/* Rotação à direita: desfaz duas ligações vermelhas seguidas à esquerda. */
static NO *rot_dir(RUBRO_NEGRA *arvore, NO *h) {
    NO *x = h->esq;

    h->esq = x->dir;
    x->dir = h;
    muda_cor(arvore, x, h->cor);
    muda_cor(arvore, h, VERMELHO);
    arvore->metricas.rotacoes++;
    return x;
}

static Cor oposta(Cor cor) {
    return cor == VERMELHO ? PRETO : VERMELHO;
}

/* Inversão de cores: os dois filhos vermelhos ficam pretos e a ligação de
   entrada fica vermelha (pode propagar o vermelho para o pai). */
static void inverte(RUBRO_NEGRA *arvore, NO *h) {
    muda_cor(arvore, h, oposta(h->cor));
    muda_cor(arvore, h->esq, oposta(h->esq->cor));
    muda_cor(arvore, h->dir, oposta(h->dir->cor));
}

/* Ajuste na volta da recursão. A ordem dos testes é importante:
   1. vermelha à direita, mas não à esquerda -> rotEsq
   2. duas vermelhas consecutivas à esquerda -> rotDir
   3. filhos esquerdo e direito vermelhos    -> inverte */
static NO *ajustar_insercao(RUBRO_NEGRA *arvore, NO *h) {
    if (vermelho(h->dir) && !vermelho(h->esq)) {
        h = rot_esq(arvore, h);
    }
    if (vermelho(h->esq) && vermelho(h->esq->esq)) {
        h = rot_dir(arvore, h);
    }
    if (vermelho(h->esq) && vermelho(h->dir)) {
        inverte(arvore, h);
    }
    return h;
}

/* 'erro' indica falta de memória. Chave repetida só acrescenta o offset;
   a árvore não muda, então os ajustes na volta não encontram nada a fazer. */
static NO *inserir_no(RUBRO_NEGRA *arvore, NO *h, const CHAVE *chave, off_t offset,
                      bool *criou, bool *erro) {
    int c;

    if (h == NULL) {
        NO *novo = no_criar(chave, offset);
        *criou = novo != NULL;
        *erro = novo == NULL;
        return novo;
    }

    c = compara(&arvore->metricas.comparacoes_insercao, chave, &h->chave);
    if (c < 0) {
        h->esq = inserir_no(arvore, h->esq, chave, offset, criou, erro);
    } else if (c > 0) {
        h->dir = inserir_no(arvore, h->dir, chave, offset, criou, erro);
    } else {
        *criou = false;
        *erro = !offsets_adicionar(&h->offsets, offset);
        return h; // chave já existente
    }

    return ajustar_insercao(arvore, h);
}

static const OFFSETS *buscar_no(RUBRO_NEGRA *arvore, const NO *h, const CHAVE *chave) {
    int c;

    if (h == NULL) {
        return NULL;
    }
    c = compara(&arvore->metricas.comparacoes_busca, chave, &h->chave);
    if (c == 0) {
        return &h->offsets;
    }
    if (c < 0) {
        return buscar_no(arvore, h->esq, chave);
    }
    return buscar_no(arvore, h->dir, chave);
}

static void apagar_no(NO *h) {
    if (h == NULL) {
        return;
    }
    apagar_no(h->esq);
    apagar_no(h->dir);
    chave_liberar(&h->chave);
    offsets_liberar(&h->offsets);
    free(h);
}

static int altura_no(const NO *h) {
    int he, hd;

    if (h == NULL) {
        return 0;
    }
    he = altura_no(h->esq);
    hd = altura_no(h->dir);
    return 1 + (he > hd ? he : hd);
}

RUBRO_NEGRA *rubro_negra_criar(void) {
    RUBRO_NEGRA *arvore = calloc(1, sizeof(RUBRO_NEGRA)); // raiz NULL, contadores em 0
    return arvore;
}

void rubro_negra_apagar(RUBRO_NEGRA **arvore) {
    if (arvore == NULL || *arvore == NULL) {
        return;
    }
    apagar_no((*arvore)->raiz);
    free(*arvore);
    *arvore = NULL;
}

bool rubro_negra_inserir(RUBRO_NEGRA *arvore, const CHAVE *chave, off_t offset) {
    bool criou = false;
    bool erro = false;

    if (arvore == NULL || chave == NULL) {
        return false;
    }
    arvore->raiz = inserir_no(arvore, arvore->raiz, chave, offset, &criou, &erro);
    if (arvore->raiz != NULL) {
        muda_cor(arvore, arvore->raiz, PRETO); // a raiz termina sempre preta
    }
    if (criou) {
        arvore->quantidade_chaves++;
    }
    return !erro;
}

const OFFSETS *rubro_negra_buscar(RUBRO_NEGRA *arvore, const CHAVE *chave) {
    if (arvore == NULL || chave == NULL) {
        return NULL;
    }
    return buscar_no(arvore, arvore->raiz, chave);
}

int rubro_negra_altura(const RUBRO_NEGRA *arvore) {
    return arvore == NULL ? 0 : altura_no(arvore->raiz);
}

long rubro_negra_quantidade_chaves(const RUBRO_NEGRA *arvore) {
    return arvore == NULL ? 0 : arvore->quantidade_chaves;
}

METRICAS rubro_negra_metricas(const RUBRO_NEGRA *arvore) {
    METRICAS vazio = {0, 0, 0, 0};
    return arvore == NULL ? vazio : arvore->metricas;
}

/* Confere a subárvore: chaves entre 'menor' e 'maior' (exclusivos, NULL =
   sem limite), nenhuma vermelha à direita, nenhuma vermelha seguida de
   vermelha à esquerda. Retorna a distância negra até um filho nulo, ou -1
   se algo estiver errado (inclusive distâncias negras diferentes). */
static int verificar_no(const NO *h, const CHAVE *menor, const CHAVE *maior, long *contados) {
    int pe, pd;

    if (h == NULL) {
        return 0;
    }
    if ((menor != NULL && chave_comparar(&h->chave, menor) <= 0) ||
        (maior != NULL && chave_comparar(&h->chave, maior) >= 0) ||
        h->offsets.quantidade < 1 ||
        vermelho(h->dir) ||
        (vermelho(h) && vermelho(h->esq))) {
        return -1;
    }
    pe = verificar_no(h->esq, menor, &h->chave, contados);
    pd = verificar_no(h->dir, &h->chave, maior, contados);
    if (pe < 0 || pd < 0 || pe != pd) {
        return -1;
    }
    (*contados)++;
    return pe + (h->cor == PRETO ? 1 : 0);
}

bool rubro_negra_verificar(const RUBRO_NEGRA *arvore) {
    long contados = 0;

    if (arvore == NULL || vermelho(arvore->raiz)) {
        return false;
    }
    return verificar_no(arvore->raiz, NULL, NULL, &contados) >= 0 &&
           contados == arvore->quantidade_chaves;
}

static bool salvar_no(const NO *h, FILE *arquivo) {
    uint8_t flags;

    if (h == NULL) {
        return true;
    }
    flags = (h->esq != NULL ? TEM_ESQ : 0) | (h->dir != NULL ? TEM_DIR : 0);
    return bin_escreve_byte(arquivo, flags) &&
           bin_escreve_byte(arquivo, h->cor == VERMELHO ? 1 : 0) &&
           chave_salvar(arquivo, &h->chave) &&
           offsets_salvar(arquivo, &h->offsets) &&
           salvar_no(h->esq, arquivo) &&
           salvar_no(h->dir, arquivo);
}

bool rubro_negra_salvar(const RUBRO_NEGRA *arvore, FILE *arquivo) {
    if (arvore == NULL || arquivo == NULL) {
        return false;
    }
    return salvar_no(arvore->raiz, arquivo);
}

/* Lê um nó e, conforme as flags, as subárvores esquerda e direita (mesma
   ordem da gravação). 'restantes' conta os nós que o cabeçalho ainda
   permite ler. Em caso de erro, o que já foi lido continua ligado ao nó
   devolvido, para ser liberado por quem chamou. */
static NO *carregar_no(FILE *arquivo, TipoColuna tipo, long *restantes, bool *erro) {
    NO *h;
    uint8_t flags, cor;

    if (*restantes == 0 || !bin_le_byte(arquivo, &flags) || flags > (TEM_ESQ | TEM_DIR) ||
        !bin_le_byte(arquivo, &cor) || cor > 1) {
        *erro = true;
        return NULL;
    }
    h = malloc(sizeof(NO));
    if (h == NULL) {
        *erro = true;
        return NULL;
    }
    offsets_iniciar(&h->offsets);
    h->esq = NULL;
    h->dir = NULL;
    if (!chave_carregar(arquivo, tipo, &h->chave)) {
        free(h);
        *erro = true;
        return NULL;
    }
    if (!offsets_carregar(arquivo, &h->offsets)) {
        chave_liberar(&h->chave);
        free(h);
        *erro = true;
        return NULL;
    }
    h->cor = cor == 1 ? VERMELHO : PRETO;
    (*restantes)--;

    if (flags & TEM_ESQ) {
        h->esq = carregar_no(arquivo, tipo, restantes, erro);
    }
    if (!*erro && (flags & TEM_DIR)) {
        h->dir = carregar_no(arquivo, tipo, restantes, erro);
    }
    return h;
}

RUBRO_NEGRA *rubro_negra_carregar(FILE *arquivo, TipoColuna tipo, long quantidade_chaves) {
    RUBRO_NEGRA *arvore;
    long restantes = quantidade_chaves;
    bool erro = false;

    if (arquivo == NULL || quantidade_chaves < 0) {
        return NULL;
    }
    arvore = rubro_negra_criar();
    if (arvore == NULL || quantidade_chaves == 0) {
        return arvore;
    }
    arvore->raiz = carregar_no(arquivo, tipo, &restantes, &erro);
    arvore->quantidade_chaves = quantidade_chaves - restantes;
    if (erro || restantes != 0) {
        rubro_negra_apagar(&arvore);
        return NULL;
    }
    return arvore;
}
