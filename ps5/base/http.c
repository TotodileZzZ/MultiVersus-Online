/*
    http.c - jogos que falam com a empresa pela biblioteca web do sistema (sceHttp)

    https://qualquer.ea.com:porta/caminho?...  ->  http://<servidor>:<JOGO.http_porta>/caminho?...
    Vai por http simples: assim nao ha certificado para o sistema recusar. Por isso mesmo, antes de
    sair do console tiramos da URL e dos cabecalhos os codigos da PSN e da conta da empresa.
    Ligado por tools/trocas.py --com-http.
*/
#include <string.h>
#include <stdio.h>
#include "base.h"

Desvio r_http_pedido_num, r_http_conexao, r_http_pedido, r_http_cabecalho;

static bool tem(const char *t, size_t n, const char *p)        /* p em minusculas */
{
    size_t k = strlen(p);
    for (size_t i = 0; i + k <= n; i++) {
        size_t j = 0;
        for (; j < k; j++) { char c = t[i + j]; if (c >= 'A' && c <= 'Z') c += 32; if (c != p[j]) break; }
        if (j == k) return true;
    }
    return false;
}
/* nome de parametro ou cabecalho que carrega segredo de conta */
bool http_segredo(const char *n, size_t k) { return tem(n, k, "ticket") || tem(n, k, "secret") || tem(n, k, "token") || tem(n, k, "authorization") || tem(n, k, "cookie") || (k == 4 && tem(n, k, "code")); }

/* 1 = trocada, 0 = nao e nossa (usar a original), -1 = e nossa mas nao coube (nao mandar nada) */
int http_trocar(const char *u, char *s, size_t cap)
{
    const char *h = u;
    if (!strncmp(u, "https://", 8)) h += 8; else if (!strncmp(u, "http://", 7)) h += 7; else return 0;
    if (!dominio_nosso(h)) return 0;
    const char *c = h + strcspn(h, "/?");
    size_t cam = strcspn(c, "?"); int k = snprintf(s, cap, "http://%s:%u%s%.*s", g_servidor, JOGO.http_porta, *c == '/' ? "" : "/", (int)cam, c);
    if (k < 0 || (size_t)k >= cap) return -1;
    size_t o = (size_t)k; char sep = '?';
    for (const char *q = c + cam; *q; ) {                       /* q aponta para '?' ou '&' */
        q++; size_t n = strcspn(q, "&"), i = strcspn(q, "=&");
        if (n && !http_segredo(q, i)) {
            if (o + n + 2 > cap) return -1;
            s[o++] = sep; memcpy(s + o, q, n); o += n; sep = '&';
        }
        q += n;
    }
    s[o] = 0;
    if (JOGO.http_quem && !strncmp(c, "/connect/", 9)) {
        char quem[64]; JOGO.http_quem(quem, sizeof(quem));
        k = snprintf(s + o, cap - o, "%chp=%s", sep, quem);
        if (k < 0 || (size_t)k >= cap - o) return -1;
    }
    return 1;
}
static bool deixa(const char *n)
{
    const char *d = JOGO.http_deixa; if (!d) return false;
    for (; *d; d++, n++) { char c = *n; if (c >= 'A' && c <= 'Z') c += 32; if (c != *d) return false; }
    return true;
}
int http_conexao(int modelo, const char *u, uint8_t manter)
{
    char n[2048]; int r = u ? http_trocar(u, n, sizeof(n)) : 0;
    if (r < 0) { lg("endereco comprido demais: nada enviado"); return -1; }
    if (r) VEZES(40, "%.90s -> servidor", u);
    if (r && JOGO.http_antes) JOGO.http_antes();
    int (*f)(int, const char *, uint8_t) = (int (*)(int, const char *, uint8_t))verdadeira(&r_http_conexao);
    int x = f ? f(modelo, r ? n : u, manter) : -1;
    if (r && x < 0) VEZES(10, "conexao recusada pelo sistema: 0x%08x", (unsigned)x);
    return x;
}
static volatile int g_nossos[16]; static volatile unsigned g_pos;
int http_pedido(int con, const char *metodo, const char *u, uint64_t tam)
{
    char n[2048]; int r = u ? http_trocar(u, n, sizeof(n)) : 0;
    if (r < 0) return -1;
    int (*f)(int, const char *, const char *, uint64_t) = (int (*)(int, const char *, const char *, uint64_t))verdadeira(&r_http_pedido);
    int x = f ? f(con, metodo, r ? n : u, tam) : -1;
    if (r && x > 0) g_nossos[__sync_fetch_and_add(&g_pos, 1) % 16] = x;
    if (!r && x > 0) for (int i = 0; i < 16; i++) if (g_nossos[i] == x) g_nossos[i] = 0;    /* numero reaproveitado */
    if (r && x < 0) VEZES(10, "pedido recusado pelo sistema: 0x%08x", (unsigned)x);
    return x;
}
int http_pedido_num(int con, int metodo, const char *u, uint64_t tam)          /* a versao antiga: metodo e um numero */
{
    char n[2048]; int r = u ? http_trocar(u, n, sizeof(n)) : 0;
    if (r < 0) return -1;
    int (*f)(int, int, const char *, uint64_t) = (int (*)(int, int, const char *, uint64_t))verdadeira(&r_http_pedido_num);
    int x = f ? f(con, metodo, r ? n : u, tam) : -1;
    if (r && x > 0) g_nossos[__sync_fetch_and_add(&g_pos, 1) % 16] = x;
    if (!r && x > 0) for (int i = 0; i < 16; i++) if (g_nossos[i] == x) g_nossos[i] = 0;
    if (r) { const char *c = strrchr(u, '/'); VEZES(60, "pedido %.60s%s", c ? c : u, x < 0 ? " RECUSADO pelo sistema" : ""); }
    return x;
}
int http_cabecalho(int id, const char *nome, const char *valor, uint32_t modo)
{
    if (nome && http_segredo(nome, strlen(nome)) && !deixa(nome))
        for (int i = 0; i < 16; i++) if (g_nossos[i] == id) { VEZES(6, "cabecalho %.30s nao enviado", nome); return 0; }
    int (*f)(int, const char *, const char *, uint32_t) = (int (*)(int, const char *, const char *, uint32_t))verdadeira(&r_http_cabecalho);
    return f ? f(id, nome, valor, modo) : -1;
}
