#include "path_internal.h"

#include <cctype>
#include <cerrno>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace GSPPath
{
    namespace Internal
    {
        namespace
        {
            constexpr int MAX_LINE_TOKENS = 32;

            bool ParseInt(const char* text, int& result)
            {
                if (text == nullptr || *text == '\0')
                    return false;

                const char* p = text;
                bool negative = false;

                if (*p == '+' || *p == '-')
                {
                    negative = (*p == '-');
                    p++;
                }

                if (*p == '\0')
                    return false;

                long long value = 0;

                while (*p != '\0')
                {
                    if (*p < '0' || *p > '9')
                        return false;

                    value = value * 10 + (*p - '0');

                    if (value > static_cast<long long>(INT_MAX) + 1)
                        return false;

                    p++;
                }

                if (negative)
                    value = -value;

                if (value < INT_MIN || value > INT_MAX)
                    return false;

                result = static_cast<int>(value);
                return true;
            }

            bool ParseFloat(const char* text, float& result)
            {
                if (text == nullptr || *text == '\0')
                    return false;

                const char* p = text;
                bool negative = false;

                if (*p == '+' || *p == '-')
                {
                    negative = (*p == '-');
                    p++;
                }

                if (*p < '0' || *p > '9')
                    return false;

                double value = 0.0;

                while (*p >= '0' && *p <= '9')
                {
                    value = value * 10.0 + (*p - '0');
                    p++;
                }

                if (*p == '.')
                {
                    p++;
                    double scale = 0.1;

                    if (*p < '0' || *p > '9')
                        return false;

                    while (*p >= '0' && *p <= '9')
                    {
                        value += (*p - '0') * scale;
                        scale *= 0.1;
                        p++;
                    }
                }

                if (*p == 'e' || *p == 'E')
                {
                    p++;
                    bool exponentNegative = false;

                    if (*p == '+' || *p == '-')
                    {
                        exponentNegative = (*p == '-');
                        p++;
                    }

                    if (*p < '0' || *p > '9')
                        return false;

                    int exponent = 0;

                    while (*p >= '0' && *p <= '9')
                    {
                        if (exponent < 1000)
                            exponent = exponent * 10 + (*p - '0');

                        p++;
                    }

                    if (exponentNegative)
                        exponent = -exponent;

                    value *= std::pow(10.0, exponent);
                }

                if (*p != '\0')
                    return false;

                if (!std::isfinite(value) || std::fabs(value) > FLT_MAX)
                    return false;

                result = static_cast<float>(negative ? -value : value);
                return true;
            }

            // Substitui separadores por '\0' e devolve os ponteiros dos tokens.
            // Retorna -1 quando a linha tem mais tokens que o limite.
            int Tokenize(char* line, const char* tokens[], int maxTokens)
            {
                int count = 0;
                char* p = line;

                while (*p != '\0')
                {
                    while (*p != '\0' && std::isspace(static_cast<unsigned char>(*p)))
                        p++;

                    if (*p == '\0')
                        break;

                    if (count >= maxTokens)
                        return -1;

                    tokens[count++] = p;

                    while (*p != '\0' && !std::isspace(static_cast<unsigned char>(*p)))
                        p++;

                    if (*p != '\0')
                        *p++ = '\0';
                }

                return count;
            }

            void FormatError(char* buffer, size_t size, int line,
                             const char* format, ...)
            {
                int written = 0;

                if (line > 0)
                {
                    written = std::snprintf(buffer, size, "line %d: ", line);
                    if (written < 0 || static_cast<size_t>(written) >= size)
                        written = 0;
                }

                va_list args;
                va_start(args, format);
                std::vsnprintf(buffer + written, size - static_cast<size_t>(written),
                               format, args);
                va_end(args);
            }

            std::string NormalizeDirectory(const char* directory)
            {
                std::string value = directory != nullptr ? directory : "";

                while (!value.empty() &&
                       (value.back() == '\\' || value.back() == '/'))
                {
                    value.pop_back();
                }

                value.push_back('/');
                return value;
            }

            bool HasNodeFile(const std::string& directory)
            {
                for (int area = 0; area < MAX_AREAS; area++)
                {
                    const std::string filename =
                        directory + "nodes" + std::to_string(area) + ".txt";

                    std::FILE* file = std::fopen(filename.c_str(), "rb");

                    if (file != nullptr)
                    {
                        std::fclose(file);
                        return true;
                    }
                }

                return false;
            }

            std::string GetExecutableDirectory()
            {
#if defined(_WIN32)
                char path[MAX_PATH] = {0};

                if (GetModuleFileNameA(nullptr, path, MAX_PATH) == 0)
                    return std::string();

                char* slash = std::strrchr(path, '\\');

                if (slash == nullptr)
                    slash = std::strrchr(path, '/');

                if (slash != nullptr)
                    *slash = '\0';

                return std::string(path);
#else
                return std::string();
#endif
            }

            bool LoadAreaFile(int areaId, const char* path, std::ifstream& file)
            {
                EngineState& state = State();

                const int nodeBase = static_cast<int>(state.nodes.size());
                const int linkBase = static_cast<int>(state.links.size());

                int localNodeCount = 0;
                int localVehicleCount = 0;
                int localPedCount = 0;

                int currentNode = -1;

                bool headerFound = false;
                bool areaRecordFound = false;
                bool bomChecked = false;
                bool missingAreaWarned = false;
                bool extraNodeFieldsWarned = false;
                bool extraLinkFieldsWarned = false;
                bool hasNaviWithoutCoordsWarned = false;

                int declaredVehicle = -1;
                int declaredPed = -1;

                char error[256] = {0};
                int errorLine = 0;

                std::string line;
                line.reserve(256);

                int lineNumber = 0;

                while (std::getline(file, line))
                {
                    lineNumber++;

                    if (!bomChecked && !line.empty())
                    {
                        bomChecked = true;

                        if (line.size() >= 3 &&
                            static_cast<unsigned char>(line[0]) == 0xEF &&
                            static_cast<unsigned char>(line[1]) == 0xBB &&
                            static_cast<unsigned char>(line[2]) == 0xBF)
                        {
                            line.erase(0, 3);
                        }
                    }

                    if (line.empty())
                        continue;

                    char* mutableLine = &line[0];
                    const char* tokens[MAX_LINE_TOKENS];
                    const int tokenCount = Tokenize(mutableLine, tokens, MAX_LINE_TOKENS);

                    if (tokenCount == 0)
                        continue;

                    if (tokenCount < 0)
                    {
                        FormatError(error, sizeof error, lineNumber,
                                    "too many fields on line");
                        errorLine = lineNumber;
                        break;
                    }

                    if (!headerFound)
                    {
                        int version = 0;

                        if (tokenCount != 2 ||
                            std::strcmp(tokens[0], "GSPPATH") != 0 ||
                            !ParseInt(tokens[1], version) ||
                            version != PATH_FORMAT_VERSION)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "invalid GSPPATH header (expected \"GSPPATH %d\")",
                                        PATH_FORMAT_VERSION);
                            errorLine = lineNumber;
                            break;
                        }

                        headerFound = true;
                        continue;
                    }

                    // Comentarios sao tolerados pelo loader, mas nao fazem
                    // parte dos dados gerados pelo conversor.
                    if (tokens[0][0] == '#' || tokens[0][0] == ';')
                        continue;

                    if (std::strcmp(tokens[0], "AREA") == 0)
                    {
                        int recordArea = 0;
                        int recordVehicle = 0;
                        int recordPed = 0;

                        if (tokenCount < 4 ||
                            !ParseInt(tokens[1], recordArea) ||
                            !ParseInt(tokens[2], recordVehicle) ||
                            !ParseInt(tokens[3], recordPed))
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "invalid AREA record (expected \"AREA id vehicles peds\")");
                            errorLine = lineNumber;
                            break;
                        }

                        if (recordArea != areaId)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "AREA id %d does not match file area %d",
                                        recordArea, areaId);
                            errorLine = lineNumber;
                            break;
                        }

                        if (recordVehicle < 0 || recordPed < 0)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "negative node count in AREA record");
                            errorLine = lineNumber;
                            break;
                        }

                        if (areaRecordFound)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "duplicate AREA record");
                            errorLine = lineNumber;
                            break;
                        }

                        declaredVehicle = recordVehicle;
                        declaredPed = recordPed;
                        areaRecordFound = true;

                        if (tokenCount > 4)
                        {
                            state.stats.warningCount++;
                            Log("[GSP Path] Warning: %s:%d: extra fields in AREA record ignored",
                                path, lineNumber);
                        }

                        continue;
                    }

                    if (std::strcmp(tokens[0], "NODE") == 0)
                    {
                        if (tokenCount < 13)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "NODE record has %d fields, expected at least 13",
                                        tokenCount);
                            errorLine = lineNumber;
                            break;
                        }

                        int recordArea = 0;
                        int nodeId = 0;
                        float x = 0.0f;
                        float y = 0.0f;
                        float z = 0.0f;
                        int type = 0;
                        int subtype = 0;
                        int flags = 0;
                        float width = 0.0f;
                        int traffic = 0;
                        int declaredLinks = 0;
                        int flagsRaw = 0;

                        if (!ParseInt(tokens[1], recordArea) ||
                            !ParseInt(tokens[2], nodeId) ||
                            !ParseFloat(tokens[3], x) ||
                            !ParseFloat(tokens[4], y) ||
                            !ParseFloat(tokens[5], z) ||
                            !ParseInt(tokens[6], type) ||
                            !ParseInt(tokens[7], subtype) ||
                            !ParseInt(tokens[8], flags) ||
                            !ParseFloat(tokens[9], width) ||
                            !ParseInt(tokens[10], traffic) ||
                            !ParseInt(tokens[11], declaredLinks) ||
                            !ParseInt(tokens[12], flagsRaw))
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "malformed NODE record");
                            errorLine = lineNumber;
                            break;
                        }

                        if (recordArea != areaId)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "NODE area %d does not match file area %d",
                                        recordArea, areaId);
                            errorLine = lineNumber;
                            break;
                        }

                        if (nodeId != localNodeCount)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "NODE id %d is not sequential (expected %d)",
                                        nodeId, localNodeCount);
                            errorLine = lineNumber;
                            break;
                        }

                        if (type != TYPE_VEHICLE && type != TYPE_PED)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "NODE %d has invalid type %d", nodeId, type);
                            errorLine = lineNumber;
                            break;
                        }

                        if (subtype < 0 || flags < 0 || traffic < 0 || declaredLinks < 0)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "NODE %d has negative type/subtype/flags/traffic/link count",
                                        nodeId);
                            errorLine = lineNumber;
                            break;
                        }

                        if (static_cast<int>(state.nodes.size()) >= MAX_NODES)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "MAX_NODES (%d) exceeded", MAX_NODES);
                            errorLine = lineNumber;
                            break;
                        }

                        if (!areaRecordFound && !missingAreaWarned)
                        {
                            missingAreaWarned = true;
                            state.stats.warningCount++;
                            Log("[GSP Path] Warning: %s: AREA record missing, using NODE data only",
                                path);
                        }

                        Node node;
                        node.x = x;
                        node.y = y;
                        node.z = z;
                        node.width = width;

                        node.type = type;
                        node.subtype = subtype;
                        node.flags = flags;
                        node.flagsRaw = flagsRaw;

                        node.traffic = traffic;
                        node.linkStart = static_cast<int>(state.links.size());
                        node.linkCount = 0;
                        node.declaredLinkCount = declaredLinks;

                        node.area = areaId;
                        node.localId = localNodeCount;

                        state.nodes.push_back(node);

                        currentNode = static_cast<int>(state.nodes.size()) - 1;
                        localNodeCount++;

                        if (type == TYPE_VEHICLE)
                            localVehicleCount++;
                        else
                            localPedCount++;

                        if (tokenCount > 13 && !extraNodeFieldsWarned)
                        {
                            extraNodeFieldsWarned = true;
                            state.stats.warningCount++;
                            Log("[GSP Path] Warning: %s:%d: extra NODE fields ignored",
                                path, lineNumber);
                        }

                        continue;
                    }

                    if (std::strcmp(tokens[0], "LINK") == 0)
                    {
                        if (currentNode < nodeBase)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "LINK record before any NODE record");
                            errorLine = lineNumber;
                            break;
                        }

                        if (tokenCount != 10 && tokenCount < 14)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "LINK record has %d fields (expected 10 or 14)",
                                        tokenCount);
                            errorLine = lineNumber;
                            break;
                        }

                        int targetArea = 0;
                        int targetNode = 0;
                        float length = 0.0f;
                        int hasNavi = 0;
                        int toward = 0;
                        int leftLanes = 0;
                        int rightLanes = 0;
                        int trafficLightDirection = 0;
                        int trafficLightBehavior = 0;

                        if (!ParseInt(tokens[1], targetArea) ||
                            !ParseInt(tokens[2], targetNode) ||
                            !ParseFloat(tokens[3], length) ||
                            !ParseInt(tokens[4], hasNavi) ||
                            !ParseInt(tokens[5], toward) ||
                            !ParseInt(tokens[6], leftLanes) ||
                            !ParseInt(tokens[7], rightLanes) ||
                            !ParseInt(tokens[8], trafficLightDirection) ||
                            !ParseInt(tokens[9], trafficLightBehavior))
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "malformed LINK record");
                            errorLine = lineNumber;
                            break;
                        }

                        Link link;
                        link.source = currentNode;
                        link.targetArea = targetArea;
                        link.targetNode = targetNode;
                        link.target = -1;
                        link.length = length;

                        link.hasNavi = hasNavi != 0;
                        link.naviToward = toward != 0;
                        link.naviPresent = tokenCount >= 14;

                        link.leftLanes = leftLanes;
                        link.rightLanes = rightLanes;
                        link.trafficLightDirection = trafficLightDirection;
                        link.trafficLightBehavior = trafficLightBehavior;

                        if (tokenCount >= 14)
                        {
                            if (!ParseFloat(tokens[10], link.naviX) ||
                                !ParseFloat(tokens[11], link.naviY) ||
                                !ParseFloat(tokens[12], link.naviDirX) ||
                                !ParseFloat(tokens[13], link.naviDirY))
                            {
                                FormatError(error, sizeof error, lineNumber,
                                            "malformed LINK navigation data");
                                errorLine = lineNumber;
                                break;
                            }

                            if (tokenCount > 14 && !extraLinkFieldsWarned)
                            {
                                extraLinkFieldsWarned = true;
                                state.stats.warningCount++;
                                Log("[GSP Path] Warning: %s:%d: extra LINK fields ignored",
                                    path, lineNumber);
                            }
                        }
                        else if (link.hasNavi && !hasNaviWithoutCoordsWarned)
                        {
                            hasNaviWithoutCoordsWarned = true;
                            state.stats.warningCount++;
                            Log("[GSP Path] Warning: %s:%d: LINK hasNavi=1 without navigation coordinates",
                                path, lineNumber);
                        }

                        if (link.hasNavi && (hasNavi < 0 || hasNavi > 1))
                        {
                            state.stats.warningCount++;
                        }

                        if (link.naviToward && (toward < 0 || toward > 1))
                        {
                            state.stats.warningCount++;
                        }

                        if (targetArea < 0 || targetArea >= MAX_AREAS)
                        {
                            state.stats.warningCount++;
                        }

                        if (targetNode < 0)
                        {
                            state.stats.warningCount++;
                        }

                        if (length < 0.0f)
                        {
                            state.stats.warningCount++;
                        }

                        if (static_cast<int>(state.links.size()) >= MAX_LINKS)
                        {
                            FormatError(error, sizeof error, lineNumber,
                                        "MAX_LINKS (%d) exceeded", MAX_LINKS);
                            errorLine = lineNumber;
                            break;
                        }

                        state.links.push_back(link);
                        state.nodes[currentNode].linkCount++;

                        continue;
                    }

                    FormatError(error, sizeof error, lineNumber,
                                "unknown record type \"%s\"", tokens[0]);
                    errorLine = lineNumber;
                    break;
                }

                if (!headerFound && error[0] == '\0')
                {
                    FormatError(error, sizeof error, 0,
                                "GSPPATH header not found");
                }

                if (error[0] != '\0')
                {
                    state.nodes.resize(nodeBase);
                    state.links.resize(linkBase);

                    Area& area = state.areas[areaId];
                    area = Area{};
                    area.fileFound = true;

                    Log("[GSP Path] Error in area %d (%s, %s): %s",
                        areaId, path,
                        errorLine > 0 ? std::to_string(errorLine).c_str() : "no line",
                        error);

                    SetLastError(ERR_LOAD_FAILED, error);
                    return false;
                }

                if (areaRecordFound)
                {
                    if (declaredVehicle != localVehicleCount ||
                        declaredPed != localPedCount)
                    {
                        state.stats.warningCount++;
                        Log("[GSP Path] Warning: area %d AREA counts (%d vehicles, %d peds) "
                            "differ from parsed data (%d vehicles, %d peds)",
                            areaId, declaredVehicle, declaredPed,
                            localVehicleCount, localPedCount);
                    }
                }

                int linkCountMismatches = 0;

                for (int node = nodeBase; node < static_cast<int>(state.nodes.size()); node++)
                {
                    if (state.nodes[node].declaredLinkCount != state.nodes[node].linkCount)
                        linkCountMismatches++;
                }

                if (linkCountMismatches > 0)
                {
                    state.stats.warningCount++;
                    Log("[GSP Path] Warning: area %d has %d NODE records whose declared qtdLinks "
                        "does not match the parsed LINK lines",
                        areaId, linkCountMismatches);
                }

                Area& area = state.areas[areaId];
                area.base = nodeBase;
                area.count = localNodeCount;
                area.vehicleCount = localVehicleCount;
                area.pedCount = localPedCount;
                area.declaredVehicleCount = declaredVehicle;
                area.declaredPedCount = declaredPed;
                area.loaded = true;
                area.fileFound = true;

                return true;
            }
        }

        bool ResolveDataDirectory(char* outDirectory, size_t outSize)
        {
            if (outDirectory == nullptr || outSize == 0)
                return false;

            outDirectory[0] = '\0';

            const char* environment = std::getenv("GSP_PATH_DATA_DIR");

            if (environment != nullptr && environment[0] != '\0')
            {
                const std::string directory = NormalizeDirectory(environment);

                if (!HasNodeFile(directory))
                {
                    Log("[GSP Path] GSP_PATH_DATA_DIR=\"%s\" does not contain any nodesN.txt file",
                        directory.c_str());
                    SetLastError(ERR_LOAD_FAILED,
                                 "GSP_PATH_DATA_DIR does not contain any nodesN.txt file");
                    return false;
                }

                if (directory.size() + 1 > outSize)
                    return false;

                std::snprintf(outDirectory, outSize, "%s", directory.c_str());
                return true;
            }

            std::vector<std::string> candidates;
            candidates.push_back("scriptfiles/path_data");
            candidates.push_back("path_data");

            const std::string executableDirectory = GetExecutableDirectory();

            if (!executableDirectory.empty())
            {
                candidates.push_back(executableDirectory + "/scriptfiles/path_data");
                candidates.push_back(executableDirectory + "/path_data");
            }

            std::vector<std::string> tried;

            for (const std::string& candidate : candidates)
            {
                const std::string directory = NormalizeDirectory(candidate.c_str());

                bool duplicate = false;

                for (const std::string& previous : tried)
                {
                    if (previous == directory)
                    {
                        duplicate = true;
                        break;
                    }
                }

                if (duplicate)
                    continue;

                tried.push_back(directory);

                if (!HasNodeFile(directory))
                    continue;

                if (directory.size() + 1 > outSize)
                    return false;

                std::snprintf(outDirectory, outSize, "%s", directory.c_str());

                if (directory != "scriptfiles/path_data/")
                {
                    Log("[GSP Path] Using data directory: %s", directory.c_str());
                }

                return true;
            }

            Log("[GSP Path] Could not find GSPPATH data. Directories tried:");

            for (const std::string& directory : tried)
                Log("[GSP Path]   %s", directory.c_str());

            SetLastError(ERR_LOAD_FAILED,
                         "GSPPATH data directory not found (expected scriptfiles/path_data)");
            return false;
        }

        bool LoadAreas(const char* dataDirectory)
        {
            EngineState& state = State();

            for (int areaId = 0; areaId < MAX_AREAS; areaId++)
            {
                const std::string filename =
                    std::string(dataDirectory) + "nodes" +
                    std::to_string(areaId) + ".txt";

                std::ifstream file(filename.c_str(), std::ios::binary);

                if (!file.is_open())
                    continue;

                state.stats.filesFound++;
                state.areas[areaId].fileFound = true;

                if (LoadAreaFile(areaId, filename.c_str(), file))
                {
                    state.stats.filesLoaded++;
                    state.stats.areasLoaded++;
                }
                else
                {
                    state.stats.filesFailed++;
                }
            }

            if (state.stats.filesFound == 0)
            {
                Log("[GSP Path] No nodesN.txt files found in %s", dataDirectory);
                SetLastError(ERR_LOAD_FAILED, "no GSPPATH files found");
                return false;
            }

            state.stats.nodeCount = static_cast<int>(state.nodes.size());
            state.stats.linkCount = static_cast<int>(state.links.size());
            state.stats.vehicleCount = 0;
            state.stats.pedCount = 0;

            for (const Node& node : state.nodes)
            {
                if (node.type == TYPE_VEHICLE)
                    state.stats.vehicleCount++;
                else if (node.type == TYPE_PED)
                    state.stats.pedCount++;
            }

            return true;
        }

        void ResolveLinks()
        {
            EngineState& state = State();

            int invalidLinks = 0;
            int crossTypeLinks = 0;
            int crossNetworkLinks = 0;
            int logged = 0;

            for (Node& node : state.nodes)
            {
                const int first = node.linkStart;
                const int last = node.linkStart + node.linkCount;

                for (int index = first; index < last; index++)
                {
                    Link& link = state.links[index];
                    link.target = -1;

                    if (link.targetArea < 0 || link.targetArea >= MAX_AREAS)
                    {
                        invalidLinks++;
                        continue;
                    }

                    const Area& targetArea = state.areas[link.targetArea];

                    if (!targetArea.loaded ||
                        link.targetNode < 0 ||
                        link.targetNode >= targetArea.count)
                    {
                        invalidLinks++;
                        continue;
                    }

                    link.target = targetArea.base + link.targetNode;

                    const Node& target = state.nodes[link.target];

                    if (target.type != node.type)
                    {
                        crossTypeLinks++;

                        if (logged < 10)
                        {
                            logged++;
                            Log("[GSP Path] Warning: link %d -> area %d node %d crosses node types "
                                "(%d -> %d); ignored by routing",
                                index, link.targetArea, link.targetNode,
                                node.type, target.type);
                        }
                    }
                    else if (target.subtype != node.subtype)
                    {
                        crossNetworkLinks++;

                        if (logged < 10)
                        {
                            logged++;
                            Log("[GSP Path] Warning: link %d -> area %d node %d crosses networks "
                                "(%d -> %d); ignored by routing",
                                index, link.targetArea, link.targetNode,
                                node.subtype, target.subtype);
                        }
                    }
                }
            }

            state.stats.invalidLinkCount = invalidLinks;
            state.stats.warningCount += crossTypeLinks + crossNetworkLinks;

            if (invalidLinks > 0)
            {
                Log("[GSP Path] Warning: %d links point to missing areas/nodes and were marked invalid",
                    invalidLinks);
            }

            if (crossTypeLinks > 0)
            {
                Log("[GSP Path] Warning: %d links connect different node types",
                    crossTypeLinks);
            }

            if (crossNetworkLinks > 0)
            {
                Log("[GSP Path] Warning: %d links connect different subtypes/networks",
                    crossNetworkLinks);
            }
        }
    }
}
