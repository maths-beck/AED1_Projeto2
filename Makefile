CC = gcc
CFLAGS = -Wall -Wextra -pedantic -g -O2 -D_FILE_OFFSET_BITS=64 $(INCLUDES)

PASTAS = src src/leitura src/arvores src/indice src/persistencia
INCLUDES = $(addprefix -I, $(PASTAS))

TARGET = trabalho

OBJS = src/main.o src/cli.o src/consulta.o \
       src/leitura/item.o src/leitura/reader.o src/leitura/reader_nasa.o src/leitura/reader_imoveis.o \
       src/arvores/abb.o src/arvores/avl.o src/arvores/rubro_negra.o \
       src/indice/indice.o src/indice/chave.o src/indice/offsets.o \
       src/persistencia/persistencia.o src/persistencia/binario.o

HEADERS = $(foreach pasta, $(PASTAS), $(wildcard $(pasta)/*.h))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lm

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# make experimentos: compila os dois programas dos experimentos.
# Primeiro garante que o trabalho (e todos os .o) já foi compilado.
experimentos: $(TARGET)
	$(CC) $(CFLAGS) -o gerar_consultas src/experimentos/gerar_consultas.c src/leitura/item.o src/leitura/reader.o src/leitura/reader_nasa.o src/leitura/reader_imoveis.o src/indice/chave.o src/persistencia/binario.o -lm
	$(CC) $(CFLAGS) -o rodar_experimentos src/experimentos/rodar_experimentos.c

clean:
	rm -f $(OBJS) $(TARGET) gerar_consultas rodar_experimentos

.PHONY: all clean experimentos