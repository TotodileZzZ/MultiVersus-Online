#!/usr/bin/env bash
# Monta os zips publicos: ./montar-release.sh <versao> [pasta do mod oficial extraido] [mvs.prx]
# Um zip por aparelho, sem endereco do servidor e sem o programa de P2P (ele so aceita o servidor para o qual foi compilado).
set -e
cd "$(dirname "$0")"; VER=${1:?versao}; OFICIAL=${2:-../mod/oficial}; PRX=${3:-../../BASE-PLUGIN-ONLINE/out/mvs.prx}; MOD=../cliente; [ -d "$MOD" ] || MOD=../mod
V=$(tr -d '\r\n' < "$MOD/VERSION"); rm -rf release; PC="release/MultiVersus-Online-PC"; PS5="release/MultiVersus-Online-PS5"; O="$PC/arquivos/plugins/OpenVersus"; mkdir -p "$O" "$PS5"
cp fonte/INSTALAR.cmd fonte/REMOVER.cmd "$PC/"; cp fonte/LEIA-ME-PC.txt "$PC/LEIA-ME.txt"
cp fonte/instalar.ps1 "$OFICIAL/xinput1_3.dll" "$OFICIAL/LICENSE_Ultimate_ASI_Loader.txt" "$PC/arquivos/"
cp "$OFICIAL/plugins/OpenVersus/LICENSE.txt" "$O/"; cp "$MOD/OpenVersus/bin/Release/net10.0/win-x64/publish/OpenVersus_$V.asi" "$O/"
sed -E -e 's/192\.168\.192\.23/IP_DO_SERVIDOR/g' -e 's/^(\[Settings\.Debug\]\r?)$/\1\n\n# No P2P program here: do not download the official one, which only works with its own server.\nNodeUpdate = false/' fonte/OpenVersus.toml > "$O/OpenVersus.toml"
[ "$(grep -c IP_DO_SERVIDOR "$O/OpenVersus.toml")" = 3 ] && grep -q '^NodeUpdate = false' "$O/OpenVersus.toml"
cp "$PRX" "$PS5/mvs.prx"; printf 'IP_DO_SERVIDOR\n' > "$PS5/server.txt"; cp fonte/LEIA-ME-PS5.txt "$PS5/LEIA-ME.txt"
python -X utf8 - "$VER" <<'P'
import sys,zipfile,pathlib
for c in ('PC','PS5'):
    b=pathlib.Path('release')/f'MultiVersus-Online-{c}'
    with zipfile.ZipFile(f'{b}-v{sys.argv[1]}.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for p in sorted(b.rglob('*')):
            if p.is_file(): z.write(p,p.relative_to(b.parent if c=='PC' else b).as_posix())
P
ls -la release/*.zip
