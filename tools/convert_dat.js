#!/usr/bin/env node
// convert_dat.js - converte direto os NODES*.DAT do GTA San Andreas para nodes<N>.txt (formato GSPPATH 3),
// sem passar por JSON. Substitui o fluxo "dat -> json -> convert_paths.js".
//
// Uso:
//   node convert_dat.js <pasta> [<pasta_de_saida>] [--force]
//
//   <pasta>  pasta com os NODES0.DAT ... NODES63.DAT. Pode ser a propria pasta "data\Paths" do jogo
//            ou a raiz do GTA SA (o script procura em <pasta>\data\Paths e <pasta>\Paths).
//   saida    padrao: ./path_data
//   --force  escreve o .txt mesmo se alguma validacao falhar (nao recomendado)
//
// Os arquivos NODES*.DAT sao do jogo (copyright Rockstar): use os da SUA copia, nao os redistribua.
//
// ---------------------------------------------------------------------------------------------
// Layout do NODES<N>.DAT (little endian)
//   cabecalho (20)  : uint32 totalNos, nosVeiculo, nosPedestre, naviNos, links
//   nos       (28)  : u32 memAddr | u32 zero | i16 x,y,z (/8) | i16 heuristica (0x7FFE) | u16 baseLinkId
//                     | u16 areaId | u16 nodeId | u8 largura | u8 nodeType (= ID da rede) | u32 flags
//   navi nos  (14)  : i16 x,y (/8) | u16 areaId | u16 nodeId (no alvo) | i8 dirX,dirY (/100) | u32 flags
//   links     (4)   : u16 areaId | u16 nodeId (destino)
//   filler    (768) : ffff0000 ...
//   navi links(2)   : u16 = (areaId << 10) | naviNodeId
//   comprimentos(1) : u8 por link
//   (o resto do arquivo nao e usado)
// Os nos de veiculo vem primeiro (indices < nosVeiculo), depois os de pedestre.
//
// Flags do no (uint32): bits 0-3 qtd de links | 4-5 nivel de trafego | 6 roadBlocks | 7 boats
//   | 8 emergencyOnly | 12 isNotHighway | 13 isHighway | 21 parking
// Flags do navi no: bits 8-10 faixas esq | 11-13 faixas dir | 14 direcao do semaforo | 15-16 comportamento
//
// Formato de saida (igual ao do convert_paths.js; ver o cabecalho dele):
//   GSPPATH 3 / AREA n veic ped / NODE ... / LINK ...

"use strict";
const fs = require("fs");
const path = require("path");

const MAX_AREAS = 64;
const HEADER = 20, NODE_SIZE = 28, NAVI_SIZE = 14, LINK_SIZE = 4, FILLER = 768;
const CAT_VEHICLE = 0, CAT_PED = 1;

// bit do raw -> mascara (igual ao PATH_FLAG_* do plugin)
function flagMask(raw) {
    return (
        ((raw >>> 6) & 1) * 1 +   // roadBlocks
        ((raw >>> 7) & 1) * 2 +   // boats
        ((raw >>> 8) & 1) * 4 +   // emergencyOnly
        ((raw >>> 12) & 1) * 8 +  // isNotHighway
        ((raw >>> 13) & 1) * 16 + // isHighway
        ((raw >>> 21) & 1) * 32   // parking
    );
}
const FLAG_NAMES = { 1: "roadBlocks", 2: "boats", 4: "emergencyOnly", 8: "isNotHighway", 16: "isHighway", 32: "parking" };

// ---- argumentos ---------------------------------------------------------------------------
const args = process.argv.slice(2);
const force = args.includes("--force");
const pos = args.filter((a) => !a.startsWith("--"));
const inArg = pos[0] ? path.resolve(pos[0]) : null;
const OUTPUT_DIR = pos[1] ? path.resolve(pos[1]) : path.join(process.cwd(), "path_data");

const DAT_NAME = /^nodes(\d+)\.dat$/i;
function findDatFiles(dir) {
    const files = new Map();
    try {
        if (!fs.statSync(dir).isDirectory()) return files;
    } catch (e) { return files; }
    for (const name of fs.readdirSync(dir)) {
        const m = DAT_NAME.exec(name);
        if (m && Number(m[1]) < MAX_AREAS) files.set(Number(m[1]), path.join(dir, name));
    }
    return files;
}

const bases = inArg ? [inArg] : [process.cwd(), __dirname];
const candidates = [];
for (const b of bases) candidates.push(b, path.join(b, "data", "Paths"), path.join(b, "Paths"));

let INPUT_DIR = null, DAT_FILES = new Map();
for (const dir of [...new Set(candidates)]) {
    const found = findDatFiles(dir);
    if (found.size > 0) { INPUT_DIR = dir; DAT_FILES = found; break; }
}
if (!INPUT_DIR) {
    console.error("[ERRO] Nenhum NODES<N>.DAT encontrado. Procurei em:");
    for (const dir of [...new Set(candidates)]) console.error(`       - ${dir}`);
    console.error("\nUse:  node convert_dat.js \"C:\\Games\\GTA San Andreas\\data\\Paths\" [pasta_de_saida]");
    process.exit(1);
}

// ---- leitura ------------------------------------------------------------------------------
function readHeader(buf) {
    if (buf.length < HEADER) return null;
    return {
        total: buf.readUInt32LE(0), veh: buf.readUInt32LE(4), ped: buf.readUInt32LE(8),
        navi: buf.readUInt32LE(12), links: buf.readUInt32LE(16),
    };
}

function sectionOffsets(h) {
    const naviStart = HEADER + h.total * NODE_SIZE;
    const linkStart = naviStart + h.navi * NAVI_SIZE;
    const naviLinkStart = linkStart + h.links * LINK_SIZE + FILLER;
    const lenStart = naviLinkStart + h.links * 2;
    return { naviStart, linkStart, fillerStart: linkStart + h.links * LINK_SIZE, naviLinkStart, lenStart, end: lenStart + h.links };
}

function parseNavi(buf, h, off) {
    const out = new Array(h.navi);
    for (let i = 0; i < h.navi; i++) {
        const o = off.naviStart + i * NAVI_SIZE;
        const f = buf.readUInt32LE(o + 10);
        out[i] = {
            x: buf.readInt16LE(o) / 8, y: buf.readInt16LE(o + 2) / 8,
            tArea: buf.readUInt16LE(o + 4), tNode: buf.readUInt16LE(o + 6),
            dx: buf.readInt8(o + 8) / 100, dy: buf.readInt8(o + 9) / 100,
            left: (f >>> 8) & 7, right: (f >>> 11) & 7, tlDir: (f >>> 14) & 1, tlBeh: (f >>> 15) & 3,
        };
    }
    return out;
}

// navi nos de OUTRAS areas (links que cruzam areas): le so o necessario, com cache
const naviCache = new Map();
function naviOfArea(area) {
    if (naviCache.has(area)) return naviCache.get(area);
    let list = null;
    const file = DAT_FILES.get(area);
    if (file) {
        const buf = fs.readFileSync(file);
        const h = readHeader(buf);
        if (h) {
            const off = sectionOffsets(h);
            if (buf.length >= off.end) list = parseNavi(buf, h, off);
        }
    }
    naviCache.set(area, list);
    return list;
}
const nodeCountCache = new Map();
function nodeCountOfArea(area) {
    if (nodeCountCache.has(area)) return nodeCountCache.get(area);
    let n = null;
    const file = DAT_FILES.get(area);
    if (file) {
        const fd = fs.openSync(file, "r");
        const b = Buffer.alloc(HEADER);
        fs.readSync(fd, b, 0, HEADER, 0);
        fs.closeSync(fd);
        const h = readHeader(b);
        n = h ? h.total : null;
    }
    nodeCountCache.set(area, n);
    return n;
}

function parseDat(buf, area) {
    const problems = []; // erros que impedem a conversao
    const warnings = [];

    const h = readHeader(buf);
    if (!h) return { problems: ["arquivo menor que o cabecalho de 20 bytes"], warnings };
    if (h.total !== h.veh + h.ped) problems.push(`cabecalho incoerente: ${h.total} nos != ${h.veh} veiculo + ${h.ped} pedestre`);
    if (h.total > 65535 || h.links > 65535 || h.navi > 1024) problems.push(`contagens absurdas no cabecalho (${JSON.stringify(h)})`);
    if (problems.length) return { h, problems, warnings };

    const off = sectionOffsets(h);
    if (buf.length < off.end) {
        problems.push(`arquivo tem ${buf.length} bytes, esperado pelo menos ${off.end} (layout diferente do esperado?)`);
        return { h, problems, warnings };
    }

    // nos
    const nodes = new Array(h.total);
    let badHeur = 0, badArea = 0, badId = 0, badPos = 0, badBase = 0, linkSum = 0;
    let runningBase = 0;
    for (let i = 0; i < h.total; i++) {
        const o = HEADER + i * NODE_SIZE;
        const n = {
            x: buf.readInt16LE(o + 8) / 8, y: buf.readInt16LE(o + 10) / 8, z: buf.readInt16LE(o + 12) / 8,
            heur: buf.readInt16LE(o + 14), baseLink: buf.readUInt16LE(o + 16),
            areaId: buf.readUInt16LE(o + 18), nodeId: buf.readUInt16LE(o + 20),
            width: buf[o + 22], nodeType: buf[o + 23], flagsRaw: buf.readUInt32LE(o + 24),
            cat: i < h.veh ? CAT_VEHICLE : CAT_PED,
        };
        n.linkCount = n.flagsRaw & 0xf;
        if (n.heur !== 0x7ffe) badHeur++;
        if (n.areaId !== area) badArea++;
        if (n.nodeId !== i) badId++;
        if (Math.abs(n.x) > 3000 || Math.abs(n.y) > 3000 || Math.abs(n.z) > 3000) badPos++;
        if (n.baseLink !== runningBase) badBase++;
        runningBase += n.linkCount;
        linkSum += n.linkCount;
        nodes[i] = n;
    }
    if (badArea) problems.push(`${badArea} no(s) com areaId diferente de ${area} (offset do areaId errado?)`);
    if (badId) problems.push(`${badId} no(s) com nodeId != indice (offset do nodeId errado?)`);
    if (badPos) problems.push(`${badPos} no(s) com posicao fora de +-3000 (offset de x/y/z errado?)`);
    if (linkSum !== h.links) problems.push(`soma dos links dos nos (${linkSum}) != links do cabecalho (${h.links}) (flags/linkCount errado?)`);
    if (badBase) problems.push(`${badBase} no(s) com baseLinkId fora de sequencia (offset do baseLinkId errado?)`);
    // no jogo original o nodeType (ID da rede) nunca e 0: zeros em massa = pathWidth/nodeType trocados
    const zeroType = nodes.filter((n) => n.nodeType === 0).length;
    if (zeroType > h.total * 0.01) problems.push(`${zeroType} no(s) com nodeType 0, o que nao ocorre no jogo (offset de pathWidth/nodeType trocado?)`);
    if (badHeur > h.total * 0.01) problems.push(`${badHeur} no(s) sem o marcador 0x7FFE no offset 14 (layout dos nos diferente?)`);

    // links
    const links = new Array(h.links), naviLinks = new Array(h.links), lengths = new Array(h.links);
    for (let i = 0; i < h.links; i++) {
        links[i] = { area: buf.readUInt16LE(off.linkStart + i * 4), node: buf.readUInt16LE(off.linkStart + i * 4 + 2) };
        const raw = buf.readUInt16LE(off.naviLinkStart + i * 2);
        naviLinks[i] = { area: raw >>> 10, id: raw & 0x3ff };
        lengths[i] = buf[off.lenStart + i];
    }

    const navi = parseNavi(buf, h, off);
    let badDir = 0;
    for (const nv of navi) {
        const m = Math.hypot(nv.dx, nv.dy);
        if (!(m > 0.9 && m < 1.1)) badDir++;
    }
    if (navi.length && badDir > navi.length * 0.05) problems.push(`${badDir}/${navi.length} navi nos com direcao nao unitaria (layout dos navi nos diferente?)`);

    // filler: so aviso
    let fillerOk = true;
    for (let i = 0; i < FILLER; i += 4) {
        if (buf.readUInt16LE(off.fillerStart + i) !== 0xffff) { fillerOk = false; break; }
    }
    if (!fillerOk) warnings.push("o bloco 'filler' nao tem o padrao ffff0000 esperado");

    return { h, off, nodes, links, naviLinks, lengths, navi, problems, warnings };
}

// ---- conversao ----------------------------------------------------------------------------
function convertArea(area, file) {
    const buf = fs.readFileSync(file);
    const d = parseDat(buf, area);
    const name = path.basename(file);
    const report = (msg, tag) => console.log(`     [${tag}] ${msg}`);

    if (d.problems.length) {
        console.log(`[FALHA] ${name}`);
        for (const p of d.problems) report(p, "ERRO");
        if (!force || !d.nodes) return false;
        report("--force: escrevendo mesmo assim", "AVISO");
    }
    for (const w of d.warnings) report(w, "AVISO");

    const { h, nodes, links, naviLinks, lengths, navi } = d;
    const out = ["GSPPATH 3", `AREA ${area} ${h.veh} ${h.ped}`];
    const stats = { links: 0, withNavi: 0, naviMissing: 0, invalidLinks: 0, flags: {}, nets: [new Set(), new Set()], netMismatch: 0, sameAreaLinks: 0 };

    for (let i = 0; i < nodes.length; i++) {
        const n = nodes[i];
        const mask = flagMask(n.flagsRaw);
        const traffic = (n.flagsRaw >>> 4) & 3;
        stats.nets[n.cat].add(n.nodeType);
        for (const bit of Object.keys(FLAG_NAMES)) if (mask & bit) stats.flags[FLAG_NAMES[bit]] = (stats.flags[FLAG_NAMES[bit]] || 0) + 1;

        // links validos do no
        const valid = [];
        for (let k = 0; k < n.linkCount; k++) {
            const li = n.baseLink + k;
            const t = links[li];
            let ok = t.area < MAX_AREAS && t.node !== 0xffff;
            if (ok && t.area === area) ok = t.node < h.total;
            else if (ok) {
                const cnt = nodeCountOfArea(t.area);
                if (cnt !== null) ok = t.node < cnt; // area sem arquivo: mantem (o plugin descarta)
            }
            if (!ok) { stats.invalidLinks++; continue; }
            valid.push(li);
        }

        out.push(
            `NODE ${area} ${i} ${n.x.toFixed(3)} ${n.y.toFixed(3)} ${n.z.toFixed(3)} ` +
            `${n.cat} ${n.nodeType} ${mask} ${n.width} ${traffic} ${valid.length} ${n.flagsRaw}`
        );

        for (const li of valid) {
            const t = links[li];
            stats.links++;
            if (t.area === area) {
                stats.sameAreaLinks++;
                if (nodes[t.node].nodeType !== n.nodeType) stats.netMismatch++;
            }

            let nv = null;
            if (n.cat === CAT_VEHICLE) {
                const nl = naviLinks[li];
                const list = nl.area === area ? navi : naviOfArea(nl.area);
                nv = list ? list[nl.id] : null;
                if (!nv) stats.naviMissing++;
            }

            if (nv) {
                stats.withNavi++;
                const toward = nv.tArea === t.area && nv.tNode === t.node ? 1 : 0;
                out.push(
                    `LINK ${t.area} ${t.node} ${lengths[li]} 1 ${toward} ${nv.left} ${nv.right} ${nv.tlDir} ${nv.tlBeh} ` +
                    `${nv.x.toFixed(3)} ${nv.y.toFixed(3)} ${nv.dx.toFixed(3)} ${nv.dy.toFixed(3)}`
                );
            } else {
                out.push(`LINK ${t.area} ${t.node} ${lengths[li]} 0 0 0 0 0 0 0.000 0.000 0.000 0.000`);
            }
        }
    }

    // links "invalidos" em massa = ordem/offset dos campos do link errada (no jogo original nao existem)
    if (stats.invalidLinks > Math.max(2, h.links * 0.01)) {
        const msg = `${stats.invalidLinks}/${h.links} links apontam para area/no inexistente (layout da tabela de links diferente?)`;
        if (!force) { console.log(`[FALHA] ${name}`); report(msg, "ERRO"); return false; }
        report(msg, "AVISO");
    }

    // nodeType tem que ser o ID da rede: nos ligados dentro da mesma area compartilham o valor
    if (stats.sameAreaLinks && stats.netMismatch > stats.sameAreaLinks * 0.01) {
        const msg = `${stats.netMismatch}/${stats.sameAreaLinks} links ligam nos com nodeType diferente (offset do nodeType errado?)`;
        if (!force) { console.log(`[FALHA] ${name}`); report(msg, "ERRO"); return false; }
        report(msg, "AVISO");
    }

    fs.mkdirSync(OUTPUT_DIR, { recursive: true });
    fs.writeFileSync(path.join(OUTPUT_DIR, `nodes${area}.txt`), out.join("\n") + "\n", "utf8");

    console.log(
        `[OK] ${name} | ${nodes.length} nos (${h.veh} veiculo, ${h.ped} pedestre) | ${stats.links} links, ${stats.withNavi} com navi`
    );
    console.log(`     redes: ${stats.nets[0].size} de veiculo, ${stats.nets[1].size} de pedestre | flags: ${JSON.stringify(stats.flags)}`);
    if (stats.invalidLinks) report(`${stats.invalidLinks} link(s) invalido(s) descartado(s)`, "AVISO");
    if (stats.naviMissing) report(`${stats.naviMissing} link(s) de veiculo sem navi (area vizinha sem .DAT na pasta?)`, "AVISO");
    return true;
}

console.log(`Entrada: ${INPUT_DIR}  (${DAT_FILES.size} arquivo(s))`);
console.log(`Saida:   ${OUTPUT_DIR}\n`);

let ok = 0, failed = 0;
for (const area of [...DAT_FILES.keys()].sort((a, b) => a - b)) {
    try {
        if (convertArea(area, DAT_FILES.get(area))) ok++; else failed++;
    } catch (e) {
        failed++;
        console.log(`[ERRO] ${path.basename(DAT_FILES.get(area))}: ${e.message}`);
    }
}

console.log(`\nConversao concluida: ${ok} area(s) convertida(s), ${failed} com erro.`);
if (ok) console.log(`Copie o conteudo de ${OUTPUT_DIR} para scriptfiles/path_data/ no servidor.`);
if (failed) console.log("Areas com erro NAO foram escritas. Se for a primeira vez, me envie a saida acima.");
process.exit(failed ? 1 : 0);
