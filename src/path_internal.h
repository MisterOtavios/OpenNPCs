#pragma once

#include "path_engine.h"

#include <array>
#include <cstdint>
#include <vector>

namespace GSPPath
{
    namespace Internal
    {
        struct EngineState
        {
            std::vector<Node> nodes;
            std::vector<Link> links;
            std::array<Area, MAX_AREAS> areas{};

            // Grid espacial (counting sort).
            std::vector<int> gridStart; // GRID_SIZE * GRID_SIZE + 1
            std::vector<int> gridFill;  // GRID_SIZE * GRID_SIZE
            std::vector<int> gridNodes; // nodes.size()

            // Estado reutilizavel do A*.
            std::vector<uint32_t> searchStamp;
            std::vector<int32_t> searchParent;
            std::vector<float> searchG;
            std::vector<uint8_t> searchClosed;

            std::vector<int32_t> heapNodes;
            std::vector<float> heapF;
            std::vector<float> heapG;
            std::vector<int32_t> heapPos;
            std::vector<uint32_t> heapStamp;

            uint32_t searchGeneration = 0;
            int heapSize = 0;
            int lastExpansions = 0;

            bool loaded = false;

            LoadStats stats;
            int lastErrorCode = ERR_NONE;
            char lastErrorMessage[512] = {0};
            char dataDirectory[520] = {0};

            LogCallback logger = nullptr;
        };

        EngineState& State();

        void Log(const char* format, ...);
        void SetLastError(int code, const char* message);

        // path_loader.cpp
        bool ResolveDataDirectory(char* outDirectory, size_t outSize);
        bool LoadAreas(const char* dataDirectory);
        void ResolveLinks();

        // path_grid.cpp
        bool BuildGrid();

        // pathfinding.cpp
        bool PrepareSearch();

        // path_engine.cpp
        void ReleaseData();
    }
}
