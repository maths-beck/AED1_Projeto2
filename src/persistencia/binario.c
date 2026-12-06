#include "binario.h"
#include <stdlib.h>
#include <string.h>

// Maior texto aceito na leitura: protege contra um tamanho corrompido
#define MAX_TEXTO (1 << 20)

bool bin_escreve_byte(FILE *arquivo, uint8_t valor) {
    return fwrite(&valor, sizeof(valor), 1, arquivo) == 1;
}

bool bin_le_byte(FILE *arquivo, uint8_t *valor) {
    return fread(valor, sizeof(*valor), 1, arquivo) == 1;
}

bool bin_escreve_int32(FILE *arquivo, int32_t valor) {
    return fwrite(&valor, sizeof(valor), 1, arquivo) == 1;
}

bool bin_le_int32(FILE *arquivo, int32_t *valor) {
    return fread(valor, sizeof(*valor), 1, arquivo) == 1;
}

bool bin_escreve_int64(FILE *arquivo, int64_t valor) {
    return fwrite(&valor, sizeof(valor), 1, arquivo) == 1;
}

bool bin_le_int64(FILE *arquivo, int64_t *valor) {
    return fread(valor, sizeof(*valor), 1, arquivo) == 1;
}

// O double é gravado byte a byte como está na memória: volta exatamente igual
bool bin_escreve_double(FILE *arquivo, double valor) {
    return fwrite(&valor, sizeof(valor), 1, arquivo) == 1;
}

bool bin_le_double(FILE *arquivo, double *valor) {
    return fread(valor, sizeof(*valor), 1, arquivo) == 1;
}

bool bin_escreve_texto(FILE *arquivo, const char *texto) {
    size_t tamanho = strlen(texto);

    if (tamanho > MAX_TEXTO || !bin_escreve_int32(arquivo, (int32_t)tamanho)) {
        return false;
    }
    return fwrite(texto, 1, tamanho, arquivo) == tamanho;
}

bool bin_le_texto_em(FILE *arquivo, char *destino, size_t tamanho) {
    int32_t n;

    if (!bin_le_int32(arquivo, &n) || n < 0 || (size_t)n >= tamanho) {
        return false;
    }
    if (fread(destino, 1, (size_t)n, arquivo) != (size_t)n) {
        return false;
    }
    destino[n] = '\0';
    return true;
}

char *bin_le_texto(FILE *arquivo) {
    int32_t n;
    char *texto;

    if (!bin_le_int32(arquivo, &n) || n < 0 || n > MAX_TEXTO) {
        return NULL;
    }
    texto = malloc((size_t)n + 1);
    if (texto == NULL) {
        return NULL;
    }
    if (fread(texto, 1, (size_t)n, arquivo) != (size_t)n) {
        free(texto);
        return NULL;
    }
    texto[n] = '\0';
    return texto;
}
