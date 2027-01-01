#!/usr/bin/env bash
# Compila o plugin de um jogo: build.sh <pasta em jogos/>   ->  out/<pasta>.prx
# O compilador e o SDK ficam em RB4DX-PS5/deps (NAO apagar aquela pasta).
set -e
RB4="${RB4:-D:/Cs/Desktop/RB4DX-PS5}"
ROOT="$(cd "$(dirname "$0")/.." && (pwd -W 2>/dev/null || pwd))"
J="$1"; [ -f "$ROOT/jogos/$J/jogo.c" ] || { echo "uso: build.sh <jogo>; existem: $(ls "$ROOT/jogos")"; exit 1; }
[ -f "$ROOT/jogos/$J/trocas.h" ] || { echo "falta jogos/$J/trocas.h: rode tools/trocas.py antes"; exit 1; }
TC="$RB4/deps/oo/OpenOrbis/PS4Toolchain"; SDK="$RB4/deps/GoldHEN_Plugins_SDK"; LLVM="/c/Program Files/LLVM/bin"
CC="$LLVM/clang.exe"; LD="$LLVM/ld.lld.exe"
B="--target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c -isysroot $TC -isystem $RB4/deps/oo-src/include -isystem $TC/include"
# jogo nativo de PS5 (trocas.h com Tabela): codigo sem leitura e parametro proprio
CRT="$SDK/crt/crtprx.c"; X="$TC/link.x"; EH=--eh-frame-hdr; SV=; N=0
if grep -q "Tabela" "$ROOT/jogos/$J/trocas.h"; then N=1; CRT="$ROOT/tools/crt_ps5.c"; X="$ROOT/tools/link_ps5.x"; EH=-Bsymbolic; SV="-sdkver 291045377"; B="-DPS5_NATIVO -fvisibility=hidden ${B/-funwind-tables/-fno-unwind-tables -fno-asynchronous-unwind-tables}"; fi
# sdk.txt (so PS5): "SDK_PS4 SDK_PS5" em hexadecimal, quando o jogo e mais antigo que o padrao
DS=; if [ $N = 1 ] && [ -f "$ROOT/jogos/$J/sdk.txt" ]; then read -r V4 V5 < "$ROOT/jogos/$J/sdk.txt"; V5="${V5%$'\r'}"; DS="-DSDK_PS4=0x$V4 -DSDK_PS5=0x$V5"; SV="-sdkver $((16#$V4))"; fi
O="$ROOT/build/$J"; mkdir -p "$O/inc/GoldHEN" "$ROOT/out"; rm -f "$O"/*.o; cp -r "$SDK/include/." "$O/inc/GoldHEN/"
"$CC" $B $DS -I"$SDK/include" -o "$O/crtprx.o" "$CRT"
for f in "$ROOT"/base/*.c "$ROOT/jogos/$J"/*.c; do
  # elo.c e np2.c (PSN nova) so entram no jogo que usa
  case "$f" in */base/elo.c|*/base/np2.c) grep -lq "np2.h\|elo.h" "$ROOT/jogos/$J"/*.[ch] || continue;; esac
  case "$f" in */base/rudp.c) grep -q "rudp.h" "$ROOT/jogos/$J/trocas.h" || continue;; esac
  case "$f" in */base/memoria.c) grep -q "mem_flexivel" "$ROOT/jogos/$J/trocas.h" || continue;; esac
  "$CC" $B -Wall -Wextra -Wno-missing-field-initializers -D__USE_KLOG__ -D__FINAL__=1 -DPLUGIN_JOGO="\"$J\"" -I"$O/inc" -I"$SDK/include" -I"$ROOT/base" -O2 -fno-builtin-bcmp -o "$O/$(basename "${f%.c}").o" "$f" 2>"$O/avisos.txt" || { cat "$O/avisos.txt"; exit 1; }
  grep -E "(base|jogos)/.*warning" "$O/avisos.txt" || true
done
"$LD" "$O"/*.o -o "$O/plugin.elf" -m elf_x86_64 -pie --script "$X" -e _init $EH -L"$TC/lib" -lkernel -lSceLibcInternal -lSceSysmodule
[ $N = 0 ] || python -X utf8 "$ROOT/tools/realoca.py" "$O/plugin.elf"
OO_PS4_TOOLCHAIN="$TC" "$TC/bin/windows/create-fself.exe" -in="$O/plugin.elf" -out="$O/plugin.oelf" --lib="$ROOT/out/$J.prx" --paid 0x3800000000000011 $SV
[ $N = 0 ] || python -X utf8 "$ROOT/tools/confere_ps5.py" "$O/plugin.elf" "$O/plugin.oelf" || { rm -f "$ROOT/out/$J.prx"; exit 1; }
ls -la "$ROOT/out/$J.prx"
