#include "cli.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Copia o valor de uma opção. Retorna false se não couber no destino
static bool copia_valor(char *destino, size_t tamanho, const char *opcao, const char *valor) {
    if (strlen(valor) >= tamanho) {
        fprintf(stderr, "Erro: valor de %s muito longo\n", opcao);
        return false;
    }
    strcpy(destino, valor);
    return true;
}

// --limit: inteiro >= 0
static bool le_limite(const char *valor, long *limite) {
    char *fim;

    *limite = strtol(valor, &fim, 10);
    if (fim == valor || *fim != '\0' || *limite < 0) {
        fprintf(stderr, "Erro: --limit deve ser um inteiro >= 0 (recebido '%s')\n", valor);
        return false;
    }
    return true;
}

// Confere se a opção obrigatória foi informada
static bool exige(const char *valor, const char *opcao, const char *modo) {
    if (valor[0] == '\0') {
        fprintf(stderr, "Erro: --mode %s exige %s\n", modo, opcao);
        return false;
    }
    return true;
}

bool parse_cli_args(int argc, char *argv[], ARGS *args) {
    bool tem_modo = false;

    // Valores padrão
    memset(args, 0, sizeof(ARGS));
    args->limit = 0; // maximo de registros indexados -> 0 = toda a base

    for (int i = 1; i < argc; i++) {
        const char *opcao = argv[i];
        bool ok = true;

        if (i + 1 >= argc) {
            fprintf(stderr, "Erro: %s exige um valor\n", opcao);
            return false;
        }
        if (strcmp(opcao, "--mode") == 0) {
            i++;
            if (strcmp(argv[i], "index") == 0) {
                args->mode = MODO_INDEX;
            } else if (strcmp(argv[i], "search") == 0) {
                args->mode = MODO_SEARCH;
            } else {
                fprintf(stderr, "Erro: --mode deve ser index ou search (recebido '%s')\n", argv[i]);
                return false;
            }
            tem_modo = true;
        } else if (strcmp(opcao, "--reader") == 0) {
            ok = copia_valor(args->reader, sizeof(args->reader), opcao, argv[++i]);
        } else if (strcmp(opcao, "--input") == 0) {
            ok = copia_valor(args->input_path, sizeof(args->input_path), opcao, argv[++i]);
        } else if (strcmp(opcao, "--tree") == 0) {
            ok = copia_valor(args->tree, sizeof(args->tree), opcao, argv[++i]);
        } else if (strcmp(opcao, "--key") == 0) {
            ok = copia_valor(args->key, sizeof(args->key), opcao, argv[++i]);
        } else if (strcmp(opcao, "--index") == 0) {
            // pode aparecer mais de uma vez (busca complexa)
            if (args->index_count == CLI_MAX_INDICES) {
                fprintf(stderr, "Erro: no maximo %d --index\n", CLI_MAX_INDICES);
                return false;
            }
            ok = copia_valor(args->index_paths[args->index_count++], CLI_MAX_CAMINHO, opcao, argv[++i]);
        } else if (strcmp(opcao, "--query") == 0) {
            ok = copia_valor(args->query_path, sizeof(args->query_path), opcao, argv[++i]);
        } else if (strcmp(opcao, "--output") == 0) {
            ok = copia_valor(args->output_path, sizeof(args->output_path), opcao, argv[++i]);
        } else if (strcmp(opcao, "--limit") == 0) {
            ok = le_limite(argv[++i], &args->limit);
        } else {
            fprintf(stderr, "Erro: opcao desconhecida '%s'\n", opcao);
            return false;
        }
        if (!ok) {
            return false;
        }
    }

    if (!tem_modo) {
        fprintf(stderr, "Erro: --mode e obrigatorio\n");
        return false;
    }
    if (!exige(args->reader, "--reader", args->mode == MODO_INDEX ? "index" : "search") ||
        !exige(args->input_path, "--input", args->mode == MODO_INDEX ? "index" : "search")) {
        return false;
    }

    if (args->mode == MODO_INDEX) {
        if (!exige(args->tree, "--tree", "index") || !exige(args->key, "--key", "index")) {
            return false;
        }
        if (args->index_count != 1) {
            fprintf(stderr, "Erro: --mode index exige exatamente um --index\n");
            return false;
        }
    } else {
        if (args->index_count == 0) {
            fprintf(stderr, "Erro: --mode search exige ao menos um --index\n");
            return false;
        }
        if (!exige(args->query_path, "--query", "search") || !exige(args->output_path, "--output", "search")) {
            return false;
        }
    }
    return true;
}

void cli_uso(const char *programa) {
    fprintf(stderr,
            "uso:\n"
            "  %s --mode index --reader <nasa|imoveis> --input <csv> --tree <abb|avl|rubro_negra>\n"
            "     --key <coluna> --index <arquivo.idx> [--limit <n>]\n"
            "  %s --mode search --reader <nasa|imoveis> --input <csv> --index <arquivo.idx>\n"
            "     [--index <arquivo.idx> ...] --query <consultas.txt> --output <saida.csv>\n",
            programa, programa);
}
