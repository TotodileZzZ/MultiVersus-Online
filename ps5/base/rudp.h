/* rudp.h - a partida que iria direto de um console ao outro (sceRudp e UDP) passa pela nossa ligacao com o servidor. Ver rudp.c. */
#pragma once
#include "np2.h"
#ifdef PS5_NATIVO   /* chamadas diretas entre os nossos arquivos: sem enderecos na parte so de leitura */
#pragma GCC visibility push(hidden)
#endif
void rudp_comeca(void);                                 /* antes de elo_comeca */
int ru_ok(void), ru_criar(void *, void *, int *), ru_fim(int), ru_porta(int, int, uint16_t, uint8_t), ru_ligar(int, const void *, uint32_t, uint16_t);
int ru_opcao(int, int, void *, uint32_t), ru_estado(int, void *, size_t), ru_vigia(size_t), ru_espera(int, void *, int, int);
int ru_quantas(int), ru_tam(int), ru_cabe(int), ru_le(int, void *, size_t, uint8_t, void *), ru_manda(int, const void *, size_t, uint8_t);
int ru_sendto(int, const void *, size_t, int, const void *, uint32_t), ru_recvfrom(int, void *, size_t, int, void *, uint32_t *), ru_epoll(int, void *, int, int);
int ru_porta_nova(const char *, int, int, int), ru_porta_fecha(int);
extern Desvio r_sendto, r_recvfrom, r_epoll, r_socket, r_sfecha;
#ifdef PS5_NATIVO
#pragma GCC visibility pop
#endif
