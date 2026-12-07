# Projeto 2 — Algoritmo e Estrutura de Dados (SCC0202)

Implementação em C de um sistema de indexação secundária em disco e recuperação direta de registros por deslocamento físico (`off_t`), utilizando **Árvore Binária de Busca (ABB)**, **Árvore AVL** e **Árvore Rubro-Negra Caída à Esquerda (LLRB)**.

> **Documentação Completa:** Toda a fundamentação teórica, layout binário do arquivo `.idx`, análise de complexidade assintótica, metodologia estatística (teste *t* pareado) e discussão experimental estão disponíveis em **[`RELATORIO.md`](RELATORIO.md)**.

---

## Visão Geral

O programa (`./trabalho`) opera sem carregar os arquivos CSV integralmente em memória principal, tanto na construção dos índices quanto nas consultas:

* **Indexação (`--mode index`):** Lê o arquivo de dados registro a registro em modo *streaming*, associa cada valor da coluna escolhida aos deslocamentos em bytes (`ftello`) de todas as suas ocorrências e serializa a topologia exata da árvore em um arquivo binário `.idx` autocontido.
* **Busca Simples e Complexa (`--mode search`):** Carrega apenas os índices necessários, resolve consultas por igualdade exata em uma coluna (busca simples) ou a união lógica (`OR`) entre múltiplas colunas (busca complexa), elimina *offsets* duplicados e recupera diretamente do CSV apenas os registros correspondentes via `fseeko()`.

---

## Estrutura do Repositório

```text
.
├── Makefile                    # Compilação do executável principal (trabalho)
├── README.md                   # Guia rápido de compilação e uso
├── RELATORIO.md                # Relatório técnico e experimental completo
├── consultas/                  # Arquivos de consulta de exemplo (KEY|coluna|valor)
│   ├── anos.txt
│   ├── complexa.txt
│   ├── imoveis_uf.txt
│   └── imoveis_complexa.txt
├── dados/                      # Bases CSV gerenciadas via Git LFS
│   ├── asteroids.csv           # Dataset NASA (--reader nasa)
│   └── imoveis.csv             # Dataset Imóveis da União (--reader imoveis)
└── src/
    ├── main.c                  # Ponto de entrada e fluxo de indexação
    ├── cli.{h,c}               # Parsing e validação dos argumentos de linha de comando
    ├── consulta.{h,c}          # Execução das buscas, união de offsets e métricas
    ├── arvores/                # TADs das estruturas de busca
    │   ├── abb.{h,c}           # ABB não balanceada (iterativa)
    │   ├── avl.{h,c}           # Árvore AVL
    │   └── rubro_negra.{h,c}   # Árvore Rubro-Negra (LLRB)
    ├── indice/                 # Camada polimórfica e manipulação de chaves/offsets
    │   ├── indice.{h,c}        # Interface unificada sobre os TADs de árvore
    │   ├── chave.{h,c}         # Tipagem (int, real, bool, texto) e comparação
    │   ├── offsets.{h,c}       # Vetor dinâmico de off_t por chave distinta
    │   └── metricas.h          # Contadores de comparações, rotações e recolorações
    ├── leitura/                # Leitores CSV especializados sem carga total em RAM
    │   ├── item.{h,c}          # TAD genérico de registro
    │   ├── reader.{h,c}        # Leitor base e acesso direto via reader_ler_em()
    │   ├── reader_nasa.{h,c}   # Parser do dataset de asteroides
    │   └── reader_imoveis.{h,c}# Parser do dataset de imóveis
    └── persistencia/           # Serialização binária e validação de integridade
        ├── binario.{h,c}       # Primitivas de leitura/escrita binária de largura fixa
        └── persistencia.{h,c}  # Cabeçalho, fingerprint stat() e reconstrução pré-ordem
