#!/usr/bin/env bash
# Cria a configuracao do servidor MultiVersus em ~/multiversus-local. Nunca sobrescreve o que ja existe.
set -euo pipefail
B=$HOME/multiversus-local; IP=${1:-192.168.1.19}; D=$B/servidor/deploy
[ -e "$B/env/services.env" ] && { echo "ja configurado: $B/env"; exit 0; }
umask 077
mkdir -p "$B"/{env,data,keys,run,log}
r() { openssl rand -hex "${1:-32}"; }
MONGO=$(r 24) REDISPW=$(r 24) MATCH=$(r 24)
bash "$B/partida/OVSRollbackNode/tools/new-signing-key.sh" "$B/keys" >/dev/null
sed -e "s|^REDIS_PW=.*|REDIS_PW=$REDISPW|" -e "s|ovs:change-me@|ovs:$MONGO@|" \
    -e "s|play\.example\.org|$IP|g" -e "s|203\.0\.113\.10|$IP|g" \
    -e "s|^JWT_SECRET=.*|JWT_SECRET=$(r)|" -e "s|^Access__IdentifySecret=.*|Access__IdentifySecret=$(r)|" \
    -e "s|^Gateway__EdgeSecret=.*|Gateway__EdgeSecret=$(r)|" -e "s|^MATCHUPDATEKEY=.*|MATCHUPDATEKEY=$MATCH|" \
    -e "s|^ADMIN_PASSWORD=.*|ADMIN_PASSWORD=$(r 16)|" -e "s|^DATA_ASSET_TOKEN=.*|DATA_ASSET_TOKEN=$(r)|" \
    "$D/env/services.env.example" > "$B/env/services.env.tmp"
sed "s|^Server__MatchUpdateKey=.*|Server__MatchUpdateKey=$MATCH|" "$D/env/relay.env.example" > "$B/env/relay.env"
# sem isto ele se desliga a cada 8,5 min, mesmo com luta no meio
echo "Server__MementoMori=false" >> "$B/env/relay.env"
# lutas do console: uma porta so, a do relay; e o jogo como era no encerramento, sem os extras do OpenVersus
cat >> "$B/env/services.env.tmp" <<'X'
SteamNames__Enabled=true
ROLLBACK_UDP_PORT_LOW=41234
ROLLBACK_UDP_PORT_HIGH=41234
Modes__NormalMutators=
Modes__Ranked1v1Mutators=
Modes__Ranked2v2Mutators=
Ffa__Mutators=
TestingGrounds__Enabled=false
Twosday__Enabled=false
Menus__BattlePass=false
Menus__Store=false
Menus__MaxMastery=true
Menus__Gleamium=0
Clients__RequiredPaks=off
X
sed "s|^MONGO_INITDB_ROOT_PASSWORD=.*|MONGO_INITDB_ROOT_PASSWORD=$MONGO|" "$D/env/mongo.env.example" > "$B/env/mongo.env"
sed "s|>change-me|>$REDISPW|" "$D/env/redis.conf.example" > "$B/env/redis.conf"; chmod 644 "$B/env/redis.conf"
sed -e "s|^OVS_PROJECT=.*|OVS_PROJECT=multiversus|" -e "s|^OVS_NETWORK=.*|OVS_NETWORK=multiversus|" \
    -e "s|^OVS_ENV_DIR=.*|OVS_ENV_DIR=$B/env|" -e "s|^OVS_DATA_DIR=.*|OVS_DATA_DIR=$B/data|" \
    -e "s|^OVS_KEYS_DIR=.*|OVS_KEYS_DIR=$B/keys|" -e "s|^OVS_RUN_DIR=.*|OVS_RUN_DIR=$B/run|" \
    -e "s|^OVS_LOG_DIR=.*|OVS_LOG_DIR=$B/log|" -e "s|^OVS_UID=.*|OVS_UID=$(id -u)|" -e "s|^OVS_GID=.*|OVS_GID=$(id -g)|" \
    -e "s|^OVS_RELAY_ADDRESS=.*|OVS_RELAY_ADDRESS=$IP|" "$D/env/deploy.env.example" > "$D/.env"
mv "$B/env/services.env.tmp" "$B/env/services.env"
echo "configurado para $IP"
