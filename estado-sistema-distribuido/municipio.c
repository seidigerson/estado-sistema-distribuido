#include "projeto.h"

// endereço do computador onde o estado está rodando
char *host_estado = "localhost";

// lê uma linha do teclado e tira o enter do final
void ler_linha(char *destino, int tamanho)
{
    if (fgets(destino, tamanho, stdin) == NULL) {
        destino[0] = '\0';
        return;
    }
    destino[strcspn(destino, "\n")] = '\0';
}

// faz uma pergunta e devolve 1 se a resposta começar com s
int perguntar_sim(char *pergunta)
{
    char resposta[20];

    printf("%s", pergunta);
    ler_linha(resposta, sizeof(resposta));
    return resposta[0] == 's' || resposta[0] == 'S';
}

// tela de cadastro. devolve o id da pessoa nova (0 se não cadastrou)
unsigned long long menu_cadastrar(sqlite3 *db, int meu_municipio)
{
    char nome[100];
    char texto[40];
    char sql[100];
    unsigned long long id;

    printf("Nome: ");
    ler_linha(nome, sizeof(nome));
    if (strlen(nome) == 0) {
        printf("O nome não pode ficar vazio.\n");
        return 0;
    }

    id = cadastrar_pessoa(db, NUMERO_ESTADO, meu_municipio, nome);
    if (id == 0) {
        printf("Não deu pra cadastrar.\n");
        return 0;
    }

    id_para_texto(id, texto);
    printf("Cadastrado! O id de %s é %s\n", nome, texto);

    // tenta avisar o estado. se não der, fica pendente e vai na sincronização
    if (enviar_pessoa_ao_estado(host_estado, id, nome)) {
        sprintf(sql, "UPDATE usuarios SET sincronizado = 1 WHERE id = %lld;", (long long) id);
        executar(db, sql);
        printf("O estado também guardou o cadastro.\n");
    } else {
        printf("Estado fora do ar, o cadastro vai ser enviado na sincronização.\n");
    }
    return id;
}

void menu_estoque(sqlite3 *db)
{
    printf("Mês %d\n", pegar_mes(db));
    printf("Vacinas: %d\n", ver_estoque(db, "vacina"));
    printf("Consultas: %d\n", ver_estoque(db, "consulta"));
}

void menu_atender(sqlite3 *db, char *tipo, int meu_municipio)
{
    char linha[100];
    char nome[100];
    char origem[60];
    char sql[100];
    unsigned long long id = 0;
    int achou;
    int codigo;

    printf("Id da pessoa (Enter se ela ainda não tem cadastro): ");
    ler_linha(linha, sizeof(linha));

    if (strlen(linha) == 0) {
        // sem cadastro: vai pra tela de cadastro e depois atende
        printf("Sem cadastro, vamos cadastrar agora.\n");
        id = menu_cadastrar(db, meu_municipio);
        if (id == 0)
            return;
    } else {
        id = texto_para_id(linha);
        if (id == 0) {
            printf("Esse id não está certo. O jeito é estado-município-pessoa.\n");
            return;
        }
        origem_texto(id, origem);

        if (buscar_nome(db, id, nome)) {
            printf("Pessoa: %s\n", nome);
        } else if (id_estado(id) != NUMERO_ESTADO) {
            // de outro estado: só a federal poderia confirmar o cadastro
            printf("Pessoa de outro estado (%s), não dá pra conferir o cadastro.\n", origem);
            if (!perguntar_sim("Atender mesmo assim? (s/n): "))
                return;
        } else {
            // não tenho o cadastro aqui, então pergunto pro estado
            achou = buscar_pessoa_no_estado(host_estado, id, nome);

            if (achou == 1) {
                printf("Pessoa: %s (o estado me passou o cadastro)\n", nome);
            } else if (achou == 0) {
                printf("Essa pessoa não tem cadastro.\n");
                if (!perguntar_sim("Cadastrar agora? (s/n): "))
                    return;
                id = menu_cadastrar(db, meu_municipio);
                if (id == 0)
                    return;
            } else {
                // sem conexão: o id já diz de onde a pessoa veio, então dá pra atender
                printf("Sem conexão com o estado e não tenho o cadastro dela (%s).\n", origem);
                if (!perguntar_sim("Atender mesmo assim? (s/n): "))
                    return;
            }
        }
    }

    codigo = atender(db, id, tipo, meu_municipio);
    if (codigo == 0) {
        printf("Acabou o estoque de %s neste mês.\n", tipo);
        return;
    }
    printf("Pronto! Sobraram %d de %s.\n", ver_estoque(db, tipo), tipo);

    // se a pessoa é de fora, o estado precisa saber (pra acertar o próximo mês)
    if (e_de_fora(id, meu_municipio)) {
        if (enviar_atendimento_ao_estado(host_estado, codigo, id, tipo, pegar_mes(db), meu_municipio)) {
            sprintf(sql, "UPDATE atendimentos SET sincronizado = 1 WHERE id = %d;", codigo);
            executar(db, sql);
            printf("O estado foi avisado do atendimento.\n");
        } else {
            printf("Estado fora do ar, o atendimento vai ser enviado na sincronização.\n");
        }
    }
}

void menu_finalizar_mes(sqlite3 *db, int meu_municipio)
{
    if (!estado_no_ar(host_estado)) {
        printf("Precisa do estado no ar pra finalizar o mês.\n");
        return;
    }
    if (!perguntar_sim("Isso finaliza o mês em TODOS os municípios. Continuar? (s/n): "))
        return;

    // antes de virar o mês, manda o que ficou pendente aqui
    sincronizar(db, meu_municipio);

    if (finalizar_mes_no_estado(host_estado) < 0) {
        printf("Não deu pra finalizar o mês.\n");
        return;
    }

    // pega a cota nova (os outros municípios pegam na próxima vez que usarem)
    atualizar_mes(db, meu_municipio);
}

int main(int argc, char *argv[])
{
    int meu_municipio;
    int opcao;
    char caminho[100];
    char linha[20];
    sqlite3 *db;

    if (argc < 2) {
        printf("Use: ./municipio <número de 1 a %d> [endereço do estado]\n", TOTAL_MUNICIPIOS);
        return 1;
    }

    // se passar um segundo argumento, é o endereço do estado
    if (argc >= 3)
        host_estado = argv[2];

    meu_municipio = atoi(argv[1]);
    if (meu_municipio < 1 || meu_municipio > TOTAL_MUNICIPIOS) {
        printf("O número tem que ser de 1 a %d.\n", TOTAL_MUNICIPIOS);
        return 1;
    }

    sprintf(caminho, "dados/municipio_%d.db", meu_municipio);
    db = abrir_banco(caminho);
    if (db == NULL)
        return 1;

    if (ver_estoque(db, "vacina") < 0) {
        printf("O banco ainda não foi criado. Rode ./criar_bancos primeiro.\n");
        return 1;
    }

    do {
        printf("\n=== %s (município %d, estado %s) ===\n",
               nome_municipio(meu_municipio), meu_municipio, NOME_ESTADO);
        printf("1 - Cadastrar pessoa\n");
        printf("2 - Aplicar vacina\n");
        printf("3 - Fazer consulta\n");
        printf("4 - Ver estoque\n");
        printf("5 - Sincronizar com o estado\n");
        printf("6 - Finalizar o mês\n");
        printf("0 - Sair\n");
        printf("Opção: ");
        ler_linha(linha, sizeof(linha));
        opcao = atoi(linha);

        // se o mês virou em outro município, pega a cota nova antes de continuar
        atualizar_mes(db, meu_municipio);

        if (opcao == 1)
            menu_cadastrar(db, meu_municipio);
        else if (opcao == 2)
            menu_atender(db, "vacina", meu_municipio);
        else if (opcao == 3)
            menu_atender(db, "consulta", meu_municipio);
        else if (opcao == 4)
            menu_estoque(db);
        else if (opcao == 5)
            sincronizar(db, meu_municipio);
        else if (opcao == 6)
            menu_finalizar_mes(db, meu_municipio);
        else if (opcao != 0)
            printf("Opção inválida.\n");
    } while (opcao != 0);

    sqlite3_close(db);
    printf("Até mais!\n");
    return 0;
}
