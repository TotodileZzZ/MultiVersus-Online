/* inicio do plugin para jogo NATIVO de PS5; copia do crtprx.c do SDK do GoldHEN com o parametro no formato do PS5 */
/*** Coded by Specter + SiSTRo ***/

#include <stdio.h>
/* nao pode ser mais nova que a do jogo (0x80020063): jogos/<jogo>/sdk.txt diz outra; ver "SDK vesion" no klog ao abrir o jogo */
#ifndef SDK_PS5
#define SDK_PS4 0x11590001
#define SDK_PS5 0x09000040
#endif
#define TXT_(x) #x
#define TXT(x) TXT_(x)

extern int module_start(size_t args, const void *argp);
extern int module_stop(size_t args, const void *argp);

// sce_module_param
__asm__(
        ".intel_syntax noprefix \n"
        ".align 0x8 \n"
        ".section \".data.sce_module_param\" \n"
        "_sceProcessParam: \n"
        /* formato do PS5 (igual ao das bibliotecas do jogo): tamanho, marca, tipo 3, SDK PS4, SDK PS5, 0.
           Sem isto o console recusa o plugin na abertura (0x80020063) */
        "	.quad 	0x20 \n"
        "	.long   0x3C13F4BF \n"
        "	.long   3 \n"
        "	.long   " TXT(SDK_PS4) " \n"
        "	.long   " TXT(SDK_PS5) " \n"
        "	.quad   0 \n"
        ".att_syntax prefix \n"
        );

/* ver link_ps5.x */
__asm__(".section .data.rel.ro.marca,\"aw\"\n .quad 0x4c414552\n .text\n");

// data globals
__asm__(
        ".intel_syntax noprefix \n"
        ".align 0x8 \n"
        ".data \n"
        "__dso_handle: \n"
        "	.quad 	0 \n"
        "_sceLibc: \n"
        "	.quad 	0 \n"
        ".att_syntax prefix \n"
        );

int _init(size_t args, const void *argp)
{
    return module_start(args, argp);
}

int _fini(size_t args, const void *argp)
{
    return module_stop(args, argp);
}
