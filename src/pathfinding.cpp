#include "path_internal.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace GSPPath
{
    namespace Internal
    {
        namespace
        {
            bool NodeAllowed(const Node& node, int type,
                             int requiredFlags, int forbiddenFlags)
            {
                return node.type == type &&
                       (node.flags & requiredFlags) == requiredFlags &&
                       (node.flags & forbiddenFlags) == 0;
            }

            float Distance(const Node& first, const Node& second)
            {
                const float dx = first.x - second.x;
                const float dy = first.y - second.y;
                const float dz = first.z - second.z;

                return std::sqrt(dx * dx + dy * dy + dz * dz);
            }

            bool HeapBetter(float firstF, float firstG,
                            float secondF, float secondG)
            {
                if (firstF < secondF)
                    return true;

                if (firstF > secondF)
                    return false;

                // Em empate, expandir primeiro o no com maior g costuma
                // reduzir bastante o numero de expansoes.
                return firstG > secondG;
            }

            void HeapSiftUp(int index)
            {
                EngineState& state = State();

                const int node = state.heapNodes[index];
                const float f = state.heapF[index];
                const float g = state.heapG[index];

                while (index > 0)
                {
                    const int parent = (index - 1) / 2;

                    if (!HeapBetter(f, g, state.heapF[parent], state.heapG[parent]))
                        break;

                    state.heapNodes[index] = state.heapNodes[parent];
                    state.heapF[index] = state.heapF[parent];
                    state.heapG[index] = state.heapG[parent];
                    state.heapPos[state.heapNodes[index]] = index;
                    state.heapStamp[state.heapNodes[index]] = state.searchGeneration;

                    index = parent;
                }

                state.heapNodes[index] = node;
                state.heapF[index] = f;
                state.heapG[index] = g;
                state.heapPos[node] = index;
                state.heapStamp[node] = state.searchGeneration;
            }

            void HeapPush(int node, float f, float g)
            {
                EngineState& state = State();

                const int index = state.heapSize++;
                state.heapNodes[index] = node;
                state.heapF[index] = f;
                state.heapG[index] = g;
                state.heapPos[node] = index;
                state.heapStamp[node] = state.searchGeneration;
                HeapSiftUp(index);
            }

            void HeapDecrease(int node, float f, float g)
            {
                EngineState& state = State();

                const int index = state.heapPos[node];
                state.heapF[index] = f;
                state.heapG[index] = g;
                HeapSiftUp(index);
            }

            int HeapPop()
            {
                EngineState& state = State();

                const int top = state.heapNodes[0];

                state.heapStamp[top] = 0;
                state.heapPos[top] = -1;

                state.heapSize--;

                if (state.heapSize > 0)
                {
                    const int lastNode = state.heapNodes[state.heapSize];
                    const float lastF = state.heapF[state.heapSize];
                    const float lastG = state.heapG[state.heapSize];
                    int index = 0;

                    for (;;)
                    {
                        int child = index * 2 + 1;

                        if (child >= state.heapSize)
                            break;

                        if (child + 1 < state.heapSize &&
                            HeapBetter(state.heapF[child + 1], state.heapG[child + 1],
                                       state.heapF[child], state.heapG[child]))
                        {
                            child++;
                        }

                        if (!HeapBetter(state.heapF[child], state.heapG[child],
                                        lastF, lastG))
                        {
                            break;
                        }

                        state.heapNodes[index] = state.heapNodes[child];
                        state.heapF[index] = state.heapF[child];
                        state.heapG[index] = state.heapG[child];
                        state.heapPos[state.heapNodes[index]] = index;

                        index = child;
                    }

                    state.heapNodes[index] = lastNode;
                    state.heapF[index] = lastF;
                    state.heapG[index] = lastG;
                    state.heapPos[lastNode] = index;
                    state.heapStamp[lastNode] = state.searchGeneration;
                }

                return top;
            }
        }

        bool PrepareSearch()
        {
            EngineState& state = State();

            const size_t nodeCount = state.nodes.size();

            state.searchStamp.assign(nodeCount, 0);
            state.searchParent.resize(nodeCount, -1);
            state.searchG.resize(nodeCount, 0.0f);
            state.searchClosed.assign(nodeCount, 0);

            state.heapNodes.resize(nodeCount);
            state.heapF.resize(nodeCount);
            state.heapG.resize(nodeCount);
            state.heapPos.resize(nodeCount, -1);
            state.heapStamp.assign(nodeCount, 0);

            state.searchGeneration = 0;
            state.heapSize = 0;
            state.lastExpansions = 0;

            return true;
        }
    }

    int FindRoute(int startNode, int endNode, int type,
                  int requiredFlags, int forbiddenFlags,
                  int* outNodes, int maxNodes)
    {
        Internal::EngineState& state = Internal::State();

        Internal::SetLastError(ERR_NONE, "");
        state.lastExpansions = 0;

        if (!state.loaded)
        {
            Internal::SetLastError(ERR_NOT_LOADED, "path data is not loaded");
            return ERR_NOT_LOADED;
        }

        if (outNodes == nullptr || maxNodes <= 0)
        {
            Internal::SetLastError(ERR_INVALID_PARAM, "invalid output array or maxNodes");
            return ERR_INVALID_PARAM;
        }

        if (maxNodes > MAX_ROUTE)
            maxNodes = MAX_ROUTE;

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

        const int nodeCount = static_cast<int>(state.nodes.size());

        if (startNode < 0 || startNode >= nodeCount ||
            endNode < 0 || endNode >= nodeCount)
        {
            Internal::SetLastError(ERR_INVALID_NODE, "start or end node index is out of range");
            return ERR_INVALID_NODE;
        }

        const Node& start = state.nodes[startNode];
        const Node& end = state.nodes[endNode];

        if (start.type != type || end.type != type)
        {
            Internal::SetLastError(ERR_TYPE_MISMATCH,
                                   "start/end node type does not match the requested type");
            return ERR_TYPE_MISMATCH;
        }

        if (start.subtype != end.subtype)
        {
            Internal::SetLastError(ERR_NETWORK_MISMATCH,
                                   "start and end nodes belong to different networks (subtype)");
            return ERR_NETWORK_MISMATCH;
        }

        if (!Internal::NodeAllowed(start, type, requiredFlags, forbiddenFlags) ||
            !Internal::NodeAllowed(end, type, requiredFlags, forbiddenFlags))
        {
            Internal::SetLastError(ERR_NODE_FILTERED,
                                   "start or end node is excluded by the flag filters");
            return ERR_NODE_FILTERED;
        }

        if (startNode == endNode)
        {
            outNodes[0] = startNode;
            return 1;
        }

        if (state.searchStamp.size() != state.nodes.size() ||
            state.heapNodes.size() != state.nodes.size())
        {
            Internal::SetLastError(ERR_NOT_LOADED, "search buffers are not initialized");
            return ERR_NOT_LOADED;
        }

        uint32_t generation = state.searchGeneration + 1;

        if (generation == 0)
        {
            std::fill(state.searchStamp.begin(), state.searchStamp.end(), 0);
            std::fill(state.heapStamp.begin(), state.heapStamp.end(), 0);
            generation = 1;
        }

        state.searchGeneration = generation;
        state.heapSize = 0;

        state.searchStamp[startNode] = generation;
        state.searchParent[startNode] = -1;
        state.searchG[startNode] = 0.0f;
        state.searchClosed[startNode] = 0;

        Internal::HeapPush(startNode, Internal::Distance(start, end), 0.0f);

        const int startSubtype = start.subtype;
        int expansions = 0;
        bool found = false;

        while (state.heapSize > 0)
        {
            const int current = Internal::HeapPop();

            if (current == endNode)
            {
                found = true;
                break;
            }

            if (state.searchClosed[current] != 0)
                continue;

            if (expansions >= MAX_EXPANSIONS)
            {
                Internal::SetLastError(ERR_EXPANSION_LIMIT,
                                       "A* expansion limit reached");
                return ERR_EXPANSION_LIMIT;
            }

            state.searchClosed[current] = 1;

            expansions++;
            state.lastExpansions = expansions;

            const Node& currentNode = state.nodes[current];

            const int first = currentNode.linkStart;
            const int last = currentNode.linkStart + currentNode.linkCount;

            for (int index = first; index < last; index++)
            {
                const int next = state.links[index].target;

                if (next < 0)
                    continue;

                const Node& nextNode = state.nodes[next];

                if (nextNode.type != type || nextNode.subtype != startSubtype)
                    continue;

                if (!Internal::NodeAllowed(nextNode, type,
                                           requiredFlags, forbiddenFlags))
                {
                    continue;
                }

                if (state.searchStamp[next] == generation &&
                    state.searchClosed[next] != 0)
                {
                    continue;
                }

                const float nextG =
                    state.searchG[current] + Internal::Distance(currentNode, nextNode);

                if (state.searchStamp[next] == generation &&
                    nextG >= state.searchG[next])
                {
                    continue;
                }

                state.searchStamp[next] = generation;
                state.searchParent[next] = current;
                state.searchClosed[next] = 0;
                state.searchG[next] = nextG;

                const float f = nextG + Internal::Distance(nextNode, end);

                if (state.heapStamp[next] == generation)
                    Internal::HeapDecrease(next, f, nextG);
                else
                    Internal::HeapPush(next, f, nextG);
            }
        }

        if (!found)
        {
            Internal::SetLastError(ERR_NO_PATH, "no path between the requested nodes");
            return ERR_NO_PATH;
        }

        int count = 0;

        for (int node = endNode; node != -1; node = state.searchParent[node])
        {
            count++;

            if (count > maxNodes || count > MAX_ROUTE)
            {
                Internal::SetLastError(ERR_ROUTE_TOO_LONG,
                                       "route exceeds maxNodes or MAX_ROUTE");
                return ERR_ROUTE_TOO_LONG;
            }
        }

        int index = count;

        for (int node = endNode; node != -1; node = state.searchParent[node])
            outNodes[--index] = node;

        return count;
    }
}
