/* elo.c - ver elo.h. Uma linha le tudo; quem escreve usa a trava. Religa sozinha a cada 3 s. */
#include "elo.h"
#ifndef TESTE_PC
/* libkernel (nomes e estruturas do FreeBSD) */
struct sockaddr_in { uint8_t len, fam; uint16_t porta; uint32_t ip; uint8_t z[8]; };
struct timeval_ { int64_t s, us; };
int socket(int, int, int); int connect(int, const void *, uint32_t); long recv(int, void *, size_t, int); long send(int, const void *, size_t, int); int setsockopt(int, int, int, const void *, uint32_t);
#define SOL_ 0xffff
#define SNDTIMEO_ 0x1005
#define RCVTIMEO_ 0x1006
#define SEM_SINAL 0x20000
#else
#define timeval_ timeval
#define SOL_ SOL_SOCKET
#define SNDTIMEO_ SO_SNDTIMEO
#define RCVTIMEO_ SO_RCVTIMEO
#define SEM_SINAL MSG_NOSIGNAL
#endif
static uint32_t g_ip; static uint16_t g_porta; static EloOla g_ola;
static volatile int g_s = -1; static Trava g_tr = TRAVA_INI;
static EloOuve g_quem[6]; static int g_nq;
static uint8_t g_ent[256 << 10];

static bool tudo(int s, const void *b, size_t n) { const uint8_t *p = b; while (n) { long k = send(s, p, n, SEM_SINAL); if (k <= 0) return false; p += k; n -= (size_t)k; } return true; }
static bool quadro(int s, uint8_t tipo, const void *a, size_t na, const void *b, size_t nb)
{
    static uint8_t j[64 << 10];                         /* junta tudo num envio so; protegido por g_tr */
    uint32_t n = (uint32_t)(1 + na + nb);
    e_n(j, n, 4); j[4] = tipo;
    if (n + 4 <= sizeof(j)) { if (na) memcpy(j + 5, a, na); if (nb) memcpy(j + 5 + na, b, nb); return tudo(s, j, n + 4); }
    return tudo(s, j, 5) && tudo(s, a, na) && tudo(s, b, nb);
}
bool elo_ligado(void) { return g_s >= 0; }
bool elo_manda(uint8_t tipo, const void *a, size_t na, const void *b, size_t nb)
{
    trava(&g_tr); int s = g_s; bool ok = s >= 0 && quadro(s, tipo, a, na, b, nb); solta(&g_tr);
    return ok;
}
void elo_inscreve(EloOuve f) { if (g_nq < 6) g_quem[g_nq++] = f; }

/* 1 = leu, 0 = caiu; no silencio de 15 s manda um "estou aqui" */
static bool le(int s, uint8_t *p, size_t n)
{
    int calado = 0;
    while (n) {
        long k = recv(s, p, n, 0);
        if (k > 0) { p += k; n -= (size_t)k; calado = 0; continue; }
        if (k == 0 || ++calado > 3) return false;
        uint64_t t = agora_ms(); trava(&g_tr); bool ok = quadro(s, 12, 0, 0, 0, 0); solta(&g_tr);
        if (!ok) return false;
        dorme(1000); (void)t;                           /* recv pode falhar na hora em vez de esperar */
    }
    return true;
}
static void *linha(void *x)
{
    (void)x; PLAT_LINHA(); bool avisei = false;
    for (;;) {
        int s = socket(2, 1, 0);
        if (s < 0) { VEZES(3, "socket: %d", s); dorme(3000000); continue; }
        struct sockaddr_in a; memset(&a, 0, sizeof(a));
#ifdef TESTE_PC
        a.sin_family = 2; a.sin_port = htons(g_porta); a.sin_addr.s_addr = htonl(g_ip);
#else
        a.len = 16; a.fam = 2; a.porta = (uint16_t)(g_porta << 8 | g_porta >> 8); a.ip = __builtin_bswap32(g_ip);
#endif
        int um = 1; struct timeval_ t1 = { 15, 0 }, t2 = { 5, 0 };
        if (connect(s, (void *)&a, 16) != 0) { if (!avisei) { lg("servidor nao respondeu; tentando de novo"); notificar("servidor nao respondeu, tentando de novo"); } avisei = true; close(s); dorme(3000000); continue; }
        setsockopt(s, 6, 1, &um, 4); setsockopt(s, SOL_, RCVTIMEO_, &t1, sizeof(t1)); setsockopt(s, SOL_, SNDTIMEO_, &t2, sizeof(t2));
        static uint8_t o[256]; size_t n = g_ola(o, sizeof(o)); uint8_t c[4];
        trava(&g_tr); bool ok = quadro(s, 1, o, n, 0, 0); if (ok) g_s = s; solta(&g_tr);
        lg("ligado ao servidor: %s", ok ? "sim" : "nao"); avisei = false;
        while (ok && le(s, c, 4)) {
            uint32_t k; memcpy(&k, c, 4);
            if (k < 1 || k > sizeof(g_ent) || !le(s, g_ent, k)) break;
            for (int i = 0; i < g_nq; i++) g_quem[i](g_ent[0], g_ent + 1, k - 1, false);
        }
        trava(&g_tr); g_s = -1; solta(&g_tr); close(s);
        lg("ligacao com o servidor caiu");
        for (int i = 0; i < g_nq; i++) g_quem[i](0, 0, 0, true);
        dorme(1000000);
    }
    return 0;
}
/* ligacao separada, sem apresentacao: funciona mesmo que o resto nao comece */
static uint32_t g_lip; static uint16_t g_lporta;
static void *linha_log(void *x)
{
    static uint8_t j[8 << 10]; size_t n = 0; int s = -1; (void)x;
    for (;;) {
        if (!n) n = lg_guardado((char *)j + 5, sizeof(j) - 5);
        if (!n) { dorme(300000); continue; }
        if (s < 0) {
            s = socket(2, 1, 0); if (s < 0) { dorme(1000000); continue; }
            struct sockaddr_in a; memset(&a, 0, sizeof(a));
#ifdef TESTE_PC
            a.sin_family = 2; a.sin_port = htons(g_lporta); a.sin_addr.s_addr = htonl(g_lip);
#else
            a.len = 16; a.fam = 2; a.porta = (uint16_t)(g_lporta << 8 | g_lporta >> 8); a.ip = __builtin_bswap32(g_lip);
#endif
            if (connect(s, (void *)&a, 16) != 0) { close(s); s = -1; dorme(2000000); continue; }
        }
        e_n(j, (uint32_t)(n + 1), 4); j[4] = 30;
        if (tudo(s, j, n + 5)) n = 0; else { close(s); s = -1; dorme(1000000); }
    }
    return 0;
}
void elo_log(uint32_t ip, uint16_t porta) { g_lip = ip; g_lporta = porta; abre_linha(linha_log, "online_log"); }
void elo_comeca(uint32_t ip, uint16_t porta, EloOla ola)
{
    static bool ja = false; if (ja) return;
    ja = true; g_ip = ip; g_porta = porta; g_ola = ola;
    if (!abre_linha(linha, "online_elo")) lg("nao consegui abrir a linha de rede");
}
