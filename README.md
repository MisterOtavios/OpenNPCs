<<<<<<< HEAD
# GSP Path - caminhos do GTA San Andreas para open.mp

O GSP Path é um plugin de 32 bits para open.mp que carrega os nodes de caminho do
GTA San Andreas e fornece buscas A* para NPCs, veículos e scripts Pawn.

Ele permite:

- encontrar o node mais próximo de uma posição;
- calcular uma rota entre dois nodes;
- calcular uma rota por coordenadas;
- separar redes de veículos e pedestres;
- aplicar filtros por flags;
- reutilizar a API pelo sistema nativo de NPCs do open.mp;
- fazer NPCs a pé ou em veículos seguirem destinos e vagarem.

> [!IMPORTANT]
> Os arquivos `NODES*.DAT` pertencem ao GTA San Andreas e aos seus detentores de
> direitos. Use apenas uma cópia obtida por meio da sua própria instalação
> legalmente adquirida do jogo. Não distribua os arquivos originais nem os dados
> convertidos deste projeto em repositórios públicos.

## Requisitos

- open.mp `>= v1.5.8.3079` para a integração com NPCs;
- Windows, porque o plugin é uma DLL de 32 bits;
- compilador `i686-w64-mingw32-g++` no `PATH`;
- Node.js para executar os conversores;
- os dados `NODES0.DAT` a `NODES63.DAT` da sua instalação do GTA SA.

O plugin pode ser usado por servidores Pawn/Legacy mesmo sem usar os helpers de
NPC, mas precisa dos dados convertidos em `scriptfiles/path_data`.

## Estrutura do projeto

```text
gsp_path/
├─ src/
│  ├─ plugin.cpp          Entrada da DLL: Load, Unload, Supports e AMX
│  ├─ path_engine.cpp     Inicialização, carregamento e gerenciamento do estado
│  ├─ path_loader.cpp     Procura e interpreta os arquivos nodes<N>.txt
│  ├─ path_grid.cpp       Grid espacial usado pela busca do node mais próximo
│  ├─ pathfinding.cpp     Implementação do A*
│  ├─ path_types.h        Estruturas, constantes e limites
│  ├─ path_internal.h     Estado interno compartilhado pelo plugin
│  ├─ path_natives.cpp    Implementação das natives Pawn
│  └─ path_natives.h      Declaração das natives
├─ pawn/
│  ├─ gsp_path.inc        Include Pawn com natives e API de alto nível
│  └─ gsp_test.pwn        Filterscript de demonstração
├─ sdk/
│  ├─ amx/                Headers do SDK Pawn/AMX
│  ├─ amxplugin.cpp       Ponte entre o plugin e o runtime AMX
│  └─ plugincommon.h      Tipos e macros comuns de plugins SA-MP/open.mp
├─ tools/
│  ├─ convert_dat.js      Converte NODES<N>.DAT diretamente para TXT
│  └─ convert_paths.js    Converte JSON intermediário para TXT
├─ build.ps1              Compila a DLL com MinGW-w64 de 32 bits
├─ exports.def            Exporta somente os cinco pontos de entrada obrigatórios
└─ LEIAME.txt             Guia curto de início rápido
```

## O que são nodes

Os nodes são pontos de navegação distribuídos pelo mapa do GTA San Andreas.
Cada node representa uma posição e possui ligações para nodes vizinhos.

O projeto trabalha principalmente com duas categorias:

- `PATH_TYPE_VEHICLE` (`0`): redes usadas por veículos;
- `PATH_TYPE_PED` (`1`): redes usadas por pedestres.

Cada node também possui:

- uma posição `x`, `y`, `z`;
- um `subtype`, chamado também de **rede** ou **network**;
- um conjunto de flags;
- o número de ligações;
- largura, nível de tráfego e dados brutos do jogo.

### Subtype/rede

O campo `subtype` é o ID da rede de nodes. Nodes com IDs diferentes não são
rotulados como conectados pelo algoritmo: uma rota só pode começar e terminar em
nodes da mesma rede.

O plugin usa este campo para:

- evitar que uma busca entre redes desconectadas;
- fazer `Path_Route` localizar origem e destino na mesma rede;
- manter uma viagem de veículo na rede apropriada;
- manter uma viagem de pedestre na rede apropriada.

### Flags

```pawn
#define PATH_FLAG_ROADBLOCKS        1
#define PATH_FLAG_BOATS             2
#define PATH_FLAG_EMERGENCY         4
#define PATH_FLAG_NOT_HIGHWAY       8
#define PATH_FLAG_HIGHWAY           16
#define PATH_FLAG_PARKING           32

#define PATH_DRIVE_FORBID           (PATH_FLAG_BOATS)
```

Use `require` para exigir todas as flags especificadas e `forbid` para rejeitar
qualquer flag especificada.

Exemplo:

```pawn
new node = GSPPath_FindNearestNode(
    x, y, z,
    200.0,
    PATH_TYPE_VEHICLE,
    0,
    PATH_DRIVE_FORBID,
    -1
);
```

Este exemplo procura o node de veículo mais próximo até 200 metros, mas exclui
nodes marcados como uso exclusivo por barcos.

## Como obter os dados dos nodes

Os arquivos de nodes podem ser obtidos de duas formas:

1. **Diretamente da pasta `Paths`** da instalação do GTA San Andreas.
2. **Extraídos do arquivo `gta3.img`** da instalação do jogo.

Na pasta `Paths`, normalmente o caminho está próximo de:

```text
GTA San Andreas\data\Paths\NODES0.DAT
GTA San Andreas\data\Paths\NODES1.DAT
...
GTA San Andreas\data\Paths\NODES63.DAT
```

Quando estiverem dentro do `gta3.img`, use um extrator compatível com os arquivos
IMG do GTA San Andreas para recuperar os mesmos `NODES0.DAT` a `NODES63.DAT`
antes de executar o conversor.

Procure os dados na sua própria instalação. Não use fontes externas públicas
para redistribuí-los.

### Versão Steam/Rockstar/Windows

Não se deve assumir que a pasta ou a versão dos arquivos será igual em todas as
instalações. Sempre use os arquivos da cópia local que você pretende servir.

O conversor valida o layout de cada arquivo e pode detectar offsets incorretos,
contagens inconsistentes, links inválidos e dados fora do padrão. O modo
`--force` existe apenas para testes ou diagnóstico; não é recomendado para
produção.

## Compilação

Instale um MinGW-w64 de 32 bits que forneça `i686-w64-mingw32-g++` e coloque
sua pasta `bin` no `PATH`.

Na pasta do projeto, execute:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

O script procura primeiro por `i686-w64-mingw32-g++`. Se não encontrar, tenta
usar `g++`, mas confirma que o compilador seja realmente de arquitetura i686.

Ao final, o resultado será:

```text
gsp_path.dll
```

A compilação usa C++17, gera uma DLL compartilhada estática e inclui o
`amxplugin.cpp` do SDK.

## Conversão dos dados

### Método recomendado: converter diretamente os DAT

```powershell
node tools\convert_dat.js "C:\Games\GTA San Andreas\data\Paths" .\path_data
```

Argumentos:

```text
node tools\convert_dat.js <pasta> [pasta_de_saida] [--force]
```

O primeiro argumento pode ser:

- a pasta `data\Paths`;
- a raiz do GTA San Andreas;
- uma pasta que contenha os `NODES*.DAT`.

Se o argumento for omitido, o script tenta localizar os arquivos na pasta atual,
na pasta `tools` e em caminhos comuns dentro delas.

A saída padrão é `.\path_data`.

O script gera arquivos como:

```text
path_data/nodes0.txt
path_data/nodes1.txt
...
path_data/nodes63.txt
```

Não use `--force` no primeiro teste:

```powershell
node tools\convert_dat.js "C:\Games\GTA San Andreas\data\Paths" .\path_data --force
```

Com `--force`, áreas que falham uma validação ainda podem ser escritas. Isso pode
produzir dados incompletos ou rotas incorretas.

### Método alternativo: converter JSON

Alguns fluxos de extração podem produzir `nodes0.json` até `nodes63.json`.

```powershell
node tools\convert_paths.js "C:\pasta\dos\json" ".\path_data"
```

O primeiro argumento é a pasta dos JSONs e o segundo é a pasta de saída.

Sem argumentos, o script procura em:

```text
tools/nodes_json
tools
pasta atual
```

Este método exige que o JSON contenha, pelo menos:

- `vehicleNodes`;
- `pedestrianNodes`, ou `pedNodes`;
- `naviNodes`;
- campos de posição, IDs, ligações e navegação compatíveis.

Os dados gerados usam o formato `GSPPATH 3`.

## Instalação no servidor

1. Copie `gsp_path.dll` para `plugins\` no servidor open.mp.
2. Adicione o plugin à lista `legacy_plugins` do `config.json`.
3. Copie `pawn\gsp_path.inc` para a pasta de includes.
4. Copie o conteúdo de `path_data\` para `scriptfiles\path_data\`.
5. Inclua e carregue o plugin no seu gamemode ou filterscript.

Exemplo de `config.json`:

```json
{
  "pawn": {
    "legacy_plugins": ["gsp_path"]
  }
}
```

A posição esperada dos dados é:

```text
servidor/
├─ plugins/gsp_path.dll
└─ scriptfiles/path_data/nodes0.txt
```

O loader também procura `path_data` na pasta atual e próximo ao executável do
servidor. Para definir um diretório explicitamente:

```powershell
$env:GSP_PATH_DATA_DIR = "C:\servidor\scriptfiles\path_data"
```

Quando `GSP_PATH_DATA_DIR` está definido, ele deve apontar diretamente para uma
pasta que contenha pelo menos um arquivo `nodes<N>.txt`.

## Uso básico em Pawn

Inclua o arquivo no gamemode ou filterscript:

```pawn
#include "gsp_path"
```

Carregue os dados na inicialização:

```pawn
public OnGameModeInit()
{
    if (!GSPPath_LoadAll())
    {
        new message[160];
        GSPPath_GetLastErrorMessage(message, sizeof message);
        printf("[paths] Falha ao carregar: %s", message);
    }
    return 1;
}
```

Alternativamente, o helper de alto nível mostra a falha no console:

```pawn
public OnFilterScriptInit()
{
    Path_LoadAll();
    return 1;
}
```

### Encontrar o node mais próximo

```pawn
new node = Path_FindNearest(
    x, y, z,
    PATH_TYPE_PED,
    200.0,
    0,
    0,
    -1
);

if (node != -1)
{
    new Float:nx, Float:ny, Float:nz;
    Path_NodePos(node, nx, ny, nz);
}
```

### Criar uma rota entre coordenadas

```pawn
new route[PATH_MAX_ROUTE];
new count = Path_Route(
    sx, sy, sz,
    dx, dy, dz,
    PATH_TYPE_VEHICLE,
    route,
    sizeof route,
    0,
    PATH_DRIVE_FORBID
);

if (count > 0)
{
    // route[0] é o início e route[count - 1] é o destino.
}
```

As coordenadas de origem e destino são vinculadas ao node mais próximo permitido
na mesma rede.

### Enviar um NPC ao destino

```pawn
if (Path_NpcGoToAuto(npcid, x, y, z))
{
    // O NPC começou a andar ou dirigir.
}
```

`Path_NpcGoToAuto` verifica se o NPC está em um veículo:

- em veículo: usa `PATH_TYPE_VEHICLE` e rejeita `PATH_FLAG_BOATS`;
- a pé: usa `PATH_TYPE_PED`.

Para vagar após cada caminho concluído:

```pawn
public OnNPCFinishMovePath(npcid, pathid)
{
    Path_NpcWanderStep(npcid, 12);
    return 1;
}

public OnNPCDestroy(npcid)
{
    Path_NpcCleanup(npcid);
    return 1;
}
```

## Filterscript de teste

Compile `pawn/gsp_test.pwn` com a include `gsp_path.inc` disponível no diretório
de includes do seu compilador.

Comandos:

```text
/npcnovo pe (gera um ped)
/npcnovo carro [modelo]
/npcvem (calcula a rota e segue até voce)
/npcvagar (Deixa o jogo escolher rotas aleatorias para p npc)
/npcpara (Encerra todos os nodes ativos)
/nodeinfo (Mostra informações sobre os nodes mais próximos)
```

O filterscript demonstra:

- criação de NPC a pé;
- criação de NPC em veículo;
- seleção automática da rede;
- criação de um caminho nativo do open.mp;
- movimento até o jogador;
- movimento aleatório por hops;
- consulta de nodes, flags e links.

Defina `PATH_DEBUG` em `gsp_test.pwn` para mostrar no console o tempo da rota,
quantidade de expansões e a última mensagem de erro.

## Nativas principais

As natives sem o prefixo de alto nível começam com `GSPPath_`.

```pawn
native GSPPath_LoadAll();
native GSPPath_Clear();
native GSPPath_IsLoaded();

native GSPPath_GetNodeCount();
native GSPPath_GetLinkCount();
native GSPPath_GetNodeCountByType(type);

native GSPPath_FindNearestNode(...);
native GSPPath_FindRoute(...);
native GSPPath_FindRouteEx(...);
native GSPPath_GetNodePosition(...);
```

As natives completas de consulta estão declaradas em `pawn/gsp_path.inc`,
incluindo:

- posição, tipo, subtype, flags e tráfego do node;
- número e destino dos links;
- comprimento dos links;
- dados de navegação, faixas e semáforo;
- contagens do carregamento;
- última rota, expansões e erro.

Os nomes de todas as natives também podem ser consultados diretamente em
`src/path_natives.cpp`.

## Códigos de erro

```pawn
GSPPATH_ERR_NONE             0
GSPPATH_ERR_NOT_LOADED      -1
GSPPATH_ERR_INVALID_PARAM   -2
GSPPATH_ERR_INVALID_NODE    -3
GSPPATH_ERR_INVALID_TYPE    -4
GSPPATH_ERR_INVALID_FLAGS   -5
GSPPATH_ERR_TYPE_MISMATCH   -6
GSPPATH_ERR_NETWORK_MISMATCH -7
GSPPATH_ERR_NODE_FILTERED   -8
GSPPATH_ERR_NO_PATH         -9
GSPPATH_ERR_EXPANSION_LIMIT -10
GSPPATH_ERR_ROUTE_TOO_LONG  -11
GSPPATH_ERR_AMX             -12
GSPPATH_ERR_LOAD_FAILED     -13
GSPPATH_ERR_NOT_FOUND       -14
```

Para recuperar uma mensagem:

```pawn
new message[160];
GSPPath_GetLastErrorMessage(message, sizeof message);
```

## Limites atuais

O sistema atual possui os seguintes limites definidos em `src/path_types.h`:

| Item | Limite |
|---|---:|
| Áreas | 64 (`0` a `63`) |
| Nodes totais | 80.000 |
| Links totais | 160.000 |
| Nodes por rota | 2.048 |
| Expansões A* por busca | 30.000 |
| Células do grid espacial | 60 × 60 |
| Tamanho de cada célula | 100 unidades |
| Mundo coberto pelo grid | aproximadamente `-3000` a `3000` |
| Versão do formato de dados | `GSPPATH 3` |

Observações:

- `MAX_ROUTE` é o maior buffer interno A* suportado. A include Pawn usa
  `PATH_MAX_ROUTE = 1100`, mas o plugin aceita até 2048 nodes.
- `FindRoute` deve receber um array com espaço suficiente. Caso a rota seja
  maior que `maxNodes`, o resultado é `GSPPATH_ERR_ROUTE_TOO_LONG`.
- o limite de expansões impede que buscas desconectadas ou excessivamente grandes
  consumam indefinidamente a CPU;
- o grid espacial cobre aproximadamente `-3000..3000`. Coordenadas fora desse
  intervalo são colocadas nas bordas pelo grid, mas o node ainda precisa estar
  dentro da distância informada;
- a distância usada pelo A* é a distância euclidiana entre os nodes. O campo
  `length` informado pelo arquivo é preservado para consulta, mas não é usado
  como custo principal;
- links para uma área ou node inexistente são descartados;
- links que cruzam categoria ou rede não são usados pelo roteamento;
- arquivos de área malformados são rejeitados sem carregar a área;
- dados parcialmente carregados podem ser usados, mas o diagnóstico deve ser
  conferido no console.

## Diagnóstico

Ao carregar, o plugin registra:

- número de áreas carregadas;
- número de nodes;
- nodes de veículos e pedestres;
- links válidos e inválidos;
- warnings;
- tempo de carregamento.

Nativas disponíveis para diagnóstico:

```pawn
GSPPath_GetLoadedAreaCount()
GSPPath_GetInvalidLinkCount()
GSPPath_GetLoadWarnings()
GSPPath_GetLastLoadTimeMs()
GSPPath_GetLastRouteExpansions()
GSPPath_GetLastErrorCode()
GSPPath_GetLastErrorMessage()
```

Se o carregamento falhar, confirme nesta ordem:

1. `GSP_PATH_DATA_DIR` aponta para a pasta certa;
2. existem pelo menos arquivos `nodes0.txt` a `nodes63.txt`;
3. os arquivos começam com `GSPPATH 3`;
4. os arquivos não foram modificados com a codificação ou separadores incorretos;
5. o servidor está procurando os dados no diretório esperado;
6. não há links/IDs além das áreas disponíveis;
7. a arquitetura da DLL é 32 bits.

## Arquivos gerados pelo conversor

Cada `nodes<N>.txt` contém:

```text
GSPPATH 3
AREA <area> <veiculos> <pedestres>
NODE <area> <id> <x> <y> <z> <categoria> <rede> <flags> <largura> <trafego> <links> <flagsRaw>
LINK <areaDestino> <nodeDestino> <comprimento> <temNavi> <naviAlvoEDestino> <faixasEsq> <faixasDir> <semaforoDir> <semaforoComportamento> <naviX> <naviY> <naviDirX> <naviDirY>
```

O loader aceita comentários iniciados por `#` ou `;`, mas os conversores
fornecem os arquivos sem comentários.

## Testes e validação

Não há uma suíte automatizada fixa incluída no diretório atual. Valide mudanças
com este fluxo mínimo:

1. compile o plugin em 32 bits;
2. converta uma cópia dos DAT sem `--force`;
3. copie os arquivos convertidos para `scriptfiles/path_data`;
4. carregue o plugin no servidor;
5. execute `/nodeinfo`;
6. teste `/npcnovo pe` e `/npcvem`;
7. teste `/npcnovo carro` e `/npcvem`;
8. teste `/npcvagar`;
9. confira o console para links inválidos, warnings e erros de carregamento.

## Direitos e redistribuição

Este projeto fornece ferramentas e código para interpretar dados de navegação,
mas não concede direitos sobre os dados ou ativos originais do GTA San Andreas.

Distribua apenas o código-fonte, os scripts de conversão e a DLL construída por
você. Não inclua:

- `NODES*.DAT`;
- arquivos `nodes*.txt` gerados a partir deles;
- JSONs extraídos diretamente desses dados;
- qualquer arquivo do jogo protegido por direitos autorais.
=======
# OpenNPCs
>>>>>>> 4af0659f711d20d52ab106c2aa550a615d83288c
