# Compilador e Flags obrigatórias
# _FILE_OFFSET_BITS=64: off_t de 64 bits em fseeko/ftello (offsets acima de 2 GB)
CC = gcc
CFLAGS = -Wall -Wextra -pedantic -g -O2 -D_FILE_OFFSET_BITS=64 $(INCLUDES)

# Pastas do código-fonte: com -I, os #include usam só o nome do arquivo
PASTAS = src src/leitura src/arvores src/indice src/persistencia
INCLUDES = $(addprefix -I, $(PASTAS))

# Executável final
TARGET = trabalho

# Todos os arquivos objeto
# (o P4 acrescenta aqui o módulo de consultas, ex.: src/consulta.o)
OBJS = src/main.o src/cli.o src/consulta.o \
       src/leitura/item.o src/leitura/reader.o src/leitura/reader_nasa.o src/leitura/reader_imoveis.o \
       src/arvores/abb.o src/arvores/avl.o src/arvores/rubro_negra.o \
       src/indice/indice.o src/indice/chave.o src/indice/offsets.o \
       src/persistencia/persistencia.o src/persistencia/binario.o

# Todos os headers: se qualquer .h mudar, os .o são recompilados
HEADERS = $(foreach pasta, $(PASTAS), $(wildcard $(pasta)/*.h))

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
