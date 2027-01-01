/* elo.h - ligacao unica e permanente com o nosso servidor (TCP). Quadro: u32 tamanho, u8 tipo, dados; tudo little-endian. */
#pragma once
#include "plat.h"
#ifdef PS5_NATIVO   /* chamadas diretas entre os nossos arquivos: sem enderecos na parte so de leitura */
#pragma GCC visibility push(hidden)
#endif
/* escreve a apresentacao (tipo 1) e devolve o tamanho; chamada a cada ligacao */
typedef size_t (*EloOla)(uint8_t *b, size_t cap);
void elo_comeca(uint32_t ip, uint16_t porta, EloOla ola);
bool elo_ligado(void);
void elo_log(uint32_t ip, uint16_t porta);       /* manda ao servidor (tipo 30, ligacao propria) o log que nao pode ir para arquivo */
bool elo_manda(uint8_t tipo, const void *a, size_t na, const void *b, size_t nb);
/* cada parte que quer receber se inscreve; caiu = true quando a ligacao cai (d = 0) */
typedef void (*EloOuve)(uint8_t tipo, const uint8_t *d, uint32_t n, bool caiu);
void elo_inscreve(EloOuve f);
/* leitura e escrita de campos */
typedef struct { const uint8_t *p, *f; bool ruim; } Leitor;
static inline uint64_t l_n(Leitor *l, int k) { uint64_t v = 0; if (l->f - l->p < k) { l->ruim = true; return 0; } memcpy(&v, l->p, k); l->p += k; return v; }
static inline uint16_t l_t(Leitor *l, const char **t) { uint16_t n = (uint16_t)l_n(l, 2); if (l->f - l->p < n) { l->ruim = true; *t = ""; return 0; } *t = (const char *)l->p; l->p += n; return n; }
static inline void l_ts(Leitor *l, char *o, size_t cap) { const char *t; size_t n = l_t(l, &t); if (n >= cap) n = cap - 1; memcpy(o, t, n); o[n] = 0; }
static inline uint8_t *e_n(uint8_t *p, uint64_t v, int k) { memcpy(p, &v, k); return p + k; }
static inline uint8_t *e_t(uint8_t *p, const char *t) { size_t n = strlen(t); p = e_n(p, n, 2); memcpy(p, t, n); return p + n; }
#ifdef PS5_NATIVO
#pragma GCC visibility pop
#endif
