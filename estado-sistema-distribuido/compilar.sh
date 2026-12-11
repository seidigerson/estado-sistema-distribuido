set -e

# o rpcgen lê o saude.x e gera os arquivos de rede na pasta "gerado" (não precisa mexer neles)
mkdir -p gerado
cp saude.x gerado/
cd gerado
rpcgen saude.x
cd ..

FLAGS="-Wall -Wno-unused-variable -I/usr/include/tirpc -Igerado"

gcc -Wall -o criar_bancos criar_bancos.c banco.c -lsqlite3
gcc $FLAGS -o estado estado.c federal.c pessoa.c banco.c gerado/saude_svc.c gerado/saude_xdr.c -lsqlite3 -ltirpc
gcc $FLAGS -o municipio municipio.c atendimento.c cliente.c pessoa.c banco.c gerado/saude_clnt.c gerado/saude_xdr.c -lsqlite3 -ltirpc
gcc -Wall -o federal_falsa federal_falsa.c

echo "Compilou!"
