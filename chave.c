#include "chave.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Maior número aceito numa consulta, em caracteres
#define MAX_NUMERO 64

bool chave_de_item(const ITEM *item, const char *coluna, TipoColuna tipo, CHAVE *chave) {
    bool ok = false;

    if (item == NULL || coluna == NULL || chave == NULL) {
        return false;
    }
    chave->tipo = tipo;
    switch (tipo) {
        case COLUNA_INT:
            chave->valor.inteiro = (long long)item_get_numero(item, coluna, &ok);
            break;
        case COLUNA_REAL:
            chave->valor.real = item_get_numero(item, coluna, &ok);
            break;
        case COLUNA_BOOL:
            chave->valor.booleano = item_get_bool(item, coluna, &ok);
            break;
        case COLUNA_TEXTO:
            chave->valor.texto = item_get_texto(item, coluna);
            ok = chave->valor.texto != NULL;
            break;
    }
    return ok;
}

/* Lê um número de uma consulta. Aceita o formato com ponto ("-8.09") e,
   se houver vírgula, o formato brasileiro do CSV de imóveis ("1.896,62"):
   nesse caso o ponto separa milhares e a vírgula, os decimais. */
static bool le_numero(const char *texto, double *valor) {
    char numero[MAX_NUMERO];
    char *fim;
    bool brasileiro = strchr(texto, ',') != NULL;
    size_t n = 0;

    for (; *texto != '\0'; texto++) {
        if (brasileiro && *texto == '.') {
            continue;
        }
        if (n == MAX_NUMERO - 1) {
            return false;
        }
        numero[n++] = (brasileiro && *texto == ',') ? '.' : *texto;
    }
    numero[n] = '\0';

    *valor = strtod(numero, &fim);
    return fim != numero && *fim == '\0' && isfinite(*valor);
}

bool chave_de_texto(const char *texto, TipoColuna tipo, CHAVE *chave) {
    double v;

    if (texto == NULL || chave == NULL) {
        return false;
    }
    chave->tipo = tipo;
    switch (tipo) {
        case COLUNA_INT:
            // aceita "2028" e também "2028.0"
            // (limite um pouco abaixo de LLONG_MAX, que não é exato em double)
            if (!le_numero(texto, &v) || v < -9e18 || v > 9e18 || v != floor(v)) {
                return false;
            }
            chave->valor.inteiro = (long long)v;
            return true;
        case COLUNA_REAL:
            return le_numero(texto, &chave->valor.real);
        case COLUNA_BOOL:
            if (strcmp(texto, "True") == 0 || strcmp(texto, "true") == 0) {
                chave->valor.booleano = true;
                return true;
            }
            if (strcmp(texto, "False") == 0 || strcmp(texto, "false") == 0) {
                chave->valor.booleano = false;
                return true;
            }
            return false;
        case COLUNA_TEXTO:
            chave->valor.texto = texto;
            return texto[0] != '\0';
    }
    return false;
}

int chave_comparar(const CHAVE *a, const CHAVE *b) {
    switch (a->tipo) {
        case COLUNA_INT:
            return (a->valor.inteiro > b->valor.inteiro) - (a->valor.inteiro < b->valor.inteiro);
        case COLUNA_REAL:
            return (a->valor.real > b->valor.real) - (a->valor.real < b->valor.real);
        case COLUNA_BOOL:
            return (int)a->valor.booleano - (int)b->valor.booleano; // false < true
        case COLUNA_TEXTO:
            // igualdade exata, byte a byte (sem ignorar maiúsculas ou acentos)
            return strcmp(a->valor.texto, b->valor.texto);
    }
    return 0;
}

bool chave_copiar(const CHAVE *origem, CHAVE *destino) {
    *destino = *origem;
    if (origem->tipo == COLUNA_TEXTO) {
        char *copia = malloc(strlen(origem->valor.texto) + 1);
        if (copia == NULL) {
            return false;
        }
        destino->valor.texto = strcpy(copia, origem->valor.texto);
    }
    return true;
}

void chave_liberar(CHAVE *chave) {
    if (chave != NULL && chave->tipo == COLUNA_TEXTO) {
        free((char *)chave->valor.texto);
        chave->valor.texto = NULL;
    }
}

void chave_imprimir(const CHAVE *chave) {
    if (chave == NULL) {
        return;
    }
    switch (chave->tipo) {
        case COLUNA_INT: printf("%lld", chave->valor.inteiro); break;
        case COLUNA_REAL: printf("%.17g", chave->valor.real); break;
        case COLUNA_BOOL: printf("%s", chave->valor.booleano ? "true" : "false"); break;
        case COLUNA_TEXTO: printf("%s", chave->valor.texto); break;
    }
}
