/* RainFM, etapa 12 (proposta): uma chave por peça. 0 = como na etapa 10 */
#ifndef D12_H_
#define D12_H_
#ifndef D12_SINO
#define D12_SINO 1              /* B: o sino balança e bate dos dois lados; a bolinha atrás, sem haste */
#endif
#ifndef D12_LINHA
#define D12_LINHA 1             /* C: um traço branco grosso por nota percorre a linha */
#endif
#ifndef D12_BAIXO
#define D12_BAIXO 1             /* D: o LENÇOL em todos os baixos, VCO e HOME 2 */
#endif
#ifndef D12_ANEIS
#define D12_ANEIS 1             /* D: a pele com anéis na HOME 2 de MEMB TOMS, GM KIT, WOOD BLOCK e STEEL DRUM */
#endif
#ifndef D12_ONDA
#define D12_ONDA 1              /* E: a onda do SOLO com o traço */
#endif
#ifndef D12_GLOBO
#define D12_GLOBO 1             /* E: o globo: cada nota no anel da altura dela */
#endif
#ifndef D12_GRAVA
#define D12_GRAVA 1             /* E: a gravação: uma agulha por nota */
#endif
#define D12_TRACO (D12_LINHA || D12_ONDA || D12_GLOBO)
#ifndef D12_LUA
#define D12_LUA 1               /* G3: a lua (e o sol) sempre no mesmo lugar e tamanho; só a fase muda (peça solta: só mexe em tela_criador.c e telas_desenhos.c) */
#endif
#ifndef D12_NUVEM
#define D12_NUVEM 1             /* G1 e G2: cada nota mexe uma nuvem, e cada ajuste enche nuvem por nuvem. Pede D12_LUA */
#endif
#ifndef D12_VENTO
#define D12_VENTO 1             /* etapa 14: linhas de vento atrás das nuvens, no lugar dos fios embaixo delas. CORO e SALA mexem nelas */
#endif
#ifndef D14_MAR
#define D14_MAR 1               /* etapa 14: o OCEAN. 0 como antes, 1 mar aberto (as ondas vêm para a frente), 2 em camadas (passam de lado). Pede D12_LUA */
#endif
#ifndef D12_COR
#define D12_COR 3               /* G4: 0 como hoje, 1 noite azul, 2 dia invertido, 3 cinza com a nuvem tocada em azul */
#endif
#ifndef D14_VENTO
#define D14_VENTO 1             /* etapa 14: o VENTO com linhas de vento, três nuvens e as linhas de cada tecla */
#endif
#endif
