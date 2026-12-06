#include "offsets.h"
#include <stdlib.h>

// Capacidade inicial: a maioria das chaves aparece poucas vezes
#define CAPACIDADE_INICIAL 4

void offsets_iniciar(OFFSETS *offsets) {
    if (offsets != NULL) {
        offsets->valores = NULL;
        offsets->quantidade = 0;
        offsets->capacidade = 0;
    }
}

bool offsets_adicionar(OFFSETS *offsets, off_t offset) {
    if (offsets == NULL) {
        return false;
    }
    if (offsets->quantidade == offsets->capacidade) {
        long nova = offsets->capacidade ? offsets->capacidade * 2 : CAPACIDADE_INICIAL;
        off_t *novo = realloc(offsets->valores, nova * sizeof(off_t));
        if (novo == NULL) {
            return false;
        }
        offsets->valores = novo;
        offsets->capacidade = nova;
    }
    offsets->valores[offsets->quantidade++] = offset;
    return true;
}

void offsets_liberar(OFFSETS *offsets) {
    if (offsets != NULL) {
        free(offsets->valores);
        offsets_iniciar(offsets);
    }
}
