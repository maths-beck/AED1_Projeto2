#include "offsets.h"
#include "binario.h"
#include <stdlib.h>
#include <limits.h>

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

bool offsets_salvar(FILE *arquivo, const OFFSETS *offsets) {
    if (!bin_escreve_int64(arquivo, offsets->quantidade)) {
        return false;
    }
    for (long i = 0; i < offsets->quantidade; i++) {
        if (!bin_escreve_int64(arquivo, offsets->valores[i])) {
            return false;
        }
    }
    return true;
}

bool offsets_carregar(FILE *arquivo, OFFSETS *offsets) {
    int64_t quantidade, valor;

    offsets_iniciar(offsets);
    // todo nó guarda ao menos um offset
    if (!bin_le_int64(arquivo, &quantidade) || quantidade < 1 || quantidade > LONG_MAX / (long)sizeof(off_t)) {
        return false;
    }
    offsets->valores = malloc(quantidade * sizeof(off_t));
    if (offsets->valores == NULL) {
        return false;
    }
    offsets->capacidade = quantidade;
    for (long i = 0; i < quantidade; i++) {
        if (!bin_le_int64(arquivo, &valor) || valor <= 0) {
            offsets_liberar(offsets);
            return false;
        }
        offsets->valores[offsets->quantidade++] = valor;
    }
    return true;
}
