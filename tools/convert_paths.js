// Converte nodes0.json ... nodes63.json (gerados do NODES*.DAT) para
// path_data/nodes0.txt ... nodes63.txt, o formato (GSPPATH 3) lido pelo gsp_paths.inc.
//
//   GSPPATH 3
//   AREA <n> <qtdVeiculo> <qtdPedestre>
//   NODE <area> <id> <x> <y> <z> <categoria> <subTipo> <flags> <largura> <trafego> <qtdLinks> <flagsRaw>
//   LINK <areaAlvo> <idAlvo> <comprimento> <temNavi> <naviAlvoEDestino> <faixasEsq> <faixasDir>
//        <semaforoDir> <semaforoComport> <naviX> <naviY> <naviDirX> <naviDirY>
//
//   categoria: 0 = veiculo, 1 = pedestre
//   subTipo  : nodeType cru do arquivo. Na pratica e o ID da REDE de nos: cada ID forma uma rede
//              conectada (confirmado no mapa completo) e IDs diferentes nunca tem caminho entre si.
//   flags    : mascara das flags decodificadas (ver FLAG_BITS abaixo; = PATH_FLAG_* do .inc)
//   flagsRaw : flags originais de 32 bits, sem perda
//   LINK     : os campos de navi so existem para nos de VEICULO; "temNavi" = 0 zera o resto.
//              naviAlvoEDestino = 1 se o navi node aponta para o no destino do link
//              (as faixas/semaforo descrevem o trafego nesse sentido; 0 = sentido oposto).
//
// Nao exportados (lixo de runtime do jogo): heuristicCost, filler, unknownData.
//
// Uso:
//   node convert_paths.js                       -> procura os nodes<N>.json em ./nodes_json, depois na pasta
//                                                  do script e na pasta atual; escreve em ./path_data
//   node convert_paths.js <pastaJson> [<pastaSaida>]

const fs = require("fs");
const path = require("path");

// ---- pastas e descoberta dos arquivos ---------------------------------------
const NODE_JSON = /^nodes(\d+)\.json$/i;

function findJsonFiles(dir) {
    const files = new Map(); // area -> caminho completo
    if (!fs.existsSync(dir) || !fs.statSync(dir).isDirectory()) return files;
    for (const name of fs.readdirSync(dir)) {
        const m = NODE_JSON.exec(name);
        if (m && Number(m[1]) < 64) files.set(Number(m[1]), path.join(dir, name));
    }
    return files;
}

const argIn = process.argv[2] ? path.resolve(process.argv[2]) : null;
const argOut = process.argv[3] ? path.resolve(process.argv[3]) : null;

const candidates = argIn
    ? [argIn]
    : [...new Set([path.join(__dirname, "nodes_json"), __dirname, process.cwd()])];

let INPUT_DIR = null;
let JSON_FILES = new Map();
for (const dir of candidates) {
    const found = findJsonFiles(dir);
    if (found.size > 0) {
        INPUT_DIR = dir;
        JSON_FILES = found;
        break;
    }
}

if (!INPUT_DIR) {
    console.error("[ERRO] Nenhum arquivo nodes<N>.json encontrado. Procurei em:");
    for (const dir of candidates) console.error(`       - ${dir}${fs.existsSync(dir) ? "" : "  (pasta nao existe)"}`);
    console.error("\nColoque os JSONs (nodes0.json ... nodes63.json) numa dessas pastas, ou rode:");
    console.error("  node convert_paths.js <pasta_dos_json> [<pasta_de_saida>]");
    process.exit(1);
}

const OUTPUT_DIR = argOut || path.join(__dirname, "path_data");
fs.mkdirSync(OUTPUT_DIR, { recursive: true });

console.log(`Entrada: ${INPUT_DIR}  (${JSON_FILES.size} arquivo(s))`);
console.log(`Saida:   ${OUTPUT_DIR}\n`);

const CAT_VEHICLE = 0;
const CAT_PED = 1;

// precisa bater com PATH_FLAG_* no gsp_paths.inc
const FLAG_BITS = {
    roadBlocks: 1,
    boats: 2,
    emergencyOnly: 4,
    isNotHighway: 8,
    isHighway: 16,
    parking: 32,
};

// ---- navi nodes de outras areas (links que cruzam areas) ---------------------
const naviCache = new Map();
function getNaviList(area, currentArea, currentData) {
    if (area === currentArea) return currentData.naviNodes || [];
    if (naviCache.has(area)) return naviCache.get(area);

    const file = JSON_FILES.get(area);
    let list = null;
    if (file) {
        list = JSON.parse(fs.readFileSync(file, "utf8")).naviNodes || [];
    }
    naviCache.set(area, list);
    return list;
}

function flagMask(decoded, unknownKeys) {
    if (!decoded) return 0;
    let mask = 0;
    for (const [key, on] of Object.entries(decoded)) {
        if (key in FLAG_BITS) {
            if (on) mask |= FLAG_BITS[key];
        } else if (on) {
            unknownKeys.add(key);
        }
    }
    return mask;
}

const num = (v, fallback = 0) => (Number.isFinite(v) ? v : fallback);

function convertFile(fileIndex) {
    const inputPath = JSON_FILES.get(fileIndex);
    if (!inputPath) return false; // area sem arquivo
    const filename = path.basename(inputPath);

    const data = JSON.parse(fs.readFileSync(inputPath, "utf8"));

    // No seu JSON a chave dos pedestres e "pedestrianNodes".
    const vehicleList = data.vehicleNodes || [];
    const pedList = data.pedestrianNodes || data.pedNodes || [];

    const nodes = [];
    for (const node of vehicleList) nodes.push({ node, cat: CAT_VEHICLE });
    for (const node of pedList) nodes.push({ node, cat: CAT_PED });

    // O loader assume nodeId contiguo (0..n-1) dentro da area.
    nodes.sort((a, b) => a.node.ids.nodeId - b.node.ids.nodeId);

    const warnings = [];
    const unknownFlagKeys = new Set();
    const stats = { subTypes: {}, flags: {}, links: 0, navi: 0, naviMissing: 0 };

    if (Array.isArray(data.pathNodes) && data.pathNodes.length !== nodes.length) {
        warnings.push(`pathNodes tem ${data.pathNodes.length} nos, mas veiculo+pedestre somam ${nodes.length}`);
    }

    const out = ["GSPPATH 3", `AREA ${fileIndex} ${vehicleList.length} ${pedList.length}`];

    nodes.forEach(({ node, cat }, k) => {
        const p = node.position;
        const ids = node.ids;
        if (!p || !ids) { warnings.push(`no #${k} sem position/ids`); return; }
        if (ids.nodeId !== k) warnings.push(`nodeId ${ids.nodeId} fora de sequencia (esperado ${k})`);
        if (ids.areaId !== fileIndex) warnings.push(`no ${ids.nodeId} com areaId ${ids.areaId}`);

        const nav = node.navigation || {};
        const flags = flagMask(nav.flagsDecoded, unknownFlagKeys);
        const subType = num(node.nodeType);
        const links = (node.connections || []).filter((c) => c.valid);

        stats.subTypes[`${cat ? "ped" : "veh"}:${subType}`] = (stats.subTypes[`${cat ? "ped" : "veh"}:${subType}`] || 0) + 1;
        for (const [key, bit] of Object.entries(FLAG_BITS)) {
            if (flags & bit) stats.flags[key] = (stats.flags[key] || 0) + 1;
        }

        out.push(
            `NODE ${ids.areaId} ${ids.nodeId} ` +
            `${p.x.toFixed(3)} ${p.y.toFixed(3)} ${p.z.toFixed(3)} ` +
            `${cat} ${subType} ${flags} ${num(node.pathWidth)} ${num(nav.trafficLevel)} ` +
            `${links.length} ${num(nav.flagsRaw)}`
        );

        for (const c of links) {
            stats.links++;
            let navi = null;

            // navi so faz sentido para nos de veiculo
            if (cat === CAT_VEHICLE && c.naviLink) {
                const list = getNaviList(c.naviLink.areaId, fileIndex, data);
                navi = list ? list[c.naviLink.naviNodeId] : null;
                if (!navi) stats.naviMissing++;
            }

            if (navi) {
                stats.navi++;
                const f = navi.flags || {};
                const lanes = [f.leftLanes, f.rightLanes, f.trafficLightDirection, f.trafficLightBehavior].map((v) => num(v));
                if (lanes.some((v) => v < 0 || v > 15)) warnings.push(`no ${ids.nodeId}: valor de navi fora de 0..15 (${lanes})`);

                const toward =
                    navi.target &&
                    navi.target.areaId === c.targetAreaId &&
                    navi.target.nodeId === c.targetNodeId
                        ? 1
                        : 0;

                out.push(
                    `LINK ${c.targetAreaId} ${c.targetNodeId} ${num(c.length)} 1 ${toward} ` +
                    `${lanes[0]} ${lanes[1]} ${lanes[2]} ${lanes[3]} ` +
                    `${num(navi.position && navi.position.x).toFixed(3)} ${num(navi.position && navi.position.y).toFixed(3)} ` +
                    `${num(navi.direction && navi.direction.x).toFixed(3)} ${num(navi.direction && navi.direction.y).toFixed(3)}`
                );
            } else {
                out.push(`LINK ${c.targetAreaId} ${c.targetNodeId} ${num(c.length)} 0 0 0 0 0 0 0.000 0.000 0.000 0.000`);
            }
        }
    });

    fs.writeFileSync(path.join(OUTPUT_DIR, `nodes${fileIndex}.txt`), out.join("\n") + "\n", "utf8");

    console.log(
        `[OK] ${filename} | ${nodes.length} nos (${vehicleList.length} veiculo, ${pedList.length} pedestre) | ` +
        `${stats.links} links, ${stats.navi} com navi`
    );
    const nets = (prefix) => Object.keys(stats.subTypes).filter((k) => k.startsWith(prefix)).length;
    console.log(`     redes: ${nets("veh:")} de veiculo, ${nets("ped:")} de pedestre | flags: ${JSON.stringify(stats.flags)}`);
    if (stats.naviMissing) console.log(`     [AVISO] ${stats.naviMissing} link(s) de veiculo apontam para navi node inexistente/area sem JSON`);
    if (unknownFlagKeys.size) console.log(`     [AVISO] flags decodificadas desconhecidas (ignoradas): ${[...unknownFlagKeys].join(", ")}`);
    for (const w of warnings.slice(0, 10)) console.log(`     [AVISO] ${w}`);
    if (warnings.length > 10) console.log(`     [AVISO] ... +${warnings.length - 10}`);
    return true;
}

let converted = 0, failed = 0;
for (const area of [...JSON_FILES.keys()].sort((a, b) => a - b)) {
    try {
        if (convertFile(area)) converted++;
    } catch (error) {
        failed++;
        console.error(`[ERRO] ${path.basename(JSON_FILES.get(area))}: ${error.message}`);
    }
}

console.log(`\nConversao concluida: ${converted} area(s) convertida(s), ${failed} com erro.`);
console.log(`Copie o conteudo de ${OUTPUT_DIR} para scriptfiles/path_data/ no servidor.`);
process.exit(failed ? 1 : 0);
