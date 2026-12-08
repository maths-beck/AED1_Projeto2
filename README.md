# Projeto 2 — Algoritmo e Estrutura de Dados (SCC0202)

Índices em disco sobre arquivos CSV usando árvore binária de busca (ABB), AVL e rubro-negra
(caída à esquerda). O programa constrói o índice de uma coluna, grava-o em um arquivo binário e o usa
para buscar registros por igualdade, lendo do CSV apenas as linhas encontradas.

**Grupo**

- Lívia Nobre Baldochi — 14589747
- Matheus Beck — 15479127
- Gabriel Moura — 16867383

O relatório (implementação, complexidade, experimentos e discussão) é entregue em PDF, separadamente.

## Requisitos

- `gcc` e `make` (Linux ou WSL).
- [Git LFS](https://git-lfs.com) para baixar as bases em `dados/`: depois de clonar, rode
  `git lfs install && git lfs pull`.

## Compilação

```sh
make               # gera ./trabalho
make experimentos  # gera ./gerar_consultas e ./rodar_experimentos
make clean
```

## Uso

### Indexação

```sh
./trabalho --mode index --reader <nasa|imoveis> --input <csv> \
  --tree <abb|avl|rubro_negra> --key <coluna> --index <arquivo.idx> [--limit <n>]
```

`--limit n` indexa apenas os `n` primeiros registros (`0` ou ausente = todos). As pastas do arquivo de
índice são criadas se não existirem.

### Busca

```sh
./trabalho --mode search --reader <nasa|imoveis> --input <csv> \
  --index <arquivo.idx> [--index <outro.idx> ...] --query <consultas.txt> --output <saida.csv>
```

O arquivo de consultas tem uma chave por linha, no formato `KEY|coluna|valor`:

```
KEY|year|2028
KEY|on_sentry_list|true
```

Toda coluna citada precisa de um `--index`. O resultado é a **união** dos registros de todas as
chaves, sem repetições, na ordem em que aparecem no CSV e com o cabeçalho original. Chaves
inexistentes são ignoradas. Se o CSV tiver mudado desde a indexação, o índice é rejeitado e precisa
ser reconstruído.

### Saída

O programa imprime métricas no formato `NOME=valor` (tempos em ms, com seis casas decimais):

- indexação: `STATUS`, `TREE`, `KEY`, `INPUT_RECORDS`, `INDEXED_RECORDS`, `DISTINCT_KEYS`,
  `TREE_HEIGHT`, `INSERT_COMPARISONS`, `ROTATIONS`, `RECOLORS`, `READ_MS`, `BUILD_MS`,
  `SAVE_INDEX_MS`, `TOTAL_MS`;
- busca: `STATUS`, `INDEX_COUNT`, `QUERY_KEYS`, `SEARCH_COMPARISONS`, `MATCHED_OFFSETS`,
  `OUTPUT_RECORDS`, `LOAD_INDEX_MS`, `SEARCH_MS`, `DEDUP_MS` (tempo da união), `FETCH_MS`,
  `WRITE_MS`, `TOTAL_MS`.

Em caso de erro, `STATUS=ERROR` e uma mensagem em `stderr`.

## Exemplos

`exemplos.sh` indexa e faz uma busca simples e uma complexa em cada base; a saída de referência está
em `exemplos_saida.txt`.

```sh
bash exemplos.sh
```

## Experimentos

```sh
make experimentos
./gerar_consultas      # recria experimentos/consultas/ (semente fixa 2026)
./rodar_experimentos   # 10 repetições por configuração, grava experimentos/dados/
```

Os dados brutos (`construcao.csv`, `busca.csv`), a descrição do ambiente (`ambiente.txt`) e a
planilha de análise (`analise.ods`, com médias, desvios, teste t pareado e gráficos calculados por
fórmulas) ficam em `experimentos/dados/`. A execução completa leva alguns minutos.

## Organização

```
src/
  main.c, cli.c, consulta.c   linha de comando e busca
  leitura/                    leitores dos CSVs (nasa, imoveis)
  arvores/                    ABB, AVL e rubro-negra
  indice/                     interface comum às árvores, chaves e vetores de offsets
  persistencia/               gravação e carga do índice binário
  experimentos/               gerador de consultas e execução dos experimentos
consultas/                    consultas usadas em exemplos.sh
dados/                        asteroids.csv e imoveis.csv (Git LFS)
experimentos/                 consultas e dados dos experimentos
```
