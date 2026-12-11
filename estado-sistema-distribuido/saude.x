struct DadosPessoa {
    unsigned hyper id;
    string nome<100>;
    int estado;
    int municipio;
};

struct DadosAtendimento {
    int codigo_local;
    unsigned hyper pessoa;
    string tipo<20>;
    int mes;
    int estado_atendeu;
    int municipio_atendeu;
};

struct Cota {
    int mes;
    int vacinas;
    int consultas;
};

program SAUDE_PROG {
    version SAUDE_VERS {
        int PING(void) = 1;
        int CADASTRAR_PESSOA_ESTADO(DadosPessoa) = 2;
        string BUSCAR_PESSOA_ESTADO(unsigned hyper) = 3;
        int REGISTRAR_ATENDIMENTO_FORA(DadosAtendimento) = 4;
        Cota PEGAR_COTA(int) = 5;
        int FINALIZAR_MES(void) = 6;
    } = 1;
} = 0x20000001;
