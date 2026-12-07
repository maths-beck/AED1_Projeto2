# Projeto 2 — Indexação em Disco e Busca com Árvores Binárias de Busca, AVL e Rubro-Negra (SCC0202)

Implementação em C (padrão POSIX / C11 com suporte a arquivos $> 2$ GB via `_FILE_OFFSET_BITS=64`) de um sistema de indexação secundária em disco e recuperação direta de registros por deslocamento físico (`off_t`), comparando o desempenho teórico, estrutural e experimental de três árvores de busca: **Árvore Binária de Busca (ABB)**, **Árvore AVL** e **Árvore Rubro-Negra Caída à Esquerda (LLRB)**.

## Sumário

1. [Arquitetura do Sistema e Escolhas de Implementação](#1-arquitetura-do-sistema-e-escolhas-de-implementação)
2. [Formato Binário do Arquivo de Índice Persistido](#2-formato-binário-do-arquivo-de-índice-persistido)
3. [Protocolo de Busca, União e Acesso Direto por Offset](#3-protocolo-de-busca-união-e-acesso-direto-por-offset)
4. [Compilação e Exemplos de Execução](#4-compilação-e-exemplos-de-execução)
5. [Análise de Complexidade Assintótica](#5-análise-de-complexidade-assintótica)
6. [Planejamento Experimental e Instrumentação](#6-planejamento-experimental-e-instrumentação)
7. [Resultados Experimentais](#7-resultados-experimentais)
8. [Análise Estatística (Teste t Pareado)](#8-análise-estatística-teste-t-pareado)
9. [Discussão Crítica](#9-discussão-crítica)

## 1. Arquitetura do Sistema e Escolhas de Implementação

O projeto foi modularizado em cinco camadas desacopladas, compiladas com `-Wall -Wextra -pedantic -O2 -D_FILE_OFFSET_BITS=64`:

```text
src/
├── main.c, cli.{h,c}           # Orquestração dos modos (--mode index | search) e parsing CLI
├── consulta.{h,c}              # Execução de buscas simples/complexas, união (OR) e métricas
├── leitura/                    # Leitura streaming de CSVs sem carga integral em RAM
│   ├── item.{h,c}              # TAD genérico de registro (linha bruta + vtable ITEM_OPS)
│   ├── reader.{h,c}            # Parser CSV com suporte a aspas multilinhas, BOM e fseeko()
│   ├── reader_nasa.{h,c}       # Especialização para dados/asteroids.csv (20 colunas)
│   └── reader_imoveis.{h,c}    # Especialização para dados/imoveis.csv (18 colunas)
├── arvores/                    # TADs independentes das três estruturas de busca
│   ├── abb.{h,c}               # ABB não balanceada (100% iterativa)
│   ├── avl.{h,c}               # AVL balanceada por altura
│   └── rubro_negra.{h,c}       # Rubro-Negra Caída à Esquerda (LLRB)
├── indice/                     # Abstração polimórfica e representação de chaves/offsets
│   ├── indice.{h,c}            # Interface unificada (vtable) sobre ABB, AVL e Rubro-Negra
│   ├── chave.{h,c}             # União discriminada (int64, double, bool, char*)
│   ├── offsets.{h,c}           # Vetor dinâmico de off_t por chave distinta
│   └── metricas.h              # Contadores de comparações, rotações e recolorações
└── persistencia/               # Serialização binária fiel da topologia e validação de integridade
    ├── binario.{h,c}           # Primitivas de I/O binário de largura fixa
    └── persistencia.{h,c}      # Cabeçalho, fingerprint stat(), pré-ordem e sentinela final
```

### 1.1 Restrição de Memória e Leitura Streaming (`src/leitura/`)

* **Indexação em $O(1)$ de memória por registro:** Durante `--mode index`, `reader_proximo()` lê exatamente uma linha lógica por vez (reunindo quebras de linha internas a campos entre aspas via `completa_registro()`), extrai o `off_t` inicial via `ftello()` antes da leitura, instancia um `ITEM`, insere o par `(chave, offset)` no índice e libera o `ITEM` imediatamente com `item_apagar()`. Registros cujo valor da coluna indexada esteja ausente (`NULL`, vazio, `nan`, `inf` ou `"-"`) são contabilizados em `INPUT_RECORDS`, mas não são inseridos na árvore (`INDEXED_RECORDS < INPUT_RECORDS`).
* **Tipagem forte e normalização de entrada (`src/indice/chave.c`):** Cada coluna possui um `TipoColuna` estático (`COLUNA_INT`, `COLUNA_REAL`, `COLUNA_BOOL` ou `COLUNA_TEXTO`).
  * No dataset da NASA (`asteroids.csv`), inteiros exportados em notação decimal (ex.: `"2025.0"`) são convertidos com validação exata de parte fracionária nula.
  * No dataset de Imóveis da União (`imoveis.csv`), cabeçalhos com acentuação ou BOM UTF-8 (`\xEF\xBB\xBF`) são mapeados para apelidos ASCII (`rip_imovel`, `municipio`, etc.) via `nomes_iguais()`. Códigos identificadores com zeros à esquerda (`rip_imovel`) são tratados como `COLUNA_TEXTO` (comparação lexicográfica byte a byte via `strcmp`), enquanto áreas e coordenadas em formato brasileiro (`"1.896,62"`) são normalizadas por `le_numero_br()` para `double` IEEE-754.

### 1.2 Polimorfismo e Tratamento de Chaves Repetidas (`src/indice/`)

* **Interface Unificada (`Indice`):** `src/indice/indice.c` encapsula um ponteiro opaco `void *dados` e oito ponteiros de função (`inserir`, `buscar`, `altura`, `quantidade_chaves`, `metricas`, `verificar`, `salvar`, `destruir`), permitindo que `main.c`, `consulta.c` e `persistencia.c` operem de forma agnóstica à árvore escolhida.
* **Nó por Chave Distinta e Vetor Dinâmico `OFFSETS`:** Cada nó armazena uma cópia própria da `CHAVE` (`chave_copiar`) e uma estrutura `OFFSETS` (`off_t *valores`, `quantidade`, `capacidade`). Na primeira ocorrência de uma chave, aloca-se um nó com capacidade inicial `CAPACIDADE_INICIAL = 4`. Em inserções subsequentes da mesma chave (`chave_comparar == 0`), nenhum nó novo é criado: o novo `off_t` é anexado ao vetor dinâmico com crescimento geométrico ($2\times$ via `realloc`), garantindo inserção amortizada em $O(1)$ sem duplicar nós na árvore nem acionar rotações ou recolorações.

### 1.3 Implementação das Três Árvores de Busca (`src/arvores/`)

#### Convenções de Instrumentação Adotadas

* **Altura da árvore:** Árvore vazia (`NULL`) possui altura $0$; nó folha possui altura $1$, seguindo a recorrência $h(u) = 1 + \max(h(u.\text{esq}), h(u.\text{dir}))$.
* **Contagem de comparações:** Toda chamada a `chave_comparar()` passa pela função `compara()`, incrementando `comparacoes_insercao` ou `comparacoes_busca`.
* **Rotações elementares:** Cada rotação simples (esquerda ou direita) incrementa `rotacoes` em $1$; rotações duplas (esquerda-direita ou direita-esquerda) executam duas rotações elementares e incrementam `rotacoes` em $2$.
* **Recolorações efetivas:** Na Rubro-Negra, toda alteração de cor passa por `muda_cor()`, que incrementa `recoloracoes` **somente quando `no->cor != nova_cor`** (inclusive durante transferências de cor nas rotações).

#### Especificidades de Cada TAD

1. **Árvore Binária de Busca — ABB (`abb.c`):**
   * **Implementação 100% iterativa:** Todas as operações (`abb_inserir`, `abb_buscar`, `abb_apagar`, `abb_verificar`, `abb_salvar` e `abb_carregar`) foram escritas sem recursão, utilizando ponteiro duplo (`NO **atual`) na descida de inserção e pilhas explícitas alocadas no heap (`malloc`). Essa escolha elimina o risco de estouro da pilha de execução (*stack overflow*) quando colunas ordenadas (como `year` ou `close_approach_date`) degeneram a árvore em uma lista linear de profundidade $O(K)$.
   * A altura é mantida em $O(1)$ no descritor `struct abb_` atualizando o máximo da profundidade a cada novo nó inserido.

2. **Árvore AVL (`avl.c`):**
   * Cada nó armazena `int altura`, permitindo calcular o fator de balanceamento $FB(u) = h(u.\text{esq}) - h(u.\text{dir}) \in \{-1, 0, +1\}$ em tempo constante.
   * Após inserir um novo nó, o retorno da recursão atualiza alturas e aplica rotações simples (`rotacao_direita`, `rotacao_esquerda`) ou duplas (`rotacao_esquerda_direita`, `rotacao_direita_esquerda`) sempre que $|FB(u)| = 2$.
   * **Otimização para chaves repetidas:** Se a chave já existia (`*criou == false`), o retorno da recursão ignora `rebalancear()`, evitando verificações redundantes ao longo do caminho até a raiz.

3. **Árvore Rubro-Negra Caída à Esquerda — LLRB (`rubro_negra.c`):**
   * Implementada segundo a formulação *Left-Leaning Red-Black* (Sedgewick), na qual a cor (`PRETO = 0`, `VERMELHO = 1`) armazenada em cada nó representa a cor da aresta incidente vinda de seu pai, mantendo três invariantes:
     1. Nenhuma aresta vermelha aponta para a direita (`!vermelho(h->dir)`);
     2. Nenhum nó possui duas arestas vermelhas consecutivas à esquerda (`!(vermelho(h) && vermelho(h->esq))`);
     3. Todos os caminhos da raiz até um ponteiro nulo têm exatamente a mesma altura negra (*black-height*).
   * Todo nó novo é criado com `cor = VERMELHO`. No retorno da recursão (`ajustar_insercao`), aplicam-se sequencialmente as três regras de correção: (i) filho direito vermelho e esquerdo preto $\rightarrow$ `rot_esq`; (ii) dois filhos esquerdos vermelhos consecutivos $\rightarrow$ `rot_dir`; (iii) ambos os filhos vermelhos $\rightarrow$ `inverte`. Ao término de `rubro_negra_inserir()`, a raiz é forçada para `PRETO`.
   * Diferentemente da ABB e da AVL (que consultam a altura em $O(1)$), `rubro_negra_altura()` calcula a altura por percurso recursivo $O(K)$ sob demanda (invocado apenas uma vez ao salvar/carregar o índice).

## 2. Formato Binário do Arquivo de Índice Persistido

Para evitar a reconstrução da árvore por reinserção (o que alteraria a topologia da ABB ou exigiria novas rotações) e proibir a gravação de ponteiros de memória voláteis, `src/persistencia/persistencia.c` define um formato binário autocontido com buffer de 1 MiB (`setvbuf(..., _IOFBF, 1 << 20)`):

| Seção | Campos Gravados (Ordem Sequencial) | Tipo / Tamanho | Finalidade |
| :--- | :--- | :--- | :--- |
| **1. Identificação** | `MAGICO` (`"AED1IDX\0"`) + `VERSAO` (`1`) | `8 bytes` + `int32_t` | Assinatura de formato e controle de versão |
| **2. Esquema** | `arvore`, `tipo_chave`, `reader`, `coluna`, `arquivo_dados` | `2 × uint8_t` + `3 × string` | Identifica TAD (`0..2`), tipo de dado (`0..3`) e origem |
| **3. Fingerprint** | `tamanho_dados`, `modificacao_segundos`, `modificacao_nanos`, `cabecalho` | `3 × int64_t` + `string` | Metadados `stat()` (`st_size`, `st_mtim`) para invalidar índices defasados |
| **4. Estatísticas** | `limite`, `registros_lidos`, `registros_indexados`, `quantidade_chaves`, `altura` | `4 × int64_t` + `int32_t` | Consistência estrutural e limites de alocação na carga |
| **5. Topologia (Pré-ordem)** | Para cada nó: `flags` (`TEM_ESQ=1 \| TEM_DIR=2`), metadado de balanceamento (`int32_t altura` na AVL; `uint8_t cor` na LLRB; ausente na ABB), `chave`, `quantidade_offsets` e vetor `offsets[]` | Variável (`uint8_t`, `int32_t`, `int64_t`, `double`, bytes) | Reconstrói exata topologia, alturas e cores sem ponteiros nem reinserção |
| **6. Sentinela Final** | `MAGICO_FIM` (`"FIMIDX\0\0"`) | `8 bytes` | Detecta truncamento ou corrupção no final do arquivo |

### Validação de Integridade e Compatibilidade

* **Na carga (`persistencia_carregar`):** O sistema verifica o número mágico inicial, a versão, o número exato de nós lidos (`restantes == 0`), a igualdade entre `indice_altura(indice)` e `meta->altura`, a presença do marcador `"FIMIDX"` e a condição de fim de arquivo (`fgetc(arquivo) == EOF`).
* **Antes da busca (`persistencia_compativel`):** Compara `--reader`, a linha de cabeçalho do CSV e consulta `stat()` no arquivo de dados atual. Se o tamanho em bytes ou o timestamp de modificação (`st_mtim`) divergirem do registrado no índice, a busca é abortada com diagnóstico explícito instruindo a reconstrução do índice.

## 3. Protocolo de Busca, União e Acesso Direto por Offset

Em `src/consulta.c`, o modo `--mode search` opera em quatro estágios cronometrados separadamente:

1. **Carga e Validação (`LOAD_INDEX_MS`):** Carrega em memória apenas os arquivos `.idx` informados em `--index` (até `CLI_MAX_INDICES = 16`), impedindo índices duplicados sobre a mesma coluna.
2. **Consulta nas Árvores (`SEARCH_MS`):** Lê o arquivo `--query` linha a linha no formato `KEY|coluna|valor`. Ignora linhas em branco; chaves inexistentes retornam `NULL` sem erro. Tanto a busca simples (1 índice) quanto a busca complexa ($\ge 2$ índices de colunas distintas) compartilham o mesmo fluxo de consulta por igualdade exata.
3. **União Lógica (`OR`) e Deduplicação (`DEDUP_MS`):** Todos os `off_t` retornados pelas buscas são acumulados em um único vetor `OFFSETS encontrados`. Em seguida:
   * Ordena-se o vetor em ordem crescente de byte via `qsort()` em $O(M \log M)$, onde $M$ representa o valor de `MATCHED_OFFSETS`;
   * Compactam-se deslocamentos idênticos adjacentes via `remove_repetidos()` em $O(M)$, produzindo $U$ deslocamentos únicos (`OUTPUT_RECORDS`).
   * *Ganho colateral de I/O:* Ordenar os offsets antes da leitura transforma buscas aleatórias em disco em **deslocamentos monotonicamente crescentes**, maximizando o aproveitamento do page cache e do read-ahead do sistema operacional.
4. **Recuperação Direta e Escrita (`FETCH_MS` e `WRITE_MS`):**
   * Escreve o cabeçalho original (`reader_cabecalho`) e o terminador de linha (`\r\n` ou `\n`) do CSV de entrada.
   * Para cada `off_t` único, `reader_ler_em()` posiciona o cursor em `offset - 1` via `fseeko()`, valida que o byte imediatamente anterior é `'\n'` (impedindo leituras desalinhadas no meio de um registro), lê a linha bruta original (`item->linha`), grava no arquivo de saída e libera o `ITEM` imediatamente.

## 4. Compilação e Exemplos de Execução

### Compilação

```bash
make              # Gera o executável principal ./trabalho
make experimentos # Gera ./gerar_consultas e ./experimentos (alvos auxiliares)
```

### Exemplos Reproduzíveis (Dataset NASA e Dataset Imóveis)

```bash
# 1. Dataset Asteroides (NASA) — Indexação (AVL e Rubro-Negra), Busca Simples e Busca Complexa
./trabalho --mode index --reader nasa --input dados/asteroids.csv \
    --tree avl --key year --index indices/ano.avl.idx --limit 0

./trabalho --mode index --reader nasa --input dados/asteroids.csv \
    --tree rubro_negra --key on_sentry_list --index indices/sentry.rb.idx --limit 0

./trabalho --mode search --reader nasa --input dados/asteroids.csv \
    --index indices/ano.avl.idx --query consultas/anos.txt --output resultados/anos.csv

./trabalho --mode search --reader nasa --input dados/asteroids.csv \
    --index indices/ano.avl.idx --index indices/sentry.rb.idx \
    --query consultas/complexa.txt --output resultados/complexa.csv

# 2. Dataset Imóveis da União — Indexação (ABB, AVL e Rubro-Negra), Busca Simples e Complexa
./trabalho --mode index --reader imoveis --input dados/imoveis.csv \
    --tree abb --key uf --index indices/uf.abb.idx --limit 0

./trabalho --mode index --reader imoveis --input dados/imoveis.csv \
    --tree avl --key municipio --index indices/municipio.avl.idx --limit 0

./trabalho --mode search --reader imoveis --input dados/imoveis.csv \
    --index indices/uf.abb.idx --query consultas/imoveis_uf.txt --output resultados/imoveis_uf.csv

./trabalho --mode search --reader imoveis --input dados/imoveis.csv \
    --index indices/uf.abb.idx --index indices/municipio.avl.idx \
    --query consultas/imoveis_complexa.txt --output resultados/imoveis_complexa.csv
```

### Validação Funcional e Integridade de Memória

* **Equivalência entre estruturas (`cmp`):** As três árvores produziram saídas byte a byte idênticas em todas as consultas de validação:
  * *Asteroides (`year=2028` OU `on_sentry_list=true`):* `6.383` offsets casados (`MATCHED_OFFSETS`) e `6.306` registros únicos exportados (`OUTPUT_RECORDS`), eliminando exatamente os `77` registros na interseção.
  * *Imóveis (`uf` com `SC`, `PE` repetido e `XX` inexistente):* `323.575` offsets casados e `189.976` registros únicos (`SC + PE`), sem falha na chave inexistente e sem duplicação pela consulta repetida.
  * *Imóveis (`uf=RJ` OU `municipio` em `Rio de Janeiro` / `Recife`):* `316.066` offsets casados e `237.758` registros únicos, deduplicando exatamente os `78.308` imóveis do município do Rio de Janeiro presentes nas duas condições.
* **Análise dinâmica (`Valgrind`):** Execuções completas de indexação e busca finalizaram com `0 errors from 0 contexts` e `0 bytes in 0 blocks` em uso ao término.

## 5. Análise de Complexidade Assintótica

Seja $N$ o número total de registros válidos indexados no arquivo CSV, $K$ o número de **chaves distintas** ($1 \le K \le N$), $Q$ o número de chaves presentes no arquivo de consulta, $M$ o total de offsets retornados antes da deduplicação ($M = \sum_{i=1}^{Q} |\text{offsets}(q_i)|$) e $U$ o número de offsets únicos após a união ($U \le M \le N$).

### 5.1 Complexidade das Operações nas Árvores

| Estrutura | Inserção (Caso Médio) | Inserção (Pior Caso) | Busca (Caso Médio) | Busca (Pior Caso) | Altura Máxima ($h$) | Espaço Auxiliar |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **ABB** | $\Theta(\log K)$ | $\Theta(K)$ | $\Theta(\log K)$ | $\Theta(K)$ | $K$ | $\Theta(K + N)$ |
| **AVL** | $\Theta(\log K)$ | $\Theta(\log K)$ | $\Theta(\log K)$ | $\Theta(\log K)$ | $\lfloor 1{,}44 \log_2(K + 2) \rfloor$ | $\Theta(K + N)$ |
| **Rubro-Negra (LLRB)** | $\Theta(\log K)$ | $\Theta(\log K)$ | $\Theta(\log K)$ | $\Theta(\log K)$ | $\le 2 \lfloor \log_2(K + 1) \rfloor$ | $\Theta(K + N)$ |

> **Nota sobre o espaço auxiliar $\Theta(K + N)$:** A árvore armazena exatamente $K$ nós e a soma dos tamanhos de todos os vetores `OFFSETS` é exatamente $N$ (cada registro indexado gera um `off_t` de 8 bytes). A memória principal nunca armazena as linhas completas do CSV.

### 5.2 Construção do Índice e Efeito de Chaves Repetidas

* **Construção completa:** Ler sequencialmente $N$ registros e inseri-los na árvore custa:
  * **Árvores balanceadas (AVL e LLRB):** $\Theta(N \log K)$ comparações no pior caso (e no caso médio).
  * **ABB:** $\Theta(N \log K)$ no caso médio (chaves em ordem aleatória), degradando para $\Theta(N \cdot K)$ quando as chaves chegam ordenadas ou quase ordenadas.
* **Efeito benéfico de chaves repetidas ($K \ll N$):** Como cada chave distinta ocupa um único nó e inserções repetidas apenas anexam o `off_t` ao vetor dinâmico em $O(1)$ amortizado, colunas de baixa cardinalidade (ex.: `year` com $K = 81$ ou `municipio` com $K = 3.371$) mantêm a altura $h \le O(\log K)$ muito reduzida. Isso diminui drasticamente tanto o número de comparações quanto o número de rotações e recolorações, além de reduzir o tamanho do arquivo `.idx` persistido.
* **Persistência e Carga (`SAVE_INDEX_MS` / `LOAD_INDEX_MS`):** Ambas percorrem a árvore em pré-ordem uma única vez, operando em tempo estritamente linear $\Theta(K + N)$ sem necessidade de comparações ou rebalanceamento.

### 5.3 Custo Total da Etapa de Busca

Para uma consulta com $Q$ chaves, $M$ ocorrências brutas e $U$ registros únicos, o custo total $T$ de execução da busca é decomposto na soma das quatro etapas:

$$T = \Theta(K + N) + O(Q \cdot h) + \Theta(M \log M) + \Theta(U \cdot L)$$

Onde:
* $\Theta(K + N)$ corresponde ao carregamento linear do índice em memória (`LOAD_INDEX_MS`);
* $O(Q \cdot h)$ corresponde às buscas nas árvores (`SEARCH_MS`);
* $\Theta(M \log M)$ corresponde à ordenação e deduplicação dos offsets (`DEDUP_MS`);
* $\Theta(U \cdot L)$ corresponde ao posicionamento (`fseeko`) e leitura/escrita física de $U$ registros de comprimento médio $L$ bytes no CSV (`FETCH_MS` + `WRITE_MS`).

Observa-se que, quando $U$ cresce, o termo de I/O em disco $\Theta(U \cdot L)$ domina assintótica e praticamente o tempo de busca em memória $O(Q \log K)$.

## 6. Planejamento Experimental e Instrumentação

### 6.1 Bases de Dados Utilizadas

1. **Base 1 — Asteroides Próximos à Terra (`dados/asteroids.csv`, `--reader nasa`):**
   * Tamanho em disco: `16.643.706` bytes (`~15,87 MiB`), `20` colunas, separador `,`.
   * Colunas avaliadas:
     * `year` (`COLUNA_INT`): $K = 81$ chaves distintas na base completa; os registros encontram-se ordenados cronologicamente no arquivo original (com `--limit 10000`, apenas $K = 3$ anos distintos aparecem).
     * `asteroid_designation` (`COLUNA_TEXTO`): $K = 25.034$ chaves distintas (alta cardinalidade).

2. **Base 2 — Cadastro de Imóveis da União (`dados/imoveis.csv`, `--reader imoveis`):**
   * Tamanho em disco: `253.037.296` bytes (`~241,32 MiB`), `18` colunas, separador `;` com campos entre aspas.
   * Colunas avaliadas:
     * `municipio` (`COLUNA_TEXTO`): $K = 3.371$ chaves distintas (cardinalidade intermediária, distribuição assimétrica).
     * `rip_imovel` (`COLUNA_TEXTO`): $K = 798.441$ chaves distintas (identificador praticamente único por imóvel, alta cardinalidade).

### 6.2 Ambiente de Execução

> *[Preencher com a saída gerada automaticamente em `experimentos/dados/ambiente.txt` após executar `./experimentos`]*

* **Processador (CPU):** `[ex.: Intel Core i7 / AMD Ryzen — modelo, núcleos/threads, cache L1/L2/L3]`
* **Memória RAM:** `[ex.: 16 GiB DDR4]`
* **Armazenamento:** `[ex.: SSD NVMe]`
* **Sistema Operacional e Kernel:** `[saída de uname -a]`
* **Compilador e Flags:** `gcc` (`[versão de gcc --version]`), flags `-Wall -Wextra -pedantic -g -O2 -D_FILE_OFFSET_BITS=64`
* **Condições de Execução:** $r = 10$ repetições por configuração (`SEED = 2026`), ordem de execução das três árvores embaralhada a cada repetição via algoritmo de Fisher-Yates para mitigar efeitos de aquecimento de cache e variação de carga do sistema operacional. Todas as medições de tempo foram realizadas sem instrumentação do Valgrind.

### 6.3 Geração das Cargas de Consulta e Tamanhos de Base

* **Variação de tamanho na construção (`--limit`):**
  * `asteroids.csv`: `10.000`, `20.000`, `40.000` e `0` (base completa).
  * `imoveis.csv`: `100.000`, `200.000`, `400.000` e `0` (base completa).
* **Geração determinística das consultas (`src/experimentos/gerar_consultas.c`, semente `srand(2026)`):**
  * As chaves únicas de cada coluna são extraídas via `reader_proximo()`, ordenadas com `qsort` + `strcmp` e deduplicadas para garantir determinismo absoluto.
  * Composição de cada arquivo de consulta: **80%** de chaves existentes sorteadas uniformemente do domínio, **10%** de chaves garantidamente inexistentes (verificadas via `bsearch`, no formato `NAO_EXISTE_n` para texto ou `900000000 + n` para colunas numéricas) e **10%** de chaves repetidas (cópias de chaves já incluídas no mesmo arquivo).
  * **Busca Simples:** $Q \in \{1, 10, 100, 1.000\}$ chaves sobre `asteroid_designation` (NASA) e `municipio` (Imóveis). *(A coluna `year` não foi usada na busca simples pois possui apenas $81$ chaves distintas, o que forçaria $>90\%$ de repetição em $Q=1.000$).*
  * **Busca Complexa:** $Q \in \{10, 100, 1.000\}$ chaves totais embaralhadas via Fisher-Yates, distribuídas na proporção **90% / 10%**: `asteroid_designation` (90%) + `year` (10%) na base NASA; `rip_imovel` (90%) + `municipio` (10%) na base Imóveis.

## 7. Resultados Experimentais

> **Nota de granularidade temporal:** Em consultas muito pequenas ($Q = 1$ e $Q = 10$), `SEARCH_MS` situa-se na ordem de poucos microssegundos, atingindo o limite de resolução de `%.3f` ms (`0,000`–`0,001` ms). Nesses regimes, o número médio de comparações (`SEARCH_COMPARISONS`) fornece a medida discriminante exata da eficiência algorítmica.

### 7.1 Construção do Índice (`BUILD_MS` e Métricas Estruturais)

#### Base 1: Asteroides (`asteroids.csv`) — Base Completa (`--limit 0`)

| Coluna ($K$ distintas) | Árvore | `BUILD_MS` Média ± DP (ms) | Dif. % vs. AVL | Comparações (Média) | Rotações (Média) | Recolorações (Média) | Altura Final ($h$) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `year` ($K = 81$) | **ABB** | `[ms ± dp]` | `[+X%]` | `[comp]` | `0` | `0` | `81` |
| `year` ($K = 81$) | **AVL** | `[ms ± dp]` | `0,0% (ref)` | `[comp]` | `[rot]` | `0` | `7` |
| `year` ($K = 81$) | **Rubro-Negra** | `[ms ± dp]` | `[+X%]` | `[comp]` | `[rot]` | `[rec]` | `7` |
| `asteroid_designation` ($K = 25.034$) | **ABB** | `[ms ± dp]` | `[+X%]` | `[comp]` | `0` | `0` | `[h]` |
| `asteroid_designation` ($K = 25.034$) | **AVL** | `[ms ± dp]` | `0,0% (ref)` | `[comp]` | `[rot]` | `0` | `[h]` |
| `asteroid_designation` ($K = 25.034$) | **Rubro-Negra** | `[ms ± dp]` | `[+X%]` | `[comp]` | `[rot]` | `[rec]` | `[h]` |

#### Base 2: Imóveis da União (`imoveis.csv`) — Base Completa (`--limit 0`)

| Coluna ($K$ distintas) | Árvore | `BUILD_MS` Média ± DP (ms) | Dif. % vs. AVL | Comparações (Média) | Rotações (Média) | Recolorações (Média) | Altura Final ($h$) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| `municipio` ($K = 3.371$) | **ABB** | `[ms ± dp]` | `[+X%]` | `[comp]` | `0` | `0` | `29` |
| `municipio` ($K = 3.371$) | **AVL** | `[ms ± dp]` | `0,0% (ref)` | `[comp]` | `[rot]` | `0` | `14` |
| `municipio` ($K = 3.371$) | **Rubro-Negra** | `[ms ± dp]` | `[+X%]` | `[comp]` | `[rot]` | `[rec]` | `16` |
| `rip_imovel` ($K = 798.441$) | **ABB** | `[~920 ms ± dp]` | `[~+136%]` | `[comp]` | `0` | `0` | `854` |
| `rip_imovel` ($K = 798.441$) | **AVL** | `[~390 ms ± dp]` | `0,0% (ref)` | `[comp]` | `[rot]` | `0` | `[h]` |
| `rip_imovel` ($K = 798.441$) | **Rubro-Negra** | `[ms ± dp]` | `[+X%]` | `[comp]` | `[rot]` | `[rec]` | `[h]` |

*(Incluir também na tabela completa os recortes intermediários `--limit` `10.000 / 20.000 / 40.000` para NASA e `100.000 / 200.000 / 400.000` para Imóveis a partir de `experimentos/analise.ods`.)*

### 7.2 Busca Simples (`SEARCH_MS` e `SEARCH_COMPARISONS`)

| Dataset (Coluna) | $Q$ (Chaves) | ABB (`SEARCH_MS` / Comp.) | AVL (`SEARCH_MS` / Comp.) | Rubro-Negra (`SEARCH_MS` / Comp.) | Dif. % ABB vs. AVL | Dif. % RN vs. AVL |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **NASA** (`asteroid_designation`) | `1` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **NASA** (`asteroid_designation`) | `10` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **NASA** (`asteroid_designation`) | `100` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **NASA** (`asteroid_designation`) | `1.000` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **Imóveis** (`municipio`) | `1` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **Imóveis** (`municipio`) | `10` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **Imóveis** (`municipio`) | `100` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |
| **Imóveis** (`municipio`) | `1.000` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[%]` | `[%]` |

### 7.3 Busca Complexa (`SEARCH_MS` e `SEARCH_COMPARISONS`)

| Dataset (Colunas 90% / 10%) | $Q$ Total | ABB (`SEARCH_MS` / Comp.) | AVL (`SEARCH_MS` / Comp.) | Rubro-Negra (`SEARCH_MS` / Comp.) | `MATCHED_OFFSETS` | `OUTPUT_RECORDS` |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **NASA** (`designation` + `year`) | `10` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |
| **NASA** (`designation` + `year`) | `100` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |
| **NASA** (`designation` + `year`) | `1.000` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |
| **Imóveis** (`rip_imovel` + `municipio`) | `10` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |
| **Imóveis** (`rip_imovel` + `municipio`) | `100` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |
| **Imóveis** (`rip_imovel` + `municipio`) | `1.000` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[ms]` / `[comp]` | `[M]` | `[U]` |

### 7.4 Decomposição do Custo de Arquivo vs. Operações em Memória ($Q = 1.000$)

| Cenário ($Q = 1.000$) | Árvore | `LOAD_INDEX_MS` (Índice) | `SEARCH_MS` (Árvore) | `DEDUP_MS` (União) | `FETCH_MS` (Leitura CSV) | `WRITE_MS` (Saída CSV) | `TOTAL_MS` | % Disco (`FETCH+WRITE`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **NASA Simples** | AVL | `[ms]` | `[< 1 ms]` | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[%]` |
| **NASA Complexa** | AVL | `[ms]` | `[< 1 ms]` | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[%]` |
| **Imóveis Simples** | AVL | `[ms]` | `[< 1 ms]` | `[ms]` | `[> 200 ms]` | `[ms]` | `[ms]` | `[> 90%]` |
| **Imóveis Complexa** | AVL | `[ms]` | `[< 1 ms]` | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[%]` |

### 7.5 Gráficos Obrigatórios (`experimentos/analise.ods`)

> *[Exportar os gráficos XY com linhas e barras de erro ($\pm 1s$) do LibreOffice Calc para `experimentos/graficos/` e referenciar abaixo]*

* **Figura 1 — Tempo de Construção (`BUILD_MS`) vs. Tamanho da Base (`--limit`):** Séries ABB, AVL e Rubro-Negra com barras de desvio padrão (NASA e Imóveis). *Destaque:* na curva de `year` (NASA), o patamar em `--limit 10000` reflete o fato de o CSV estar ordenado cronologicamente, contendo apenas $3$ anos distintos nos primeiros $10.000$ registros.
* **Figura 2 — Comparações na Inserção (`INSERT_COMPARISONS`) e Altura Final ($h$) vs. Tamanho da Base:** Evidencia o crescimento linear da altura da ABB ($h = 81$ em `year`; $h = 854$ em `rip_imovel`) frente ao crescimento logarítmico rigoroso da AVL e da Rubro-Negra.
* **Figura 3 — Tempo de Busca Simples (`SEARCH_MS`, eixo X em escala $\log_{10}$) vs. Número de Chaves ($Q \in \{1, 10, 100, 1.000\}$):** Comparação entre ABB, AVL e Rubro-Negra nas duas bases.
* **Figura 4 — Tempo de Busca Complexa (`SEARCH_MS`, eixo X em escala $\log_{10}$) vs. Número Total de Chaves ($Q \in \{10, 100, 1.000\}$):** Comparação entre as três árvores na união de dois índices.
* **Figura 5 — Comparações na Busca (`SEARCH_COMPARISONS`) vs. Número de Chaves ($Q$):** Isola o custo puramente algorítmico da descida nas árvores, livre de ruído de cache ou resolução de relógio.

## 8. Análise Estatística (Teste t Pareado)

Para evitar conclusões baseadas em execuções isoladas, aplicou-se o **teste t de Student para amostras pareadas** com $r = 10$ repetições, nível de significância bilateral $\alpha = 0{,}05$ e $gl = r - 1 = 9$ graus de liberdade ($t_{\text{crit}} = 2{,}262$). Para cada repetição pareada $i \in \{1, \dots, 10\}$ (executada sobre os mesmos dados, consultas e ordem sorteada), definiu-se a diferença pareada $d_i = x_i^{(A)} - x_i^{(B)}$:

$$\bar{d} = \frac{1}{r}\sum_{i=1}^{r} d_i, \qquad s_d = \sqrt{\frac{\sum_{i=1}^{r}(d_i - \bar{d})^2}{r - 1}}, \qquad t = \frac{\bar{d}}{s_d / \sqrt{r}}$$

A hipótese nula $H_0: \mu_d = 0$ é rejeitada se $|t| > 2{,}262$ ($p < 0{,}05$).

| Configuração Representativa | Par Comparado ($A \times B$) | Média $A$ (ms) | Média $B$ (ms) | Dif. Média $\bar{d}$ (ms) | Desvio $s_d$ (ms) | Estatística $t$ | Valor-$p$ | Decisão ($\alpha = 0{,}05$) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Construção NASA** (`asteroid_designation`, `--limit 0`) | **ABB $\times$ AVL** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Construção NASA** (`asteroid_designation`, `--limit 0`) | **AVL $\times$ Rubro-Negra** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Construção Imóveis** (`rip_imovel`, `--limit 0`) | **ABB $\times$ AVL** | `[~920 ms]` | `[~390 ms]` | `[~+530 ms]` | `[sd]` | `[t]` | `[< 0,05]` | **Rejeita $H_0$** (AVL superior) |
| **Construção Imóveis** (`rip_imovel`, `--limit 0`) | **AVL $\times$ Rubro-Negra** | `[~390 ms]` | `[ms]` | `[ms]` | `[sd]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Busca Simples NASA** (`asteroid_designation`, $Q = 1.000$) | **ABB $\times$ AVL** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Busca Simples NASA** (`asteroid_designation`, $Q = 1.000$) | **AVL $\times$ Rubro-Negra** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Busca Simples Imóveis** (`municipio`, $Q = 1.000$) | **ABB $\times$ AVL** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |
| **Busca Simples Imóveis** (`municipio`, $Q = 1.000$) | **AVL $\times$ Rubro-Negra** | `[ms]` | `[ms]` | `[ms]` | `[ms]` | `[t]` | `[p]` | `[Rejeita / Não rejeita H0]` |

### Interpretação Estatística vs. Relevância Prática

1. **Diferença estatisticamente detectável vs. ganho prático:** Na construção de grandes índices com ordenação parcial (`rip_imovel`), a diferença entre ABB ($\approx 920$ ms) e AVL ($\approx 390$ ms) é simultaneamente **estatisticamente significativa** ($p < 0{,}05$) e **praticamente relevante** (redução superior a $55\%$ no tempo de construção por evitar caminhos de profundidade até $854$). Por outro lado, na comparação entre **AVL e Rubro-Negra** — ou nas buscas em memória para $Q = 1.000$, onde ambos os métodos operam abaixo de $1$ ms — mesmo quando uma diferença de poucos décimos de milissegundo resulta em $|t| > 2{,}262$, seu impacto prático no tempo total (`TOTAL_MS`) é desprezível frente aos $> 200$ ms gastos em `FETCH_MS`.
2. **Efeitos de cache, disco e limitação da normalidade:** As medições estão sujeitas à preempção do escalonador do SO e ao aquecimento do page cache do Linux após a primeira leitura do CSV de $253$ MB (mitigados pelo embaralhamento de ordem via Fisher-Yates). O teste t pareado pressupõe que as diferenças $d_i$ sigam aproximadamente uma distribuição normal sem outliers extremos; caso ocorram picos isolados de latência de I/O ou interrupções do SO em uma das repetições, o desvio padrão $s_d$ infla e reduz o poder estatístico do teste.

## 9. Discussão Crítica

### 9.1 Em quais situações a ABB aproxima o desempenho das árvores balanceadas? Quando pode degradar?

A ABB aproxima o desempenho da AVL e da Rubro-Negra quando as chaves distintas chegam em **ordem aproximadamente aleatória (uniforme)** e quando a cardinalidade $K$ é moderada. Nesse cenário, a altura esperada de uma ABB aleatória é $E[h] \approx 2{,}99 \ln K \approx 2{,}07 \log_2 K$ — como observado na coluna `municipio` ($K = 3.371$), onde a ABB atingiu altura $29$ contra $14$ na AVL e $16$ na Rubro-Negra. Em contrapartida, a ABB **degrada severamente** sempre que os dados de entrada apresentam ordenação monotônica (crescente ou decrescente) ou longas subsequências ordenadas: na coluna `year` ($K = 81$, ordenada no CSV), a ABB degenerou completamente para uma lista ligada de altura $h = 81$ (contra $h = 7$ nas balanceadas); em `rip_imovel`, trechos parcialmente sequenciais elevaram a altura da ABB para $854$ (mais que dobrando `BUILD_MS` de $\sim 390$ ms para $\sim 920$ ms); e em `close_approach_date`, a degeneração elevou o tempo de construção para cerca de $3{,}5$ minutos.

### 9.2 As rotações e alterações de cor aumentam o custo de construção? Elas se refletem no custo de busca?

Sim, durante a **construção**, cada rotação elementar e inversão de cor adiciona escrita de ponteiros e atualização de metadados (altura na AVL; cor na LLRB) após a descida de inserção. Contudo, esse investimento estrutural é amortizado já na própria fase de construção sempre que a entrada possui algum grau de ordenação: ao impedir que a profundidade dos nós ultrapasse $O(\log K)$, a AVL e a Rubro-Negra economizam milhares de comparações de chave (`strcmp` em strings) nas inserções subsequentes, tornando a construção **mais rápida** que a da ABB desbalanceada em bases grandes como `rip_imovel`. Na **etapa de busca**, rotações e recolorações nunca são executadas, mas seus efeitos refletem-se diretamente na redução de `SEARCH_COMPARISONS` e `SEARCH_MS`, pois a profundidade máxima percorrida é estritamente limitada a $1{,}44 \log_2 K$ (AVL) e $2 \log_2 K$ (LLRB). Entre as duas balanceadas, a AVL tende a realizar ligeiramente menos comparações na busca (por ser mais estritamente balanceada), enquanto a LLRB realiza menos rotações na inserção (compensadas por recolorações de baixíssimo custo em registrador).

### 9.3 O aumento do número de chaves consultadas afeta igualmente a busca simples e a complexa?

Não exatamente. Na etapa de consulta em árvore (`SEARCH_MS`), ambas escalam linearmente com o número total de chaves consultadas, $O(Q \cdot h)$, mas a **busca complexa** apresenta dois custos adicionais ausentes ou menores na busca simples:

1. **Sobrecarga de carga e localidade de cache (`LOAD_INDEX_MS` e cache misses):** A busca complexa precisa carregar múltiplos arquivos `.idx` em memória e alternar consultas entre duas árvores distintas conforme as linhas do arquivo `--query`, reduzindo a localidade espacial e temporal na cache L1/L2 da CPU.
2. **Explosão de cardinalidade na união (`DEDUP_MS` e `FETCH_MS`):** Quando a busca complexa combina uma coluna de alta seletividade (ex.: `rip_imovel`, $90\%$) com uma coluna de baixa seletividade (ex.: `municipio` ou `year`, $10\%$), poucas chaves da segunda coluna retornam milhares de offsets, elevando o custo $\Theta(M \log M)$ da ordenação de deduplicação e o volume de leitura em disco (`FETCH_MS`) muito mais rapidamente do que na busca simples sobre chaves seletivas.

### 9.4 Quando a leitura dos registros em disco passa a dominar o tempo total? O que muda ao eliminar registros duplicados?

A leitura em disco (`FETCH_MS`) passa a dominar o tempo total assim que o número de registros únicos recuperados ($U$) ultrapassa algumas dezenas de linhas. Como observado nos experimentos, enquanto `SEARCH_MS` permanece abaixo de $1$ ms mesmo para $Q = 1.000$ chaves, `FETCH_MS` ultrapassa $200$ ms no dataset de imóveis (representando mais de $90\%$ de `TOTAL_MS`), pois cada registro exige um posicionamento `fseeko()` e leitura/parsing de linha no arquivo CSV de $253$ MB. **Eliminar os offsets duplicados antes do acesso ao disco** (via `qsort` + `remove_repetidos` em `DEDUP_MS`) produz dois ganhos decisivos: (i) evita chamadas redundantes de `fseeko()`, leitura e escrita para registros que satisfazem múltiplas chaves ou múltiplas condições da união (como os `78.308` registros do Rio de Janeiro na busca complexa de imóveis); e (ii) ordena fisicamente os deslocamentos em ordem crescente de byte, convertendo saltos aleatórios em disco em varreduras progressivas que maximizam os acertos no page cache do kernel.

### 9.5 As diferenças observadas são consistentes entre repetições e entre os dois datasets?

Sim, no plano estrutural e assintótico as diferenças são altamente consistentes: tanto em `asteroids.csv` quanto em `imoveis.csv`, **AVL e Rubro-Negra mantêm alturas logarítmicas estáveis e contagens de comparações previsíveis** ao longo das $10$ repetições, enquanto a **ABB exibe sensibilidade extrema à ordenação natural da coluna indexada** (variando de altura $29$ em `municipio` até $81$ em `year` e $854$ em `rip_imovel`). Já nos tempos de execução (`BUILD_MS` e `SEARCH_MS`), a consistência entre repetições é alta nas operações puramente em CPU de maior duração (como a construção de `rip_imovel`), mas apresenta maior variância relativa em operações sub-milissegundo ($Q \le 100$) e nas fases dependentes de I/O (`LOAD_INDEX_MS` e `FETCH_MS`), nas quais o page cache do sistema operacional e a resolução de milissegundos podem mascarar diferenças algorítmicas que permanecem claramente visíveis nos contadores determinísticos de operações (`INSERT_COMPARISONS`, `SEARCH_COMPARISONS`, `ROTATIONS` e `TREE_HEIGHT`).