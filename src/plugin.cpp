#include <windows.h>

#include "amx/amx.h"
#include "plugincommon.h"

#include "path_engine.h"
#include "path_natives.h"

typedef void (*logprintf_t)(const char* format, ...);

extern void* pAMXFunctions;

static logprintf_t logprintf = nullptr;
static bool gPluginLoaded = false;

static void EngineLog(const char* message)
{
    if (logprintf != nullptr && message != nullptr)
        logprintf("%s", message);
}

PLUGIN_EXPORT unsigned int PLUGIN_CALL Supports()
{
    return SUPPORTS_VERSION | SUPPORTS_AMX_NATIVES;
}

PLUGIN_EXPORT bool PLUGIN_CALL Load(void** ppData)
{
    if (ppData == nullptr)
        return false;

    void* amxExports = ppData[PLUGIN_DATA_AMX_EXPORTS];

    if (amxExports == nullptr)
        return false;

    pAMXFunctions = amxExports;

    logprintf = reinterpret_cast<logprintf_t>(
        ppData[PLUGIN_DATA_LOGPRINTF]
    );

    GSPPath::SetLogCallback(EngineLog);

    gPluginLoaded = true;

    EngineLog("[GSP Path] Plugin carregado. Versao 1.0.0. "
              "Chame GSPPath_LoadAll() na inicializacao.");

    return true;
}

PLUGIN_EXPORT void PLUGIN_CALL Unload()
{
    GSPPath::Clear();
    GSPPath::SetLogCallback(nullptr);

    gPluginLoaded = false;

    if (logprintf != nullptr)
        logprintf("%s", "[GSP Path] Plugin descarregado.");

    logprintf = nullptr;
}

PLUGIN_EXPORT int PLUGIN_CALL AmxLoad(AMX* amx)
{
    if (!gPluginLoaded || amx == nullptr)
        return AMX_ERR_PARAMS;

    return GSPPath::Natives::Register(amx);
}

PLUGIN_EXPORT int PLUGIN_CALL AmxUnload(AMX* amx)
{
    (void)amx;
    return AMX_ERR_NONE;
}
