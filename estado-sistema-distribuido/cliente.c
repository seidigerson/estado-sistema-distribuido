#include "projeto.h"
#include "saude.h"

// tudo aqui é o município chamando uma função que roda no estado (RPC)

// abre a ligação com o estado. devolve NULL se o estado estiver fora do ar
static CLIENT *conectar(char *host)
{
    return clnt_create(host, SAUDE_PROG, SAUDE_VERS, "tcp");
}

// testa se o estado está respondendo. devolve 1 se sim
int estado_no_ar(char *host)
{
    CLIENT *clnt;
    int *resposta;
    int no_ar = 0;

    clnt = conectar(host);
    if (clnt == NULL)
        return 0;

    resposta = ping_1(NULL, clnt);
    if (resposta != NULL && *resposta == 1)
        no_ar = 1;

    clnt_destroy(clnt);
    return no_ar;
}

// manda a pessoa pro estado guardar. devolve 1 se deu certo e 0 se não deu
int enviar_pessoa_ao_estado(char *host, unsigned long long id, char *nome)
{
    CLIENT *clnt;
    DadosPessoa p;
    int *resposta;
    int deu_certo = 0;

    clnt = conectar(host);
    if (clnt == NULL)
        return 0;

    p.id = id;
    p.nome = nome;
    p.estado = id_estado(id);
    p.municipio = id_municipio(id);

    resposta = cadastrar_pessoa_estado_1(&p, clnt);
    if (resposta != NULL && *resposta == 1)
        deu_certo = 1;

    clnt_destroy(clnt);
    return deu_certo;
}

// pergunta pro estado quem é a pessoa e coloca o nome em "nome"
// devolve 1 se achou, 0 se o estado não conhece e -1 se não deu pra falar com ele
int buscar_pessoa_no_estado(char *host, unsigned long long id, char *nome)
{
    CLIENT *clnt;
    u_quad_t id_enviado = id;
    char **resposta;
    int resultado;

    clnt = conectar(host);
    if (clnt == NULL)
        return -1;

    resposta = buscar_pessoa_estado_1(&id_enviado, clnt);
    if (resposta == NULL) {
        clnt_destroy(clnt);
        return -1;
    }

    if ((*resposta)[0] == '\0') {
        resultado = 0;
    } else {
        strcpy(nome, *resposta);
        resultado = 1;
    }

    clnt_destroy(clnt);
    return resultado;
}

// avisa o estado de um atendimento de pessoa de fora. devolve 1 se ele guardou
int enviar_atendimento_ao_estado(char *host, int codigo, unsigned long long id, char *tipo, int mes, int meu_municipio)
{
    CLIENT *clnt;
    DadosAtendimento a;
    int *resposta;
    int deu_certo = 0;

    clnt = conectar(host);
    if (clnt == NULL)
        return 0;

    a.codigo_local = codigo;
    a.pessoa = id;
    a.tipo = tipo;
    a.mes = mes;
    a.estado_atendeu = NUMERO_ESTADO;
    a.municipio_atendeu = meu_municipio;

    resposta = registrar_atendimento_fora_1(&a, clnt);
    if (resposta != NULL && *resposta == 1)
        deu_certo = 1;

    clnt_destroy(clnt);
    return deu_certo;
}

// pergunta pro estado qual é o mês e a cota do meu município. devolve 0 se não deu
int pegar_cota_do_estado(char *host, int municipio, int *mes, int *vacinas, int *consultas)
{
    CLIENT *clnt;
    Cota *resposta;

    clnt = conectar(host);
    if (clnt == NULL)
        return 0;

    resposta = pegar_cota_1(&municipio, clnt);
    if (resposta == NULL) {
        clnt_destroy(clnt);
        return 0;
    }

    *mes = resposta->mes;
    *vacinas = resposta->vacinas;
    *consultas = resposta->consultas;

    clnt_destroy(clnt);
    return 1;
}

// pede pro estado finalizar o mês. devolve o mês novo, ou -1 se não deu
int finalizar_mes_no_estado(char *host)
{
    CLIENT *clnt;
    int *resposta;
    int novo_mes = -1;

    clnt = conectar(host);
    if (clnt == NULL)
        return -1;

    resposta = finalizar_mes_1(NULL, clnt);
    if (resposta != NULL)
        novo_mes = *resposta;

    clnt_destroy(clnt);
    return novo_mes;
}
