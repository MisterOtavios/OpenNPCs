#include "path_natives.h"
#include "path_internal.h"

#include <cmath>
#include <cstring>

namespace GSPPath
{
    namespace Natives
    {
        namespace
        {
            bool HasArguments(const cell* params, int count)
            {
                return params != nullptr &&
                       params[0] >= static_cast<cell>(count * sizeof(cell));
            }

            cell FloatToCell(float value)
            {
                static_assert(sizeof(cell) == sizeof(float),
                              "Pawn cell must be 32-bit for Float parameters");

                cell result = 0;
                std::memcpy(&result, &value, sizeof result);
                return result;
            }

            float CellToFloat(cell value)
            {
                float result = 0.0f;
                std::memcpy(&result, &value, sizeof result);
                return result;
            }

            bool GetAddress(AMX* amx, cell address, cell** destination)
            {
                // O endereco 0 e VALIDO na AMX: e o primeiro global do script
                // (o compilador gera "push.c 0" para &gPrimeiroGlobal). A validacao
                // real fica por conta de amx_GetAddr.
                if (amx == nullptr || destination == nullptr)
                    return false;

                return amx_GetAddr(amx, address, destination) == AMX_ERR_NONE &&
                       *destination != nullptr;
            }

            cell FindRouteCommon(AMX* amx, int startNode, int endNode, int type,
                                 int requiredFlags, int forbiddenFlags,
                                 cell outputAddress, int maxNodes)
            {
                Internal::State().lastExpansions = 0;

                if (maxNodes <= 0)
                {
                    Internal::SetLastError(ERR_INVALID_PARAM, "maxNodes must be greater than zero");
                    return ERR_INVALID_PARAM;
                }

                if (maxNodes > MAX_ROUTE)
                    maxNodes = MAX_ROUTE;

                cell* destination = nullptr;

                if (!GetAddress(amx, outputAddress, &destination))
                {
                    Internal::SetLastError(ERR_AMX, "invalid output array address");
                    return ERR_AMX;
                }

                // Valida tambem a ultima celula que a native pode escrever.
                // Isto nao substitui o tamanho declarado pelo script, mas evita
                // escrever fora do espaco de enderecos valido da AMX.
                if (maxNodes > 1)
                {
                    const cell lastAddress =
                        outputAddress +
                        static_cast<cell>((maxNodes - 1) * static_cast<int>(sizeof(cell)));

                    cell* lastCell = nullptr;

                    if (!GetAddress(amx, lastAddress, &lastCell))
                    {
                        Internal::SetLastError(ERR_AMX, "output array exceeds the AMX address space");
                        return ERR_AMX;
                    }
                }

                int route[MAX_ROUTE];

                const int count = GSPPath::FindRoute(
                    startNode, endNode, type, requiredFlags, forbiddenFlags,
                    route, maxNodes);

                if (count <= 0)
                    return count;

                for (int i = 0; i < count; i++)
                    destination[i] = static_cast<cell>(route[i]);

                return count;
            }
        }

        AMX_NATIVE_INFO NativeList[] =
        {
            {"GSPPath_GetVersion",          GetVersion},
            {"GSPPath_LoadAll",             LoadAll},
            {"GSPPath_Clear",               Clear},
            {"GSPPath_IsLoaded",            IsLoaded},

            {"GSPPath_GetNodeCount",        GetNodeCount},
            {"GSPPath_GetLinkCount",        GetLinkCount},
            {"GSPPath_GetNodeCountByType",  GetNodeCountByType},

            {"GSPPath_FindNearestNode",     FindNearestNode},
            {"GSPPath_FindRoute",           FindRoute},
            {"GSPPath_FindRouteEx",         FindRouteEx},
            {"GSPPath_GetNodePosition",     GetNodePosition},

            {"GSPPath_GetNodeType",         GetNodeType},
            {"GSPPath_GetNodeSubtype",      GetNodeSubtype},
            {"GSPPath_GetNodeFlags",        GetNodeFlags},
            {"GSPPath_GetNodeFlagsRaw",     GetNodeFlagsRaw},
            {"GSPPath_GetNodeWidth",        GetNodeWidth},
            {"GSPPath_GetNodeTraffic",      GetNodeTraffic},
            {"GSPPath_GetNodeArea",         GetNodeArea},
            {"GSPPath_GetNodeLocalId",      GetNodeLocalId},

            {"GSPPath_GetNodeLinkCount",    GetNodeLinkCount},
            {"GSPPath_GetLinkTarget",       GetLinkTarget},
            {"GSPPath_GetLinkLength",       GetLinkLength},
            {"GSPPath_GetLinkData",         GetLinkData},
            {"GSPPath_GetLinkNavi",         GetLinkNavi},

            {"GSPPath_GetLastRouteExpansions", GetLastRouteExpansions},
            {"GSPPath_GetLastErrorCode",    GetLastErrorCode},
            {"GSPPath_GetLastErrorMessage", GetLastErrorMessage},

            {"GSPPath_GetLoadedAreaCount",  GetLoadedAreaCount},
            {"GSPPath_GetInvalidLinkCount", GetInvalidLinkCount},
            {"GSPPath_GetLoadWarnings",     GetLoadWarnings},
            {"GSPPath_GetLastLoadTimeMs",   GetLastLoadTimeMs},

            {nullptr, nullptr}
        };

        int Register(AMX* amx)
        {
            if (amx == nullptr)
                return AMX_ERR_PARAMS;

            return amx_Register(amx, NativeList, -1);
        }

        cell AMX_NATIVE_CALL GetVersion(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return PLUGIN_VERSION;
        }

        cell AMX_NATIVE_CALL LoadAll(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::LoadAll() ? 1 : 0;
        }

        cell AMX_NATIVE_CALL Clear(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            GSPPath::Clear();
            return 1;
        }

        cell AMX_NATIVE_CALL IsLoaded(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::IsLoaded() ? 1 : 0;
        }

        cell AMX_NATIVE_CALL GetNodeCount(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetNodeCount();
        }

        cell AMX_NATIVE_CALL GetLinkCount(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLinkCount();
        }

        cell AMX_NATIVE_CALL GetNodeCountByType(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return 0;

            return GSPPath::GetNodeCountByType(static_cast<int>(params[1]));
        }

        cell AMX_NATIVE_CALL FindNearestNode(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 8))
            {
                Internal::SetLastError(ERR_INVALID_PARAM, "FindNearestNode expects 8 arguments");
                return ERR_INVALID_PARAM;
            }

            const float x = CellToFloat(params[1]);
            const float y = CellToFloat(params[2]);
            const float z = CellToFloat(params[3]);
            const float maxDistance = CellToFloat(params[4]);

            return GSPPath::FindNearestNode(
                x, y, z, maxDistance,
                static_cast<int>(params[5]),
                static_cast<int>(params[6]),
                static_cast<int>(params[7]),
                static_cast<int>(params[8]));
        }

        cell AMX_NATIVE_CALL FindRoute(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 6))
            {
                Internal::SetLastError(ERR_INVALID_PARAM, "FindRoute expects 6 arguments");
                return ERR_INVALID_PARAM;
            }

            return FindRouteCommon(
                amx,
                static_cast<int>(params[1]),
                static_cast<int>(params[2]),
                static_cast<int>(params[3]),
                0,
                static_cast<int>(params[4]),
                params[5],
                static_cast<int>(params[6]));
        }

        cell AMX_NATIVE_CALL FindRouteEx(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 7))
            {
                Internal::SetLastError(ERR_INVALID_PARAM, "FindRouteEx expects 7 arguments");
                return ERR_INVALID_PARAM;
            }

            return FindRouteCommon(
                amx,
                static_cast<int>(params[1]),
                static_cast<int>(params[2]),
                static_cast<int>(params[3]),
                static_cast<int>(params[4]),
                static_cast<int>(params[5]),
                params[6],
                static_cast<int>(params[7]));
        }

        cell AMX_NATIVE_CALL GetNodePosition(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 4))
                return 0;

            const int nodeIndex = static_cast<int>(params[1]);
            const Node* node = GSPPath::GetNode(nodeIndex);

            if (node == nullptr)
                return 0;

            cell* x = nullptr;
            cell* y = nullptr;
            cell* z = nullptr;

            if (!GetAddress(amx, params[2], &x) ||
                !GetAddress(amx, params[3], &y) ||
                !GetAddress(amx, params[4], &z))
            {
                return 0;
            }

            *x = FloatToCell(node->x);
            *y = FloatToCell(node->y);
            *z = FloatToCell(node->z);
            return 1;
        }

        cell AMX_NATIVE_CALL GetNodeType(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->type : -1;
        }

        cell AMX_NATIVE_CALL GetNodeSubtype(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->subtype : -1;
        }

        cell AMX_NATIVE_CALL GetNodeFlags(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->flags : -1;
        }

        cell AMX_NATIVE_CALL GetNodeFlagsRaw(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->flagsRaw : -1;
        }

        cell AMX_NATIVE_CALL GetNodeWidth(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return FloatToCell(0.0f);

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));

            if (node == nullptr)
                return FloatToCell(0.0f);

            return FloatToCell(node->width);
        }

        cell AMX_NATIVE_CALL GetNodeTraffic(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->traffic : -1;
        }

        cell AMX_NATIVE_CALL GetNodeArea(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->area : -1;
        }

        cell AMX_NATIVE_CALL GetNodeLocalId(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return -1;

            const Node* node = GSPPath::GetNode(static_cast<int>(params[1]));
            return node != nullptr ? node->localId : -1;
        }

        cell AMX_NATIVE_CALL GetNodeLinkCount(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 1))
                return 0;

            return GSPPath::GetNodeLinkCount(static_cast<int>(params[1]));
        }

        cell AMX_NATIVE_CALL GetLinkTarget(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 2))
                return -1;

            return GSPPath::GetNodeLinkTarget(
                static_cast<int>(params[1]),
                static_cast<int>(params[2]));
        }

        cell AMX_NATIVE_CALL GetLinkLength(AMX* amx, cell* params)
        {
            (void)amx;

            if (!HasArguments(params, 2))
                return FloatToCell(0.0f);

            const Link* link = GSPPath::GetNodeLink(
                static_cast<int>(params[1]),
                static_cast<int>(params[2]));

            if (link == nullptr)
                return FloatToCell(0.0f);

            return FloatToCell(link->length);
        }

        cell AMX_NATIVE_CALL GetLinkData(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 8))
                return 0;

            const Link* link = GSPPath::GetNodeLink(
                static_cast<int>(params[1]),
                static_cast<int>(params[2]));

            if (link == nullptr)
                return 0;

            cell* hasNavi = nullptr;
            cell* toward = nullptr;
            cell* leftLanes = nullptr;
            cell* rightLanes = nullptr;
            cell* trafficLightDirection = nullptr;
            cell* trafficLightBehavior = nullptr;

            if (!GetAddress(amx, params[3], &hasNavi) ||
                !GetAddress(amx, params[4], &toward) ||
                !GetAddress(amx, params[5], &leftLanes) ||
                !GetAddress(amx, params[6], &rightLanes) ||
                !GetAddress(amx, params[7], &trafficLightDirection) ||
                !GetAddress(amx, params[8], &trafficLightBehavior))
            {
                return 0;
            }

            *hasNavi = link->hasNavi ? 1 : 0;
            *toward = link->naviToward ? 1 : 0;
            *leftLanes = link->leftLanes;
            *rightLanes = link->rightLanes;
            *trafficLightDirection = link->trafficLightDirection;
            *trafficLightBehavior = link->trafficLightBehavior;
            return 1;
        }

        cell AMX_NATIVE_CALL GetLinkNavi(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 6))
                return 0;

            const Link* link = GSPPath::GetNodeLink(
                static_cast<int>(params[1]),
                static_cast<int>(params[2]));

            if (link == nullptr || !link->naviPresent)
                return 0;

            cell* x = nullptr;
            cell* y = nullptr;
            cell* dirX = nullptr;
            cell* dirY = nullptr;

            if (!GetAddress(amx, params[3], &x) ||
                !GetAddress(amx, params[4], &y) ||
                !GetAddress(amx, params[5], &dirX) ||
                !GetAddress(amx, params[6], &dirY))
            {
                return 0;
            }

            *x = FloatToCell(link->naviX);
            *y = FloatToCell(link->naviY);
            *dirX = FloatToCell(link->naviDirX);
            *dirY = FloatToCell(link->naviDirY);
            return 1;
        }

        cell AMX_NATIVE_CALL GetLastRouteExpansions(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLastExpansions();
        }

        cell AMX_NATIVE_CALL GetLastErrorCode(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLastErrorCode();
        }

        cell AMX_NATIVE_CALL GetLastErrorMessage(AMX* amx, cell* params)
        {
            if (!HasArguments(params, 2))
                return 0;

            int size = static_cast<int>(params[2]);

            if (size <= 0)
                return 0;

            cell* destination = nullptr;

            if (!GetAddress(amx, params[1], &destination))
                return 0;

            const char* message = GSPPath::GetLastErrorMessage();
            const int messageSize = static_cast<int>(std::strlen(message)) + 1;

            if (size > messageSize)
                size = messageSize;

            if (size > 1)
            {
                const cell lastAddress =
                    params[1] +
                    static_cast<cell>((size - 1) * static_cast<int>(sizeof(cell)));

                cell* lastCell = nullptr;

                if (!GetAddress(amx, lastAddress, &lastCell))
                    return 0;
            }

            return amx_SetString(destination, message, 0, 0,
                                 static_cast<size_t>(size)) == AMX_ERR_NONE
                       ? 1
                       : 0;
        }

        cell AMX_NATIVE_CALL GetLoadedAreaCount(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLoadStats().areasLoaded;
        }

        cell AMX_NATIVE_CALL GetInvalidLinkCount(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLoadStats().invalidLinkCount;
        }

        cell AMX_NATIVE_CALL GetLoadWarnings(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return GSPPath::GetLoadStats().warningCount;
        }

        cell AMX_NATIVE_CALL GetLastLoadTimeMs(AMX* amx, cell* params)
        {
            (void)amx;
            (void)params;
            return static_cast<cell>(GSPPath::GetLoadStats().loadTimeMs + 0.5);
        }
    }
}
