#include <sys/stat.h>
#include "projeto.h"

int main()
{
    char caminho[100];
    sqlite3 *db;
    int i;

    mkdir("dados", 0755);

    db = abrir_banco("dados/estado.db");
    if (db == NULL)
        return 1;
    criar_banco_estado(db);
    sqlite3_close(db);
    printf("Banco do estado %s criado.\n", NOME_ESTADO);

    for (i = 1; i <= TOTAL_MUNICIPIOS; i++) {
        sprintf(caminho, "dados/municipio_%d.db", i);
        db = abrir_banco(caminho);
        if (db == NULL)
            return 1;
        criar_banco_municipio(db);
        sqlite3_close(db);
        printf("Banco de %s criado.\n", nome_municipio(i));
    }

    printf("Pronto!\n");
    return 0;
}
