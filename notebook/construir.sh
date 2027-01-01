#!/usr/bin/env bash
# Constroi as imagens do servidor e da partida (sem subir nada).
set -euo pipefail
B=$HOME/multiversus-local
bash "$B/servidor/build-images.sh" latest
docker build -t ovs-rollback-server-csharp:latest "$B/partida"
echo "IMAGENS PRONTAS"
