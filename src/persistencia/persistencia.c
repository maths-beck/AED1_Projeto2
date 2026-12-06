#define _POSIX_C_SOURCE 200809L // st_mtim
#include "persistencia.h"
#include "binario.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>

#define MAGICO "AED1IDX"   // 7 letras + '\0' = 8 bytes
#define MAGICO_FIM "FIMIDX" // 6 letras + '\0' + '\0' = 8 bytes
#define TAMANHO_MAGICO 8
#define VERSAO 1

// Buffer maior que o padrão do stdio: os nós são lidos e gravados campo a campo
#define TAMANHO_BUFFER (1 << 20)

static bool escreve_magico(FILE *arquivo, const char *magico) {
    char bytes[TAMANHO_MAGICO] = {0};

    memcpy(bytes, magico, strlen(magico)); // o resto fica em zero
    return fwrite(bytes, 1, TAMANHO_MAGICO, arquivo) == TAMANHO_MAGICO;
}

static bool confere_magico(FILE *arquivo, const char *magico) {
    char lidos[TAMANHO_MAGICO], esperado[TAMANHO_MAGICO] = {0};

    memcpy(esperado, magico, strlen(magico));
    return fread(lidos, 1, TAMANHO_MAGICO, arquivo) == TAMANHO_MAGICO &&
           memcmp(lidos, esperado, TAMANHO_MAGICO) == 0;
}

bool persistencia_criar_pastas(const char *caminho) {
    char pasta[PERSISTENCIA_MAX_NOME];

    if (caminho == NULL || strlen(caminho) >= sizeof(pasta)) {
        return false;
    }
    strcpy(pasta, caminho);
    // cria cada pasta do caminho, da mais externa para a mais interna
    // (a partir do segundo caractere, para não tratar a raiz "/" como pasta)
    for (char *barra = strchr(pasta + 1, '/'); barra != NULL; barra = strchr(barra + 1, '/')) {
        *barra = '\0';
        if (mkdir(pasta, 0755) != 0 && errno != EEXIST) {
            fprintf(stderr, "erro: nao foi possivel criar a pasta '%s'\n", pasta);
            return false;
        }
        *barra = '/';
    }
    return true;
}

bool persistencia_identificar_dados(const char *caminho, METADADOS_INDICE *meta) {
    struct stat info;

    if (caminho == NULL || meta == NULL || stat(caminho, &info) != 0) {
        return false;
    }
    strncpy(meta->arquivo_dados, caminho, sizeof(meta->arquivo_dados) - 1);
    meta->arquivo_dados[sizeof(meta->arquivo_dados) - 1] = '\0';
    meta->tamanho_dados = info.st_size;
    meta->modificacao_segundos = info.st_mtim.tv_sec;
    meta->modificacao_nanos = info.st_mtim.tv_nsec;
    return true;
}

static bool escreve_cabecalho(FILE *arquivo, const METADADOS_INDICE *meta) {
    return escreve_magico(arquivo, MAGICO) &&
           bin_escreve_int32(arquivo, VERSAO) &&
           bin_escreve_byte(arquivo, (uint8_t)meta->arvore) &&
           bin_escreve_byte(arquivo, (uint8_t)meta->tipo_chave) &&
           bin_escreve_texto(arquivo, meta->reader) &&
           bin_escreve_texto(arquivo, meta->coluna) &&
           bin_escreve_texto(arquivo, meta->arquivo_dados) &&
           bin_escreve_int64(arquivo, meta->tamanho_dados) &&
           bin_escreve_int64(arquivo, meta->modificacao_segundos) &&
           bin_escreve_int64(arquivo, meta->modificacao_nanos) &&
           bin_escreve_texto(arquivo, meta->cabecalho) &&
           bin_escreve_int64(arquivo, meta->limite) &&
           bin_escreve_int64(arquivo, meta->registros_lidos) &&
           bin_escreve_int64(arquivo, meta->registros_indexados) &&
           bin_escreve_int64(arquivo, meta->quantidade_chaves) &&
           bin_escreve_int32(arquivo, meta->altura);
}

bool persistencia_salvar(const char *caminho, METADADOS_INDICE *meta, const Indice *indice) {
    FILE *arquivo;
    bool ok;

    if (caminho == NULL || meta == NULL || indice == NULL) {
        return false;
    }
    meta->arvore = indice_tipo(indice);
    meta->quantidade_chaves = indice_quantidade_chaves(indice);
    meta->altura = indice_altura(indice);

    if (!persistencia_criar_pastas(caminho)) {
        return false;
    }
    arquivo = fopen(caminho, "wb");
    if (arquivo == NULL) {
        fprintf(stderr, "erro: nao foi possivel criar o indice '%s'\n", caminho);
        return false;
    }
    setvbuf(arquivo, NULL, _IOFBF, TAMANHO_BUFFER);

    ok = escreve_cabecalho(arquivo, meta) &&
         indice_salvar(indice, arquivo) &&
         escreve_magico(arquivo, MAGICO_FIM);
    if (fclose(arquivo) != 0) {
        ok = false;
    }
    if (!ok) {
        fprintf(stderr, "erro: falha ao gravar o indice '%s'\n", caminho);
        remove(caminho); // não deixa um índice pela metade
    }
    return ok;
}

static bool le_cabecalho(FILE *arquivo, METADADOS_INDICE *meta) {
    int32_t versao, altura;
    uint8_t arvore, tipo_chave;
    int64_t tamanho, segundos, nanos, limite, lidos, indexados, chaves;

    if (!confere_magico(arquivo, MAGICO) || !bin_le_int32(arquivo, &versao) || versao != VERSAO) {
        return false;
    }
    if (!bin_le_byte(arquivo, &arvore) || arvore > ARVORE_RUBRO_NEGRA ||
        !bin_le_byte(arquivo, &tipo_chave) || tipo_chave > COLUNA_TEXTO ||
        !bin_le_texto_em(arquivo, meta->reader, sizeof(meta->reader)) ||
        !bin_le_texto_em(arquivo, meta->coluna, sizeof(meta->coluna)) ||
        !bin_le_texto_em(arquivo, meta->arquivo_dados, sizeof(meta->arquivo_dados)) ||
        !bin_le_int64(arquivo, &tamanho) ||
        !bin_le_int64(arquivo, &segundos) ||
        !bin_le_int64(arquivo, &nanos) ||
        !bin_le_texto_em(arquivo, meta->cabecalho, sizeof(meta->cabecalho)) ||
        !bin_le_int64(arquivo, &limite) ||
        !bin_le_int64(arquivo, &lidos) ||
        !bin_le_int64(arquivo, &indexados) ||
        !bin_le_int64(arquivo, &chaves) || chaves < 0 || chaves > indexados ||
        !bin_le_int32(arquivo, &altura) || altura < 0 || altura > chaves) {
        return false;
    }
    meta->arvore = (TipoArvore)arvore;
    meta->tipo_chave = (TipoColuna)tipo_chave;
    meta->tamanho_dados = tamanho;
    meta->modificacao_segundos = segundos;
    meta->modificacao_nanos = nanos;
    meta->limite = limite;
    meta->registros_lidos = lidos;
    meta->registros_indexados = indexados;
    meta->quantidade_chaves = chaves;
    meta->altura = altura;
    return true;
}

Indice *persistencia_carregar(const char *caminho, METADADOS_INDICE *meta) {
    FILE *arquivo;
    Indice *indice = NULL;

    if (caminho == NULL || meta == NULL) {
        return NULL;
    }
    arquivo = fopen(caminho, "rb");
    if (arquivo == NULL) {
        fprintf(stderr, "erro: nao foi possivel abrir o indice '%s'\n", caminho);
        return NULL;
    }
    setvbuf(arquivo, NULL, _IOFBF, TAMANHO_BUFFER);

    if (!le_cabecalho(arquivo, meta)) {
        fprintf(stderr, "erro: '%s' nao e um arquivo de indice valido\n", caminho);
    } else {
        indice = indice_carregar(meta->arvore, meta->tipo_chave, (long)meta->quantidade_chaves, arquivo);
        // a árvore reconstruída precisa ter a altura do cabeçalho, e o
        // arquivo precisa terminar com o marcador de fim
        if (indice == NULL || indice_altura(indice) != meta->altura ||
            !confere_magico(arquivo, MAGICO_FIM) || fgetc(arquivo) != EOF) {
            fprintf(stderr, "erro: indice '%s' corrompido ou incompleto\n", caminho);
            indice_destruir(indice);
            indice = NULL;
        }
    }
    fclose(arquivo);
    return indice;
}

bool persistencia_compativel(const METADADOS_INDICE *meta, const READER *reader, const char *caminho_dados) {
    METADADOS_INDICE atual;

    if (meta == NULL || reader == NULL || caminho_dados == NULL) {
        return false;
    }
    if (strcmp(meta->reader, reader_nome(reader)) != 0) {
        fprintf(stderr, "erro: indice construido com --reader %s, nao %s\n", meta->reader, reader_nome(reader));
        return false;
    }
    if (strcmp(meta->cabecalho, reader_cabecalho(reader)) != 0) {
        fprintf(stderr, "erro: o cabecalho de '%s' difere do usado no indice\n", caminho_dados);
        return false;
    }
    if (!persistencia_identificar_dados(caminho_dados, &atual)) {
        fprintf(stderr, "erro: nao foi possivel consultar '%s'\n", caminho_dados);
        return false;
    }
    if (atual.tamanho_dados != meta->tamanho_dados ||
        atual.modificacao_segundos != meta->modificacao_segundos ||
        atual.modificacao_nanos != meta->modificacao_nanos) {
        fprintf(stderr, "erro: '%s' foi alterado depois da indexacao (indice construido sobre '%s'); "
                        "reconstrua o indice\n", caminho_dados, meta->arquivo_dados);
        return false;
    }
    return true;
}
