// Roda o loader.ts original do OpenVersus sem banco: cada upsert vira uma linha em catalogo.json.
import { registerHooks } from "node:module"; import fs from "node:fs"; import path from "node:path"; import { pathToFileURL } from "node:url";
const src = path.resolve("servidor/legacy/reference/ts_server/src"); const rows = new Map(); globalThis.__rows = rows;
const gc = fs.readFileSync(path.join(src, "utils/garbagecan.ts"), "utf8");
globalThis.__disabled = JSON.parse(process.env.DESATIVADOS ?? "[]");
const stubs = {
  "./config/logger": `export const logger={info(){},warn:console.warn,error:console.error}; export const logwrapper=logger; export const BE_VERBOSE=false;`,
  "./database/client": `export const connect=async()=>{};`,
  "./database/DataAssets": `export const DataAssetModel={findOneAndUpdate(f,u){return{exec:async()=>{globalThis.__rows.set(f.assetPath,{...globalThis.__rows.get(f.assetPath),...u.$set})}}}};`,
  "./utils/garbagecan": `export const disabledCharacters=globalThis.__disabled; const has=s=>disabledCharacters.some(d=>d.toLowerCase()===String(s).toLowerCase()); export const isDisabledChar=has; export const isEnabledChar=s=>!has(s);`,
};
registerHooks({ resolve(s, c, n) {
  if (s in stubs && c.parentURL?.endsWith("/loader.ts")) return { url: "data:text/javascript," + encodeURIComponent(stubs[s]), shortCircuit: true };
  if (s.startsWith(".") && c.parentURL?.startsWith("file:") && !/\.\w+$/.test(s)) return n(s + ".ts", c);
  return n(s, c); } });
await import(pathToFileURL(path.join(src, "loader.ts")).href); await new Promise(r => setTimeout(r, 3000));
const extra = JSON.parse(fs.readFileSync("servidor/tools/assets/end-game-assets.json", "utf8")); let novos = 0;
for (const r of extra) { if (!rows.has(r.assetPath)) novos++; rows.set(r.assetPath, { ...rows.get(r.assetPath), ...r, enabled: true }); }
const out = [...rows.values()]; fs.writeFileSync("catalogo/catalogo.json", JSON.stringify(out));
const cont = {}; for (const r of out) cont[r.assetType] = (cont[r.assetType] ?? 0) + 1;
const slugs = out.map(r => r.slug); console.log(out.length, cont, "novos do end-game", novos, "slugs repetidos", slugs.filter((s, i) => slugs.indexOf(s) !== i), "sem caminho", out.filter(r => !r.assetPath || r.assetPath === "NONE").length, "desligados", out.filter(r => !r.enabled).map(r => r.slug));
console.log(out.filter(r => r.assetType === "CharacterData").map(r => r.slug).join(" "));
