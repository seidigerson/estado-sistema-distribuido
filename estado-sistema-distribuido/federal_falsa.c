#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

// FEDERAL DE MENTIRA, só pra testar o nosso estado enquanto a do professor não está disponível.
// Ela guarda quantas pessoas de cada estado foram atendidas fora do estado delas.
//
// mensagens que ela entende (uma por conexão, terminadas com \n):
//   ATENDIMENTO <estado> <município> <tipo> <mês>   -> responde OK
//   AJUSTES <estado>                                 -> responde uma linha "município tipo quantidade"
//                                                       pra cada município, e termina com FIM
#define PORTA 5000

// contagem[estado][município][0 = vacina, 1 = consulta]
int contagem[32][100][2];

int main()
{
    int servidor, cliente;
    int ligado = 1;
    int estado, municipio, mes, i, t;
    char mensagem[200];
    char tipo[20];
    char resposta[8192];
    char linha[100];
    struct sockaddr_in endereco;
    int lidos;

    // para o texto aparecer na hora, mesmo se estiver redirecionado
    setvbuf(stdout, NULL, _IOLBF, 0);

    servidor = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(servidor, SOL_SOCKET, SO_REUSEADDR, &ligado, sizeof(ligado));

    memset(&endereco, 0, sizeof(endereco));
    endereco.sin_family = AF_INET;
    endereco.sin_addr.s_addr = INADDR_ANY;
    endereco.sin_port = htons(PORTA);

    if (bind(servidor, (struct sockaddr *) &endereco, sizeof(endereco)) < 0) {
        printf("Não consegui usar a porta %d (já tem outra federal rodando?)\n", PORTA);
        return 1;
    }
    listen(servidor, 5);
    printf("[FEDERAL] Esperando na porta %d...\n", PORTA);

    while (1) {
        cliente = accept(servidor, NULL, NULL);
        if (cliente < 0)
            continue;

        lidos = recv(cliente, mensagem, sizeof(mensagem) - 1, 0);
        if (lidos <= 0) {
            close(cliente);
            continue;
        }
        mensagem[lidos] = '\0';
        strcpy(resposta, "ERRO\n");

        if (sscanf(mensagem, "ATENDIMENTO %d %d %19s %d", &estado, &municipio, tipo, &mes) == 4) {
            if (estado >= 1 && estado < 32 && municipio >= 1 && municipio < 100) {
                t = (strcmp(tipo, "vacina") == 0) ? 0 : 1;
                contagem[estado][municipio][t]++;
                printf("[FEDERAL] Pessoa do estado %d, município %d atendida fora (%s)\n", estado, municipio, tipo);
                strcpy(resposta, "OK\n");
            }
        } else if (sscanf(mensagem, "AJUSTES %d", &estado) == 1) {
            if (estado >= 1 && estado < 32) {
                resposta[0] = '\0';
                for (i = 1; i < 100; i++) {
                    for (t = 0; t < 2; t++) {
                        if (contagem[estado][i][t] > 0) {
                            sprintf(linha, "%d %s %d\n", i, t == 0 ? "vacina" : "consulta", contagem[estado][i][t]);
                            strcat(resposta, linha);
                            contagem[estado][i][t] = 0;
                        }
                    }
                }
                strcat(resposta, "FIM\n");
                printf("[FEDERAL] Mandei os ajustes do estado %d\n", estado);
            }
        }

        send(cliente, resposta, strlen(resposta), 0);
        close(cliente);
    }
    return 0;
}
