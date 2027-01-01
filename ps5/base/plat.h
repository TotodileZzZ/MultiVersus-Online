/* plat.h - o que elo.c e np2.c usam do sistema. No console vem do libkernel; com -DTESTE_PC, do Linux (testes fora do console). */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef TESTE_PC
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
void diz(const char *f, ...);
void iniciar_linha(void);
#define lg diz
#define VEZES(q, ...) do { static int v_; if (v_ < (q)) { v_++; lg(__VA_ARGS__); } } while (0)
#define notificar(t) diz("AVISO NA TELA: %s", t)
typedef pthread_mutex_t Trava; typedef pthread_cond_t Sino; typedef pthread_t Linha;
#define TRAVA_INI PTHREAD_MUTEX_INITIALIZER
static inline size_t lg_guardado(char *b, size_t n) { (void)b; (void)n; return 0; }
#define SINO_INI PTHREAD_COND_INITIALIZER
static inline void trava(Trava *t) { pthread_mutex_lock(t); }
static inline void solta(Trava *t) { pthread_mutex_unlock(t); }
static inline void toca(Sino *s) { pthread_cond_broadcast(s); }
static inline void ouve(Sino *s, Trava *t, unsigned us) { struct timespec x; clock_gettime(CLOCK_REALTIME, &x); uint64_t n = x.tv_nsec + us * 1000ull; x.tv_sec += n / 1000000000; x.tv_nsec = n % 1000000000; pthread_cond_timedwait(s, t, &x); }
static inline bool abre_linha(void *(*f)(void *), const char *n) { (void)n; pthread_t t; return pthread_create(&t, 0, f, 0) == 0; }
static inline void dorme(unsigned us) { usleep(us); }
static inline uint64_t agora_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000ull + t.tv_nsec / 1000000; }
#define PLAT_LINHA() iniciar_linha()
#define modulos_agora() ((void)0)
static inline void *mem_pega(size_t n) { return malloc(n); }
static inline void mem_larga(void *p, size_t n) { (void)n; free(p); }
#define SO_SOCKET_ SOL_SOCKET
typedef struct { void *slot; } Desvio; void *verdadeira(const Desvio *d);
#else
#include "base.h"
#include <unistd.h>
#include <orbis/libkernel.h>
typedef OrbisPthreadMutex Trava; typedef OrbisPthreadCond Sino;
#define TRAVA_INI { 0 }
#define SINO_INI { 0 }
static inline void trava(Trava *t) { scePthreadMutexLock(t); }
static inline void solta(Trava *t) { scePthreadMutexUnlock(t); }
static inline void toca(Sino *s) { scePthreadCondBroadcast(s); }
static inline void ouve(Sino *s, Trava *t, unsigned us) { scePthreadCondTimedwait(s, t, us); }
static inline bool abre_linha(void *(*f)(void *), const char *n) { static OrbisPthread t[8]; static int k = 0; if (k >= 8) return false; OrbisPthreadAttr a; scePthreadAttrInit(&a); scePthreadAttrSetstacksize(&a, 512 << 10); int r = scePthreadCreate(&t[k++], &a, f, 0, n); scePthreadAttrDestroy(&a); return r == 0; }
static inline void dorme(unsigned us) { sceKernelUsleep(us); }
static inline uint64_t agora_ms(void) { return sceKernelGetProcessTime() / 1000; }
#define PLAT_LINHA() ((void)0)
/* memoria emprestada do sistema so enquanto precisa: o jogo ja usa quase tudo, nada de vetores grandes fixos no plugin */
static inline void *mem_pega(size_t n) { void *p = 0; n = (n + 0x3fff) & ~(size_t)0x3fff; return sceKernelMmap(0, n, 3, 0x1000 | 0x2, -1, 0, &p) < 0 || p == (void *)-1 ? 0 : p; }
static inline void mem_larga(void *p, size_t n) { if (p) sceKernelMunmap(p, (n + 0x3fff) & ~(size_t)0x3fff); }
#endif
