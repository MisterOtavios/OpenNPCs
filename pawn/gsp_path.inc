/*
 * gsp_path.inc - Include Pawn para o plugin GSPPath (gsp_path.dll / natives GSPPath_*).
 *
 * Alem de declarar as natives, oferece a mesma API de alto nivel do gsp_paths.inc em Pawn puro
 * (Path_FindNearest, Path_Route, Path_NpcGoToAuto, Path_NpcWanderStep...), entao o codigo de
 * NPC nao muda: so trocar o #include.
 *
 * Requer: plugin carregado, open.mp >= v1.5.8.3079 (NPCs) e scriptfiles/path_data/nodes<N>.txt.
 */
#if defined _gsp_path_included
    #endinput
#endif
#define _gsp_path_included

// Pilha maior para os arrays de rota (padrao do Pawn = 4096 cells).
#if !defined PATH_NO_PRAGMA
    #pragma dynamic 8192
#endif

#if !defined PATH_MAX_ROUTE
    #define PATH_MAX_ROUTE          1100    // maior rota medida: 1005 nos (precisa ser <= MAX_ROUTE do plugin)
#endif

// categoria do no
#define PATH_TYPE_VEHICLE           0
#define PATH_TYPE_PED               1

// flags do no
#define PATH_FLAG_ROADBLOCKS        1
#define PATH_FLAG_BOATS             2
#define PATH_FLAG_EMERGENCY         4
#define PATH_FLAG_NOT_HIGHWAY       8
#define PATH_FLAG_HIGHWAY           16
#define PATH_FLAG_PARKING           32

// nos que carros nunca usam
#define PATH_DRIVE_FORBID           (PATH_FLAG_BOATS)

// codigos de erro do plugin (retornos negativos)
#define GSPPATH_ERR_NONE            0
#define GSPPATH_ERR_NOT_LOADED      -1
#define GSPPATH_ERR_INVALID_PARAM   -2
#define GSPPATH_ERR_INVALID_NODE    -3
#define GSPPATH_ERR_INVALID_TYPE    -4
#define GSPPATH_ERR_INVALID_FLAGS   -5
#define GSPPATH_ERR_TYPE_MISMATCH   -6
#define GSPPATH_ERR_NETWORK_MISMATCH -7
#define GSPPATH_ERR_NODE_FILTERED   -8
#define GSPPATH_ERR_NO_PATH         -9
#define GSPPATH_ERR_EXPANSION_LIMIT -10
#define GSPPATH_ERR_ROUTE_TOO_LONG  -11
#define GSPPATH_ERR_AMX             -12
#define GSPPATH_ERR_LOAD_FAILED     -13
#define GSPPATH_ERR_NOT_FOUND       -14

// ------------------------------------------------------------------- natives
native GSPPath_GetVersion();
native GSPPath_LoadAll();                       // 1 = ok, 0 = falhou (veja GetLastErrorMessage)
native GSPPath_Clear();
native GSPPath_IsLoaded();

native GSPPath_GetNodeCount();
native GSPPath_GetLinkCount();
native GSPPath_GetNodeCountByType(type);

/// No mais proximo. subtype < 0 = qualquer rede. Retorna o no (>= 0) ou GSPPATH_ERR_* (< 0).
native GSPPath_FindNearestNode(Float:x, Float:y, Float:z, Float:maxDistance, type, requiredFlags, forbiddenFlags, subtype);
/// A*. Retorna a qtd de nos (> 0) ou GSPPATH_ERR_* (< 0).
native GSPPath_FindRoute(startNode, endNode, type, forbiddenFlags, route[], maxNodes = sizeof route);
native GSPPath_FindRouteEx(startNode, endNode, type, requiredFlags, forbiddenFlags, route[], maxNodes = sizeof route);
native GSPPath_GetNodePosition(node, &Float:x, &Float:y, &Float:z);

native GSPPath_GetNodeType(node);
native GSPPath_GetNodeSubtype(node);            // ID da rede de nos
native GSPPath_GetNodeFlags(node);
native GSPPath_GetNodeFlagsRaw(node);
native Float:GSPPath_GetNodeWidth(node);
native GSPPath_GetNodeTraffic(node);
native GSPPath_GetNodeArea(node);
native GSPPath_GetNodeLocalId(node);

native GSPPath_GetNodeLinkCount(node);
native GSPPath_GetLinkTarget(node, slot);
native Float:GSPPath_GetLinkLength(node, slot);
native GSPPath_GetLinkData(node, slot, &hasNavi, &towardDest, &leftLanes, &rightLanes, &trafficLightDirection, &trafficLightBehavior);
native GSPPath_GetLinkNavi(node, slot, &Float:x, &Float:y, &Float:dirX, &Float:dirY);

native GSPPath_GetLastRouteExpansions();
native GSPPath_GetLastErrorCode();
native GSPPath_GetLastErrorMessage(message[], size = sizeof message);

native GSPPath_GetLoadedAreaCount();
native GSPPath_GetInvalidLinkCount();
native GSPPath_GetLoadWarnings();
native GSPPath_GetLastLoadTimeMs();

// ------------------------------------------- API de alto nivel (igual ao gsp_paths.inc)
/// Carrega os dados. Retorna o total de nos (0 se falhou, com o motivo no console).
stock Path_LoadAll()
{
    if (!GSPPath_LoadAll())
    {
        new msg[160];
        GSPPath_GetLastErrorMessage(msg, sizeof msg);
        printf("[paths] falha ao carregar: %s", msg);
        return 0;
    }
    return GSPPath_GetNodeCount();
}

stock Path_NodeCount() return GSPPath_GetNodeCount();
stock Path_TypeCount(type) return GSPPath_GetNodeCountByType(type);
stock Path_NodeType(node) return GSPPath_GetNodeType(node);
stock Path_NodeNetwork(node) return GSPPath_GetNodeSubtype(node);
stock Path_NodeFlags(node) return GSPPath_GetNodeFlags(node);
stock Path_NodeTraffic(node) return GSPPath_GetNodeTraffic(node);
stock Float:Path_NodeWidth(node) return GSPPath_GetNodeWidth(node);
stock Path_NodePos(node, &Float:x, &Float:y, &Float:z) return GSPPath_GetNodePosition(node, x, y, z);
stock Path_NodeLinkCount(node) return GSPPath_GetNodeLinkCount(node);
stock Path_NodeLink(node, slot) return GSPPath_GetLinkTarget(node, slot);
stock Path_LinkNavi(node, slot, &Float:x, &Float:y, &Float:dirX, &Float:dirY) return GSPPath_GetLinkNavi(node, slot, x, y, dirX, dirY);
stock Path_LastExpansions() return GSPPath_GetLastRouteExpansions();

stock Path_NodeAllowed(node, type, require = 0, forbid = 0)
{
    if (GSPPath_GetNodeType(node) != type) return 0;
    new flags = GSPPath_GetNodeFlags(node);
    return ((flags & require) == require && !(flags & forbid)) ? 1 : 0;
}

/// Faixas de um link (so veiculo). towardDest = 1 se descrevem o sentido do proprio link.
stock Path_LinkLanes(node, slot, &left, &right, &towardDest = 0)
{
    new hasNavi, tlDir, tlBeh;
    if (!GSPPath_GetLinkData(node, slot, hasNavi, towardDest, left, right, tlDir, tlBeh)) return 0;
    return hasNavi ? 1 : 0;
}

stock Path_LinkTrafficLight(node, slot, &direction, &behavior)
{
    new hasNavi, toward, left, right;
    if (!GSPPath_GetLinkData(node, slot, hasNavi, toward, left, right, direction, behavior)) return 0;
    return hasNavi ? 1 : 0;
}

/// No mais proximo (-1 se nao houver). network >= 0 restringe a essa rede.
stock Path_FindNearest(Float:x, Float:y, Float:z, type, Float:maxDist = 200.0, require = 0, forbid = 0, network = -1)
{
    new node = GSPPath_FindNearestNode(x, y, z, maxDist, type, require, forbid, network);
    return (node >= 0) ? node : -1;
}

/// A* entre dois nos. Retorna a qtd de nos, 0 se nao ha caminho/erro, -1 se nao cabe em maxOut.
stock Path_Find(from, to, out[], maxOut = sizeof out, require = 0, forbid = 0)
{
    new type = GSPPath_GetNodeType(from);
    if (type < 0) return 0;

    new count = GSPPath_FindRouteEx(from, to, type, require, forbid, out, maxOut);
    if (count > 0) return count;
    return (count == GSPPATH_ERR_ROUTE_TOO_LONG) ? -1 : 0;
}

/// No mais proximo da origem + no mais proximo do destino NA MESMA REDE + A*.
stock Path_Route(Float:sx, Float:sy, Float:sz, Float:dx, Float:dy, Float:dz, type, out[], maxOut = sizeof out, require = 0, forbid = 0, Float:maxDist = 200.0)
{
    new from = Path_FindNearest(sx, sy, sz, type, maxDist, require, forbid);
    if (from == -1) return 0;

    new to = Path_FindNearest(dx, dy, dz, type, maxDist, require, forbid, GSPPath_GetNodeSubtype(from));
    if (to == -1) return 0;

    return Path_Find(from, to, out, maxOut, require, forbid);
}

/// Anda `hops` ligacoes ao acaso (so por nos permitidos) e devolve o no final.
stock Path_RandomWalkTarget(node, hops = 12, require = 0, forbid = 0)
{
    new type = GSPPath_GetNodeType(node);
    if (type < 0) return node;

    for (new i = 0; i < hops; i++)
    {
        new count = GSPPath_GetNodeLinkCount(node);
        if (count == 0) break;

        new first = random(count), found = -1;
        for (new k = 0; k < count; k++)
        {
            new nxt = GSPPath_GetLinkTarget(node, (first + k) % count);
            if (nxt >= 0 && Path_NodeAllowed(nxt, type, require, forbid))
            {
                found = nxt;
                break;
            }
        }
        if (found == -1) break;
        node = found;
    }
    return node;
}

// ----------------------------------------------------------- ligacao com NPCs
static gNpcPath[MAX_PLAYERS] = {-1, ...};

/// Cria um path nativo do open.mp a partir de uma rota de nos. Retorna o pathid ou -1.
stock Path_ToNpcPath(const route[], count, Float:stopRange = 1.0)
{
    if (count < 1) return -1;

    new pathid = NPC_CreatePath();
    for (new i = 0; i < count; i++)
    {
        new Float:x, Float:y, Float:z;
        Path_NodePos(route[i], x, y, z);
        NPC_AddPointToPath(pathid, x, y, z, stopRange);
    }
    return pathid;
}

/// Manda o NPC ate (x, y, z) seguindo os nodes. Retorna 1 se comecou a andar.
stock Path_NpcGoTo(npcid, Float:x, Float:y, Float:z, NPC_MOVE_TYPE:moveType = NPC_MOVE_TYPE_WALK, type = PATH_TYPE_PED, require = 0, forbid = 0)
{
    new Float:nx, Float:ny, Float:nz;
    NPC_GetPos(npcid, nx, ny, nz);

    #if defined PATH_DEBUG
        new t0 = GetTickCount();
    #endif

    new route[PATH_MAX_ROUTE];
    new count = Path_Route(nx, ny, nz, x, y, z, type, route, sizeof route, require, forbid);

    #if defined PATH_DEBUG
        new msg[96];
        GSPPath_GetLastErrorMessage(msg, sizeof msg);
        printf("[paths] NPC %d: %d nos na rota, %d expansoes, %d ms | erro %d: %s",
            npcid, count, Path_LastExpansions(), GetTickCount() - t0, GSPPath_GetLastErrorCode(), msg);
    #endif
    if (count <= 0) return 0;

    // libera a rota anterior deste NPC
    if (gNpcPath[npcid] != -1)
    {
        NPC_DestroyPath(gNpcPath[npcid]);
        gNpcPath[npcid] = -1;
    }

    new pathid = Path_ToNpcPath(route, count);
    if (pathid == -1) return 0;

    gNpcPath[npcid] = pathid;
    return NPC_MoveByPath(npcid, pathid, moveType) ? 1 : 0;
}

/// Chame em OnNPCDestroy para liberar o path do NPC.
stock Path_NpcCleanup(npcid)
{
    if (npcid < 0 || npcid >= MAX_PLAYERS) return;
    if (gNpcPath[npcid] != -1)
    {
        NPC_DestroyPath(gNpcPath[npcid]);
        gNpcPath[npcid] = -1;
    }
}

// ------------------------------------------------- escolha automatica do tipo de no
/// NPC dentro de um veiculo usa nos de VEICULO e dirige; NPC a pe usa nos de PEDESTRE e anda.
stock Path_NpcNodeType(npcid)
{
    return (NPC_GetVehicleID(npcid) != INVALID_VEHICLE_ID) ? PATH_TYPE_VEHICLE : PATH_TYPE_PED;
}

stock Path_NpcForbidFlags(npcid)
{
    return (Path_NpcNodeType(npcid) == PATH_TYPE_VEHICLE) ? PATH_DRIVE_FORBID : 0;
}

/// Manda o NPC ate (x, y, z) escolhendo sozinho a rede de nos e o tipo de movimento.
stock Path_NpcGoToAuto(npcid, Float:x, Float:y, Float:z, NPC_MOVE_TYPE:walkType = NPC_MOVE_TYPE_WALK)
{
    if (Path_NpcNodeType(npcid) == PATH_TYPE_VEHICLE)
        return Path_NpcGoTo(npcid, x, y, z, NPC_MOVE_TYPE_DRIVE, PATH_TYPE_VEHICLE, 0, PATH_DRIVE_FORBID);

    return Path_NpcGoTo(npcid, x, y, z, walkType, PATH_TYPE_PED);
}

/// Anda a um destino aleatorio proximo (rede escolhida automaticamente). Util para "vagar".
stock Path_NpcWanderStep(npcid, hops = 12)
{
    new type = Path_NpcNodeType(npcid);
    new forbid = Path_NpcForbidFlags(npcid);

    new Float:x, Float:y, Float:z;
    NPC_GetPos(npcid, x, y, z);

    new start = Path_FindNearest(x, y, z, type, 200.0, 0, forbid);
    if (start == -1) return 0;

    new dest = Path_RandomWalkTarget(start, hops, 0, forbid);
    if (dest == start) return 0;

    Path_NodePos(dest, x, y, z);
    return Path_NpcGoToAuto(npcid, x, y, z);
}
