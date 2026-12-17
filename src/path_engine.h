#pragma once

#include "path_types.h"

namespace GSPPath
{
    // Callback opcional para mensagens de diagnostico do loader.
    // O plugin conecta isto ao logprintf do servidor.
    using LogCallback = void (*)(const char* message);
    void SetLogCallback(LogCallback callback);

    // Carrega todas as areas disponiveis. Idempotente: se os dados ja
    // estiverem carregados, retorna true sem recarregar.
    // Chame uma vez na inicializacao (OnGameModeInit/OnFilterScriptInit).
    bool LoadAll();

    // Libera todos os dados e estruturas auxiliares.
    void Clear();

    bool IsLoaded();

    int GetNodeCount();
    int GetLinkCount();
    int GetNodeCountByType(int type);

    // Retorna nullptr para indice invalido. Os ponteiros sao somente leitura
    // e ficam invalidos apos Clear()/LoadAll().
    const Node* GetNode(int nodeIndex);
    const Area* GetArea(int areaId);

    bool GetNodePosition(int nodeIndex, float& x, float& y, float& z);

    int GetNodeLinkCount(int nodeIndex);
    const Link* GetNodeLink(int nodeIndex, int slot);
    int GetNodeLinkTarget(int nodeIndex, int slot);

    // Busca o no mais proximo usando o grid espacial.
    // subtype < 0 significa qualquer network ID.
    // Retorna indice global >= 0, ou um codigo ERR_* negativo.
    int FindNearestNode(float x, float y, float z, float maxDistance,
                        int type, int requiredFlags, int forbiddenFlags,
                        int subtype);

    // A* entre dois nos. Retorna a quantidade de nos (>0) ou ERR_* negativo.
    // maxNodes e limitado a MAX_ROUTE. O array de saida deve ter espaco para
    // maxNodes cells.
    int FindRoute(int startNode, int endNode, int type,
                  int requiredFlags, int forbiddenFlags,
                  int* outNodes, int maxNodes);

    // Diagnostico da ultima busca.
    int GetLastExpansions();
    int GetLastErrorCode();
    const char* GetLastErrorMessage();

    // Informacoes do ultimo carregamento.
    const LoadStats& GetLoadStats();
    const char* GetDataDirectory();
}
