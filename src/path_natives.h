#pragma once

#include "amx/amx.h"
#include "plugincommon.h"

namespace GSPPath
{
    namespace Natives
    {
        // Registra todas as natives no AMX informado.
        int Register(AMX* amx);

        // Lista terminada em {nullptr, nullptr}; util para testes.
        extern AMX_NATIVE_INFO NativeList[];

        // Implementacoes expostas para testes unitarios do plugin.
        cell AMX_NATIVE_CALL GetVersion(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL LoadAll(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL Clear(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL IsLoaded(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL GetNodeCount(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLinkCount(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeCountByType(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL FindNearestNode(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL FindRoute(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL FindRouteEx(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodePosition(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL GetNodeType(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeSubtype(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeFlags(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeFlagsRaw(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeWidth(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeTraffic(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeArea(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetNodeLocalId(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL GetNodeLinkCount(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLinkTarget(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLinkLength(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLinkData(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLinkNavi(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL GetLastRouteExpansions(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLastErrorCode(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLastErrorMessage(AMX* amx, cell* params);

        cell AMX_NATIVE_CALL GetLoadedAreaCount(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetInvalidLinkCount(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLoadWarnings(AMX* amx, cell* params);
        cell AMX_NATIVE_CALL GetLastLoadTimeMs(AMX* amx, cell* params);
    }
}
