#!/usr/bin/env bash
# Traz as copias de trabalho (branch brasil) para este repositorio; depois e so conferir, commitar e enviar.
# So no PC do projeto: espera servidor, partida, cliente, pacote, notebook e catalogo na pasta de cima.
set -e
cd "$(dirname "$0")"
por(){ rm -rf "$2"; mkdir "$2"; git -C "../$1" -c core.autocrlf=false archive brasil | tar -x -C "$2"; }
por servidor servidor; por partida partida; por cliente mod
rm -rf pacote; mkdir pacote; cp -r ../pacote/fonte ../pacote/montar.sh pacote/
cp ../notebook/*.sh notebook/; cp ../catalogo/* catalogo/
git add -Af; git reset -q -- pacote/rede.txt 2>/dev/null || true; git status --short
