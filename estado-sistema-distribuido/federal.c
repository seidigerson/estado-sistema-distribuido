#include <unistd.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include "projeto.h"

// =====================================================================
//  AQUI É A LIGAÇÃO COM O CÓDIGO DO PROFESSOR (a federal), POR SOCKET.
//  O endereço e a porta ficam no projeto.h (FEDERAL_HOST e FEDERAL_PORTA).
//  Se o professor combinar outro formato de mensagem, é nas funções do
//  estado.c que chamam essa daqui que a gente muda.
// =====================================================================

// conecta na federal, manda uma mensagem e guarda a resposta em "resposta".
// devolve 0 se não conseguiu falar com ela
int falar_com_federal(char *mensagem, char *resposta, int tamanho)
{
    int s;
    int lidos;
    int total = 0;
    struct sockaddr_in endereco;
    struct hostent *host;

    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0)
        return 0;

    host = gethostbyname(FEDERAL_HOST);
    if (host == NULL) {
        close(s);
        return 0;
    }

    memset(&endereco, 0, sizeof(endereco));
    endereco.sin_family = AF_INET;
    endereco.sin_port = htons(FEDERAL_PORTA);
    memcpy(&endereco.sin_addr, host->h_addr_list[0], host->h_length);

    if (connect(s, (struct sockaddr *) &endereco, sizeof(endereco)) < 0) {
        close(s);
        return 0;
    }

    send(s, mensagem, strlen(mensagem), 0);

    // lê a resposta até a federal terminar de falar
    while (total < tamanho - 1) {
        lidos = recv(s, resposta + total, tamanho - 1 - total, 0);
        if (lidos <= 0)
            break;
        total += lidos;
    }
    resposta[total] = '\0';

    close(s);
    return 1;
}
