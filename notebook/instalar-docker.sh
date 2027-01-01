#!/usr/bin/env bash
# Rodar com sudo. Instala o Docker do proprio Debian e deixa o usuario totodilez usa-lo.
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo "rode com: sudo bash $0"; exit 1; }
apt-get update
apt-get install -y --no-install-recommends docker.io docker-cli docker-compose docker-buildx
systemctl enable --now docker
usermod -aG docker totodilez
docker version --format 'Docker {{.Server.Version}} OK'
docker compose version
docker buildx version
echo "PRONTO. Pode avisar o Claude."
