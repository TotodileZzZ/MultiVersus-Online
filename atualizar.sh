#!/usr/bin/env bash
# Traz as copias de trabalho (branch brasil) para este repositorio; depois e so conferir, commitar e enviar.
# So no PC do projeto: espera servidor, partida, cliente, pacote, notebook e catalogo na pasta de cima.
set -e
cd "$(dirname "$0")"
por(){ rm -rf "$2"; mkdir "$2"; git -C "../$1" -c core.autocrlf=false archive brasil | tar -x -C "$2"; }
por servidor servidor; por partida partida; por cliente mod
rm -rf pacote; mkdir pacote; cp -r ../pacote/fonte ../pacote/montar.sh ../pacote/montar-release.sh pacote/
cp ../notebook/*.sh notebook/; cp ../catalogo/* catalogo/
B=../../BASE-PLUGIN-ONLINE; rm -rf ps5; mkdir -p ps5/base ps5/jogos/mvs ps5/tools; cp $B/base/* ps5/base/
cp $B/jogos/mvs/{jogo.c,sdk.txt,trocas.h} ps5/jogos/mvs/
for f in build.sh confere_ps5.py console.py crt_ps5.c elfo.py espera_e_instala.py instala.py link_ps5.x nomes.txt pega.py realoca.py trocas.py; do cp $B/tools/$f ps5/tools/; done
git add -Af; git reset -q -- pacote/rede.txt 2>/dev/null || true; git status --short
