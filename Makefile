# Compilador e flags
# _FILE_OFFSET_BITS=64: off_t de 64 bits em fseeko/ftello (offsets acima de 2 GB)
CC = gcc
CFLAGS = -Wall -Wextra -pedantic -g -O2 -D_FILE_OFFSET_BITS=64 $(INCLUDES)

# Pastas do código-fonte: com -I, os #include usam só o nome do arquivo
PASTAS = src src/leitura src/arvores src/indice src/persistencia
INCLUDES = $(addprefix -I, $(PASTAS))

# Executável principal
TARGET = trabalho

# Todos os arquivos objeto do executável principal
OBJS = src/main.o src/cli.o src/consulta.o \
       src/leitura/item.o src/leitura/reader.o src/leitura/reader_nasa.o src/leitura/reader_imoveis.o \
       src/arvores/abb.o src/arvores/avl.o src/arvores/rubro_negra.o \
       src/indice/indice.o src/indice/chave.o src/indice/offsets.o \
       src/persistencia/persistencia.o src/persistencia/binario.o

# Objetos reaproveitados pelo gerador de consultas (leitura dos CSVs e chaves)
OBJS_GERADOR = src/leitura/item.o src/leitura/reader.o src/leitura/reader_nasa.o src/leitura/reader_imoveis.o \
               src/indice/chave.o src/persistencia/binario.o

# Todos os headers: se qualquer .h mudar, os .o são recompilados
HEADERS = $(foreach pasta, $(PASTAS), $(wildcard $(pasta)/*.h))

# Regra principal
all: $(TARGET)

# Linkagem do executável 'trabalho'
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lm

# Regra genérica: .c -> .o
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Programas dos experimentos: gerador de consultas e execução das repetições
experimentos: gerar_consultas rodar_experimentos

gerar_consultas: src/experimentos/gerar_consultas.c $(OBJS_GERADOR) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/experimentos/gerar_consultas.c $(OBJS_GERADOR) -lm

rodar_experimentos: src/experimentos/rodar_experimentos.c $(TARGET)
	$(CC) $(CFLAGS) -o $@ src/experimentos/rodar_experimentos.c

# Remove os compilados
clean:
	rm -f $(OBJS) $(TARGET) gerar_consultas rodar_experimentos

.PHONY: all clean experimentos
