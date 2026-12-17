#include "path_internal.h"

#include <cmath>
#include <cfloat>

namespace GSPPath
{
    namespace Internal
    {
        namespace
        {
            int CellCoord(float value)
            {
                const float raw = (value - WORLD_MIN) / CELL_SIZE;
                int cell = static_cast<int>(std::floor(raw));

                if (cell < 0)
                    cell = 0;
                else if (cell >= GRID_SIZE)
                    cell = GRID_SIZE - 1;

                return cell;
            }

            int CellIndex(float x, float y)
            {
                return CellCoord(y) * GRID_SIZE + CellCoord(x);
            }
        }

        bool BuildGrid()
        {
            EngineState& state = State();

            const int cellCount = GRID_SIZE * GRID_SIZE;

            state.gridStart.assign(cellCount + 1, 0);
            state.gridFill.assign(cellCount, 0);
            state.gridNodes.resize(state.nodes.size());

            for (const Node& node : state.nodes)
            {
                const int cell = CellIndex(node.x, node.y);
                state.gridStart[cell + 1]++;
            }

            for (int cell = 1; cell <= cellCount; cell++)
                state.gridStart[cell] += state.gridStart[cell - 1];

            for (int node = 0; node < static_cast<int>(state.nodes.size()); node++)
            {
                const int cell = CellIndex(state.nodes[node].x, state.nodes[node].y);
                const int destination =
                    state.gridStart[cell] + state.gridFill[cell]++;

                state.gridNodes[destination] = node;
            }

            return true;
        }
    }

    int FindNearestNode(float x, float y, float z, float maxDistance,
                        int type, int requiredFlags, int forbiddenFlags,
                        int subtype)
    {
        Internal::EngineState& state = Internal::State();

        Internal::SetLastError(ERR_NONE, "");

        if (!state.loaded)
        {
            Internal::SetLastError(ERR_NOT_LOADED, "path data is not loaded");
            return ERR_NOT_LOADED;
        }

        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
            !std::isfinite(maxDistance) || maxDistance < 0.0f)
        {
            Internal::SetLastError(ERR_INVALID_PARAM, "invalid coordinates or maxDistance");
            return ERR_INVALID_PARAM;
        }

        if (type != TYPE_VEHICLE && type != TYPE_PED)
        {
            Internal::SetLastError(ERR_INVALID_TYPE, "type must be TYPE_VEHICLE or TYPE_PED");
            return ERR_INVALID_TYPE;
        }

        if (requiredFlags < 0 || forbiddenFlags < 0)
        {
            Internal::SetLastError(ERR_INVALID_FLAGS, "flag masks must not be negative");
            return ERR_INVALID_FLAGS;
        }

        if (subtype < -1)
        {
            Internal::SetLastError(ERR_INVALID_PARAM, "subtype must be -1 or a network id >= 0");
            return ERR_INVALID_PARAM;
        }

        const int cellCount = GRID_SIZE * GRID_SIZE;

        if (static_cast<int>(state.gridStart.size()) != cellCount + 1 ||
            state.gridNodes.size() != state.nodes.size())
        {
            Internal::SetLastError(ERR_NOT_LOADED, "spatial grid is not initialized");
            return ERR_NOT_LOADED;
        }

        const int centerX = Internal::CellCoord(x);
        const int centerY = Internal::CellCoord(y);

        int maxRadius = 0;

        if (maxDistance > 0.0f)
        {
            const double cells = std::ceil(static_cast<double>(maxDistance) / CELL_SIZE);

            if (cells >= GRID_SIZE - 1)
                maxRadius = GRID_SIZE - 1;
            else
                maxRadius = static_cast<int>(cells);
        }

        const double maxDistanceSquared =
            static_cast<double>(maxDistance) * static_cast<double>(maxDistance);

        int bestNode = -1;
        double bestDistanceSquared = DBL_MAX;

        for (int radius = 0; radius <= maxRadius; radius++)
        {
            if (bestNode >= 0 && radius > 0)
            {
                const double limit =
                    static_cast<double>(radius - 1) * static_cast<double>(CELL_SIZE);

                if (bestDistanceSquared <= limit * limit)
                    break;
            }

            for (int offsetY = -radius; offsetY <= radius; offsetY++)
            {
                const int cellY = centerY + offsetY;

                if (cellY < 0 || cellY >= GRID_SIZE)
                    continue;

                for (int offsetX = -radius; offsetX <= radius; offsetX++)
                {
                    if (radius > 0 &&
                        offsetX != -radius && offsetX != radius &&
                        offsetY != -radius && offsetY != radius)
                    {
                        continue;
                    }

                    const int cellX = centerX + offsetX;

                    if (cellX < 0 || cellX >= GRID_SIZE)
                        continue;

                    const int cell = cellY * GRID_SIZE + cellX;
                    const int first = state.gridStart[cell];
                    const int last = state.gridStart[cell + 1];

                    for (int index = first; index < last; index++)
                    {
                        const int candidateIndex = state.gridNodes[index];
                        const Node& candidate = state.nodes[candidateIndex];

                        if (candidate.type != type)
                            continue;

                        if ((candidate.flags & requiredFlags) != requiredFlags)
                            continue;

                        if ((candidate.flags & forbiddenFlags) != 0)
                            continue;

                        if (subtype >= 0 && candidate.subtype != subtype)
                            continue;

                        const double dx = static_cast<double>(candidate.x) - x;
                        const double dy = static_cast<double>(candidate.y) - y;
                        const double dz = static_cast<double>(candidate.z) - z;
                        const double distanceSquared = dx * dx + dy * dy + dz * dz;

                        if (distanceSquared > maxDistanceSquared)
                            continue;

                        if (bestNode < 0 || distanceSquared < bestDistanceSquared)
                        {
                            bestNode = candidateIndex;
                            bestDistanceSquared = distanceSquared;
                        }
                    }
                }
            }

            if (bestNode >= 0 && bestDistanceSquared == 0.0)
                break;
        }

        if (bestNode < 0)
        {
            Internal::SetLastError(ERR_NOT_FOUND, "no matching node within maxDistance");
            return ERR_NOT_FOUND;
        }

        return bestNode;
    }
}
