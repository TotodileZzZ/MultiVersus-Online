#!/usr/bin/env bash
# Grava data/catalogo.json em dataassets (upsert por assetPath, como o /syncAsset) e sobe o CRC uma vez.
set -euo pipefail
B=$HOME/multiversus-local; C=multiversus-dbs-mongo-1
docker cp "$B/data/catalogo.json" $C:/tmp/catalogo.json >/dev/null
cat > "$B/data/carregar.js" <<'J'
const d=db.getSiblingDB("openversus"); const rows=JSON.parse(require("fs").readFileSync("/tmp/catalogo.json","utf8"));
print("antes", d.dataassets.countDocuments(), "CRC", JSON.stringify(d.config.findOne()));
const r=d.dataassets.bulkWrite(rows.map(x=>({updateOne:{filter:{assetPath:x.assetPath},update:{$set:x},upsert:true}})),{ordered:true});
const c=d.config.findOne(); if(c) d.config.updateOne({_id:c._id},{$inc:{CRC:1}}); else d.config.insertOne({CRC:1267552957});
print("novos", r.upsertedCount, "depois", d.dataassets.countDocuments(), "personagens", d.dataassets.countDocuments({assetType:"CharacterData",enabled:true}), "CRC", JSON.stringify(d.config.findOne()));
J
docker cp "$B/data/carregar.js" $C:/tmp/carregar.js >/dev/null
docker exec $C bash -c 'mongosh --quiet -u "$MONGO_INITDB_ROOT_USERNAME" -p "$MONGO_INITDB_ROOT_PASSWORD" --authenticationDatabase admin /tmp/carregar.js'
