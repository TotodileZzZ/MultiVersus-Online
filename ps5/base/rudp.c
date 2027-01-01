/*
    rudp.c - sceRudp e o UDP entre consoles, respondidos por nos. So troca funcoes importadas: serve para jogo nativo de PS5,
    onde o codigo do jogo nao pode ser alterado.

    A sala (np2.c) da a cada jogador um endereco de mentira 10.77.x.y. Aqui:
      sceRudp: cada contexto e um canal garantido com um jogador; a porta virtual (100 + tipo) diz qual. canal 0 = tipo 0 ; 2 = tipo 1 ; 3 = tipo 2...
      sceNetSendto para um endereco de mentira: canal rapido (1). A volta sai em sceNetRecvfrom da mesma porta, e
      sceNetEpollWait avisa o jogo que ha o que ler.
    Quadros 8 (vai) e 107 (vem): conta u64, canal u8, dados.
*/
#include "rudp.h"
#define PORTA_BASE 100
#define N_CTX 32
#define N_MSG 384
#define T_MSG 0x1000
#define N_PED 1024
#define T_PED 256
Desvio r_sendto, r_recvfrom, r_epoll, r_socket, r_sfecha;
static int g_p2p[8], g_np2p = 0;                        /* portas entre consoles (tipo 6) abertas pelo jogo */
static struct { int id; uint64_t conta; uint8_t canal; } g_ctx[N_CTX]; static int g_id = 0x100;
static struct { uint64_t conta; uint8_t end[16]; } g_rap[16]; static int g_nrap = 0, g_soq = -1;            /* a quem ja mandamos pelo rapido */
typedef struct { uint64_t de, quando; uint32_t n; uint16_t p; uint8_t canal, usada; } Msg;
static uint8_t g_ped[N_PED][T_PED]; static uint16_t g_prox[N_PED], g_livre; static int g_sobra = -1;         /* pedacos encadeados: quase toda mensagem e pequena */
static Msg g_msg[N_MSG]; static uint16_t g_ordem[N_MSG]; static int g_n = 0; static Trava g_t = TRAVA_INI;
static uint32_t g_env, g_rec; static uint64_t g_quando; static int g_resto = -1;     /* quanto ainda cabe na leitura do rapido */

static bool poe(Msg *m, const uint8_t *d, uint32_t n)
{
    int q = (int)((n + T_PED - 1) / T_PED); m->n = n; m->p = 0xffff;
    if (g_sobra < 0) { for (int i = 0; i < N_PED; i++) g_prox[i] = (uint16_t)(i + 1 < N_PED ? i + 1 : 0xffff); g_livre = 0; g_sobra = N_PED; }
    if (q > g_sobra) return false;
    uint16_t *onde = &m->p;
    for (uint32_t i = 0; i < n; i += T_PED) { uint16_t k = g_livre; g_livre = g_prox[k]; g_sobra--; memcpy(g_ped[k], d + i, n - i < T_PED ? n - i : T_PED); *onde = k; onde = &g_prox[k]; }
    *onde = 0xffff; return true;
}
static void tira(Msg *m, uint8_t *o, size_t cap)
{
    size_t i = 0, t = m->n < cap ? m->n : cap;
    for (uint16_t k = m->p, x; k != 0xffff; k = x, i += T_PED) { if (o && i < t) memcpy(o + i, g_ped[k], t - i < T_PED ? t - i : T_PED); x = g_prox[k]; g_prox[k] = g_livre; g_livre = k; g_sobra++; }
    m->p = 0xffff; m->usada = 0;
}
/* daqui para baixo, as que comecam com q_ sao chamadas com g_t */
static int q_ctx(int id) { for (int i = 0; i < N_CTX; i++) if (id && g_ctx[i].id == id) return i; return -1; }
static int q_rap(uint64_t conta) { for (int i = 0; i < g_nrap; i++) if (g_rap[i].conta == conta) return i; return -1; }
static bool q_tem_dono(const Msg *m)
{
    if (m->canal == 1) return q_rap(m->de) >= 0;
    for (int i = 0; i < N_CTX; i++) if (g_ctx[i].id && g_ctx[i].conta == m->de && g_ctx[i].canal == m->canal) return true;
    return false;
}
/* o canal ainda pode abrir: o que chega antes espera 8 segundos */
static void q_velhas(void)
{
    int j = 0; uint64_t a = agora_ms();
    for (int i = 0; i < g_n; i++) { Msg *m = &g_msg[g_ordem[i]]; if (!q_tem_dono(m) && a - m->quando > 8000) tira(m, 0, 0); else g_ordem[j++] = g_ordem[i]; }
    g_n = j;
}
static int q_acha(uint64_t conta, uint8_t canal, int depois) { for (int i = depois; i < g_n; i++) { Msg *m = &g_msg[g_ordem[i]]; if (m->canal == canal && (canal == 1 ? q_rap(m->de) >= 0 : m->de == conta)) return i; } return -1; }
static void q_sai(int i, uint8_t *o, size_t cap) { tira(&g_msg[g_ordem[i]], o, cap); g_n--; memmove(&g_ordem[i], &g_ordem[i + 1], (size_t)(g_n - i) * sizeof(g_ordem[0])); g_rec++; }
static int sai(uint64_t conta, uint8_t canal, const void *b, size_t n)
{
    uint8_t c[9]; memcpy(c, &conta, 8); c[8] = canal;
    if (!elo_manda(8, c, 9, b, n)) return -1;
    g_env++;
    if (agora_ms() - g_quando > 10000) { g_quando = agora_ms(); VEZES(400, "luta: %u enviadas, %u recebidas", g_env, g_rec); g_env = g_rec = 0; }
    return (int)n;
}

int ru_ok(void) { return 0; }
int ru_criar(void *f, void *a, int *id)
{
    (void)f; (void)a; int r = -1; trava(&g_t);
    for (int i = 0; i < N_CTX && r < 0; i++) if (!g_ctx[i].id) { g_ctx[i].id = ++g_id; g_ctx[i].conta = 0; g_ctx[i].canal = 0; if (id) *id = g_id; r = 0; }
    solta(&g_t); if (r) VEZES(5, "canais demais"); return r;
}
int ru_fim(int id) { trava(&g_t); int i = q_ctx(id); if (i >= 0) { g_ctx[i].id = 0; g_ctx[i].conta = 0; } solta(&g_t); lg("canal %x fechado", id); return 0; }
int ru_porta(int id, int s, uint16_t porta, uint8_t modo)
{
    (void)s; (void)modo; int t = porta >= PORTA_BASE ? porta - PORTA_BASE : 0;
    trava(&g_t); int i = q_ctx(id); if (i >= 0) g_ctx[i].canal = (uint8_t)(t ? t + 1 : 0); solta(&g_t); return i >= 0 ? 0 : -1;
}
int ru_ligar(int id, const void *para, uint32_t n, uint16_t porta)
{
    uint32_t ip; (void)n; (void)porta; memcpy(&ip, (const uint8_t *)para + 4, 4); uint64_t c = np2_dono_do_ip(ip); int k = 0;
    trava(&g_t); int i = q_ctx(id); if (i >= 0) { g_ctx[i].conta = c; k = g_ctx[i].canal; } solta(&g_t);
    lg("canal %x aberto com %llx (garantido %d)%s", id, (unsigned long long)c, k, c ? "" : ": endereco desconhecido"); return i >= 0 && c ? 0 : -1;
}
/* 14 = ultimo erro do canal */
int ru_opcao(int id, int q, void *v, uint32_t n) { (void)id; (void)q; if (v && n) memset(v, 0, n); return 0; }
/* o primeiro campo e o estado: 4 = ligado */
int ru_estado(int id, void *o, size_t n)
{
    trava(&g_t); int i = q_ctx(id); uint64_t c = i >= 0 ? g_ctx[i].conta : 0; solta(&g_t); uint32_t e = c ? 4 : 0;
    if (i < 0) return -1;
    memset(o, 0, n); if (n >= 4) memcpy(o, &e, 4); return 0;
}
int ru_vigia(size_t n) { (void)n; return 1; }
/* cada aviso: canal u32, pedido u16, aconteceu u16 (1 = ha o que ler) */
int ru_espera(int v, void *o, int max, int us)
{
    (void)v; (void)us; int k = 0; uint8_t *p = o; trava(&g_t); q_velhas();
    for (int i = 0; i < N_CTX && k < max; i++) if (g_ctx[i].id && g_ctx[i].conta && q_acha(g_ctx[i].conta, g_ctx[i].canal, 0) >= 0) {
        uint16_t a = 15, b = 1; memcpy(p + 8 * k, &g_ctx[i].id, 4); memcpy(p + 8 * k + 4, &a, 2); memcpy(p + 8 * k + 6, &b, 2); k++;
    }
    solta(&g_t); return k;
}
/* o jogo junta tudo num espaco de T_MSG e joga fora se encher: so contamos o que cabe, o resto fica para a proxima volta */
int ru_quantas(int id)
{
    int q = 0; uint32_t t = 0; trava(&g_t); int i = q_ctx(id);
    for (int k = i < 0 ? -1 : q_acha(g_ctx[i].conta, g_ctx[i].canal, 0); k >= 0; k = q_acha(g_ctx[i].conta, g_ctx[i].canal, k + 1)) { t += g_msg[g_ordem[k]].n; if ((t >= T_MSG && q) || q == 255) break; q++; }
    solta(&g_t); return q;
}
int ru_tam(int id) { int r = 0; trava(&g_t); int i = q_ctx(id), k = i < 0 ? -1 : q_acha(g_ctx[i].conta, g_ctx[i].canal, 0); if (k >= 0) r = (int)g_msg[g_ordem[k]].n; solta(&g_t); return r; }
int ru_cabe(int id) { (void)id; return elo_ligado() ? 0x10000 : 0; }
int ru_le(int id, void *o, size_t cap, uint8_t f, void *inf)
{
    (void)f; (void)inf; int r = 0; trava(&g_t); int i = q_ctx(id), k = i < 0 ? -1 : q_acha(g_ctx[i].conta, g_ctx[i].canal, 0);
    if (k >= 0) { uint32_t n = g_msg[g_ordem[k]].n; r = (int)(n < cap ? n : cap); q_sai(k, o, cap); }
    solta(&g_t); return r;
}
int ru_manda(int id, const void *b, size_t n, uint8_t f)
{
    (void)f; trava(&g_t); int i = q_ctx(id); uint64_t c = i >= 0 ? g_ctx[i].conta : 0; uint8_t k = i >= 0 ? g_ctx[i].canal : 0; solta(&g_t);
    return c ? sai(c, k, b, n) : -1;
}

int ru_sendto(int s, const void *b, size_t n, int f, const void *para, uint32_t np)
{
    uint32_t ip = 0; uint64_t c = 0; if (para && np >= 16) { memcpy(&ip, (const uint8_t *)para + 4, 4); c = np2_dono_do_ip(ip); }
    if (!c) { int (*v)(int, const void *, size_t, int, const void *, uint32_t) = (int (*)(int, const void *, size_t, int, const void *, uint32_t))verdadeira(&r_sendto); return v ? v(s, b, n, f, para, np) : -1; }
    trava(&g_t); int i = q_rap(c); bool novo = i < 0;
    if (novo) { i = g_nrap < 16 ? g_nrap++ : 0; g_rap[i].conta = c; }
    memcpy(g_rap[i].end, para, 16); g_soq = s; solta(&g_t);
    if (novo) lg("canal rapido com %llx (porta %d)", (unsigned long long)c, s);
    int r = sai(c, 1, b, n); return r < 0 ? (int)n : r;            /* rapido = pode perder: sem ligacao, some como na rede */
}
int ru_recvfrom(int s, void *b, size_t cap, int f, void *de, uint32_t *nde)
{
    int r = -1; trava(&g_t);
    if (s == g_soq && s >= 0) {
        int k = q_acha(0, 1, 0);
        if (k >= 0) { Msg *m = &g_msg[g_ordem[k]]; int i = q_rap(m->de); r = (int)(m->n < cap ? m->n : cap); if (de) memcpy(de, g_rap[i].end, 16); if (nde) *nde = 16; g_resto = (int)cap - r; q_sai(k, b, cap); }
    }
    solta(&g_t); if (r >= 0) return r;
    int (*v)(int, void *, size_t, int, void *, uint32_t *) = (int (*)(int, void *, size_t, int, void *, uint32_t *))verdadeira(&r_recvfrom);
    return v ? v(s, b, cap, f, de, nde) : -1;
}
int ru_porta_nova(const char *nome, int fam, int tipo, int prot)
{
    int (*v)(const char *, int, int, int) = (int (*)(const char *, int, int, int))verdadeira(&r_socket); int s = v ? v(nome, fam, tipo, prot) : -1;
    if (tipo == 6 || tipo == 10) { VEZES(12, "porta entre consoles (%d) -> %d", tipo, s); if (s >= 0) { trava(&g_t); if (g_np2p < 8) g_p2p[g_np2p++] = s; solta(&g_t); } }
    return s;
}
int ru_porta_fecha(int s)
{
    int (*v)(int) = (int (*)(int))verdadeira(&r_sfecha); trava(&g_t);
    for (int i = 0; i < g_np2p; i++) if (g_p2p[i] == s) g_p2p[i--] = g_p2p[--g_np2p];
    if (g_soq == s) g_soq = -1;
    solta(&g_t); return v ? v(s) : 0;
}
/* aviso: acontecimentos u32 (1 ler, 2 escrever), u32, porta u64, dado u64 = 24 bytes */
int ru_epoll(int e, void *o, int max, int us)
{
    int (*v)(int, void *, int, int) = (int (*)(int, void *, int, int))verdadeira(&r_epoll); int r = v ? v(e, o, max, us) : 0; uint8_t *p = o;
    if (r < 0) return r;
    trava(&g_t); q_velhas(); int s = g_soq, k = s >= 0 ? q_acha(0, 1, 0) : -1;
    bool tem = k >= 0 && (g_resto < 0 || (int)g_msg[g_ordem[k]].n < g_resto); g_resto = -1; solta(&g_t);      /* nao cabe junto: fica para a proxima leitura */
    /* as portas entre consoles estao sempre prontas para enviar: quem entrega somos nos, sem erro de rede */
    int k2[8], n2; trava(&g_t); n2 = g_np2p; memcpy(k2, g_p2p, sizeof(k2)); solta(&g_t);
    if (tem) { int i = 0; while (i < n2 && k2[i] != s) i++; if (i == n2 && n2 < 8) k2[n2++] = s; }
    for (int j = 0; j < n2; j++) {
        uint32_t a = 2 | (tem && k2[j] == s ? 1 : 0); uint64_t q = 0; int i = 0;
        for (; i < r; i++) { memcpy(&q, p + 24 * i + 8, 8); if (q == (uint64_t)k2[j]) break; }
        if (i == r) { if (r >= max) break; r++; }
        memset(p + 24 * i, 0, 24); q = (uint64_t)k2[j]; memcpy(p + 24 * i, &a, 4); memcpy(p + 24 * i + 8, &q, 8);
    }
    return r;
}

static void ouvir(uint8_t tipo, const uint8_t *d, uint32_t n, bool caiu)
{
    if (caiu) { trava(&g_t); for (int i = 0; i < N_MSG; i++) if (g_msg[i].usada) tira(&g_msg[i], 0, 0); g_n = 0; solta(&g_t); return; }
    if (tipo != 107 || n < 9) return;
    if (n - 9 > T_MSG) { VEZES(5, "mensagem grande demais (%u)", n - 9); return; }
    trava(&g_t); int k = -1;
    if (g_n < N_MSG) for (int i = 0; i < N_MSG && k < 0; i++) if (!g_msg[i].usada) k = i;
    if (k < 0 || !poe(&g_msg[k], d + 9, n - 9)) VEZES(5, "luta: fila cheia");
    else { Msg *m = &g_msg[k]; memcpy(&m->de, d, 8); m->canal = d[8]; m->usada = 1; m->quando = agora_ms(); g_ordem[g_n++] = (uint16_t)k; }
    solta(&g_t);
}
void rudp_comeca(void) { elo_inscreve(ouvir); }
