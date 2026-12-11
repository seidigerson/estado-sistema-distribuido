#include "projeto.h"
#include "saude.h"

// o estado fica rodando e guarda tudo no dados/estado.db
static sqlite3 *db_estado = NULL;

static void garantir_banco_estado()
{
    if (db_estado == NULL) {
        db_estado = abrir_banco("dados/estado.db");
    }
}

// o ajuste de vacina e o de consulta ficam em colunas diferentes
static char *coluna_ajuste(char *tipo)
{
    if (strcmp(tipo, "vacina") == 0)
        return "ajuste_vacinas";
    return "ajuste_consultas";
}

// ---------- conversa com a federal (professor) ----------

// avisa a federal que uma pessoa de OUTRO estado foi atendida aqui. devolve 1 se ela confirmou
static int avisar_federal(unsigned long long pessoa, char *tipo, int mes)
{
    char mensagem[100];
    char resposta[100];

    sprintf(mensagem, "ATENDIMENTO %d %d %s %d\n", id_estado(pessoa), id_municipio(pessoa), tipo, mes);

    if (!falar_com_federal(mensagem, resposta, sizeof(resposta)))
        return 0;
    return strncmp(resposta, "OK", 2) == 0;
}

typedef struct {
    int achou;
    int codigo;
    unsigned long long pessoa;
    char tipo[20];
    int mes;
} Pendente;

static int guardar_pendente(void *destino, int colunas, char **v, char **nomes)
{
    Pendente *p = (Pendente *) destino;

    p->achou = 1;
    p->codigo = atoi(v[0]);
    p->pessoa = (unsigned long long) atoll(v[1]);
    snprintf(p->tipo, sizeof(p->tipo), "%s", v[2]);
    p->mes = atoi(v[3]);
    return 0;
}

// tenta de novo mandar pra federal o que ela não recebeu antes
static void reenviar_para_federal()
{
    Pendente p;
    char sql[100];

    while (1) {
        p.achou = 0;
        sqlite3_exec(db_estado, "SELECT id, pessoa, tipo, mes FROM atendimentos_fora "
                                "WHERE enviado_federal = 0 ORDER BY id LIMIT 1;",
                     guardar_pendente, &p, NULL);
        if (!p.achou)
            break;

        if (!avisar_federal(p.pessoa, p.tipo, p.mes))
            break;

        sprintf(sql, "UPDATE atendimentos_fora SET enviado_federal = 1 WHERE id = %d;", p.codigo);
        if (!executar(db_estado, sql))
            break;
    }
}

// pergunta pra federal quantas pessoas do nosso estado foram atendidas em outros estados
// e tira isso da cota dos municípios de origem
static void buscar_ajustes_na_federal()
{
    char mensagem[50];
    char resposta[8192];
    char tipo[20];
    char sql[200];
    char *linha;
    int municipio, quantidade;

    sprintf(mensagem, "AJUSTES %d\n", NUMERO_ESTADO);

    if (!falar_com_federal(mensagem, resposta, sizeof(resposta))) {
        printf("[ESTADO] Federal fora do ar, fechando o mês sem os ajustes de outros estados.\n");
        return;
    }

    // a federal responde uma linha por município: "municipio tipo quantidade"
    linha = strtok(resposta, "\n");
    while (linha != NULL) {
        if (sscanf(linha, "%d %19s %d", &municipio, tipo, &quantidade) == 3) {
            sprintf(sql, "UPDATE municipios SET %s = %s - %d WHERE numero = %d;",
                    coluna_ajuste(tipo), coluna_ajuste(tipo), quantidade, municipio);
            executar(db_estado, sql);
            printf("[ESTADO] Federal: %s perde %d de %s\n", nome_municipio(municipio), quantidade, tipo);
        }
        linha = strtok(NULL, "\n");
    }
}

// ---------- funções que o município chama por RPC ----------

// teste rápido de conexão
int *ping_1_svc(void *argp, struct svc_req *rqstp)
{
    static int resposta = 1;

    garantir_banco_estado();
    return &resposta;
}

// guarda o cadastro da pessoa no banco do estado
int *cadastrar_pessoa_estado_1_svc(DadosPessoa *dados, struct svc_req *rqstp)
{
    static int ok;
    char *sql;
    char texto_id[40];

    garantir_banco_estado();
    ok = 0;
    if (db_estado == NULL)
        return &ok;

    sql = sqlite3_mprintf("INSERT OR REPLACE INTO usuarios (id, nome, estado, municipio) "
                          "VALUES (%lld, '%q', %d, %d);",
                          (long long) dados->id, dados->nome, dados->estado, dados->municipio);
    ok = executar(db_estado, sql);
    sqlite3_free(sql);

    id_para_texto(dados->id, texto_id);
    printf("[ESTADO] Cadastro recebido: %s (%s)\n", dados->nome, texto_id);
    return &ok;
}

// procura o nome de uma pessoa pelo id. devolve texto vazio se não achar
char **buscar_pessoa_estado_1_svc(u_quad_t *id, struct svc_req *rqstp)
{
    static char nome[100];
    static char *resultado;
    char sql[120];
    char texto_id[40];

    garantir_banco_estado();
    nome[0] = '\0';
    resultado = nome;

    if (db_estado == NULL)
        return &resultado;

    sprintf(sql, "SELECT nome FROM usuarios WHERE id = %lld;", (long long) (*id));
    ler_texto(db_estado, sql, nome);

    id_para_texto(*id, texto_id);
    if (strlen(nome) > 0)
        printf("[ESTADO] Consulta do id %s: achei %s\n", texto_id, nome);
    else
        printf("[ESTADO] Consulta do id %s: não achei\n", texto_id);

    return &resultado;
}

// registra um atendimento de pessoa de fora e já faz a conta do próximo mês:
// quem atendeu ganha 1, e o município de origem da pessoa perde 1
int *registrar_atendimento_fora_1_svc(DadosAtendimento *at, struct svc_req *rqstp)
{
    static int ok;
    char sql[400];
    char texto_id[40];
    int origem_estado = id_estado(at->pessoa);
    int origem_municipio = id_municipio(at->pessoa);
    int da_federal;

    garantir_banco_estado();
    ok = 0;
    if (db_estado == NULL)
        return &ok;

    // se a pessoa é do nosso estado não precisa avisar a federal
    da_federal = (origem_estado == NUMERO_ESTADO);

    sprintf(sql, "INSERT OR IGNORE INTO atendimentos_fora "
                 "(codigo_local, pessoa, tipo, mes, estado_atendeu, municipio_atendeu, enviado_federal) "
                 "VALUES (%d, %lld, '%s', %d, %d, %d, %d);",
            at->codigo_local, (long long) at->pessoa, at->tipo, at->mes,
            at->estado_atendeu, at->municipio_atendeu, da_federal);
    ok = executar(db_estado, sql);

    // se não inseriu nada, esse atendimento já tinha chegado antes: não conta de novo
    if (ok && ler_numero(db_estado, "SELECT changes();") == 1) {
        sprintf(sql, "UPDATE municipios SET %s = %s + 1 WHERE numero = %d;",
                coluna_ajuste(at->tipo), coluna_ajuste(at->tipo), at->municipio_atendeu);
        executar(db_estado, sql);

        if (origem_estado == NUMERO_ESTADO) {
            sprintf(sql, "UPDATE municipios SET %s = %s - 1 WHERE numero = %d;",
                    coluna_ajuste(at->tipo), coluna_ajuste(at->tipo), origem_municipio);
            executar(db_estado, sql);
        } else if (avisar_federal(at->pessoa, at->tipo, at->mes)) {
            sprintf(sql, "UPDATE atendimentos_fora SET enviado_federal = 1 "
                         "WHERE estado_atendeu = %d AND municipio_atendeu = %d AND codigo_local = %d;",
                    at->estado_atendeu, at->municipio_atendeu, at->codigo_local);
            executar(db_estado, sql);
        }
    }

    id_para_texto(at->pessoa, texto_id);
    printf("[ESTADO] Atendimento de fora: pessoa %s (%s) atendida em %s\n",
           texto_id, at->tipo, nome_municipio(at->municipio_atendeu));

    return &ok;
}

// devolve o mês atual e a cota do município
Cota *pegar_cota_1_svc(int *municipio, struct svc_req *rqstp)
{
    static Cota cota;
    char sql[100];

    garantir_banco_estado();
    cota.mes = 1;
    cota.vacinas = VACINAS_POR_MES;
    cota.consultas = CONSULTAS_POR_MES;

    if (db_estado == NULL)
        return &cota;

    cota.mes = ler_numero(db_estado, "SELECT valor FROM config WHERE chave = 'mes_atual';");

    sprintf(sql, "SELECT vacinas FROM municipios WHERE numero = %d;", *municipio);
    cota.vacinas = ler_numero(db_estado, sql);
    sprintf(sql, "SELECT consultas FROM municipios WHERE numero = %d;", *municipio);
    cota.consultas = ler_numero(db_estado, sql);

    return &cota;
}

// finaliza o mês pra todo mundo: calcula a cota nova de cada município e passa pro mês seguinte.
// os municípios descobrem o mês novo na próxima vez que falarem com o estado
int *finalizar_mes_1_svc(void *argp, struct svc_req *rqstp)
{
    static int novo_mes;
    char sql[400];

    garantir_banco_estado();
    novo_mes = -1;
    if (db_estado == NULL)
        return &novo_mes;

    // primeiro acerta as contas com a federal
    reenviar_para_federal();
    buscar_ajustes_na_federal();

    // cota nova = cota padrão + ajuste (nunca menor que zero). depois zera o ajuste
    sprintf(sql, "UPDATE municipios SET "
                 "vacinas = MAX(0, %d + ajuste_vacinas), "
                 "consultas = MAX(0, %d + ajuste_consultas), "
                 "ajuste_vacinas = 0, ajuste_consultas = 0;",
            VACINAS_POR_MES, CONSULTAS_POR_MES);
    executar(db_estado, sql);

    executar(db_estado, "UPDATE config SET valor = valor + 1 WHERE chave = 'mes_atual';");
    novo_mes = ler_numero(db_estado, "SELECT valor FROM config WHERE chave = 'mes_atual';");

    printf("[ESTADO] Mês finalizado! Agora é o mês %d.\n", novo_mes);
    return &novo_mes;
}
