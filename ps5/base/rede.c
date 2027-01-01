/*
    rede.c - leva os enderecos da empresa para o nosso servidor, sem mexer no DNS do console

    rede_texto_ip  jogos da EA (DirtySDK). Substitui SocketInTextGetAddr: antes de perguntar ao
                   DNS o jogo ve se o nome "ja e um IP"; respondemos que sim, com o nosso.
                   TESTADO no Rivals (PS4 e PS5).
    rede_resolver  jogos que chamam sceNetResolverStartNtoa e ESPERAM a resposta. NAO TESTADO.
                   Em jogo da EA trava: la a resposta e aguardada por outro caminho.
*/
#include <string.h>
#include "base.h"

Desvio r_resolver;

bool dominio_nosso(const char *t)
{
    size_t n = 0;
    while (t[n] && t[n] != ':' && t[n] != '/' && n < 255) n++;
    for (int d = 0; JOGO.dominios && JOGO.dominios[d]; d++) {
        const char *s = JOGO.dominios[d]; size_t k = strlen(s), i = 0;
        if (n < k) continue;
        for (; i < k; i++) { char c = t[n - k + i]; if (c >= 'A' && c <= 'Z') c += 32; if (c != s[i]) break; }
        if (i == k) return true;
    }
    return false;
}
uint32_t rede_texto_ip(const char *t)
{
    if (t && dominio_nosso(t)) { VEZES(200, "%.120s -> servidor", t); return g_servidor_ip; }
    uint8_t sa[32]; memset(sa, 0, sizeof(sa));
    int (*f)(uint8_t *, const char *) = (int (*)(uint8_t *, const char *))(g_eboot + JOGO.dirtysdk_texto_sock);
    if (f(sa, t) == 0) return (uint32_t)sa[4] << 24 | (uint32_t)sa[5] << 16 | (uint32_t)sa[6] << 8 | sa[7];
    if (t) VEZES(200, "%.120s -> DNS do console", t);
    return 0;
}
int rede_resolver(int32_t id, const char *nome, uint32_t *ip, int32_t tempo, int32_t vezes, int32_t flags)
{
    if (nome && ip && g_servidor_ip && dominio_nosso(nome)) {
        VEZES(200, "%.120s -> servidor", nome);
        *ip = __builtin_bswap32(g_servidor_ip);
        return 0;
    }
    if (nome) VEZES(200, "%.120s -> DNS do console", nome);
    int (*f)(int32_t, const char *, uint32_t *, int32_t, int32_t, int32_t) =
        (int (*)(int32_t, const char *, uint32_t *, int32_t, int32_t, int32_t))verdadeira(&r_resolver);
    return f ? f(id, nome, ip, tempo, vezes, flags) : -1;
}
/* "a rede esta conectada": sem PSN alguns jogos nem tentam */
int rede_estado(int32_t *st)                 { VEZES(2, "NetCtlGetState -> 3"); if (st) *st = 3; return 0; }
int rede_resultado(int32_t ev, int32_t *e)   { (void)ev; if (e) *e = 0; return 0; }

/* --com-endereco: o servidor anuncia um endereco (JOGO.ip_fora) que o console nao alcanca; vai para o do server.txt.
   No que chega fazemos o contrario, para o jogo reconhecer quem respondeu. sockaddr_in: tam, familia 2, porta, ip. */
Desvio r_connect, r_psendto, r_precvfrom, r_nsendto, r_nrecvfrom;
static const void *ir(const void *a, uint32_t n, uint8_t c[16])
{
    uint32_t f = JOGO.ip_fora ? __builtin_bswap32(ip_de(JOGO.ip_fora)) : 0, ip; const uint8_t *p = a;
    if (!p || n < 16 || p[1] != 2 || !f || !g_servidor_ip) return a;
    memcpy(&ip, p + 4, 4); if (ip != f) return a;
    memcpy(c, p, 16); ip = __builtin_bswap32(g_servidor_ip); memcpy(c + 4, &ip, 4); return c;
}
static void voltar(uint8_t *p, const uint32_t *n)
{
    uint32_t f = JOGO.ip_fora ? __builtin_bswap32(ip_de(JOGO.ip_fora)) : 0, ip;
    if (!p || !n || *n < 16 || p[1] != 2 || !f || !g_servidor_ip) return;
    memcpy(&ip, p + 4, 4); if (ip == __builtin_bswap32(g_servidor_ip)) memcpy(p + 4, &f, 4);
}
static unsigned porta_de(const void *a) { const uint8_t *p = a; return p ? (unsigned)p[2] << 8 | p[3] : 0; }
int rede_connect(int s, const void *a, uint32_t n)
{
    uint8_t c[16]; const void *d = ir(a, n, c); const uint8_t *p = d;
    int (*f)(int, const void *, uint32_t) = (int (*)(int, const void *, uint32_t))verdadeira(&r_connect);
    if (p && n >= 16 && p[1] == 2) VEZES(30, "ligacao para %u.%u.%u.%u:%u%s", p[4], p[5], p[6], p[7], porta_de(p), d == a ? "" : " (trocada)");
    return f ? f(s, d, n) : -1;
}
#define ENVIA(nome, desvio, T) T nome(int s, const void *b, size_t k, int fl, const void *a, uint32_t n) \
{ \
    uint8_t c[16]; const void *d = ir(a, n, c); const uint8_t *p = d; \
    T (*f)(int, const void *, size_t, int, const void *, uint32_t) = (T (*)(int, const void *, size_t, int, const void *, uint32_t))verdadeira(&desvio); \
    if (d != a) VEZES(5, "pacote para %u.%u.%u.%u:%u (trocado)", p[4], p[5], p[6], p[7], porta_de(p)); \
    return f ? f(s, b, k, fl, d, n) : -1; \
}
#define RECEBE(nome, desvio, T) T nome(int s, void *b, size_t k, int fl, void *a, uint32_t *n) \
{ \
    T (*f)(int, void *, size_t, int, void *, uint32_t *) = (T (*)(int, void *, size_t, int, void *, uint32_t *))verdadeira(&desvio); \
    T r = f ? f(s, b, k, fl, a, n) : -1; \
    if (r >= 0) voltar(a, n); \
    return r; \
}
ENVIA(rede_sendto, r_psendto, long)
ENVIA(rede_nsendto, r_nsendto, int)
RECEBE(rede_recvfrom, r_precvfrom, long)
RECEBE(rede_nrecvfrom, r_nrecvfrom, int)
