#include "reader_imoveis.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Delimitador do CSV (o arquivo usa ';', com todos os campos entre aspas)
#define DELIMITADOR_IMOVEIS ';'

// Maior número aceito, em caracteres (ex.: "-34,912129443895" ou "1.896,62")
#define MAX_NUMERO 64

// Posição de cada coluna no CSV
enum {
    COL_CLASSE,
    COL_RIP_IMOVEL,
    COL_RIP_UTILIZACAO,
    COL_DATA_CADASTRO,
    COL_UF,
    COL_MUNICIPIO,
    COL_ENDERECO,
    COL_BAIRRO,
    COL_LATITUDE,
    COL_LONGITUDE,
    COL_NIVEL_PRECISAO,
    COL_CONCEITUACAO,
    COL_TIPO_IMOVEL,
    COL_REGIME,
    COL_PROPRIETARIO,
    COL_DATA_INICIO,
    COL_AREA_TERRENO,
    COL_AREA_UNIAO,
    TOTAL_CAMPOS
};

/* Cabeçalho do arquivo. A validação em reader.c ignora maiúsculas, espaços,
   pontuação e acentos, então BOM ou diferenças de codificação não impedem a
   leitura. */
static const char *COLUNAS[TOTAL_CAMPOS] = {
    "Classe",
    "Rip Imóvel",
    "Nº/RIP Utilização",
    "Data do Cadastro do Imóvel",
    "UF",
    "Município",
    "Endereço",
    "Bairro",
    "Latitude",
    "Longitude",
    "Nível de Precisão",
    "Conceituação do Terreno",
    "Tipo de Imóvel",
    "Regime de Utilização",
    "Proprietário Oficial",
    "Data Início da Utilização",
    "Área do Terreno (m²)",
    "Área da União (m²)"
};

/* Nomes usados em --key e nas consultas.
   São ASCII e sem espaços, para não depender de acentos nem de codificação. */
static const char *APELIDOS[TOTAL_CAMPOS] = {
    "classe",
    "rip_imovel",
    "rip_utilizacao",
    "data_cadastro",
    "uf",
    "municipio",
    "endereco",
    "bairro",
    "latitude",
    "longitude",
    "nivel_precisao",
    "conceituacao_terreno",
    "tipo_imovel",
    "regime_utilizacao",
    "proprietario_oficial",
    "data_inicio_utilizacao",
    "area_terreno",
    "area_uniao"
};

/* Tipo de cada coluna. Os RIPs são texto: têm zeros à esquerda
   ("0255007525001", "003"). As datas (dd/mm/aaaa) também são texto,
   já que as consultas são por igualdade exata. */
static const TipoColuna TIPOS[TOTAL_CAMPOS] = {
    COLUNA_TEXTO, // classe
    COLUNA_TEXTO, // rip_imovel
    COLUNA_TEXTO, // rip_utilizacao
    COLUNA_TEXTO, // data_cadastro
    COLUNA_TEXTO, // uf
    COLUNA_TEXTO, // municipio
    COLUNA_TEXTO, // endereco
    COLUNA_TEXTO, // bairro
    COLUNA_REAL,  // latitude
    COLUNA_REAL,  // longitude
    COLUNA_TEXTO, // nivel_precisao
    COLUNA_TEXTO, // conceituacao_terreno
    COLUNA_TEXTO, // tipo_imovel
    COLUNA_TEXTO, // regime_utilizacao
    COLUNA_TEXTO, // proprietario_oficial
    COLUNA_TEXTO, // data_inicio_utilizacao
    COLUNA_REAL,  // area_terreno
    COLUNA_REAL   // area_uniao
};

// Registro de imóvel, visível apenas neste arquivo.
// Textos são alocados com o tamanho exato (NULL = campo ausente).
typedef struct {
    char *texto[TOTAL_CAMPOS];
    double numero[TOTAL_CAMPOS];
    bool presente[TOTAL_CAMPOS]; // false quando o campo veio vazio ou "-" (ausente)
} Imovel;

/* Copia o texto sem espaços nas pontas. Retorna NULL se ficar vazio ou for
   "-" (campo ausente), ou se faltar memória (*erro = true). */
static char *copia_aparada(const char *s, bool *erro) {
    const char *fim;
    char *copia;
    size_t n;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    fim = s + strlen(s);
    while (fim > s && isspace((unsigned char)fim[-1])) {
        fim--;
    }
    n = (size_t)(fim - s);
    if (n == 0 || (n == 1 && s[0] == '-')) {
        return NULL;
    }
    copia = malloc(n + 1);
    if (copia == NULL) {
        *erro = true;
        return NULL;
    }
    memcpy(copia, s, n);
    copia[n] = '\0';
    return copia;
}

/* Converte um número no formato brasileiro ("1.896,62" -> 1896.62):
   o ponto separa milhares e a vírgula separa os decimais.
   Retorna false se o texto não for um número. */
static bool le_numero_br(const char *texto, double *valor) {
    char numero[MAX_NUMERO];
    char *fim;
    size_t n = 0;

    for (; *texto != '\0'; texto++) {
        if (*texto == '.') {
            continue; // separador de milhar
        }
        if (n == MAX_NUMERO - 1) {
            return false;
        }
        numero[n++] = (*texto == ',') ? '.' : *texto;
    }
    numero[n] = '\0';

    *valor = strtod(numero, &fim);
    return fim != numero && *fim == '\0' && isfinite(*valor);
}

static void imoveis_apagar(void *dados) {
    Imovel *im = dados;

    if (im != NULL) {
        for (int i = 0; i < TOTAL_CAMPOS; i++) {
            free(im->texto[i]);
        }
        free(im);
    }
}

/* Converte os campos de uma linha. Campo vazio, "-" ou número inválido são
   tratados como ausentes e não descartam o registro; só a falta de memória falha. */
static void *imoveis_converter(char **campos) {
    Imovel *im = calloc(1, sizeof(Imovel));
    bool erro = false;

    if (im == NULL) {
        return NULL;
    }
    for (int i = 0; i < TOTAL_CAMPOS && !erro; i++) {
        char *copia = copia_aparada(campos[i], &erro);

        if (copia == NULL) {
            continue; // ausente (ou erro de memória, tratado abaixo)
        }
        if (TIPOS[i] == COLUNA_REAL) {
            im->presente[i] = le_numero_br(copia, &im->numero[i]);
            free(copia);
        } else {
            im->texto[i] = copia;
            im->presente[i] = true;
        }
    }
    if (erro) {
        imoveis_apagar(im);
        return NULL;
    }
    return im;
}

// Retorna a coluna com esse apelido, ou -1 se não existir
static int procura_campo(const char *nome) {
    for (int i = 0; i < TOTAL_CAMPOS; i++) {
        if (APELIDOS[i][0] == nome[0] && strcmp(APELIDOS[i], nome) == 0) {
            return i;
        }
    }
    return -1;
}

// Getters usados pelo ITEM: 'ok' fica false se o campo não existir,
// estiver ausente ou não for do tipo pedido
static double imoveis_get_numero(const void *dados, const char *campo, bool *ok) {
    const Imovel *im = dados;
    int coluna = procura_campo(campo);

    *ok = coluna >= 0 && TIPOS[coluna] == COLUNA_REAL && im->presente[coluna];
    return *ok ? im->numero[coluna] : 0.0;
}

// Este dataset não tem campos booleanos
static bool imoveis_get_bool(const void *dados, const char *campo, bool *ok) {
    (void)dados;
    (void)campo;
    *ok = false;
    return false;
}

static const char *imoveis_get_texto(const void *dados, const char *campo) {
    const Imovel *im = dados;
    int coluna = procura_campo(campo);

    if (coluna < 0 || TIPOS[coluna] != COLUNA_TEXTO) {
        return NULL;
    }
    return im->texto[coluna]; // NULL quando ausente
}

static const ITEM_OPS IMOVEIS_OPS = {
    imoveis_get_numero,
    imoveis_get_bool,
    imoveis_get_texto,
    imoveis_apagar
};

const LEITOR LEITOR_IMOVEIS = {
    "imoveis",
    DELIMITADOR_IMOVEIS,
    COLUNAS,
    APELIDOS,
    TIPOS,
    TOTAL_CAMPOS,
    imoveis_converter,
    &IMOVEIS_OPS
};
