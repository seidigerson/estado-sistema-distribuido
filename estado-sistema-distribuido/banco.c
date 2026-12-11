#include "projeto.h"

sqlite3 *abrir_banco(char *caminho)
{
    sqlite3 *db;

    if (sqlite3_open(caminho, &db) != SQLITE_OK) {
        printf("Não consegui abrir o banco %s\n", caminho);
        return NULL;
    }
    return db;
}

// roda um comando sql que não devolve nada (criar tabela, inserir, atualizar)
int executar(sqlite3 *db, char *sql)
{
    char *erro = NULL;

    if (sqlite3_exec(db, sql, NULL, NULL, &erro) != SQLITE_OK) {
        printf("Erro no SQL: %s\n", erro);
        sqlite3_free(erro);
        return 0;
    }
    return 1;
}

// o sqlite chama essa função uma vez pra cada linha que o select achou
// aqui a gente só guarda o primeiro valor da linha
static int guardar_valor(void *destino, int colunas, char **valores, char **nomes)
{
    if (valores[0] != NULL)
        strcpy((char *) destino, valores[0]);
    return 0;
}

// roda um select e guarda o primeiro valor em "destino". devolve 0 se não achou nada
int ler_texto(sqlite3 *db, char *sql, char *destino)
{
    destino[0] = '\0';
    sqlite3_exec(db, sql, guardar_valor, destino, NULL);
    return destino[0] != '\0';
}

// igual ao de cima, mas pra números. devolve -1 se não achou
long long ler_numero(sqlite3 *db, char *sql)
{
    char texto[100];

    if (!ler_texto(db, sql, texto))
        return -1;
    return atoll(texto);
}

char *nome_municipio(int numero)
{
    char *nomes[] = {"", "Gotham", "Metropolis", "Atlântida", "Themyscira", "Star City",
                     "Central City", "Coast City", "Keystone", "Bludhaven", "Smallville"};

    // só tem 10 nomes aqui em cima
    if (numero < 1 || numero > 10)
        return "desconhecido";
    return nomes[numero];
}

// banco de cada município: só tem os dados dele (funciona sem internet)
void criar_banco_municipio(sqlite3 *db)
{
    char sql[200];

    // sincronizado = 0 quer dizer que o estado ainda não recebeu esse cadastro
    executar(db, "CREATE TABLE IF NOT EXISTS usuarios ("
                 "id INTEGER PRIMARY KEY, nome TEXT NOT NULL, "
                 "estado INTEGER NOT NULL, municipio INTEGER NOT NULL, "
                 "sincronizado INTEGER NOT NULL DEFAULT 0);");

    executar(db, "CREATE TABLE IF NOT EXISTS estoque ("
                 "tipo TEXT PRIMARY KEY, quantidade INTEGER NOT NULL);");

    executar(db, "CREATE TABLE IF NOT EXISTS config ("
                 "chave TEXT PRIMARY KEY, valor INTEGER NOT NULL);");

    // de_fora = 1 se a pessoa não é do meu município
    // sincronizado = 0 quer dizer que o estado ainda não sabe desse atendimento
    executar(db, "CREATE TABLE IF NOT EXISTS atendimentos ("
                 "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                 "pessoa INTEGER NOT NULL, "
                 "tipo TEXT NOT NULL, "
                 "mes INTEGER NOT NULL, "
                 "de_fora INTEGER NOT NULL, "
                 "sincronizado INTEGER NOT NULL);");

    sprintf(sql, "INSERT OR IGNORE INTO estoque VALUES ('vacina', %d);", VACINAS_POR_MES);
    executar(db, sql);

    sprintf(sql, "INSERT OR IGNORE INTO estoque VALUES ('consulta', %d);", CONSULTAS_POR_MES);
    executar(db, sql);

    executar(db, "INSERT OR IGNORE INTO config VALUES ('mes_atual', 1);");
}

// banco do estado: cadastro de todo mundo e a conta de quem atendeu quem
void criar_banco_estado(sqlite3 *db)
{
    char sql[200];
    int i;

    executar(db, "CREATE TABLE IF NOT EXISTS usuarios ("
                 "id INTEGER PRIMARY KEY, nome TEXT NOT NULL, "
                 "estado INTEGER NOT NULL, municipio INTEGER NOT NULL);");

    // vacinas e consultas = a cota do mês atual de cada município
    // ajuste = quanto vai somar (ou tirar) na cota do mês que vem
    executar(db, "CREATE TABLE IF NOT EXISTS municipios ("
                 "numero INTEGER PRIMARY KEY, nome TEXT NOT NULL, "
                 "vacinas INTEGER NOT NULL, consultas INTEGER NOT NULL, "
                 "ajuste_vacinas INTEGER NOT NULL DEFAULT 0, "
                 "ajuste_consultas INTEGER NOT NULL DEFAULT 0);");

    executar(db, "CREATE TABLE IF NOT EXISTS config ("
                 "chave TEXT PRIMARY KEY, valor INTEGER NOT NULL);");

    // o UNIQUE evita contar a mesma dose duas vezes se o município mandar de novo
    // enviado_federal = 0 quer dizer que a federal ainda não foi avisada
    executar(db, "CREATE TABLE IF NOT EXISTS atendimentos_fora ("
                 "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                 "codigo_local INTEGER NOT NULL, "
                 "pessoa INTEGER NOT NULL, "
                 "tipo TEXT NOT NULL, "
                 "mes INTEGER NOT NULL, "
                 "estado_atendeu INTEGER NOT NULL, "
                 "municipio_atendeu INTEGER NOT NULL, "
                 "enviado_federal INTEGER NOT NULL DEFAULT 0, "
                 "UNIQUE (estado_atendeu, municipio_atendeu, codigo_local));");

    for (i = 1; i <= TOTAL_MUNICIPIOS; i++) {
        sprintf(sql, "INSERT OR IGNORE INTO municipios (numero, nome, vacinas, consultas) "
                     "VALUES (%d, '%s', %d, %d);",
                i, nome_municipio(i), VACINAS_POR_MES, CONSULTAS_POR_MES);
        executar(db, sql);
    }

    executar(db, "INSERT OR IGNORE INTO config VALUES ('mes_atual', 1);");
}
