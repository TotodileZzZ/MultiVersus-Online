/*
    psn.c - respostas no lugar da PSN, comuns a todos os jogos

    Nome:  nome.txt ; se nao houver, o nome do usuario do console.
    Conta: sem PSN nao existe numero de conta: sorteamos um por usuario do console e guardamos
           em conta_<usuario>.txt. conta.txt troca o codigo de acesso mandado ao servidor.
    As funcoes com "A" no fim recebem o usuario; as antigas recebem o nome (OnlineId).
*/
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <GoldHEN/Common.h>
#include <orbis/libkernel.h>
#include "base.h"

/* O jogo percorre 4 vagas e as vazias vem com usuario -1. O sistema devolve erro nelas; se
   respondermos "tem conta", jogos da EA consultam os pais de ninguem e derrubam o login. */
#define NP_ERRO_ARGUMENTO ((int)0x80550003)
#define SEM_USUARIO(u) ((u) < 0)

Desvio r_check_cb, r_usuario_inicial, r_usuario_nome, r_plus, r_poll;

static int32_t usuario_inicial(void)
{
    static int32_t u = -1; int32_t x = -1;
    int (*f)(int32_t *) = (int (*)(int32_t *))verdadeira(&r_usuario_inicial);
    if (u < 0 && f) { int r = f(&x); if (r == 0) u = x; else VEZES(3, "GetInitialUser: 0x%08x", r); }
    return u;
}
static void nome_do_usuario(int32_t uid, char out[17])
{
    char t[40]; int k = 0; memset(t, 0, sizeof(t)); memset(out, 0, 17);
    if (uid == 0) uid = usuario_inicial();                  /* 0 = o jogo ainda nao sabe quem e: sempre a mesma pessoa */
    if (!ler_linha("nome.txt", t, sizeof(t))) {
        int (*f)(int32_t, char *, size_t) = (int (*)(int32_t, char *, size_t))verdadeira(&r_usuario_nome);
        if (!f || f(uid, t, 17) != 0) t[0] = 0;
    }
    for (int i = 0; t[i] && k < 16; i++) {
        char c = t[i];
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-') out[k++] = c;
    }
    if (k < 3) strcpy(out, "Jogador");
}
static uint64_t conta_do_usuario(int32_t uid)
{
    static struct { int32_t u; uint64_t id; } tab[4]; static int n = 0; static volatile int trava = 0;
    if (uid == 0) uid = usuario_inicial();
    while (__sync_lock_test_and_set(&trava, 1)) sceKernelUsleep(200);
    uint64_t id = 0;
    for (int i = 0; i < n; i++) if (tab[i].u == uid) id = tab[i].id;
    if (!id) {
        char a[40], t[32]; snprintf(a, sizeof(a), "conta_%08x.txt", (unsigned)uid);
        if (ler_linha(a, t, sizeof(t))) for (int i = 0; t[i] >= '0' && t[i] <= '9'; i++) id = id * 10 + (uint64_t)(t[i] - '0');
        if (!id) {
            char p[160]; bool bom = false; int fd = open("/dev/urandom", O_RDONLY, 0);
            if (fd >= 0) { bom = read(fd, &id, 8) == 8; close(fd); }
            if (!bom) id = sceKernelReadTsc() * 0x9E3779B97F4A7C15ull ^ ((uint64_t)sceKernelGetProcessTime() << 32);
            id = (id & 0x0000ffffffffffffull) | 0x7b46000000000000ull;      /* faixa nossa, sempre positiva */
            int k = snprintf(t, sizeof(t), "%llu\n", (unsigned long long)id), g = -1;
            snprintf(p, sizeof(p), "%s/%s", JOGO.pasta, a);
            fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0777);
            if (fd >= 0) { g = (int)write(fd, t, k); close(fd); }
            lg("conta nova do console (gravada: %s)", g == k ? "sim" : "NAO");
        }
        if (n < 4) { tab[n].u = uid; tab[n].id = id; n++; }
    }
    __sync_lock_release(&trava);
    return id;
}
static void codigo_de_acesso(char out[128])
{
    memset(out, 0, 128);
    if (!ler_linha("conta.txt", out, 128))
        snprintf(out, 128, "%s-%llx", JOGO.nome, (unsigned long long)conta_do_usuario(usuario_inicial()));
}

int psn_get_state(int32_t uid, int32_t *st)
{
    VEZES(3, "GetState(%d)", uid);
    if (SEM_USUARIO(uid)) return NP_ERRO_ARGUMENTO;
    if (st) *st = 2;                       /* SIGNED_IN */
    return 0;
}
int psn_account_a(int32_t uid, uint64_t *id)
{
    VEZES(4, "GetAccountIdA(%d)", uid);
    if (SEM_USUARIO(uid) || !id) return NP_ERRO_ARGUMENTO;
    *id = conta_do_usuario(uid);
    return 0;
}
int psn_account(const void *online_id, uint64_t *id)
{
    (void)online_id; VEZES(4, "GetAccountId");
    if (!id) return NP_ERRO_ARGUMENTO;
    *id = conta_do_usuario(usuario_inicial());
    return 0;
}
int psn_online_id(int32_t uid, char *o)                    /* 16 letras + fim + 3 = 20 bytes */
{
    VEZES(3, "GetOnlineId(%d)", uid);
    if (SEM_USUARIO(uid) || !o) return NP_ERRO_ARGUMENTO;
    char n[17]; nome_do_usuario(uid, n);
    memset(o, 0, 20); memcpy(o, n, strlen(n));
    return 0;
}
int psn_np_id(int32_t uid, char *o)                        /* OnlineId + 16 = 36 bytes */
{
    int r = psn_online_id(uid, o);
    if (r == 0) memset(o + 20, 0, 16);
    return r;
}
int psn_user_by_account(uint64_t id, int32_t *uid)
{
    (void)id; VEZES(3, "GetUserIdByAccountId");
    int32_t u = usuario_inicial();
    if (!uid || u < 0) return NP_ERRO_ARGUMENTO;
    *uid = u; return 0;
}
int psn_criar(void) { static volatile int n = 0x100; int r = __sync_add_and_fetch(&n, 1); VEZES(4, "Create(Async)Request -> %d", r); return r; }
int psn_ok(void)    { return 0; }
int psn_pais(int32_t uid, char *p)                         /* 2 letras + fim + 1 = 4 bytes */
{
    VEZES(3, "GetAccountCountryA(%d)", uid);
    if (SEM_USUARIO(uid) || !p) return NP_ERRO_ARGUMENTO;
    p[0] = 'b'; p[1] = 'r'; p[2] = p[3] = 0;
    return 0;
}
/* so em jogo nativo de PS5 */
int psn_idade(int32_t r, int32_t uid, uint8_t *idade) { (void)r; VEZES(2, "GetAccountAge(%d)", uid); if (idade) *idade = 30; return 0; }
int psn_tem_conta(int32_t uid, uint8_t *tem) { VEZES(2, "HasSignedUp(%d)", uid); if (SEM_USUARIO(uid)) return NP_ERRO_ARGUMENTO; if (tem) *tem = 1; return 0; }
int psn_alcance(int32_t uid, int32_t *st) { VEZES(2, "GetNpReachabilityState(%d)", uid); if (st) *st = 2; return 0; }   /* 2 = alcanca a PSN */
int psn_presenca(int32_t uid, int32_t *st) { VEZES(2, "GetGamePresenceStatusA(%d)", uid); if (st) *st = 1; return 0; }  /* 1 = online */
int psn_parental(int32_t r, const void *quem, int8_t *idade, uint8_t *info)
{
    (void)r; (void)quem; VEZES(3, "GetParentalControlInfo");
    if (idade) *idade = 30;
    if (info) memset(info, 0, 3);          /* sem restricao de conteudo, conversa ou criacoes */
    return 0;
}
int psn_auth_code(int32_t r, const void *p, char *code, int32_t *issuer)
{
    (void)p; VEZES(3, "AuthGetAuthorizationCode(%d)", r);
    if (code) codigo_de_acesso(code);
    if (issuer) *issuer = 0x100;
    return 0;
}
int psn_id_token(int32_t r, const void *p, char *tok)
{
    char c[128]; (void)p; VEZES(3, "AuthGetIdToken(%d)", r);
    if (tok) { codigo_de_acesso(c); strcpy(tok, c); }
    return 0;
}

/* Plus. Com a PSN verdadeira (so_dns.txt) o pedido corre normal e so a RESPOSTA dele muda:
   o resultado chega depois, pelo poll daquele pedido, e os outros pedidos passam intactos. */
static int32_t g_plus_req = -1; static uint8_t *g_plus_res = 0;
int psn_plus(int32_t r, const void *p, uint8_t *res)
{
    VEZES(4, "CheckPlus(%d)", r);
    if (res) *res = 1;                     /* authorized */
    if (!g_so_dns) return 0;
    g_plus_res = res; g_plus_req = r;
    int (*f)(int32_t, const void *, uint8_t *) = (int (*)(int32_t, const void *, uint8_t *))verdadeira(&r_plus);
    int x = f ? f(r, p, res) : 0;
    if (x < 0 && res) *res = 1;
    return x;
}
/* PS5 nativo: o mesmo que a Plus */
int psn_premium(int32_t r, const void *p, uint8_t *res) { (void)p; VEZES(4, "CheckPremium(%d)", r); if (res) *res = 1; return 0; }
int psn_pronto(int32_t r, int32_t *res) { VEZES(4, "Poll/Wait(%d) -> pronto", r); if (res) *res = 0; return 0; }
int psn_poll(int32_t r, int32_t *res)
{
    if (!g_so_dns) { VEZES(4, "PollAsync(%d)", r); if (res) *res = 0; return 0; }     /* 0 = terminou */
    int (*f)(int32_t, int32_t *) = (int (*)(int32_t, int32_t *))verdadeira(&r_poll);
    int x = f ? f(r, res) : 0;
    if (r != g_plus_req || x == 1) return x;                                          /* 1 = em andamento */
    if (res) *res = 0;
    if (g_plus_res) *g_plus_res = 1;
    g_plus_req = -1;
    lg("Plus liberado");
    return 0;
}

/* O sistema avisaria "desconectado": guardamos o pedido e nunca o repassamos. Se o jogo precisa
   ouvir "conectado" para comecar (avisar_conectado), nos mesmos avisamos no CheckCallback.
   Aviso antigo: cb(usuario, estado, NpId*, dado). O da funcao com "A": cb(usuario, estado, dado). */
static struct { void *cb, *ud; int faltam; bool novo; } g_cbs[4]; static int g_ncb = 0;
static int guardar_cb(void *cb, void *ud, bool novo)
{
    VEZES(4, "RegisterStateCallback%s cb=%p", novo ? "A" : "", cb);
    if (cb && g_ncb < 4) { g_cbs[g_ncb].cb = cb; g_cbs[g_ncb].ud = ud; g_cbs[g_ncb].faltam = 12; g_cbs[g_ncb].novo = novo; g_ncb++; }
    return 0;
}
int psn_reg_cb(void *cb, void *ud)   { return guardar_cb(cb, ud, false); }
int psn_reg_cb_a(void *cb, void *ud) { return guardar_cb(cb, ud, true); }
int psn_check_cb(void)
{
    static char npid[36]; int32_t u = JOGO.avisar_conectado && !g_so_dns ? usuario_inicial() : -1;
    if (u >= 0)
        for (int i = 0; i < g_ncb; i++) {
            if (g_cbs[i].faltam <= 0) continue;
            if (g_cbs[i].faltam-- == 12) { psn_np_id(u, npid); lg("aviso de conectado para cb=%p", g_cbs[i].cb); }
            if (g_cbs[i].novo) ((void (*)(int32_t, int32_t, void *))g_cbs[i].cb)(u, 2, g_cbs[i].ud);
            else ((void (*)(int32_t, int32_t, void *, void *))g_cbs[i].cb)(u, 2, npid, g_cbs[i].ud);
        }
    int (*f)(void) = (int (*)(void))verdadeira(&r_check_cb);
    return f ? f() : 0;
}
