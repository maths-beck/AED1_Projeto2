#ifndef BINARIO_H
#define BINARIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Leitura e escrita de valores no arquivo de índice, em binário.
   Os inteiros têm tamanho fixo (int32_t, int64_t) e ficam na ordem de bytes
   da máquina (little-endian no x86-64). Todas retornam false em caso de erro
   ou de fim de arquivo inesperado. */

bool bin_escreve_byte(FILE *arquivo, uint8_t valor);
bool bin_le_byte(FILE *arquivo, uint8_t *valor);

bool bin_escreve_int32(FILE *arquivo, int32_t valor);
bool bin_le_int32(FILE *arquivo, int32_t *valor);

bool bin_escreve_int64(FILE *arquivo, int64_t valor);
bool bin_le_int64(FILE *arquivo, int64_t *valor);

bool bin_escreve_double(FILE *arquivo, double valor);
bool bin_le_double(FILE *arquivo, double *valor);

// Texto: tamanho (int32) seguido dos bytes, sem o '\0'
bool bin_escreve_texto(FILE *arquivo, const char *texto);

// Lê um texto para um buffer de 'tamanho' bytes (falha se não couber)
bool bin_le_texto_em(FILE *arquivo, char *destino, size_t tamanho);

// Lê um texto para memória alocada com malloc. Retorna NULL em caso de erro
char *bin_le_texto(FILE *arquivo);

#endif
