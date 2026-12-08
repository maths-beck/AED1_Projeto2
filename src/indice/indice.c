#include "indice.h"
#include "abb.h"
#include "avl.h"
#include "rubro_negra.h"

#include <stdlib.h>

// Cada árvore concreta é acessada por meio destas operações:
// quem usa o índice não precisa conhecer a implementação interna.

struct Indice {
    TipoArvore tipo;
    void *dados;
    bool (*inserir)(void *dados, const CHAVE *chave, off_t offset);
    const OFFSETS *(*buscar)(void *dados, const CHAVE *chave);
    int (*altura)(const void *dados);
    long (*quantidade_chaves)(const void *dados);
    METRICAS (*metricas)(const void *dados);
    bool (*verificar)(const void *dados);
    bool (*salvar)(const void *dados, FILE *arquivo);
    void (*destruir)(void *dados);
};

// Adaptadores para ABB
static bool abb_inserir_adapter(void *dados, const CHAVE *chave, off_t offset) {
    return abb_inserir((ABB *)dados, chave, offset);
}
static const OFFSETS *abb_buscar_adapter(void *dados, const CHAVE *chave) {
    return abb_buscar((ABB *)dados, chave);
}
static int abb_altura_adapter(const void *dados) {
    return abb_altura((const ABB *)dados);
}
static long abb_quantidade_chaves_adapter(const void *dados) {
    return abb_quantidade_chaves((const ABB *)dados);
}
static METRICAS abb_metricas_adapter(const void *dados) {
    return abb_metricas((const ABB *)dados);
}
static bool abb_verificar_adapter(const void *dados) {
    return abb_verificar((const ABB *)dados);
}
static bool abb_salvar_adapter(const void *dados, FILE *arquivo) {
    return abb_salvar((const ABB *)dados, arquivo);
}
static void abb_destruir_adapter(void *dados) {
    ABB *abb = (ABB *)dados;
    // abb_apagar espera um ponteiro duplo (ABB **), então passamos o endereço
    abb_apagar(&abb);
}

// Adaptadores para AVL
static bool avl_inserir_adapter(void *dados, const CHAVE *chave, off_t offset) {
    return avl_inserir((AVL *)dados, chave, offset);
}
static const OFFSETS *avl_buscar_adapter(void *dados, const CHAVE *chave) {
    return avl_buscar((AVL *)dados, chave);
}
static int avl_altura_adapter(const void *dados) {
    return avl_altura((const AVL *)dados);
}
static long avl_quantidade_chaves_adapter(const void *dados) {
    return avl_quantidade_chaves((const AVL *)dados);
}
static METRICAS avl_metricas_adapter(const void *dados) {
    return avl_metricas((const AVL *)dados);
}
static bool avl_verificar_adapter(const void *dados) {
    return avl_verificar((const AVL *)dados);
}
static bool avl_salvar_adapter(const void *dados, FILE *arquivo) {
    return avl_salvar((const AVL *)dados, arquivo);
}
static void avl_destruir_adapter(void *dados) {
    AVL *avl = (AVL *)dados;
    avl_apagar(&avl);
}

// Adaptadores para rubro-negra
static bool rubro_negra_inserir_adapter(void *dados, const CHAVE *chave, off_t offset) {
    return rubro_negra_inserir((RUBRO_NEGRA *)dados, chave, offset);
}
static const OFFSETS *rubro_negra_buscar_adapter(void *dados, const CHAVE *chave) {
    return rubro_negra_buscar((RUBRO_NEGRA *)dados, chave);
}
static int rubro_negra_altura_adapter(const void *dados) {
    return rubro_negra_altura((const RUBRO_NEGRA *)dados);
}
static long rubro_negra_quantidade_chaves_adapter(const void *dados) {
    return rubro_negra_quantidade_chaves((const RUBRO_NEGRA *)dados);
}
static METRICAS rubro_negra_metricas_adapter(const void *dados) {
    return rubro_negra_metricas((const RUBRO_NEGRA *)dados);
}
static bool rubro_negra_verificar_adapter(const void *dados) {
    return rubro_negra_verificar((const RUBRO_NEGRA *)dados);
}
static bool rubro_negra_salvar_adapter(const void *dados, FILE *arquivo) {
    return rubro_negra_salvar((const RUBRO_NEGRA *)dados, arquivo);
}
static void rubro_negra_destruir_adapter(void *dados) {
    RUBRO_NEGRA *arvore = (RUBRO_NEGRA *)dados;
    rubro_negra_apagar(&arvore);
}

// Liga as operações da árvore escolhida. Retorna false se o tipo for inválido
static bool configurar_operacoes(Indice *indice, TipoArvore tipo) {
    indice->tipo = tipo;
    switch (tipo) {
        case ARVORE_ABB:
            indice->inserir = abb_inserir_adapter;
            indice->buscar = abb_buscar_adapter;
            indice->altura = abb_altura_adapter;
            indice->quantidade_chaves = abb_quantidade_chaves_adapter;
            indice->metricas = abb_metricas_adapter;
            indice->verificar = abb_verificar_adapter;
            indice->salvar = abb_salvar_adapter;
            indice->destruir = abb_destruir_adapter;
            return true;

        case ARVORE_AVL:
            indice->inserir = avl_inserir_adapter;
            indice->buscar = avl_buscar_adapter;
            indice->altura = avl_altura_adapter;
            indice->quantidade_chaves = avl_quantidade_chaves_adapter;
            indice->metricas = avl_metricas_adapter;
            indice->verificar = avl_verificar_adapter;
            indice->salvar = avl_salvar_adapter;
            indice->destruir = avl_destruir_adapter;
            return true;

        case ARVORE_RUBRO_NEGRA:
            indice->inserir = rubro_negra_inserir_adapter;
            indice->buscar = rubro_negra_buscar_adapter;
            indice->altura = rubro_negra_altura_adapter;
            indice->quantidade_chaves = rubro_negra_quantidade_chaves_adapter;
            indice->metricas = rubro_negra_metricas_adapter;
            indice->verificar = rubro_negra_verificar_adapter;
            indice->salvar = rubro_negra_salvar_adapter;
            indice->destruir = rubro_negra_destruir_adapter;
            return true;
    }
    return false;
}

// Criação do índice genérico (árvore vazia)
Indice *indice_criar(TipoArvore tipo) {
    Indice *indice = malloc(sizeof(Indice));
    if (indice == NULL) {
        return NULL;
    }
    if (!configurar_operacoes(indice, tipo)) {
        free(indice);
        return NULL;
    }

    switch (tipo) {
        case ARVORE_ABB: indice->dados = abb_criar(); break;
        case ARVORE_AVL: indice->dados = avl_criar(); break;
        case ARVORE_RUBRO_NEGRA: indice->dados = rubro_negra_criar(); break;
    }
    if (indice->dados == NULL) {
        free(indice);
        return NULL;
    }

    return indice;
}

// Criação a partir dos nós gravados por indice_salvar
Indice *indice_carregar(TipoArvore tipo, TipoColuna tipo_chave, long quantidade_chaves, FILE *arquivo) {
    Indice *indice = malloc(sizeof(Indice));
    if (indice == NULL) {
        return NULL;
    }
    if (!configurar_operacoes(indice, tipo)) {
        free(indice);
        return NULL;
    }

    switch (tipo) {
        case ARVORE_ABB: indice->dados = abb_carregar(arquivo, tipo_chave, quantidade_chaves); break;
        case ARVORE_AVL: indice->dados = avl_carregar(arquivo, tipo_chave, quantidade_chaves); break;
        case ARVORE_RUBRO_NEGRA: indice->dados = rubro_negra_carregar(arquivo, tipo_chave, quantidade_chaves); break;
    }
    if (indice->dados == NULL) {
        free(indice);
        return NULL;
    }

    return indice;
}

// Funções Polimórficas

bool indice_inserir(Indice *indice, const CHAVE *chave, off_t offset) {
    if (indice == NULL || chave == NULL) {
        return false;
    }
    return indice->inserir(indice->dados, chave, offset);
}

const OFFSETS *indice_buscar(Indice *indice, const CHAVE *chave) {
    if (indice == NULL || chave == NULL) {
        return NULL;
    }
    return indice->buscar(indice->dados, chave);
}

int indice_altura(const Indice *indice) {
    return indice != NULL ? indice->altura(indice->dados) : 0;
}

long indice_quantidade_chaves(const Indice *indice) {
    return indice != NULL ? indice->quantidade_chaves(indice->dados) : 0;
}

METRICAS indice_metricas(const Indice *indice) {
    METRICAS vazio = {0, 0, 0, 0};
    return indice != NULL ? indice->metricas(indice->dados) : vazio;
}

bool indice_verificar(const Indice *indice) {
    return indice != NULL && indice->verificar(indice->dados);
}

bool indice_salvar(const Indice *indice, FILE *arquivo) {
    return indice != NULL && arquivo != NULL && indice->salvar(indice->dados, arquivo);
}

TipoArvore indice_tipo(const Indice *indice) {
    return indice != NULL ? indice->tipo : ARVORE_ABB;
}

void indice_destruir(Indice *indice) {
    if (indice == NULL) {
        return;
    }
    if (indice->destruir != NULL && indice->dados != NULL) {
        indice->destruir(indice->dados);
    }
    free(indice);
}
