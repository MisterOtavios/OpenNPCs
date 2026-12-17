// Filterscript de teste.
//   /npcnovo pe              -> NPC a pe       (usa nos de PEDESTRE e anda)
//   /npcnovo carro [modelo]  -> NPC num carro  (usa nos de VEICULO e dirige; modelo padrao 426)
//   /npcvem      -> NPC vem ate voce, pela rede de nos certa para o tipo dele
//   /npcvagar    -> NPC fica andando/dirigindo por destinos aleatorios proximos
//   /npcpara     -> para o NPC
//   /nodeinfo    -> mostra o no de veiculo e de pedestre mais proximos
#include <open.mp>
#define PATH_DEBUG          // imprime no console o custo de cada rota (nos, expansoes, ms)
#include "gsp_path"

#define DEFAULT_CAR_MODEL   426     // Premier

new gTestNpc = INVALID_NPC_ID;
new gTestVehicle = INVALID_VEHICLE_ID;
new bool:gWander[MAX_PLAYERS];
new Float:gSpawnX, Float:gSpawnY, Float:gSpawnZ;
new bool:gSpawnOnFoot;

public OnFilterScriptInit()
{
    Path_LoadAll();
    return 1;
}

public OnFilterScriptExit()
{
    if (NPC_IsValid(gTestNpc)) NPC_Destroy(gTestNpc);
    if (gTestVehicle != INVALID_VEHICLE_ID) DestroyVehicle(gTestVehicle);
    return 1;
}

// "/comando arg" -> true e `args` aponta para o inicio do argumento
stock bool:Cmd(const cmdtext[], const name[], &args)
{
    new len = strlen(name);
    if (strcmp(cmdtext, name, true, len)) return false;
    if (cmdtext[len] != EOS && cmdtext[len] != ' ') return false;
    args = len;
    while (cmdtext[args] == ' ') args++;
    return true;
}

stock Msg(playerid, color, const text[]) return SendClientMessage(playerid, color, text);

stock DestroyTestNpc()
{
    if (NPC_IsValid(gTestNpc)) NPC_Destroy(gTestNpc); // OnNPCDestroy limpa o carro
    gTestNpc = INVALID_NPC_ID;
}

public OnPlayerCommandText(playerid, cmdtext[])
{
    new args;

    // ---------------------------------------------------------------- /npcnovo
    if (Cmd(cmdtext, "/npcnovo", args))
    {
        new bool:drive;
        new model = DEFAULT_CAR_MODEL;

        if (!strcmp(cmdtext[args], "pe", true, 2))
        {
            drive = false;
        }
        else if (!strcmp(cmdtext[args], "carro", true, 5) || !strcmp(cmdtext[args], "veiculo", true, 7))
        {
            drive = true;
            new p = args;
            while (cmdtext[p] > ' ') p++;       // pula a palavra
            while (cmdtext[p] == ' ') p++;
            if (cmdtext[p] != EOS)
            {
                new m = strval(cmdtext[p]);
                if (m >= 400 && m <= 611) model = m;
            }
        }
        else return Msg(playerid, 0xFFFF00FF, "Uso: /npcnovo pe   |   /npcnovo carro [modelo]");

        DestroyTestNpc();

        // aviso se a rede escolhida nao tem nos carregados
        new type = drive ? PATH_TYPE_VEHICLE : PATH_TYPE_PED;
        if (Path_TypeCount(type) == 0)
        {
            return Msg(playerid, 0xFF0000FF, drive
                ? "Nenhum no de VEICULO carregado. Confira path_data/ e o console."
                : "Nenhum no de PEDESTRE carregado. Converta uma area de cidade (que tenha pedestres) para path_data/.");
        }

        new Float:px, Float:py, Float:pz;
        GetPlayerPos(playerid, px, py, pz);

        // onde o NPC nasce: a pe = perto de voce; carro = no no de veiculo mais proximo (na pista)
        new Float:vx = px + 3.0, Float:vy = py, Float:vz = pz, Float:vang = 0.0;
        if (drive)
        {
            new node = Path_FindNearest(px, py, pz, PATH_TYPE_VEHICLE, 300.0, 0, PATH_DRIVE_FORBID);
            if (node == -1)
                return Msg(playerid, 0xFF0000FF, "Nenhum no de veiculo ate 300m de voce. Va para perto de uma estrada.");

            Path_NodePos(node, vx, vy, vz);
            vz += 1.0;

            // vira o carro na direcao do primeiro vizinho
            new nxt = Path_NodeLink(node, 0);
            if (nxt >= 0)
            {
                new Float:nx, Float:ny, Float:nz;
                Path_NodePos(nxt, nx, ny, nz);
                vang = -atan2(nx - vx, ny - vy);
            }
        }

        new npcid = NPC_Create("Teste");
        printf("[teste] NPC_Create -> %d", npcid);
        if (npcid == INVALID_NPC_ID || !NPC_IsValid(npcid))
            return Msg(playerid, 0xFF0000FF, "FALHOU: NPC_Create nao criou o NPC (veja o console).");
        gTestNpc = npcid;

        if (!NPC_Spawn(npcid))
            return Msg(playerid, 0xFF0000FF, "FALHOU: NPC_Spawn retornou false.");

        NPC_SetVirtualWorld(npcid, GetPlayerVirtualWorld(playerid));
        NPC_SetInterior(npcid, GetPlayerInterior(playerid));

        gSpawnX = vx; gSpawnY = vy; gSpawnZ = vz;
        gSpawnOnFoot = !drive;
        NPC_SetPos(npcid, vx, vy, vz);
        gWander[npcid] = false;

        if (!drive) return Msg(playerid, 0x00FF00FF, "NPC a PE criado (usa nos de pedestre).");

        gTestVehicle = CreateVehicle(model, vx, vy, vz, vang, -1, -1, -1);
        if (gTestVehicle == INVALID_VEHICLE_ID)
            return Msg(playerid, 0xFF0000FF, "FALHOU: CreateVehicle nao criou o carro.");
        SetVehicleVirtualWorld(gTestVehicle, GetPlayerVirtualWorld(playerid));
        LinkVehicleToInterior(gTestVehicle, GetPlayerInterior(playerid));

        if (!NPC_PutInVehicle(npcid, gTestVehicle, 0))
            return Msg(playerid, 0xFF0000FF, "FALHOU: NPC_PutInVehicle retornou false.");

        return Msg(playerid, 0x00FF00FF, "NPC no CARRO criado (usa nos de veiculo e dirige).");
    }

    // ---------------------------------------------------------------- /npcvem
    if (Cmd(cmdtext, "/npcvem", args))
    {
        if (!NPC_IsValid(gTestNpc)) return Msg(playerid, 0xFF0000FF, "Use /npcnovo primeiro.");

        new Float:x, Float:y, Float:z;
        GetPlayerPos(playerid, x, y, z);
        gWander[gTestNpc] = false;

        if (!Path_NpcGoToAuto(gTestNpc, x, y, z))
            return Msg(playerid, 0xFF0000FF, "Sem rota (nenhum no perto de voce/do NPC, ou sem caminho entre eles).");

        return Msg(playerid, 0x00FF00FF,
            Path_NpcNodeType(gTestNpc) == PATH_TYPE_VEHICLE ? "NPC dirigindo ate voce (nos de veiculo)." : "NPC andando ate voce (nos de pedestre).");
    }

    // -------------------------------------------------------------- /npcvagar
    if (Cmd(cmdtext, "/npcvagar", args))
    {
        if (!NPC_IsValid(gTestNpc)) return Msg(playerid, 0xFF0000FF, "Use /npcnovo primeiro.");
        gWander[gTestNpc] = true;
        if (!Path_NpcWanderStep(gTestNpc))
        {
            gWander[gTestNpc] = false;
            return Msg(playerid, 0xFF0000FF, "Nao consegui iniciar (sem no perto do NPC?).");
        }
        return Msg(playerid, 0x00FF00FF, "NPC vagando.");
    }

    // --------------------------------------------------------------- /npcpara
    if (Cmd(cmdtext, "/npcpara", args))
    {
        if (!NPC_IsValid(gTestNpc)) return Msg(playerid, 0xFF0000FF, "Use /npcnovo primeiro.");
        gWander[gTestNpc] = false;
        NPC_StopMove(gTestNpc);
        return Msg(playerid, 0x00FF00FF, "NPC parado.");
    }

    // ------------------------------------------------------------- /nodeinfo
    if (Cmd(cmdtext, "/nodeinfo", args))
    {
        new Float:x, Float:y, Float:z;
        GetPlayerPos(playerid, x, y, z);

        for (new type = PATH_TYPE_VEHICLE; type <= PATH_TYPE_PED; type++)
        {
            new node = Path_FindNearest(x, y, z, type, 300.0);
            if (node == -1)
            {
                SendClientMessage(playerid, 0xFFFF00FF, type == PATH_TYPE_VEHICLE ? "[veiculo] nenhum no ate 300m." : "[pedestre] nenhum no ate 300m.");
                continue;
            }

            new Float:nx, Float:ny, Float:nz;
            Path_NodePos(node, nx, ny, nz);

            new msg[144];
            format(msg, sizeof msg, "[%s] no %d em %.1f %.1f %.1f | rede %d | flags %d | largura %.1f | trafego %d | %d links",
                type == PATH_TYPE_VEHICLE ? "veiculo" : "pedestre", node, nx, ny, nz,
                Path_NodeNetwork(node), Path_NodeFlags(node), Path_NodeWidth(node), Path_NodeTraffic(node), Path_NodeLinkCount(node));
            SendClientMessage(playerid, 0x00FFFFFF, msg);

            for (new slot = 0; slot < Path_NodeLinkCount(node); slot++)
            {
                new left, right, toward, tlDir, tlBeh;
                if (Path_LinkLanes(node, slot, left, right, toward))
                {
                    Path_LinkTrafficLight(node, slot, tlDir, tlBeh);
                    format(msg, sizeof msg, "   link %d -> no %d | faixas esq %d dir %d | navi aponta p/ destino: %d | semaforo %d/%d",
                        slot, Path_NodeLink(node, slot), left, right, toward, tlDir, tlBeh);
                }
                else format(msg, sizeof msg, "   link %d -> no %d | sem navi", slot, Path_NodeLink(node, slot));
                SendClientMessage(playerid, 0xCCCCCCFF, msg);
            }
        }
        return 1;
    }
    return 0;
}

// ------------------------------------------------------------------ callbacks
public OnNPCFinishMovePath(npcid, pathid)
{
    if (gWander[npcid] && !Path_NpcWanderStep(npcid))
    {
        gWander[npcid] = false;
        printf("[teste] NPC %d parou de vagar: sem destino/rota.", npcid);
    }
    return 1;
}

public OnNPCCreate(npcid)
{
    printf("[teste] OnNPCCreate(%d)", npcid);
    return 1;
}

public OnNPCSpawn(npcid)
{
    printf("[teste] OnNPCSpawn(%d)", npcid);
    // So reaplica a posicao se o NPC for a pe: no carro, isso o tiraria do veiculo.
    if (npcid == gTestNpc && gSpawnOnFoot) NPC_SetPos(npcid, gSpawnX, gSpawnY, gSpawnZ);
    return 1;
}

public OnNPCDestroy(npcid)
{
    Path_NpcCleanup(npcid);
    gWander[npcid] = false;
    if (npcid == gTestNpc)
    {
        gTestNpc = INVALID_NPC_ID;
        if (gTestVehicle != INVALID_VEHICLE_ID)
        {
            DestroyVehicle(gTestVehicle);
            gTestVehicle = INVALID_VEHICLE_ID;
        }
    }
    return 1;
}
