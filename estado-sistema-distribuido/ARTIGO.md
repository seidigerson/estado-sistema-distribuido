# Por que fizemos assim (resumo para explicar o trabalho)

## A ideia
Um estado (DC) com 10 municípios e uma federal. Cada município atende sozinho, mesmo sem internet.
Quando alguém é atendido fora do seu município, no mês seguinte quem atendeu recebe 1 dose a mais
e o município de origem recebe 1 a menos.

## Por que em C, RPC e socket
- **C**: é o que a disciplina pede e deixa claro o que acontece na rede.
- **RPC (município → estado)**: o município chama funções do estado como se fossem locais
  (`cadastrar`, `buscar pessoa`, `registrar atendimento`, `pegar cota`, `finalizar mês`).
  O `rpcgen` escreve a parte de rede a partir do `saude.x`, então só escrevemos a regra de negócio.
- **Socket (estado → federal)**: a federal é de outro grupo (o professor), então usamos algo simples
  e independente de linguagem: mensagens de texto por TCP. É o mesmo padrão `socket/connect/send/recv`
  dos exemplos básicos. Fica tudo no `federal.c`.

## Por que SQLite e um banco por município
- O trabalho pede banco relacional. O SQLite é relacional, não precisa de servidor e é um arquivo só,
  o que combina com rodar tudo em um PC.
- **Cada município tem o próprio banco** porque ele precisa funcionar offline: estoque, cadastros dele
  e atendimentos ficam salvos localmente. O **estado tem outro banco** com o cadastro de todos
  e as contas do mês.
- Usamos só `sqlite3_exec` com `sprintf`, que é o jeito mais simples de ler e explicar.

## Por que o ID tem 46 bits
O ID junta **5 bits de estado + 16 de município + 25 de pessoa**. Assim só de olhar o ID já se sabe
de onde a pessoa veio, e dá para atendê-la em outro município sem consultar ninguém.
Mostramos como `1-3-25` para ficar fácil de ler. A montagem usa deslocamento de bits (`<<`, `>>`)
e máscara (`&`).

## Para que serve cada arquivo
- **banco.c / criar_bancos.c**: criam as tabelas e os 11 bancos (estado + 10 municípios).
- **pessoa.c**: monta/desmonta o ID e faz o cadastro.
- **atendimento.c**: estoque, atendimento e a parte offline. Cada atendimento de pessoa de fora fica
  com `sincronizado = 0` até o estado confirmar; a opção "Sincronizar" reenvia os pendentes.
- **municipio.c**: o menu. Se a pessoa não tem cadastro, vai direto para a tela de cadastro.
- **cliente.c**: as chamadas RPC do município (um arquivo só para a rede ficar separada da regra).
- **estado.c**: o servidor. Guarda cadastros, registra atendimentos de fora e fecha o mês.
- **federal.c**: a ligação por socket com o professor. **federal_falsa.c** é só para teste.
- **saude.x**: a lista das funções remotas. A pasta `gerado` é criada pelo `rpcgen`.

## Como o offline funciona
1. Sem estado, o município atende com o banco local e marca o que ficou pendente.
2. Quando o estado volta, a sincronização envia cadastros e atendimentos pendentes.
3. O banco do estado tem um `UNIQUE` em cada atendimento: se o mesmo registro chegar duas vezes,
   a segunda é ignorada e **não conta em dobro**.

## Como o mês fecha
- Qualquer município pode finalizar o mês. O estado pede à federal os ajustes dos nossos moradores
  atendidos em outros estados, calcula `cota nova = 50 + ajuste` para cada município,
  zera os ajustes e avança o mês.
- Os outros municípios descobrem o mês novo na próxima vez que falam com o estado e renovam o estoque.

## Limites (para falar com honestidade)
- O formato das mensagens com a federal foi proposto por nós e precisa ser confirmado com o professor.
- Atendimentos que chegam ao estado depois da virada entram no fechamento seguinte.
- Não conseguimos conferir o cadastro de pessoas de outros estados.


