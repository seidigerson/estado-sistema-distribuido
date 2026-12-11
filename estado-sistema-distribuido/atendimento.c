#include "projeto.h"

int pegar_mes(sqlite3 *db)
{
    long long mes = ler_numero(db, "SELECT valor FROM config WHERE chave = 'mes_atual';");

    if (mes < 0)
        return 1;
    return mes;
}

// quanto ainda tem no estoque ("vacina" ou "consulta"). -1 se der problema
int ver_estoque(sqlite3 *db, char *tipo)
{
    char sql[100];

    sprintf(sql, "SELECT quantidade FROM estoque WHERE tipo = '%s';", tipo);
    return ler_numero(db, sql);
}

// a pessoa é de fora se o estado ou o município dela não é o meu
int e_de_fora(unsigned long long id, int meu_municipio)
{
    if (id_estado(id) != NUMERO_ESTADO || id_municipio(id) != meu_municipio)
        return 1;
    return 0;
}

// atende a pessoa: tira 1 do estoque e guarda o registro.
// devolve o código do atendimento, ou 0 se não tinha estoque
int atender(sqlite3 *db, unsigned long long id, char *tipo, int meu_municipio)
{
    char sql[300];
    int de_fora = e_de_fora(id, meu_municipio);
    int sincronizado = 1;

    if (ver_estoque(db, tipo) <= 0)
        return 0;

    // se for de fora, fica pendente até o estado confirmar que recebeu
    if (de_fora)
        sincronizado = 0;

    sprintf(sql, "UPDATE estoque SET quantidade = quantidade - 1 WHERE tipo = '%s';", tipo);
    executar(db, sql);

    sprintf(sql, "INSERT INTO atendimentos (pessoa, tipo, mes, de_fora, sincronizado) "
                 "VALUES (%lld, '%s', %d, %d, %d);",
            (long long) id, tipo, pegar_mes(db), de_fora, sincronizado);
    executar(db, sql);

    // o último atendimento guardado é o que acabamos de fazer
    return ler_numero(db, "SELECT MAX(id) FROM atendimentos;");
}

// ---------- offline: mandar pro estado o que ficou pendente ----------

typedef struct {
    int achou;
    int codigo;
    unsigned long long id;
    char texto[100];
    int mes;
} Pendente;

// guarda a primeira linha do select na struct
static int guardar_pendente(void *destino, int colunas, char **v, char **nomes)
{
    Pendente *p = (Pendente *) destino;

    p->achou = 1;
    p->codigo = atoi(v[0]);
    p->id = (unsigned long long) atoll(v[1]);
    snprintf(p->texto, sizeof(p->texto), "%s", v[2]);
    p->mes = atoi(v[3]);
    return 0;
}

// manda um cadastro de cada vez, até acabar ou o estado cair. devolve quantos mandou
static int enviar_cadastros_pendentes(sqlite3 *db)
{
    Pendente p;
    char sql[100];
    int enviados = 0;

    while (1) {
        p.achou = 0;
        sqlite3_exec(db, "SELECT 0, id, nome, 0 FROM usuarios WHERE sincronizado = 0 LIMIT 1;",
                     guardar_pendente, &p, NULL);
        if (!p.achou)
            break;

        if (!enviar_pessoa_ao_estado(host_estado, p.id, p.texto))
            break;

        sprintf(sql, "UPDATE usuarios SET sincronizado = 1 WHERE id = %lld;", (long long) p.id);
        if (!executar(db, sql))
            break;
        enviados++;
    }
    return enviados;
}

// o mesmo, mas com os atendimentos de gente de fora
static int enviar_atendimentos_pendentes(sqlite3 *db, int meu_municipio)
{
    Pendente p;
    char sql[100];
    int enviados = 0;

    while (1) {
        p.achou = 0;
        sqlite3_exec(db, "SELECT id, pessoa, tipo, mes FROM atendimentos "
                         "WHERE de_fora = 1 AND sincronizado = 0 ORDER BY id LIMIT 1;",
                     guardar_pendente, &p, NULL);
        if (!p.achou)
            break;

        if (!enviar_atendimento_ao_estado(host_estado, p.codigo, p.id, p.texto, p.mes, meu_municipio))
            break;

        sprintf(sql, "UPDATE atendimentos SET sincronizado = 1 WHERE id = %d;", p.codigo);
        if (!executar(db, sql))
            break;
        enviados++;
    }
    return enviados;
}

// manda tudo que ficou pendente e pega o mês do estado. devolve 0 se o estado está fora do ar
int sincronizar(sqlite3 *db, int meu_municipio)
{
    int cadastros, atendimentos;

    if (!estado_no_ar(host_estado)) {
        printf("O estado está fora do ar. Tente de novo mais tarde.\n");
        return 0;
    }

    cadastros = enviar_cadastros_pendentes(db);
    atendimentos = enviar_atendimentos_pendentes(db, meu_municipio);
    printf("Enviei %d cadastros e %d atendimentos pro estado.\n", cadastros, atendimentos);

    atualizar_mes(db, meu_municipio);
    return 1;
}

// ---------- o mês ----------

// pergunta pro estado em que mês estamos. se ele já virou, renova o estoque
// (se o estado estiver fora do ar, não faz nada)
void atualizar_mes(sqlite3 *db, int meu_municipio)
{
    int mes, vacinas, consultas;
    char sql[200];

    if (!pegar_cota_do_estado(host_estado, meu_municipio, &mes, &vacinas, &consultas))
        return;
    if (mes <= pegar_mes(db))
        return;

    sprintf(sql, "UPDATE estoque SET quantidade = %d WHERE tipo = 'vacina';", vacinas);
    executar(db, sql);
    sprintf(sql, "UPDATE estoque SET quantidade = %d WHERE tipo = 'consulta';", consultas);
    executar(db, sql);
    sprintf(sql, "UPDATE config SET valor = %d WHERE chave = 'mes_atual';", mes);
    executar(db, sql);

    printf("\n>>> O mês virou! Agora é o mês %d: %d vacinas e %d consultas.\n",
           mes, vacinas, consultas);
}
