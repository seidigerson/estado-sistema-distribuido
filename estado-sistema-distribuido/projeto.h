#ifndef PROJETO_H
#define PROJETO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sqlite3.h>

// ---------- números do trabalho (é só mudar aqui) ----------
#define NUMERO_ESTADO 1
#define NOME_ESTADO "DC"
#define TOTAL_MUNICIPIOS 10

#define VACINAS_POR_MES 50
#define CONSULTAS_POR_MES 50

// ID com 46 bits: 5 estado + 16 município + 25 pessoa
#define BITS_ESTADO 5
#define BITS_MUNICIPIO 16
#define BITS_PESSOA 25
#define MASCARA_ID ((1ULL << 46) - 1)

// onde está a federal (o computador do professor)
#define FEDERAL_HOST "localhost"
#define FEDERAL_PORTA 5000

// endereço do estado, definido no municipio.c
extern char *host_estado;

// ---------- banco.c ----------
sqlite3 *abrir_banco(char *caminho);
int executar(sqlite3 *db, char *sql);
int ler_texto(sqlite3 *db, char *sql, char *destino);
long long ler_numero(sqlite3 *db, char *sql);
char *nome_municipio(int numero);
void criar_banco_municipio(sqlite3 *db);
void criar_banco_estado(sqlite3 *db);

// ---------- pessoa.c (o id e o cadastro) ----------
unsigned long long montar_id(int estado, int municipio, unsigned long long pessoa);
int id_estado(unsigned long long id);
int id_municipio(unsigned long long id);
unsigned long long id_pessoa(unsigned long long id);
void id_para_texto(unsigned long long id, char *texto);
unsigned long long texto_para_id(char *texto);
void origem_texto(unsigned long long id, char *texto);
unsigned long long cadastrar_pessoa(sqlite3 *db, int estado, int municipio, char *nome);
int buscar_nome(sqlite3 *db, unsigned long long id, char *nome);

// ---------- atendimento.c (estoque, atendimento, offline e mês) ----------
int pegar_mes(sqlite3 *db);
int ver_estoque(sqlite3 *db, char *tipo);
int e_de_fora(unsigned long long id, int meu_municipio);
int atender(sqlite3 *db, unsigned long long id, char *tipo, int meu_municipio);
int sincronizar(sqlite3 *db, int meu_municipio);
void atualizar_mes(sqlite3 *db, int meu_municipio);

// ---------- cliente.c (município fala com o estado por RPC) ----------
int estado_no_ar(char *host);
int enviar_pessoa_ao_estado(char *host, unsigned long long id, char *nome);
int buscar_pessoa_no_estado(char *host, unsigned long long id, char *nome);
int enviar_atendimento_ao_estado(char *host, int codigo, unsigned long long id, char *tipo, int mes, int meu_municipio);
int pegar_cota_do_estado(char *host, int municipio, int *mes, int *vacinas, int *consultas);
int finalizar_mes_no_estado(char *host);

// ---------- federal.c (estado fala com a federal por socket) ----------
int falar_com_federal(char *mensagem, char *resposta, int tamanho);

#endif
