#pragma once

#include <cstdint>

namespace GSPPath
{
    // ---------------------------------------------------------------------
    // Limites do sistema original. Nao aumente estes valores sem revisar
    // toda a arquitetura de memoria e as garantias da API Pawn.
    // ---------------------------------------------------------------------
    constexpr int MAX_AREAS = 64;
    constexpr int MAX_NODES = 80000;
    constexpr int MAX_LINKS = 160000;
    // Maior rota medida no mapa completo: 1005 nos (veiculo) / 857 (pedestre),
    // extremo a extremo. 2048 da folga; o buffer (int[MAX_ROUTE], 8 KB) fica na pilha.
    constexpr int MAX_ROUTE = 2048;
    constexpr int MAX_EXPANSIONS = 30000;

    constexpr int PATH_FORMAT_VERSION = 3;

    constexpr int TYPE_VEHICLE = 0;
    constexpr int TYPE_PED = 1;

    constexpr int FLAG_ROADBLOCKS = 1;
    constexpr int FLAG_BOATS = 2;
    constexpr int FLAG_EMERGENCY = 4;
    constexpr int FLAG_NOT_HIGHWAY = 8;
    constexpr int FLAG_HIGHWAY = 16;
    constexpr int FLAG_PARKING = 32;

    // Grid espacial: 60 x 60 celulas de 100 unidades, cobrindo -3000..3000.
    constexpr int GRID_SIZE = 60;
    constexpr float CELL_SIZE = 100.0f;
    constexpr float WORLD_MIN = -3000.0f;

    // Versao retornada por GSPPath_GetVersion().
    constexpr int PLUGIN_VERSION = 100;

    // ---------------------------------------------------------------------
    // Codigos de retorno. Natives que retornam contagens/indices usam
    // valores >= 0 em caso de sucesso e os codigos negativos abaixo em erro.
    // ---------------------------------------------------------------------
    enum ErrorCode : int
    {
        ERR_NONE = 0,
        ERR_NOT_LOADED = -1,
        ERR_INVALID_PARAM = -2,
        ERR_INVALID_NODE = -3,
        ERR_INVALID_TYPE = -4,
        ERR_INVALID_FLAGS = -5,
        ERR_TYPE_MISMATCH = -6,
        ERR_NETWORK_MISMATCH = -7,
        ERR_NODE_FILTERED = -8,
        ERR_NO_PATH = -9,
        ERR_EXPANSION_LIMIT = -10,
        ERR_ROUTE_TOO_LONG = -11,
        ERR_AMX = -12,
        ERR_LOAD_FAILED = -13,
        ERR_NOT_FOUND = -14
    };

    struct Node
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float width = 0.0f;

        int type = 0;
        int subtype = 0;
        int flags = 0;
        int flagsRaw = 0;

        int traffic = 0;
        int linkStart = 0;
        int linkCount = 0;
        int declaredLinkCount = 0;

        int area = -1;
        int localId = -1;
    };

    struct Link
    {
        int source = -1;

        // Destino como escrito no arquivo, preservado para diagnostico.
        int targetArea = -1;
        int targetNode = -1;

        // Indice global resolvido do no de destino. -1 = link invalido.
        int target = -1;

        // Comprimento informado pelo arquivo (arredondado). O A* usa a
        // distancia euclidiana real, conforme o formato GSPPATH 3.
        float length = 0.0f;

        bool hasNavi = false;
        bool naviToward = false;
        bool naviPresent = false;

        int leftLanes = 0;
        int rightLanes = 0;
        int trafficLightDirection = 0;
        int trafficLightBehavior = 0;

        float naviX = 0.0f;
        float naviY = 0.0f;
        float naviDirX = 0.0f;
        float naviDirY = 0.0f;
    };

    struct Area
    {
        int base = 0;
        int count = 0;
        int vehicleCount = 0;
        int pedCount = 0;

        // Contagens declaradas no registro AREA (vehicle, ped).
        int declaredVehicleCount = -1;
        int declaredPedCount = -1;

        bool loaded = false;
        bool fileFound = false;
    };

    struct LoadStats
    {
        int filesFound = 0;
        int filesLoaded = 0;
        int filesFailed = 0;
        int areasLoaded = 0;

        int nodeCount = 0;
        int linkCount = 0;
        int invalidLinkCount = 0;

        int vehicleCount = 0;
        int pedCount = 0;
        int warningCount = 0;

        double loadTimeMs = 0.0;
    };
}
