
# Exemplos de execução: uma indexação, uma busca simples e uma complexa para cada dataset.
# Saída gravada em exemplos_saida.txt com: bash exemplos.sh > exemplos_saida.txt
set -e
make

# Mostra o comando antes de executá-lo
roda() {
    echo "\$ $*"
    "$@"
}

echo "=== Asteroides: indexacao ==="
roda ./trabalho --mode index --reader nasa --input dados/asteroids.csv --tree avl \
  --key year --index indices/ano.avl.idx --limit 0
roda ./trabalho --mode index --reader nasa --input dados/asteroids.csv --tree rubro_negra \
  --key on_sentry_list --index indices/sentry.rb.idx --limit 0
echo "=== Asteroides: busca simples ==="
roda ./trabalho --mode search --reader nasa --input dados/asteroids.csv \
  --index indices/ano.avl.idx --query consultas/anos.txt --output resultados/anos.csv
echo "=== Asteroides: busca complexa ==="
roda ./trabalho --mode search --reader nasa --input dados/asteroids.csv \
  --index indices/ano.avl.idx --index indices/sentry.rb.idx \
  --query consultas/multiplas.txt --output resultados/multiplas.csv

echo "=== Imoveis: indexacao ==="
roda ./trabalho --mode index --reader imoveis --input dados/imoveis.csv --tree abb \
  --key uf --index indices/uf.abb.idx --limit 0
roda ./trabalho --mode index --reader imoveis --input dados/imoveis.csv --tree avl \
  --key municipio --index indices/municipio.avl.idx --limit 0
echo "=== Imoveis: busca simples ==="
roda ./trabalho --mode search --reader imoveis --input dados/imoveis.csv \
  --index indices/uf.abb.idx --query consultas/imoveis_uf.txt --output resultados/imoveis_uf.csv
echo "=== Imoveis: busca complexa ==="
roda ./trabalho --mode search --reader imoveis --input dados/imoveis.csv \
  --index indices/uf.abb.idx --index indices/municipio.avl.idx \
  --query consultas/imoveis_complexa.txt --output resultados/imoveis_complexa.csv
