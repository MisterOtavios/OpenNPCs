#include "path_internal.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <exception>
#include <new>

namespace GSPPath
{
    namespace Internal
    {
        EngineState& State()
        {
            static EngineState state;
            return state;
        }

        void Log(const char* format, ...)
        {
            EngineState& state = State();

            if (state.logger == nullptr)
                return;

            char message[1024];

            va_list args;
            va_start(args, format);
            std::vsnprintf(message, sizeof message, format, args);
            va_end(args);

            message[sizeof message - 1] = '\0';
            state.logger(message);
        }

        void SetLastError(int code, const char* message)
        {
            EngineState& state = State();

            state.lastErrorCode = code;

            if (message == nullptr)
            {
                state.lastErrorMessage[0] = '\0';
                return;
            }

            std::snprintf(state.lastErrorMessage, sizeof state.lastErrorMessage,
                          "%s", message);
        }

        void ReleaseData()
        {
            EngineState& state = State();

            std::vector<Node>().swap(state.nodes);
            std::vector<Link>().swap(state.links);

            for (Area& area : state.areas)
                area = Area{};

            std::vector<int>().swap(state.gridStart);
            std::vector<int>().swap(state.gridFill);
            std::vector<int>().swap(state.gridNodes);

            std::vector<uint32_t>().swap(state.searchStamp);
            std::vector<int32_t>().swap(state.searchParent);
            std::vector<float>().swap(state.searchG);
            std::vector<uint8_t>().swap(state.searchClosed);

            std::vector<int32_t>().swap(state.heapNodes);
            std::vector<float>().swap(state.heapF);
            std::vector<float>().swap(state.heapG);
            std::vector<int32_t>().swap(state.heapPos);
            std::vector<uint32_t>().swap(state.heapStamp);

            state.searchGeneration = 0;
            state.heapSize = 0;
            state.lastExpansions = 0;
            state.loaded = false;
        }
    }

    void SetLogCallback(LogCallback callback)
    {
        Internal::State().logger = callback;
    }

    bool LoadAll()
    {
        Internal::EngineState& state = Internal::State();

        if (state.loaded)
        {
            Internal::Log("[GSP Path] Data is already loaded; call GSPPath_Clear() before reloading.");
            Internal::SetLastError(ERR_NONE, "");
            return true;
        }

        Internal::ReleaseData();

        state.stats = LoadStats{};
        state.dataDirectory[0] = '\0';
        Internal::SetLastError(ERR_NONE, "");

        const auto started = std::chrono::steady_clock::now();

        auto finishFailure = [&state, &started](const char* message) -> bool
        {
            char reason[512];
            std::snprintf(reason, sizeof reason, "%s",
                          message != nullptr && message[0] != '\0'
                              ? message
                              : "unknown load error");

            const auto finished = std::chrono::steady_clock::now();
            state.stats.loadTimeMs =
                std::chrono::duration<double, std::milli>(finished - started).count();

            Internal::ReleaseData();
            Internal::SetLastError(ERR_LOAD_FAILED, reason);

            Internal::Log(
                "[GSP Path] Load failed: %s (%d files found, %d loaded, %d failed, %.1f ms)",
                reason,
                state.stats.filesFound,
                state.stats.filesLoaded,
                state.stats.filesFailed,
                state.stats.loadTimeMs);

            return false;
        };

        char directory[sizeof state.dataDirectory] = {0};

        if (!Internal::ResolveDataDirectory(directory, sizeof directory))
        {
            return finishFailure(state.lastErrorMessage[0] != '\0'
                                     ? state.lastErrorMessage
                                     : "GSPPATH data directory not found");
        }

        std::snprintf(state.dataDirectory, sizeof state.dataDirectory, "%s", directory);

        try
        {
            state.nodes.reserve(MAX_NODES);
            state.links.reserve(MAX_LINKS);

            if (!Internal::LoadAreas(directory))
            {
                return finishFailure(state.lastErrorMessage[0] != '\0'
                                         ? state.lastErrorMessage
                                         : "could not load any GSPPATH area");
            }

            if (state.nodes.empty())
            {
                return finishFailure(state.lastErrorMessage[0] != '\0'
                                         ? state.lastErrorMessage
                                         : "GSPPATH files contain no nodes");
            }

            Internal::ResolveLinks();

            if (!Internal::BuildGrid())
                return finishFailure("could not build spatial grid");

            if (!Internal::PrepareSearch())
                return finishFailure("could not initialize pathfinding buffers");

            state.stats.nodeCount = static_cast<int>(state.nodes.size());
            state.stats.linkCount = static_cast<int>(state.links.size());

            state.loaded = true;

            const auto finished = std::chrono::steady_clock::now();
            state.stats.loadTimeMs =
                std::chrono::duration<double, std::milli>(finished - started).count();

            Internal::Log(
                "[GSP Path] Loaded %d areas, %d nodes (%d vehicle, %d ped), %d links "
                "(%d invalid), %d warnings in %.1f ms",
                state.stats.areasLoaded,
                state.stats.nodeCount,
                state.stats.vehicleCount,
                state.stats.pedCount,
                state.stats.linkCount,
                state.stats.invalidLinkCount,
                state.stats.warningCount,
                state.stats.loadTimeMs);

            Internal::SetLastError(ERR_NONE, "");
            return true;
        }
        catch (const std::bad_alloc&)
        {
            return finishFailure("out of memory while loading path data");
        }
        catch (const std::exception& exception)
        {
            return finishFailure(exception.what());
        }
        catch (...)
        {
            return finishFailure("unexpected error while loading path data");
        }
    }

    void Clear()
    {
        Internal::EngineState& state = Internal::State();

        Internal::ReleaseData();

        state.stats = LoadStats{};
        state.dataDirectory[0] = '\0';
        Internal::SetLastError(ERR_NONE, "");
    }

    bool IsLoaded()
    {
        return Internal::State().loaded;
    }

    int GetNodeCount()
    {
        return static_cast<int>(Internal::State().nodes.size());
    }

    int GetLinkCount()
    {
        return static_cast<int>(Internal::State().links.size());
    }

    int GetNodeCountByType(int type)
    {
        Internal::EngineState& state = Internal::State();

        if (!state.loaded || (type != TYPE_VEHICLE && type != TYPE_PED))
            return 0;

        return type == TYPE_VEHICLE ? state.stats.vehicleCount : state.stats.pedCount;
    }

    const Node* GetNode(int nodeIndex)
    {
        Internal::EngineState& state = Internal::State();

        if (nodeIndex < 0 || nodeIndex >= static_cast<int>(state.nodes.size()))
            return nullptr;

        return &state.nodes[nodeIndex];
    }

    const Area* GetArea(int areaId)
    {
        Internal::EngineState& state = Internal::State();

        if (areaId < 0 || areaId >= MAX_AREAS)
            return nullptr;

        return &state.areas[areaId];
    }

    bool GetNodePosition(int nodeIndex, float& x, float& y, float& z)
    {
        const Node* node = GetNode(nodeIndex);

        if (node == nullptr)
            return false;

        x = node->x;
        y = node->y;
        z = node->z;
        return true;
    }

    int GetNodeLinkCount(int nodeIndex)
    {
        const Node* node = GetNode(nodeIndex);
        return node != nullptr ? node->linkCount : 0;
    }

    const Link* GetNodeLink(int nodeIndex, int slot)
    {
        const Node* node = GetNode(nodeIndex);

        if (node == nullptr || slot < 0 || slot >= node->linkCount)
            return nullptr;

        return &Internal::State().links[node->linkStart + slot];
    }

    int GetNodeLinkTarget(int nodeIndex, int slot)
    {
        const Link* link = GetNodeLink(nodeIndex, slot);
        return link != nullptr ? link->target : -1;
    }

    int GetLastExpansions()
    {
        return Internal::State().lastExpansions;
    }

    int GetLastErrorCode()
    {
        return Internal::State().lastErrorCode;
    }

    const char* GetLastErrorMessage()
    {
        return Internal::State().lastErrorMessage;
    }

    const LoadStats& GetLoadStats()
    {
        return Internal::State().stats;
    }

    const char* GetDataDirectory()
    {
        return Internal::State().dataDirectory;
    }
}
