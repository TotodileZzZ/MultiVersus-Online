/* memoria.c - bibliotecas que carregamos por conta (Jogo.carregar) pedem "memoria flexivel" ao console, e o jogo pode ja ter usado toda a dele.
   Se o console recusar: 1) memoria direta  2) um pedaco da libc do jogo. Tudo fica no log. Liga com trocas.py --com-memoria (nunca no eboot). */
#include "base.h"
#include <string.h>
#include <orbis/libkernel.h>
#define PAG 0x4000u
Desvio r_mem_flexivel, r_mem_solta;
static struct { void *p; size_t n; int64_t fis; int tipo; } g_dada[8];     /* tipo: 0 livre, 1 direta, 2 libc do jogo */
static bool anotar(void *p, size_t n, int64_t fis, int tipo)
{
    for (int i = 0; i < 8; i++) if (__sync_bool_compare_and_swap(&g_dada[i].tipo, 0, tipo)) { g_dada[i].n = n; g_dada[i].fis = fis; g_dada[i].p = p; return true; }
    return false;
}
static size_t flexivel_livre(void) { size_t v = 0; return ((int (*)(size_t *))(void *)sceKernelAvailableFlexibleMemorySize)(&v) < 0 ? 0 : v; }
int mem_flexivel(void **onde, size_t n, int prot, int modo, const char *nome)
{
    int (*f)(void **, size_t, int, int, const char *) = (int (*)(void **, size_t, int, int, const char *))verdadeira(&r_mem_flexivel);
    size_t livre = flexivel_livre(), t = (n + PAG - 1) & ~(size_t)(PAG - 1); void *pedido = onde ? *onde : 0;
    int r = f ? f(onde, n, prot, modo, nome) : -1;
    VEZES(20, "memoria %zu (%.24s) prot %x modo %x, livre %zu -> 0x%x %p", n, nome ? nome : "", prot, modo, livre, (unsigned)r, onde ? *onde : 0);
    if (r >= 0 || !onde || modo & 0x10) return r;                          /* 0x10: endereco fixo, nao da para trocar */
    int64_t fis = 0; void *p = 0;
    int a = ((int (*)(size_t, size_t, int, int64_t *))(void *)sceKernelAllocateMainDirectMemory)(t, PAG, 0, &fis), b = -1;
    if (a >= 0) {
        b = ((int (*)(void **, size_t, int, int, int64_t, size_t, const char *))(void *)sceKernelMapNamedDirectMemory)(&p, t, 3, 0, fis, PAG, "online");
        if (b >= 0 && p && anotar(p, t, fis, 1)) { memset(p, 0, t); *onde = p; lg("   memoria direta no lugar: %p", p); return 0; }
        if (b >= 0 && p) sceKernelMunmap(p, t);
        sceKernelReleaseDirectMemory(fis, t);
    }
    void *(*al)(size_t, size_t) = 0; OrbisKernelModuleInfoEx info; p = 0;
    for (int m = 0; m < 1024 && !al; m++) {
        memset(&info, 0, sizeof(info)); info.size = sizeof(info);
        if (sceKernelGetModuleInfoInternal(m, &info) >= 0 && strcmp(info.name, "libc.prx") == 0 && sceKernelDlsym(m, "memalign", (void **)&al) < 0) al = 0;
    }
    if (al) p = al(PAG, t);
    lg("   direta recusada (0x%x, 0x%x); libc do jogo: %p", (unsigned)a, (unsigned)b, p);
    if (p && anotar(p, t, 0, 2)) { memset(p, 0, t); *onde = p; return 0; }
    *onde = pedido; notificar("faltou memoria para as salas (ver plugin.log)");
    return r;
}
int mem_solta(void *p, size_t n)
{
    for (int i = 0; i < 8; i++) {
        if (!g_dada[i].tipo || g_dada[i].p != p) continue;
        if (g_dada[i].tipo == 2) return 0;                                 /* 1 pedaco so, fica com o jogo ate fechar */
        int64_t fis = g_dada[i].fis; size_t t = g_dada[i].n; int r = sceKernelMunmap(p, t); sceKernelReleaseDirectMemory(fis, t);
        g_dada[i].p = 0; __sync_lock_release(&g_dada[i].tipo); return r;
    }
    int (*f)(void *, size_t) = (int (*)(void *, size_t))verdadeira(&r_mem_solta);
    return f ? f(p, n) : -1;
}
