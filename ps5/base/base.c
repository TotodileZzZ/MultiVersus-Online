/* base.c - entrada do plugin, log, configuracao e troca dos saltos. Ver GUIA.md. */
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <GoldHEN/Common.h>
#include <orbis/libkernel.h>
#include "base.h"

#define PAGINA 0x4000u
/* O GoldHEN do PS4 entra com a pilha fora do alinhamento de 16: sem isto o jogo cai. */
#define ENTRADA __attribute__((visibility("default"))) __attribute__((force_align_arg_pointer))

char g_servidor[64];
uint32_t g_servidor_ip = 0;
bool g_so_dns = false;
uint64_t g_eboot = 0;

/* o que nao deu para gravar em arquivo espera aqui */
static char g_pend[48 << 10]; static size_t g_npend; static volatile int g_tpend; static int g_erro_arq;
static void tp(void) { while (__sync_lock_test_and_set(&g_tpend, 1)) sceKernelUsleep(100); }
static void sp(void) { __sync_lock_release(&g_tpend); }
size_t lg_guardado(char *b, size_t cap)
{
    tp(); size_t n = g_npend < cap ? g_npend : cap; memcpy(b, g_pend, n); memmove(g_pend, g_pend + n, g_npend - n); g_npend -= n; sp();
    return n;
}
void lg(const char *fmt, ...)
{
    char m[420], p[128]; int k = snprintf(m, sizeof(m), "%7u ", (unsigned)(sceKernelGetProcessTime() / 1000));
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(m + k, sizeof(m) - k - 1, fmt, ap); va_end(ap);
    if (n < 0) return;
    n += k; if (n > (int)sizeof(m) - 2) n = sizeof(m) - 2;
    m[n] = 0; klog("[%s] %s\n", JOGO.nome, m); m[n++] = '\n';      /* uma gravacao por linha: ha varias threads */
    snprintf(p, sizeof(p), "%s/plugin.log", JOGO.pasta);
    int fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0777);
    tp();
    if (fd < 0) { if (g_npend + (size_t)n <= sizeof(g_pend)) { memcpy(g_pend + g_npend, m, n); g_npend += n; } sp(); return; }
    if (g_npend) { write(fd, g_pend, g_npend); g_npend = 0; }
    sp(); write(fd, m, n); close(fd);
}

void notificar(const char *texto)
{
    OrbisNotificationRequest r;
    memset(&r, 0, sizeof(r));
    r.targetId = -1;
    r.useIconImageUri = 1;
    snprintf(r.message, sizeof(r.message), "%s: %s", JOGO.nome, texto);
    strncpy(r.iconUri, "cxml://psnotification/tex_icon_system", sizeof(r.iconUri) - 1);
    sceKernelSendNotificationRequest(0, &r, sizeof(r), 0);
}

bool ler_linha(const char *arquivo, char *saida, size_t cap)
{
    char p[128], t[160]; snprintf(p, sizeof(p), "%s/%s", JOGO.pasta, arquivo);
    int fd = open(p, O_RDONLY, 0);
    if (fd < 0) return false;
    int n = (int)read(fd, t, sizeof(t) - 1); close(fd);
    if (n <= 0) return false;
    t[n] = 0;
    char *q = t; while (*q == ' ' || *q == '\t') q++;
    q[strcspn(q, "\r\n")] = 0;
    for (size_t k = strlen(q); k && (q[k - 1] == ' ' || q[k - 1] == '\t'); ) q[--k] = 0;
    if (!q[0] || strlen(q) >= cap) return false;
    strcpy(saida, q);
    return true;
}
bool existe(const char *arquivo)
{
    char p[128]; snprintf(p, sizeof(p), "%s/%s", JOGO.pasta, arquivo);
    int fd = open(p, O_RDONLY, 0);
    if (fd >= 0) close(fd);
    return fd >= 0;
}

#ifdef PS5_NATIVO
/* O console chama o plugin ANTES de acertar os enderecos guardados nele (R_X86_64_RELATIVE): nomes, pastas e tabelas chegam zerados.
   As funcoes do sistema ja estao ligadas. A lista abaixo e preenchida por tools/realoca.py depois do ligador: { onde, para onde }. */
#define N_REALOCA 1200
extern char __text_start[] __attribute__((visibility("hidden")));
__attribute__((visibility("hidden"), aligned(16))) volatile uint32_t g_realoca[2 + 2 * N_REALOCA] = { 0x4c414552, 0 };
static int g_acertei;
static void realocar(void)                            /* nao usa nada que dependa dela mesma; repetir nao muda nada */
{
    uint64_t b = (uint64_t)__text_start;
    for (uint32_t i = 0; i < g_realoca[1]; i++) {
        volatile uint64_t *s = (volatile uint64_t *)(b + g_realoca[2 + 2 * i]); uint64_t v = b + g_realoca[3 + 2 * i];
        if (*s != v) { *s = v; g_acertei++; }
    }
    __sync_synchronize();
}
#else
#define realocar() ((void)0)
#endif
static bool endereco_ok(const char *c)
{
    if (!*c) return false;
    for (; *c; c++) if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '.' || *c == '-')) return false;
    return true;
}
uint32_t ip_de(const char *c)                  /* 0 = nao e um IP */
{
    uint32_t r = 0;
    for (int k = 0; k < 4; k++) {
        unsigned v = 0; int d = 0; while (*c >= '0' && *c <= '9' && d < 4) { v = v * 10 + (unsigned)(*c++ - '0'); d++; }
        if (!d || v > 255 || *c != (k < 3 ? '.' : 0)) return 0;
        r = r << 8 | v; c++;
    }
    return r;
}
static char g_lido[96];                               /* o que o console devolveu ao ler o server.txt: vai no log e no aviso de erro */
static void ver_arquivo(const char *quando)
{
    char p[128]; uint8_t b[24]; int n = -1, k; memset(b, 0, sizeof(b)); snprintf(p, sizeof(p), "%s/server.txt", JOGO.pasta);
    int fd = sceKernelOpen(p, 0, 0); if (fd >= 0) { n = (int)sceKernelRead(fd, b, sizeof(b)); sceKernelClose(fd); }
    k = snprintf(g_lido, sizeof(g_lido), "abriu 0x%x leu 0x%x ", (unsigned)fd, (unsigned)n);
    for (int i = 0; i < 16 && k > 0 && k < 90; i++) k += snprintf(g_lido + k, sizeof(g_lido) - (size_t)k, "%02x", b[i]);
    lg("server.txt (%s): %s", quando, g_lido);
}
static bool ler_servidor(void)
{
    bool li = ler_linha("server.txt", g_servidor, sizeof(g_servidor));
    if (!li || !endereco_ok(g_servidor)) {
        const char *d = JOGO.servidor_padrao; size_t n = 0; g_erro_arq = -1;
        ver_arquivo(li ? "texto estranho" : "nao li");
        if (d) { while (d[n] && n < sizeof(g_servidor) - 1) { g_servidor[n] = d[n]; n++; } g_servidor[n] = 0; lg("uso o endereco de dentro do plugin"); }
        if (!d || !endereco_ok(g_servidor)) return false;
    }
    g_servidor_ip = ip_de(g_servidor);
    return true;
}

/* ---- saltos ----
   Os programas do jogo chamam o sistema por saltos de 16 bytes, de dois tipos:
       ff 25 disp32 ; cc * 10                          slot ja preenchido
       ff 25 disp32 ; 68 idx32 ; e9 rel32 (PLT0)       slot preenchido na 1a chamada
   Trocamos o salto (codigo do jogo na memoria), nunca as bibliotecas do sistema. */
bool gravavel(void *onde, size_t n)
{
    uintptr_t p = (uintptr_t)onde & ~(uintptr_t)(PAGINA - 1), f = ((uintptr_t)onde + n + PAGINA - 1) & ~(uintptr_t)(PAGINA - 1);
    int r = sceKernelMprotect((void *)p, f - p, VM_PROT_ALL);
    if (r < 0) lg("o console nao deixou alterar %p (0x%08x)", onde, r);
    return r >= 0;
}
static void escrever_salto(uint8_t *s, const void *nossa)
{
    static const uint8_t jmp[6] = { 0xff, 0x25, 0, 0, 0, 0 };
    memcpy(s, jmp, 6); memcpy(s + 6, &nossa, 8);
}
bool desviar_funcao(uint64_t onde, const uint8_t *orig, size_t n, void *nossa)
{
    if (memcmp((void *)onde, orig, n) != 0 || !gravavel((void *)onde, 14)) return false;
    escrever_salto((uint8_t *)onde, nossa);
    return true;
}

/* 31 c0 c3 d1 d2 d3 cc...: o salto "ff 25 d0 d1 d2 d3" desligado por quem adaptou a copia */
static bool desligado(const uint8_t *s, int32_t disp)
{
    static const uint8_t z[3] = { 0x31, 0xc0, 0xc3 };
    if (memcmp(s, z, 3) != 0 || memcmp(s + 3, (const uint8_t *)&disp + 1, 3) != 0) return false;
    for (int i = 6; i < 16; i++) if (s[i] != 0xcc) return false;
    return true;
}
static bool religar_salto(uint8_t *s, int32_t disp)
{
    if (!gravavel(s, 16)) return false;
    memcpy(s + 2, &disp, 4); __sync_synchronize(); s[0] = 0xff; s[1] = 0x25; return true;
}
static int tipo_salto(const uint8_t *s, int32_t disp)
{
    int32_t d; memcpy(&d, s + 2, 4);
    if (s[0] != 0xff || s[1] != 0x25 || d != disp) return 0;
    if (s[6] == 0x68 && s[11] == 0xe9) return 2;
    for (int i = 6; i < 16; i++) if (s[i] != 0xcc) return 0;
    return 1;
}
static bool trocar(uint8_t *s, const Troca *t)
{
    static uint8_t *livre = 0, *fim = 0;
    Desvio d = { (void **)(s + 6 + t->disp), 0, 0 };
    if (tipo_salto(s, t->disp) == 2) {               /* guarda a metade que liga a funcao na 1a chamada */
        int32_t plt0; memcpy(&plt0, s + 12, 4);
        if (livre == fim) {
            void *p = 0;
            if (sceKernelMmap(0, PAGINA, VM_PROT_ALL, 0x1000 | 0x2, -1, 0, &p) < 0 || !p) return false;
            livre = (uint8_t *)p; fim = livre + PAGINA;
        }
        memcpy(livre, s + 6, 5); escrever_salto(livre + 5, s + 16 + plt0);
        d.pendente = s + 6; d.ligar = livre; livre += 32;
    }
    if (t->d && !t->d->slot) *t->d = d;
    if (!t->nossa) return true;
    if (!gravavel(s, 16)) return false;
    /* o destino entra antes; o salto novo so vale na ultima gravacao */
    memcpy(s + 6, &t->nossa, 8);
    __sync_synchronize();
    __atomic_store_n((int32_t *)(void *)(s + 2), 0, __ATOMIC_SEQ_CST);
    return true;
}
void *verdadeira(const Desvio *d)
{
    if (d->nome) {                                    /* veio da tabela (PS5): o endereco guardado ou, se ainda nao havia, o sistema diz */
        Desvio *m = (Desvio *)(uintptr_t)d; void *f = 0;
        if (m->guardada) return m->guardada;
        for (int i = 0; i < 1024 && !f; i++) if (sceKernelDlsym(i, d->nome, &f) < 0) f = 0;
        return m->guardada = f;
    }
    if (!d->slot) return 0;
    void *f = *(void *volatile *)d->slot;
    return d->ligar && f == d->pendente ? d->ligar : f;
}

/* so_dns.txt: a PSN e de verdade; nada da PSN e trocado, menos a assinatura Plus (rede e arquivos continuam) */
static bool pular(const Troca *t)
{
    static void *const ficam[] = { (void *)psn_plus, (void *)psn_poll, (void *)rede_estado, (void *)rede_resultado,
                                   (void *)rede_resolver, (void *)arq_open, (void *)arq_kopen, (void *)mod_carregar, (void *)mod_sistema,
                                   (void *)http_pedido_num, (void *)http_conexao, (void *)http_pedido, (void *)http_cabecalho };
    if (!g_so_dns || !t->nossa) return false;
    for (unsigned i = 0; i < sizeof(ficam) / sizeof(ficam[0]); i++) if (t->nossa == ficam[i]) return false;
    return true;
}
/* ---- PS5 nativo ---- */
static bool gravavel_dado(void *onde)
{
    uintptr_t p = (uintptr_t)onde & ~(uintptr_t)(PAGINA - 1); int r = sceKernelMprotect((void *)p, PAGINA, 3);
    if (r < 0) VEZES(5, "o console nao deixou alterar a tabela %p (0x%08x)", onde, r);
    return r >= 0;
}
static int retabelar_um(Alvo *a, int *cedo)
{
    int feitas = 0;
    for (int i = 0; i < a->ntb; i++) {
        const Tabela *t = &a->tb[i]; void *volatile *s = (void *volatile *)(a->base + t->slot); void *v = *s;
        if (v != t->nossa && (uint64_t)v == t->cru) { if (cedo) ++*cedo; continue; }   /* mexer agora faria o console estragar a troca */
        if (t->d) {
            t->d->nome = t->nome; t->d->slot = (void **)(uintptr_t)s;
            /* dentro do proprio jogo = ainda nao achada pelo sistema */
            if (v && v != t->nossa && ((uint64_t)v < a->base || (uint64_t)v >= a->base + a->tam)) t->d->guardada = v;
        }
        if (!t->nossa || v == t->nossa) continue;
        Troca q = { 0, 0, t->nossa, 0 };
        if (pular(&q) || !gravavel_dado((void *)(uintptr_t)s)) continue;
        *s = t->nossa; __sync_synchronize(); feitas++;
    }
    return feitas;
}
void retabelar(void)
{
    for (int i = 0; i < N_ALVOS; i++) if (ALVOS[i].ntb && ALVOS[i].estado == 1) { int n = retabelar_um(&ALVOS[i], 0); if (n) VEZES(40, "%s: %d de volta na tabela", ALVOS[i].modulo, n); }
}
static int tabelar_modulo(uint64_t base, uint64_t tam, Alvo *a)
{
    if (a->prova_txt && strcmp((const char *)(base + a->prova), a->prova_txt)) { lg("%s: nao e a versao %s", a->modulo, JOGO.versao); return -1; }
    a->base = base; a->tam = tam; int cedo = 0, n = retabelar_um(a, &cedo), falta = 0;
    if (cedo) { VEZES(3, "%s: o console ainda nao arrumou %d de %d; espero", a->modulo, cedo, a->ntb); return 0; }
    for (int i = 0; i < a->ntb; i++) falta += a->tb[i].nossa && *(void *volatile *)(base + a->tb[i].slot) != a->tb[i].nossa;
    lg("%s: %d trocada(s) na tabela, %d recusada(s), base %p", a->modulo, n, falta, (void *)base);
    return falta && !g_so_dns ? -1 : 1;
}
static bool achar_modulo(const char *nome, int *id, uint64_t *base, uint64_t *fim)
{
    OrbisKernelModuleInfoEx info; size_t k = strcspn(nome, ".");
    for (int m = 0; m < 1024; m++) {
        memset(&info, 0, sizeof(info)); info.size = sizeof(info);
        if (sceKernelGetModuleInfoInternal(m, &info) < 0 || strncmp(info.name, nome, k) != 0 || (info.name[k] && info.name[k] != '.')) continue;
        *id = m; *base = (uint64_t)info.segmentInfo[0].address; *fim = *base + info.segmentInfo[0].size; return true;
    }
    return false;
}
/* os do modulo que ainda nao entrou ficam para a proxima vez */
static void religar(uint64_t base, Alvo *a)
{
    int certos = 0, postos = 0, perdidos = 0, falta = 0, id = -1; const char *qual = 0; uint64_t b = 0, f = 0; bool tem = false;
    for (int i = 0; i < a->nr; i++) {
        const Religa *r = &a->r[i]; uint8_t *s = (uint8_t *)(base + r->stub); void **slot = (void **)(void *)(s + 6 + r->disp);
        if (!desligado(s, r->disp)) continue;
        if (!qual || strcmp(qual, r->modulo)) { qual = r->modulo; tem = achar_modulo(qual, &id, &b, &f); }
        if (!tem) { falta++; continue; }
        uint64_t v = (uint64_t)*slot; void *n = 0;
        /* modulo que vem com o jogo: o endereco e sempre inicio + onde. Do sistema muda com a versao: basta estar dentro dele */
        bool ok = r->nome ? v >= b && v < f : v == b + r->onde;
        if (!ok) {
            if (r->nome) { if (sceKernelDlsym(id, r->nome, &n) < 0) n = 0; } else n = (void *)(b + r->onde);
            if (!n || !gravavel(slot, 8)) { perdidos++; continue; }
            *slot = n; postos++;
        } else certos++;
        if (!religar_salto(s, r->disp)) perdidos++;
    }
    static bool disse = false; if (!(certos + postos + perdidos) && disse) return;
    disse = true; lg("%s: funcoes religadas: %d (o sistema ja tinha achado %d), %d sem endereco, %d esperando", a->modulo, certos + postos, certos, perdidos, falta);
    if (!falta) a->nr = 0;
}
static int trocar_modulo(uint64_t base, const Alvo *a)
{
    int feitas = 0;
    for (int i = 0; i < a->n; i++)                    /* tudo ou nada: confere todos antes */
        if (!tipo_salto((const uint8_t *)(base + a->t[i].stub), a->t[i].disp) && !desligado((const uint8_t *)(base + a->t[i].stub), a->t[i].disp)) {
            lg("%s: 0x%x nao bate com a versao %s", a->modulo, a->t[i].stub, JOGO.versao); return -1;
        }
    for (int i = 0; i < a->n; i++) {
        Troca t = a->t[i];
        if (pular(&t)) t.nossa = 0;
        if (desligado((const uint8_t *)(base + t.stub), t.disp) && (!t.nossa || !religar_salto((uint8_t *)(base + t.stub), t.disp))) continue;
        if (!trocar((uint8_t *)(base + t.stub), &t)) return -1;
        feitas += t.nossa != 0;
    }
    lg("%s: %d ligada(s), %d conferida(s), base %p", a->modulo, feitas, a->n, (void *)base);
    return 1;
}
static void procurar_modulos(void)
{
    static volatile int trava = 0; static bool avisou = false; bool falta = false; retabelar();
    for (int i = 0; i < N_ALVOS; i++) falta |= ALVOS[i].estado == 0 || (ALVOS[i].estado == 1 && ALVOS[i].nr);
    if (!falta) return;
    while (__sync_lock_test_and_set(&trava, 1)) sceKernelUsleep(200);
    OrbisKernelModuleInfoEx info;
    for (int m = 0; m < 1024; m++) {
        memset(&info, 0, sizeof(info)); info.size = sizeof(info);
        if (sceKernelGetModuleInfoInternal(m, &info) < 0) continue;
        for (int i = 0; i < N_ALVOS; i++) {
            if (ALVOS[i].estado != 0 || strcmp(info.name, ALVOS[i].modulo) != 0) continue;
            uint64_t base = (uint64_t)info.segmentInfo[0].address;
            if (i == 0) g_eboot = base;
            ALVOS[i].estado = ALVOS[i].ntb ? tabelar_modulo(base, info.segmentInfo[0].size, &ALVOS[i]) : trocar_modulo(base, &ALVOS[i]);
            if (ALVOS[i].estado < 0) { char t[64]; snprintf(t, sizeof(t), "o jogo nao esta na versao %s", JOGO.versao); notificar(t); }
        }
    }
    if (g_eboot && ALVOS[0].estado == 1 && ALVOS[0].nr) religar(g_eboot, &ALVOS[0]);
    bool todos = true;
    for (int i = 0; i < N_ALVOS; i++) todos &= ALVOS[i].estado == 1;
    if (todos && !avisou) { char t[96]; avisou = true; snprintf(t, sizeof(t), "online proprio ligado (%s)", g_servidor); notificar(t); }
    __sync_lock_release(&trava);
}
static void listar_modulos(const char *quando)
{
    OrbisKernelModuleInfoEx info; lg("-- modulos (%s)", quando);
    for (int m = 0; m < 1024; m++) {
        memset(&info, 0, sizeof(info)); info.size = sizeof(info);
        if (sceKernelGetModuleInfoInternal(m, &info) >= 0) lg("   0x%x %.60s %p", m, info.name, info.segmentInfo[0].address);
    }
}
void modulos_agora(void)
{
    static bool ja = false;
    procurar_modulos();
    if (ja || !JOGO.carregar) return;
    ja = true; listar_modulos("antes");
    for (int i = 0; JOGO.carregar[i]; i++) {
        const char *c = JOGO.carregar[i], *n = strrchr(c, '/'); int id; uint64_t b, f; n = n ? n + 1 : c;
        if (achar_modulo(n, &id, &b, &f)) continue;
        int r = 0, x = (int)sceKernelLoadStartModule(c, 0, 0, 0, 0, &r);
        lg("carregar %s -> 0x%x (inicio %d)", c, (unsigned)x, r);
        if (x < 0) notificar("o console recusou uma biblioteca do jogo (ver plugin.log)");
    }
    procurar_modulos();
}
/* alguns programas so entram depois do jogo abrir: olhamos de novo a cada um */
int mod_carregar(const char *nome, size_t a, const void *b, uint32_t c, void *d, void *e)
{
    int r = (int)sceKernelLoadStartModule(nome, a, b, c, d, e);
    VEZES(40, "modulo %s -> 0x%x", nome ? nome : "?", r);
    procurar_modulos();
    return r;
}

/* biblioteca do sistema pedida pelo jogo: religar ANTES de devolver, porque ele a inicia na instrucao seguinte.
   Esperar a vigia deixava a iniciacao cair na funcao desligada (Bleach: Json2 sem memoria, queda bem depois) */
Desvio r_mod_sistema;
int mod_sistema(uint32_t id)
{
    int (*f)(uint32_t) = (int (*)(uint32_t))verdadeira(&r_mod_sistema);
    int r = f ? f(id) : -1;
    VEZES(40, "biblioteca do sistema 0x%x -> 0x%x", id, r);
    procurar_modulos();
    return r;
}

/* modulo que o religamento espera pode entrar depois de nos: olhamos por um minuto */
static void comecar_jogo(void);
static void *vigia(void *x) { (void)x; for (int i = 0; i < 2500 && ALVOS[0].ntb && ALVOS[0].estado == 0; i++) { sceKernelUsleep(2000); procurar_modulos(); }
    for (int i = 0; i < 600 || ALVOS[0].ntb; i++) { sceKernelUsleep(i < 600 ? 100000 : 1000000); procurar_modulos();
        if (ALVOS[0].ntb && ALVOS[0].estado == 1) comecar_jogo();
        if (g_erro_arq < 0 && (i == 20 || i == 100 || i == 590)) ver_arquivo(i == 20 ? "2 s depois" : i == 100 ? "10 s depois" : "1 min depois"); } return 0; }
static void comecar_jogo(void) { static volatile int ja = 0; if (__sync_lock_test_and_set(&ja, 1)) return; if (JOGO.extra) JOGO.extra(g_eboot); }
static int32_t comecar(const char *via)
{
    static bool ja = false;
    if (ja) return 0;
    ja = true;
    OrbisAppInfo ai; memset(&ai, 0, sizeof(ai)); sceKernelGetAppInfo(0, &ai);
    if (JOGO.titulos && ai.TitleId[0])   /* no PS4 volta vazio: conferir pelos bytes */ {
        bool meu = false;
        for (int i = 0; JOGO.titulos[i]; i++) meu |= strcmp(ai.TitleId, JOGO.titulos[i]) == 0;
        if (!meu) return 0;
    }
    lg("== %s (via %s) TitleId=%s", JOGO.nome, via, ai.TitleId);
#ifdef PS5_NATIVO
    lg("enderecos internos acertados por nos: %d de %u", g_acertei, g_realoca[1]);
#endif
    if (!ler_servidor()) { lg("sem server.txt valido: nada foi ligado"); char t[140]; snprintf(t, sizeof(t), "falta o server.txt (%s)", g_lido); notificar(t); return 0; }
    g_so_dns = JOGO.psn_real_se_so_dns && existe("so_dns.txt");
    lg("servidor %s%s", g_servidor, g_so_dns ? " ; PSN verdadeira (so_dns.txt)" : "");
    procurar_modulos();
    if (ALVOS[0].estado != 1 && !(ALVOS[0].ntb && ALVOS[0].estado == 0)) return 0;
    if (JOGO.dirtysdk_texto_ip) {
        static const uint8_t ini[] = { 0x55, 0x48, 0x89, 0xe5, 0x53, 0x48, 0x83, 0xec, 0x18, 0x48, 0x89, 0xf8 };
        bool ok = g_servidor_ip && desviar_funcao(g_eboot + JOGO.dirtysdk_texto_ip, ini, sizeof(ini), (void *)rede_texto_ip);
        lg("enderecos da EA -> servidor: %s", ok ? "OK" : "FALHOU (server.txt precisa ser um IP)");
        if (!ok) notificar("enderecos NAO redirecionados (ver plugin.log)");
    }
    if (ALVOS[0].estado == 1) comecar_jogo();
    bool espera = ALVOS[0].nr != 0 || ALVOS[0].ntb; for (int i = 0; i < N_ALVOS && ALVOS[0].r; i++) espera |= ALVOS[i].estado == 0;
    if (espera) { static OrbisPthread t; scePthreadCreate(&t, 0, vigia, 0, "online_vigia"); }
    return 0;
}

int32_t ENTRADA module_start(size_t argc, const void *args)          { (void)argc; (void)args; realocar(); return comecar("module_start"); }  /* GoldHEN */
int32_t ENTRADA plugin_load(int32_t argc, const char *argv[])        { (void)argc; (void)argv; realocar(); return comecar("plugin_load"); }   /* nexHEN  */
int32_t ENTRADA plugin_unload(int32_t argc, const char *argv[])      { (void)argc; (void)argv; return 0; }
int32_t ENTRADA module_stop(size_t argc, const void *args)           { (void)argc; (void)args; return 0; }

/* nomes que alguns carregadores procuram */
__attribute__((visibility("default"))) const char *g_pluginName = PLUGIN_JOGO;
__attribute__((visibility("default"))) const char *g_pluginDesc = "online proprio";
__attribute__((visibility("default"))) const char *g_pluginAuth = "TotodileZ";
