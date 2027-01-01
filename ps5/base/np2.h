/* np2.h - PSN "nova" (sceNpWebApi2 e sceNpSessionSignaling) respondida pelo nosso servidor. Ver GUIA.md. */
#pragma once
#include "elo.h"
#ifdef PS5_NATIVO   /* chamadas diretas entre os nossos arquivos: sem enderecos na parte so de leitura */
#pragma GCC visibility push(hidden)
#endif
void np2_comeca(void);                                  /* depois de elo_comeca */
uint64_t np2_dono_do_ip(uint32_t ip_rede);              /* IP de mentira dado pela conexao -> conta do outro jogador; 0 = nao e nosso */
typedef struct { size_t tam; const char *tipo; uint8_t r[16]; } N2Conteudo;
typedef struct { int32_t http; char *erro; size_t erro_cap; size_t erro_tam; } N2Resposta;
typedef struct { char tipo[72]; const void *ext; size_t next; } N2Filtro;
int n2_iniciar(int, size_t), n2_ok(void), n2_usuario(int, int32_t);
int n2_criar(int, const char *, const char *, const char *, const N2Conteudo *, int64_t *), n2_cabecalho(int64_t, const char *, const char *);
int n2_enviar(int64_t, const void *, size_t, N2Resposta *), n2_ler(int64_t, void *, size_t), n2_apagar(int64_t), n2_abortar(int64_t);
int n2_resp_cab(int64_t, const char *, char *, size_t), n2_resp_cab_tam(int64_t, const char *, size_t *);
int n2_ev_id(int), n2_ev_filtro(int, int, const char *, uint32_t, const N2Filtro *, size_t);
int n2_ev_cb(int, int, void *, void *), n2_ev_cb_ctx(int, int, void *, void *), n2_ev_tira(int, int);
int n2_ctx_criar(int, char *), n2_ctx_comecar(int, const char *), n2_ctx_apagar(int, const char *);
int ns_criar2(const void *, int32_t *), ns_ativar(int, const char *, int, const void *, int32_t *), ns_desativar(int, int);
int ns_estado(int, int, int32_t *, uint32_t *, uint16_t *), ns_info(int, int, int, void *);
#ifdef PS5_NATIVO
#pragma GCC visibility pop
#endif
