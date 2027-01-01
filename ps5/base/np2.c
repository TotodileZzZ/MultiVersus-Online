/*
    np2.c - ver np2.h

    Pedidos web:  jogo -> n2_criar/enviar -> quadro 20 (seq, metodo, caminho, cabecalhos, corpo)
                  servidor -> quadro 120 (seq, situacao http, corpo) -> n2_enviar volta, n2_ler entrega
    Avisos:       servidor -> quadro 121 (tipo, conta e nome de quem causou, plataforma, dados) -> funcoes que o jogo registrou
    Conexao:      n2 ativar sessao -> quadro 21 ; servidor -> quadro 122 (evento, conta, plataforma, sessao)
    As funcoes do jogo sao chamadas numa linha so nossa: elas podem fazer outro pedido sem travar a leitura.
*/
#include "np2.h"
#define ERRO_ABORTADO ((int)0x80553407)
#define ERRO_REDE     ((int)0x80553410)
#define ERRO_ARG      ((int)0x80553402)
#define N_PED 24
#define CORPO (1 << 20)
typedef struct { int64_t id; uint32_t seq; int fase; int32_t http; bool aborta; uint32_t tam, lido; char metodo[8], caminho[400], cab[600]; char *corpo; } Pedido;   /* fase 0 livre, 1 criado, 2 esperando, 3 pronto, 4 falhou */
static Pedido g_ped[N_PED]; static Trava g_tp = TRAVA_INI; static Sino g_sp = SINO_INI; static int64_t g_prox = 1;

int n2_ok(void) { return 0; }
int n2_iniciar(int http, size_t n) { static int k = 1; lg("WebApi2: iniciar(%d, %zu)", http, n); modulos_agora(); return k++; }
int n2_usuario(int ctx, int32_t u) { static int k = 0x100; VEZES(4, "WebApi2: usuario %d", u); (void)ctx; return k++; }
static void sem_corpo(Pedido *p) { if (p->corpo) mem_larga(p->corpo, p->tam); p->corpo = 0; p->tam = p->lido = 0; }
static Pedido *ped(int64_t id) { for (int i = 0; i < N_PED; i++) if (g_ped[i].fase && g_ped[i].id == id) return &g_ped[i]; return 0; }
int n2_criar(int u, const char *grupo, const char *caminho, const char *metodo, const N2Conteudo *c, int64_t *id)
{
    (void)u; if (!caminho || !metodo || !id) return ERRO_ARG;
    trava(&g_tp); Pedido *p = 0;
    for (int i = 0; i < N_PED && !p; i++) if (!g_ped[i].fase) p = &g_ped[i];
    if (p) {
        p->fase = 1; p->id = *id = g_prox++; p->http = 0; p->aborta = false; sem_corpo(p);
        snprintf(p->metodo, sizeof(p->metodo), "%s", metodo); snprintf(p->caminho, sizeof(p->caminho), "%s:%s", grupo ? grupo : "", caminho);
        snprintf(p->cab, sizeof(p->cab), "%s%s", c && c->tipo ? "content-type: " : "", c && c->tipo ? c->tipo : "");
        if (p->cab[0]) strcat(p->cab, "\n");
    }
    solta(&g_tp);
    if (!p) { VEZES(5, "WebApi2: pedidos demais ao mesmo tempo"); return ERRO_REDE; }
    return 0;
}
int n2_cabecalho(int64_t id, const char *k, const char *v)
{
    trava(&g_tp); Pedido *p = ped(id); if (p && k && v) { size_t n = strlen(p->cab); snprintf(p->cab + n, sizeof(p->cab) - n, "%s: %s\n", k, v); } solta(&g_tp);
    return p ? 0 : ERRO_ARG;
}
int n2_enviar(int64_t id, const void *d, size_t n, N2Resposta *r)
{
    static uint32_t seq = 1; static uint8_t cab[1200]; static Trava tc = TRAVA_INI;
    trava(&g_tp); Pedido *p = ped(id); if (!p) { solta(&g_tp); return ERRO_ARG; }
    p->seq = seq++; p->fase = 2; uint32_t q = p->seq; solta(&g_tp);
    uint64_t t0 = agora_ms();
    trava(&tc); uint8_t *e = e_n(cab, q, 4); e = e_t(e, p->metodo); e = e_t(e, p->caminho); e = e_t(e, p->cab);
    bool ok = elo_manda(20, cab, (size_t)(e - cab), d, d ? n : 0); solta(&tc);
    trava(&g_tp);
    while (ok && p->fase == 2 && !p->aborta && agora_ms() - t0 < 20000) ouve(&g_sp, &g_tp, 500000);
    int32_t st = p->http; int x = 0;
    if (p->aborta) x = ERRO_ABORTADO;
    else if (!ok || p->fase != 3) x = ERRO_REDE;
    else if (st >= 400) x = (int)(0x82220000u | (uint32_t)st);
    if (p->fase == 2) p->fase = 4;
    if (r) {
        r->http = st;
        if (x && r->erro && r->erro_cap) { size_t k = p->tam < r->erro_cap - 1 ? p->tam : r->erro_cap - 1; if (k) memcpy(r->erro, p->corpo, k); r->erro[k] = 0; r->erro_tam = k; } else r->erro_tam = 0;
    }
    solta(&g_tp);
    VEZES(200, "%s %.120s -> %d (%u bytes, %u ms)%s", p->metodo, p->caminho, st, p->tam, (unsigned)(agora_ms() - t0), x && st < 400 ? " SEM RESPOSTA" : "");
    return x;
}
int n2_ler(int64_t id, void *b, size_t n)
{
    trava(&g_tp); Pedido *p = ped(id); int r = ERRO_ARG;
    if (p) { size_t k = p->fase == 3 ? p->tam - p->lido : 0; if (k > n) k = n; if (k) memcpy(b, p->corpo + p->lido, k); p->lido += (uint32_t)k; r = (int)k; }
    solta(&g_tp); return r;
}
int n2_apagar(int64_t id) { trava(&g_tp); Pedido *p = ped(id); if (p) { sem_corpo(p); p->fase = 0; } solta(&g_tp); return 0; }
int n2_abortar(int64_t id) { trava(&g_tp); Pedido *p = ped(id); if (p) p->aborta = true; toca(&g_sp); solta(&g_tp); return 0; }
int n2_resp_cab(int64_t id, const char *k, char *v, size_t n) { (void)id; VEZES(5, "cabecalho pedido: %s", k); if (v && n) v[0] = 0; return (int)0x80553406; }
int n2_resp_cab_tam(int64_t id, const char *k, size_t *n) { (void)id; VEZES(5, "cabecalho pedido: %s", k); if (n) *n = 0; return (int)0x80553406; }

/* ---- avisos ---- */
#define N_FIL 16
static struct { int id, nt; char tipo[16][64]; char servico[32]; uint32_t rotulo; } g_fil[N_FIL]; static int g_nfil;
static struct { int id, fil, usu; void *cb, *arg; bool ctx; } g_cb[N_FIL];
static struct { char id[40]; bool usado, ligado; int usu; } g_ctx[8];
static Trava g_te = TRAVA_INI; static int g_evid = 0x200;
int n2_ev_id(int c) { (void)c; return g_evid++; }
int n2_ev_filtro(int c, int h, const char *servico, uint32_t rot, const N2Filtro *f, size_t n)
{
    (void)c; (void)h; trava(&g_te); int id = ERRO_ARG;
    if (g_nfil < N_FIL) {
        int k = g_nfil++; g_fil[k].id = id = g_evid++; g_fil[k].nt = 0; g_fil[k].rotulo = rot; snprintf(g_fil[k].servico, 32, "%s", servico ? servico : "");
        for (size_t i = 0; i < n && i < 16; i++) { snprintf(g_fil[k].tipo[i], 64, "%s", f[i].tipo); g_fil[k].nt++; lg("aviso que o jogo quer: %s", f[i].tipo); }
    }
    solta(&g_te); return id;
}
static int cb_por(int u, int fil, void *cb, void *arg, bool ctx)
{
    trava(&g_te); int id = ERRO_ARG;
    for (int i = 0; i < N_FIL; i++) if (!g_cb[i].cb) { g_cb[i].id = id = g_evid++; g_cb[i].fil = fil; g_cb[i].usu = u; g_cb[i].arg = arg; g_cb[i].ctx = ctx; g_cb[i].cb = cb; break; }
    solta(&g_te); lg("aviso registrado: filtro %d%s -> %d", fil, ctx ? " (contexto)" : "", id); return id;
}
int n2_ev_cb(int u, int fil, void *cb, void *arg) { return cb_por(u, fil, cb, arg, false); }
int n2_ev_cb_ctx(int u, int fil, void *cb, void *arg) { return cb_por(u, fil, cb, arg, true); }
int n2_ev_tira(int u, int id) { (void)u; trava(&g_te); for (int i = 0; i < N_FIL; i++) if (g_cb[i].cb && g_cb[i].id == id) g_cb[i].cb = 0; solta(&g_te); return 0; }
int n2_ctx_criar(int u, char *o)
{
    static uint32_t n = 0; trava(&g_te); int r = ERRO_ARG;
    for (int i = 0; i < 8; i++) if (!g_ctx[i].usado) {
        uint64_t t = agora_ms(); n++; g_ctx[i].usado = true; g_ctx[i].ligado = false; g_ctx[i].usu = u;
        snprintf(g_ctx[i].id, 40, "%08x-%04x-4%03x-8%03x-%012llx", (unsigned)(t * 2654435761u), n & 0xffff, (unsigned)(t >> 4) & 0xfff, n * 7 & 0xfff, (unsigned long long)(t ^ (uintptr_t)o) & 0xffffffffffffull);
        memcpy(o, g_ctx[i].id, 37); r = 0; break;
    }
    solta(&g_te); if (r) VEZES(5, "contextos demais"); return r;
}
static int ctx_acha(const char *o) { for (int i = 0; i < 8; i++) if (g_ctx[i].usado && !strncmp(g_ctx[i].id, o, 36)) return i; return -1; }
int n2_ctx_comecar(int u, const char *o) { (void)u; trava(&g_te); int i = ctx_acha(o); if (i >= 0) g_ctx[i].ligado = true; solta(&g_te); return i >= 0 ? 0 : ERRO_ARG; }
int n2_ctx_apagar(int u, const char *o) { (void)u; trava(&g_te); int i = ctx_acha(o); if (i >= 0) g_ctx[i].usado = false; solta(&g_te); return 0; }

/* ---- conexao entre jogadores ---- */
typedef struct { uint64_t conta; int32_t plat, z; } Par;                         /* o mesmo formato da PSN */
static struct { int32_t usu, z; void *cb1, *a1, *cb2, *a2, *cb3, *a3; } g_ns; static int g_ns_id = 0;
#define N_CON 32
static struct { int id; Par p; int grupo; bool viva; } g_con[N_CON]; static int g_ncon = 0;
static struct { int id; char sessao[80]; } g_gru[8];
int ns_criar2(const void *p, int32_t *id) { memcpy(&g_ns, p, sizeof(g_ns)); *id = ++g_ns_id; lg("conexao: contexto %d", g_ns_id); return 0; }
int ns_ativar(int c, const char *s, int tipo, const void *o, int32_t *grupo)
{
    static int n = 0; (void)c; (void)o; uint8_t b[96]; if (!s) return ERRO_ARG;
    trava(&g_te); int k = n++ & 7; g_gru[k].id = n; snprintf(g_gru[k].sessao, 80, "%s", s); if (grupo) *grupo = n; solta(&g_te);
    lg("conexao: ativar sala %.40s (tipo %d) grupo %d", s, tipo, n);
    size_t t = strlen(s); if (t > 79) return ERRO_ARG;
    uint8_t *e = e_t(b, s); elo_manda(21, b, (size_t)(e - b), 0, 0);
    return 0;
}
int ns_desativar(int c, int g)
{
    (void)c; uint8_t b[96]; trava(&g_te); char s[80] = "";
    for (int i = 0; i < 8; i++) if (g_gru[i].id == g && g) { strcpy(s, g_gru[i].sessao); g_gru[i].id = 0; }
    for (int i = 0; i < N_CON; i++) if (g_con[i].viva && g_con[i].grupo == g) g_con[i].viva = false;
    solta(&g_te); lg("conexao: desativar grupo %d", g);
    if (s[0]) { uint8_t *e = e_t(b, s); elo_manda(22, b, (size_t)(e - b), 0, 0); }
    return 0;
}
#define IP_FALSO(id) (0x0a4d0000u | (uint32_t)(id))                               /* 10.77.x.y */
int ns_estado(int c, int con, int32_t *st, uint32_t *ip, uint16_t *porta)
{
    (void)c; bool v = false; trava(&g_te); for (int i = 0; i < N_CON; i++) if (g_con[i].id == con) v = g_con[i].viva; solta(&g_te);
    if (st) *st = v ? 2 : 0;
    if (ip) *ip = __builtin_bswap32(IP_FALSO(con));
    if (porta) *porta = (uint16_t)(9308 << 8 | 9308 >> 8);
    return 0;
}
int ns_info(int c, int con, int qual, void *o)
{
    (void)c; int r = ERRO_ARG; trava(&g_te);
    for (int i = 0; i < N_CON; i++) if (g_con[i].id == con) {
        r = 0;
        if (qual == 7) memcpy(o, &g_con[i].p, 16);
        else if (qual == 1) *(uint32_t *)o = 5000;                                /* demora, em us */
        else if (qual == 6) *(uint32_t *)o = 0;                                   /* perda */
        else { VEZES(5, "conexao: informacao %d?", qual); r = ERRO_ARG; }
    }
    solta(&g_te); return r;
}
uint64_t np2_dono_do_ip(uint32_t ip)
{
    uint32_t h = __builtin_bswap32(ip); uint64_t v = 0; if (h >> 16 != 0x0a4d) return 0;
    trava(&g_te); for (int i = 0; i < N_CON; i++) if (g_con[i].id == (int)(h & 0xffff)) v = g_con[i].p.conta; solta(&g_te); return v;
}

/* ---- fila para a linha que chama o jogo ---- */
#define N_FILA 32
#define T_FILA (16 << 10)
static struct { uint8_t tipo; uint32_t n; uint8_t *d; } g_fila[N_FILA]; static uint32_t g_fi, g_ff; static Trava g_tf = TRAVA_INI; static Sino g_sf = SINO_INI;
static void ouvir(uint8_t tipo, const uint8_t *d, uint32_t n, bool caiu)
{
    if (caiu) { trava(&g_tp); for (int i = 0; i < N_PED; i++) if (g_ped[i].fase == 2) g_ped[i].fase = 4; toca(&g_sp); solta(&g_tp); }
    else if (tipo == 120 && n >= 6) {
        uint32_t q = 0; memcpy(&q, d, 4); trava(&g_tp);
        for (int i = 0; i < N_PED; i++) if (g_ped[i].fase == 2 && g_ped[i].seq == q) {
            uint32_t k = n - 6; sem_corpo(&g_ped[i]); g_ped[i].http = d[4] | d[5] << 8;
            if (k > CORPO || (k && !(g_ped[i].corpo = mem_pega(k)))) { lg("resposta de %u bytes nao coube", k); g_ped[i].fase = 4; continue; }
            if (k) memcpy(g_ped[i].corpo, d + 6, k);
            g_ped[i].tam = k; g_ped[i].fase = 3;
        }
        toca(&g_sp); solta(&g_tp);
        return;
    }
    if (!caiu && tipo != 121 && tipo != 122) return;
    if (n > T_FILA) { lg("aviso grande demais (%u)", n); return; }
    trava(&g_tf);
    if (g_ff - g_fi >= N_FILA) VEZES(5, "avisos demais na fila");
    else { int k = g_ff % N_FILA; g_fila[k].tipo = caiu ? 0 : tipo; g_fila[k].n = n; g_fila[k].d = n ? mem_pega(n) : 0; if (n && !g_fila[k].d) lg("sem memoria para um aviso"); else { if (n) memcpy(g_fila[k].d, d, n); g_ff++; } }
    toca(&g_sf); solta(&g_tf);
}
typedef struct { char t[17]; char fim[3]; } Nome;                                /* 20 bytes, como o OnlineId */
typedef void (*CbA)(int, int, const char *, uint32_t, const Par *, const Nome *, const Par *, const Nome *, const char *, const char *, size_t, const void *, size_t, void *);
typedef void (*CbC)(int, int, const char *, int, const char *, uint32_t, const Par *, const Nome *, const Par *, const Nome *, const char *, const char *, size_t, const void *, size_t, void *);
static void avisa(Leitor *l)
{
    static char tipo[72], dados[T_FILA]; Par de = { 0, 0, 0 }, eu = { 0, 1, 0 }; Nome nde, neu; memset(&nde, 0, sizeof(nde)); memset(&neu, 0, sizeof(neu));
    memset(tipo, 0, sizeof(tipo)); l_ts(l, tipo, 64); de.conta = l_n(l, 8); de.plat = (int32_t)l_n(l, 1); l_ts(l, nde.t, 17); eu.conta = l_n(l, 8); l_ts(l, neu.t, 17); l_ts(l, dados, sizeof(dados));
    if (l->ruim) { lg("aviso cortado"); return; }
    size_t n = strlen(dados); int foram = 0;
    for (int i = 0; i < N_FIL; i++) {
        trava(&g_te); void *cb = g_cb[i].cb, *arg = g_cb[i].arg; int id = g_cb[i].id, u = g_cb[i].usu, f = -1; bool ctx = g_cb[i].ctx; char c[8][40]; int nc = 0;
        if (cb) for (int k = 0; k < g_nfil; k++) if (g_fil[k].id == g_cb[i].fil) for (int j = 0; j < g_fil[k].nt; j++) if (!strcmp(g_fil[k].tipo[j], tipo)) f = k;
        if (cb && ctx) for (int k = 0; k < 8; k++) if (g_ctx[k].usado && g_ctx[k].ligado) memcpy(c[nc++], g_ctx[k].id, 40);
        solta(&g_te);
        if (!cb || f < 0) continue;
        if (!ctx) { foram++; ((CbA)cb)(u, id, g_fil[f].servico, g_fil[f].rotulo, &eu, &neu, &de, &nde, tipo, dados, n, 0, 0, arg); }
        else for (int k = 0; k < nc; k++) { foram++; ((CbC)cb)(u, id, c[k], 1, g_fil[f].servico, g_fil[f].rotulo, &eu, &neu, &de, &nde, tipo, dados, n, 0, 0, arg); }
    }
    VEZES(200, "aviso %s de %s -> %d funcao(oes)", tipo, nde.t, foram);
}
typedef void (*CbCon)(int, int, int, int, int, void *);
static void conexao(int ev, uint64_t conta, int plat, const char *sessao)
{
    int id = 0, grupo = 0; trava(&g_te);
    for (int i = 0; i < 8; i++) if (g_gru[i].id && (!sessao || !strcmp(g_gru[i].sessao, sessao))) grupo = g_gru[i].id;
    for (int i = 0; i < N_CON; i++) if (g_con[i].viva && g_con[i].p.conta == conta && g_con[i].grupo == grupo) id = g_con[i].id;
    if (ev == 1 && !id && grupo) {
        int k = g_ncon++ % N_CON; id = g_ncon; g_con[k].id = id; g_con[k].p.conta = conta; g_con[k].p.plat = plat; g_con[k].grupo = grupo; g_con[k].viva = true;
    } else if (ev == 1) id = 0;                                                  /* ja estava, ou a sala foi fechada */
    else if (ev == 0) for (int i = 0; i < N_CON; i++) if (g_con[i].id == id) g_con[i].viva = false;
    solta(&g_te);
    if (!id || !g_ns.cb3) return;
    lg("conexao %d com %llx: %s", id, (unsigned long long)conta, ev == 1 ? "aberta" : "fechada");
    if (ev == 1) ((CbCon)g_ns.cb3)(g_ns_id, grupo, id, 2, 0, g_ns.a3);
    ((CbCon)g_ns.cb3)(g_ns_id, grupo, id, ev, 0, g_ns.a3);
}
static void *linha(void *x)
{
    static uint8_t d[T_FILA]; (void)x; PLAT_LINHA();
    for (;;) {
        trava(&g_tf); while (g_fi == g_ff) ouve(&g_sf, &g_tf, 1000000);
        int k = g_fi % N_FILA; uint8_t tipo = g_fila[k].tipo; uint32_t n = g_fila[k].n; if (n) { memcpy(d, g_fila[k].d, n); mem_larga(g_fila[k].d, n); } g_fi++; solta(&g_tf);
        Leitor l = { d, d + n, false };
        if (tipo == 121) avisa(&l);
        else if (tipo == 122) { char s[80]; int ev = (int)l_n(&l, 1); uint64_t c = l_n(&l, 8); int p = (int)l_n(&l, 1); l_ts(&l, s, sizeof(s)); if (!l.ruim) conexao(ev, c, p, s); }
        else for (int i = 0; i < N_CON; i++) if (g_con[i].viva) conexao(0, g_con[i].p.conta, 0, 0);     /* servidor caiu */
    }
    return 0;
}
void np2_comeca(void) { elo_inscreve(ouvir); if (!abre_linha(linha, "online_avisos")) lg("nao consegui abrir a linha de avisos"); }
