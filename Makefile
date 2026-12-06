# Compilador e Flags obrigatórias
# _FILE_OFFSET_BITS=64: off_t de 64 bits em fseeko/ftello (offsets acima de 2 GB)
CC = gcc
CFLAGS = -Wall -Wextra -pedantic -g -O2 -D_FILE_OFFSET_BITS=64

# Executável final
TARGET = trabalho

# Todos os arquivos objeto
OBJS = cli.o item.o reader.o reader_nasa.o reader_imoveis.o \
       chave.o offsets.o abb.o avl.o rubro_negra.o indice.o consulta.o main.o

# Todos os headers: se qualquer .h mudar, os .o são recompilados
HEADERS = $(wildcard *.h)

# Regra principal
all: $(TARGET)

# Regra de linkagem (Gera o executável 'trabalho')
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) -lm

# Regras de compilação genéricas para transformar .c em .o
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Regra para limpar os compilados
clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean
