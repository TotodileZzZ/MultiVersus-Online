/*
    arquivos.c - endereco escrito dentro de um arquivo do jogo (ex.: Unity, global-metadata.dat)

    Quando o jogo abre o arquivo cujo caminho termina em "final", entregamos uma COPIA (na pasta
    do plugin) com o texto "velho" trocado por "novo", onde %s e o servidor. O tamanho nao muda:
    completa com espacos, entao use em texto que os aceite (JSON, por exemplo) e com
    novo <= velho. Os arquivos do jogo nao sao alterados. arq_copiar e C puro: testado no PC.
*/
#include <string.h>
#include <stdio.h>
#ifndef TESTE_NO_PC
#include <fcntl.h>
#include <unistd.h>
#include <GoldHEN/Common.h>
#include <orbis/libkernel.h>
#endif
#include "base.h"

int arq_copiar(const TrocaTexto *t, const char *servidor, long (*le)(void *, void *, size_t), void *cl,
               long (*grava)(void *, const void *, size_t), void *cg, char *buf, size_t cap)
{
    char novo[512]; size_t tam = strlen(t->velho), tem = 0; int trocas = 0, fim = 0;
    int k = snprintf(novo, sizeof(novo), t->novo, servidor);
    if (k < 0 || (size_t)k > tam || tam >= sizeof(novo) || cap < 2 * tam) return -1;
    memset(novo + k, ' ', tam - (size_t)k);
    while (!fim) {
        long r = le(cl, buf + tem, cap - tem);
        if (r < 0) return -1;
        if (r == 0) fim = 1;
        tem += (size_t)r;
        for (size_t i = 0; i + tam <= tem; i++)
            if (buf[i] == t->velho[0] && memcmp(buf + i, t->velho, tam) == 0) { memcpy(buf + i, novo, tam); trocas++; i += tam - 1; }
        size_t fica = fim ? 0 : (tem < tam - 1 ? tem : tam - 1), sai = tem - fica;   /* pode estar cortado entre leituras */
        for (size_t p = 0; p < sai; ) { long w = grava(cg, buf + p, sai - p); if (w <= 0) return -1; p += (size_t)w; }
        memmove(buf, buf + sai, fica); tem = fica;
    }
    return trocas;
}

#ifndef TESTE_NO_PC
#define MAX_TEXTOS 4
static char g_buf[256 * 1024];
static long le_fd(void *c, void *b, size_t n)          { return (long)sceKernelRead(*(int *)c, b, n); }
static long grava_fd(void *c, const void *b, size_t n) { return (long)sceKernelWrite(*(int *)c, b, n); }

static const char *caminho(const char *path)
{
    static volatile int trava = 0; static int estado[MAX_TEXTOS], vezes[MAX_TEXTOS]; static char copia[MAX_TEXTOS][128];
    size_t n = path ? strlen(path) : 0;
    for (int i = 0; JOGO.textos && i < MAX_TEXTOS && JOGO.textos[i].final; i++) {
        const TrocaTexto *t = &JOGO.textos[i]; size_t k = strlen(t->final);
        if (n < k || strcmp(path + n - k, t->final) != 0) continue;
        while (__sync_lock_test_and_set(&trava, 1)) sceKernelUsleep(1000);
        if (!estado[i]) {               /* pode haver outro arquivo com o mesmo nome: tenta algumas vezes */
            snprintf(copia[i], sizeof(copia[i]), "%s/copia%d.dat", JOGO.pasta, i);
            int in = sceKernelOpen(path, O_RDONLY, 0), out = sceKernelOpen(copia[i], O_WRONLY | O_CREAT | O_TRUNC, 0777), r = -1;
            if (in >= 0 && out >= 0) r = arq_copiar(t, g_servidor, le_fd, &in, grava_fd, &out, g_buf, sizeof(g_buf));
            if (in >= 0) sceKernelClose(in);
            if (out >= 0) sceKernelClose(out);
            lg("%s: %d troca(s)", path, r);
            estado[i] = r > 0 ? 1 : (++vezes[i] < 8 ? 0 : -1);
        }
        __sync_lock_release(&trava);
        return estado[i] == 1 ? copia[i] : path;
    }
    return path;
}
int arq_open(const char *p, int f, int m)       { return open(caminho(p), f, m); }
int arq_kopen(const char *p, int f, uint16_t m) { return sceKernelOpen(caminho(p), f, m); }
#endif
