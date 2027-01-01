#!/usr/bin/env bash
# Monta o pacote do amigo: ./montar.sh [pasta do mod oficial extraido]
# Antes: mod compilado (build.ps1 publish), no compilado (partida) e pacote/rede.txt com o numero da rede ZeroTier.
set -e
cd "$(dirname "$0")"; OFICIAL=${1:-../mod/oficial}; MOD=../cliente; [ -d "$MOD" ] || MOD=../mod
NOME="MultiVersus Online (amigo)"; V=$(tr -d '\r\n' < "$MOD/VERSION"); REDE=$(tr -d '\r\n' < rede.txt)
rm -rf "$NOME" MultiVersus-Online-amigo.zip; O="$NOME/arquivos/plugins/OpenVersus"; mkdir -p "$O/node"
cp fonte/INSTALAR.cmd fonte/REMOVER.cmd "$NOME/"; sed "s/NUMERO-DA-REDE/$REDE/" fonte/LEIA-ME.txt > "$NOME/LEIA-ME.txt"
cp fonte/instalar.ps1 "$OFICIAL/xinput1_3.dll" "$OFICIAL/LICENSE_Ultimate_ASI_Loader.txt" "$NOME/arquivos/"
cp fonte/OpenVersus.toml "$OFICIAL/plugins/OpenVersus/"{LICENSE.txt,VERSION.txt,sample_config.toml} "$O/"
cp "$MOD/OpenVersus/bin/Release/net10.0/win-x64/publish/OpenVersus_$V.asi" "$O/"
cp -r ../partida/out/node-win-x64 "$O/node/win-x64"; rm -f "$O/node/win-x64/"*.pdb
powershell.exe -NoProfile -Command "Compress-Archive -LiteralPath '$NOME' -DestinationPath MultiVersus-Online-amigo.zip"
ls -la MultiVersus-Online-amigo.zip
