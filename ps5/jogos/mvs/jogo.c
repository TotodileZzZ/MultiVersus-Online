/* MultiVersus NATIVO de PS5 (PPSA03190, 01.055.000) - conta, menus e partidas pelo nosso servidor.
   trocas.h: trocas.py mvs eboot.bin=... --com-http --com-endereco
   - login e menus: sceHttp (base/http.c), porta 8000
   - mensagens (websocket) e partidas: o servidor anuncia o endereco do ZeroTier, que o console nao tem; base/rede.c troca
   - o jogo se desliga sozinho depois de 01/06/2025: a data fica numa variavel, e nos a colocamos la na frente
   - sem Steam, o servidor conhece o console por um codigo de instalacao (/api/identify), tirado do usuario do console */
#include <stdio.h>
#include <string.h>
#include "../../base/base.h"
extern Desvio r_relogio; void mvs_relogio(void);
#include "trocas.h"
#include "../../base/plat.h"
#define PORTA 8000
#define FIM_DATA  0x863ca88u                    /* FDateTime: quando o jogo passa a se recusar */
#define FIM_PRONTA 0x863ca90u                   /* 1 = a data ja foi preenchida */
#define LONGE 3155378975999999999ll             /* 31/12/9999 */
#define VERSAO_CLIENTE "2026.12.14.17"          /* a do mod do PC que esta no ar; o servidor exige uma */
static const char *const TITULOS[]  = { "PPSA03190", 0 };
static const char *const DOMINIOS[] = { ".wbagora.com", 0 };
struct sockaddr_in { uint8_t len, fam; uint16_t porta; uint32_t ip; uint8_t z[8]; };
struct timeval_ { int64_t s, us; };
int socket(int, int, int); int connect(int, const void *, uint32_t); long recv(int, void *, size_t, int); long send(int, const void *, size_t, int); int setsockopt(int, int, int, const void *, uint32_t);

/* Queda no fim da luta (pilha estourada, 0x849ca7): cada envio leva a lista de quadros desde o ultimo confirmado (+0x624)
   ate o atual, num espaco de 287. Acabada a luta o jogo para de olhar as confirmacoes, e em uns 5 s a lista passa disso.
   O envio pergunta a hora logo depois de montar a lista (volta em 0x849c3a, r14 = a sessao): ali adiantamos o confirmado. */
#define ENVIO_VOLTA 0x849c3au
#define CONFIRMADO 0x624
#define CABEM 200
Desvio r_relogio;
__attribute__((used)) uint64_t relogio_c(uint64_t volta, uint8_t *sessao)
{
    static uint64_t (*volatile real)(void);
    if (volta == g_eboot + ENVIO_VOLTA) {
        uint32_t atual = *(uint32_t *)(*(uint8_t **)(sessao + 0x710) + 0x420), *conf = (uint32_t *)(sessao + CONFIRMADO), falta = atual - *conf;
        if (falta > CABEM && falta < 0x80000000u) { VEZES(5, "fim da luta: confirmado %u -> %u", *conf, atual - 30); *conf = atual - 30; }
    }
    if (!real) real = (uint64_t (*)(void))verdadeira(&r_relogio);
    return real();
}
__attribute__((naked)) void mvs_relogio(void) { __asm__("mov (%rsp), %rdi\n mov %r14, %rsi\n jmp relogio_c"); }

static int32_t usuario(void)
{
    int32_t u = -1; int (*f)(int32_t *) = (int (*)(int32_t *))verdadeira(&r_usuario_inicial);
    return f && f(&u) == 0 ? u : -1;
}
static uint64_t mistura(uint64_t h, const char *t) { for (; *t; t++) { h ^= (uint8_t)*t; h *= 0x100000001b3ull; } h ^= h >> 32; return h * 0x9E3779B97F4A7C15ull; }

/* o registro vale 5 minutos no servidor: renovamos quando o jogo abre conexao nova */
static Trava g_t = TRAVA_INI; static uint64_t g_quando; static bool g_ok;
static bool pedir(const char *corpo, int n)
{
    char p[700]; int k = snprintf(p, sizeof(p), "POST /api/identify HTTP/1.1\r\nHost: %s\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s", g_servidor, n, corpo);
    int s = socket(2, 1, 0); if (s < 0 || k >= (int)sizeof(p)) { lg("registro: sem conexao (%d)", s); if (s >= 0) close(s); return false; }
    struct sockaddr_in a; memset(&a, 0, sizeof(a)); a.len = 16; a.fam = 2; a.porta = __builtin_bswap16(PORTA); a.ip = __builtin_bswap32(g_servidor_ip);
    struct timeval_ t = { 4, 0 }; setsockopt(s, 0xffff, 0x1005, &t, sizeof(t)); setsockopt(s, 0xffff, 0x1006, &t, sizeof(t));
    char r[200]; long l = 0, x; memset(r, 0, sizeof(r));
    if (connect(s, &a, 16) != 0 || send(s, p, (size_t)k, 0x20000) != k) { lg("registro: o servidor nao respondeu"); close(s); return false; }
    while (l < (long)sizeof(r) - 1 && (x = recv(s, r + l, sizeof(r) - 1 - (size_t)l, 0)) > 0) l += x;
    close(s); r[strcspn(r, "\r\n")] = 0;
    VEZES(10, "registro do console: %.60s", r);
    return strstr(r, " 200") != 0;
}
static void identificar(void)
{
    trava(&g_t);
    uint64_t a = agora_ms();
    if (!g_ok || a - g_quando > 120000) {
        int32_t u = usuario(); char nome[20], semente[48], corpo[320]; memset(nome, 0, sizeof(nome));
        if (u < 0) lg("registro: ainda sem usuario do console");
        else {
            psn_online_id(u, nome); snprintf(semente, sizeof(semente), "%08x:%s", (unsigned)u, nome);
            int n = snprintf(corpo, sizeof(corpo), "{\"installId\":\"%016llx%016llx\",\"clientVersion\":\"" VERSAO_CLIENTE "\",\"console\":\"ps5\",\"consoleName\":\"%s\"}",
                (unsigned long long)mistura(0xcbf29ce484222325ull, semente), (unsigned long long)mistura(0x84222325cbf29ce4ull, semente), nome);
            g_ok = pedir(corpo, n); g_quando = a;
        }
    }
    solta(&g_t);
}
static void *data_longe(void *x)
{
    volatile int64_t *d = (volatile int64_t *)(g_eboot + FIM_DATA); volatile uint8_t *p = (volatile uint8_t *)(g_eboot + FIM_PRONTA); (void)x;
    for (int i = 0; i < 1200; i++) {            /* se o jogo estava preenchendo na mesma hora, a nossa volta */
        if (*d != LONGE) { VEZES(5, "data de encerramento do jogo: %lld -> longe", (long long)*d); *d = LONGE; __sync_synchronize(); }
        if (!*p) *p = 1;
        dorme(100000);
    }
    return 0;
}
/* Cartao "progressao da conta" da tela inicial: o jogo so o mostra com o recurso Fighter Road desligado; ligado e completo, nada.
   Tres funcoes montam o painel, chamadas por tabelas (dado). Nas nossas, ligamos o "forcar Fighter Road" so enquanto ele monta;
   o resto do jogo segue com o recurso desligado. O servidor responde as duas trilhas completas. */
#define FORCAR 0x85c0318u                       /* -> os dois valores (linha do jogo e as outras) */
typedef uint64_t (*Painel)(void *, void *, void *, void *);
static const struct { uint32_t slot, funcao; } PAINEL[3] = { { 0x7a1e960, 0x20bb060 }, { 0x7c52598, 0x20bb760 }, { 0x7c525a0, 0x20bb800 } };
static uint64_t montar(int i, void *a, void *b, void *c, void *d)
{
    volatile uint8_t *f = *(volatile uint8_t **)(g_eboot + FORCAR); uint8_t x = 0, y = 0;
    if (f) { x = f[0]; y = f[1]; f[0] = f[1] = 1; }
    uint64_t r = ((Painel)(g_eboot + PAINEL[i].funcao))(a, b, c, d);
    if (f) { f[0] = x; f[1] = y; }
    VEZES(3, "tela inicial montada sem o cartao da conta (%d, %s)", i, f ? "ok" : "sem a variavel");
    return r;
}
static uint64_t painel0(void *a, void *b, void *c, void *d) { return montar(0, a, b, c, d); }
static uint64_t painel1(void *a, void *b, void *c, void *d) { return montar(1, a, b, c, d); }
static uint64_t painel2(void *a, void *b, void *c, void *d) { return montar(2, a, b, c, d); }
static void sem_cartao(void)
{
    const Painel nossas[3] = { painel0, painel1, painel2 };
    for (int i = 0; i < 3; i++) if (*(uint64_t *)(g_eboot + PAINEL[i].slot) != g_eboot + PAINEL[i].funcao) { lg("cartao da conta: tabela %d diferente, nada trocado", i); return; }
    for (int i = 0; i < 3; i++) if (!gravavel_dado((void *)(g_eboot + PAINEL[i].slot))) { lg("cartao da conta: nao consegui liberar a tabela %d", i); return; }
    for (int i = 0; i < 3; i++) *(volatile uint64_t *)(g_eboot + PAINEL[i].slot) = (uint64_t)nossas[i];
    lg("cartao da conta: 3 tabelas trocadas");
}

static void extra(uint64_t b)
{
    (void)b;
    if (!g_servidor_ip) { lg("server.txt precisa ser um IP"); notificar("NAO redirecionado (ver plugin.log)"); return; }
    *(volatile int64_t *)(g_eboot + FIM_DATA) = LONGE; __sync_synchronize(); *(volatile uint8_t *)(g_eboot + FIM_PRONTA) = 1;
    sem_cartao();
    if (!abre_linha(data_longe, "online_data")) lg("nao consegui abrir a linha da data");
}
const Jogo JOGO = {
    .nome = "MVS", .pasta = "/data/GoldHEN/MVS", .versao = "01.055.000",
    .titulos = TITULOS, .dominios = DOMINIOS, .avisar_conectado = true,
    .http_porta = PORTA, .http_antes = identificar, .http_deixa = "x-hydra-", .ip_fora = "192.168.192.23",
    .servidor_padrao = "192.168.1.19", .extra = extra,
};
