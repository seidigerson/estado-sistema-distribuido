#include "projeto.h"

// ---------- o id de 46 bits ----------

// junta as 3 partes num número só, empurrando cada uma pra sua posição
unsigned long long montar_id(int estado, int municipio, unsigned long long pessoa)
{
    unsigned long long id;

    id = (unsigned long long) estado << (BITS_MUNICIPIO + BITS_PESSOA);
    id = id | ((unsigned long long) municipio << BITS_PESSOA);
    id = id | pessoa;

    return id & MASCARA_ID;
}

int id_estado(unsigned long long id)
{
    return (id & MASCARA_ID) >> (BITS_MUNICIPIO + BITS_PESSOA);
}

int id_municipio(unsigned long long id)
{
    unsigned long long mascara = (1ULL << BITS_MUNICIPIO) - 1;

    return ((id & MASCARA_ID) >> BITS_PESSOA) & mascara;
}

unsigned long long id_pessoa(unsigned long long id)
{
    unsigned long long mascara = (1ULL << BITS_PESSOA) - 1;

    return id & mascara;
}

// mostra o id de um jeito fácil de ler: estado-município-pessoa (ex: 1-3-25)
void id_para_texto(unsigned long long id, char *texto)
{
    sprintf(texto, "%d-%d-%llu", id_estado(id), id_municipio(id), id_pessoa(id));
}

// o contrário: lê o "1-3-25" e monta o id. devolve 0 se o texto estiver errado
unsigned long long texto_para_id(char *texto)
{
    int estado, municipio;
    unsigned long long pessoa;
    unsigned long long max_pessoa = (1ULL << BITS_PESSOA) - 1;

    if (sscanf(texto, "%d-%d-%llu", &estado, &municipio, &pessoa) != 3)
        return 0;
    if (estado < 1 || estado > (1 << BITS_ESTADO) - 1)
        return 0;
    if (municipio < 1 || municipio > (1 << BITS_MUNICIPIO) - 1)
        return 0;
    // no nosso estado só existem os municípios de 1 a TOTAL_MUNICIPIOS
    if (estado == NUMERO_ESTADO && municipio > TOTAL_MUNICIPIOS)
        return 0;
    if (pessoa < 1 || pessoa > max_pessoa)
        return 0;

    return montar_id(estado, municipio, pessoa);
}

// de onde a pessoa veio, em palavras
void origem_texto(unsigned long long id, char *texto)
{
    if (id_estado(id) == NUMERO_ESTADO)
        sprintf(texto, "%s", nome_municipio(id_municipio(id)));
    else
        sprintf(texto, "estado %d, município %d", id_estado(id), id_municipio(id));
}

// ---------- o cadastro (no banco do município) ----------

// devolve o id da pessoa nova (ou 0 se der erro)
unsigned long long cadastrar_pessoa(sqlite3 *db, int estado, int municipio, char *nome)
{
    char sql[200];
    char *comando;
    long long quantos;
    unsigned long long id;

    // o número da pessoa é quantos já tem nesse município + 1
    sprintf(sql, "SELECT COUNT(*) FROM usuarios WHERE estado = %d AND municipio = %d;", estado, municipio);
    quantos = ler_numero(db, sql);
    if (quantos < 0)
        return 0;

    id = montar_id(estado, municipio, quantos + 1);

    // o %q do sqlite arruma as aspas do nome (ex: D'Ávila)
    comando = sqlite3_mprintf("INSERT INTO usuarios (id, nome, estado, municipio) "
                              "VALUES (%lld, '%q', %d, %d);",
                              (long long) id, nome, estado, municipio);
    if (!executar(db, comando))
        id = 0;
    sqlite3_free(comando);

    return id;
}

// procura a pessoa pelo id e coloca o nome em "nome". devolve 0 se não achou
int buscar_nome(sqlite3 *db, unsigned long long id, char *nome)
{
    char sql[100];

    sprintf(sql, "SELECT nome FROM usuarios WHERE id = %lld;", (long long) id);
    return ler_texto(db, sql, nome);
}
