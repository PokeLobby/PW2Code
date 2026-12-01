#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

//COMMANDER (Comandar): el portador puede ser de cualquier especie, el anfitrion solo Dondozo (streamers-serie-2#30)
// En dobles/triples el portador se oculta en un Dondozo aliado valido y este gana +2 en
// Atq, Def, AtEsp, DefEsp y Vel. Un Dondozo valido esta en el campo, no debilitado, no es ya anfitrion de otro
// Comandar y no esta oculto (NOACTION). Un portador que ya es anfitrion no se oculta (evita que dos Comandar se
// escondan el uno en el otro y bloqueen el combate). En individuales no hay aliado y no hace nada. Si el
// anfitrion se debilita o deja el campo, el portador se libera.
// PAREJA (streamers-serie-2#30): la pareja anfitrion-portador (pairedDondozos) se libera cuando cualquiera de los dos se
// debilita o sale del campo (el anfitrion puede volver a emparejarse y Remolino/Rugido/Cola Dragon dejan de fallarle) y,
// si el anfitrion sigue en el campo, se le quita el bloqueo permanente de cambio. Las subidas +2 se conservan.
// ANFITRION QUE MEGAEVOLUCIONA O CAMBIA DE FORMA con el portador dentro: la pareja es por slot, no por especie, asi que
// se mantiene, las subidas de etapa se conservan (BattleMon_ChangeForm solo recarga las estadisticas base) y nada mas
// lee la especie del anfitrion despues de emparejar (la forma 0 se exige solo al emparejar).
// work[0] -> the battle slot of the Dondozo
// work[1] -> the index where the Dondozo slot is stored in the "pairedDondozos" array, plus one
// Anfitriones (streamers-serie-2#30): 45 especies, solo en su forma base (forma 0). Regla: evolucion final sin categoria
// (ni legendario, mitico, ultraente ni paradoja), no mega, PS >= 90, Vel <= 65, max(Atq, AtEsp) <= 110, total 460-570.
// Clefable, Slowbro, Muk, Lapras, Vaporeon, Snorlax, Umbreon, Slowking, Blissey, Swampert, Swalot, Wailord, Whiscash, Tropius,
// Walrein, Relicanth, Torterra, Gastrodon, Abomasnow, Lickilicky, Tangrowth, Musharna, Throh, Amoonguss, Jellicent, Alomomola,
// Beartic, Stunfisk, Bouffalant, Aromatisse, Aurorus, Sylveon, Oranguru, Greedent, Coalossal, Appletun, Arctozolt, Arctovish,
// Wyrdeer, Oinkologne, Garganacl, Bellibolt, Dondozo, Farigiraf, Dudunsparce
static const u16 kCommanderHosts[] = {
    36, 80, 89, 131, 134, 143, 197, 199, 242, 260, 317, 321, 340, 357, 365, 369, 389, 423, 460, 463, 465, 518, 538,
    591, 593, 594, 614, 618, 626, 683, 699, 700, 765, 820, 839, 842, 881, 883, 899, 916, 934, 939, 977, 981, 982
};
static bool CommanderHostIsListed(const BattleMon* mon) {
    if (mon->form != 0) {
        return false;
    }
    for (u32 i = 0; i < sizeof(kCommanderHosts) / sizeof(kCommanderHosts[0]); i++) {
        if (kCommanderHosts[i] == mon->species) {
            return true;
        }
    }
    return false;
}
static bool IsValidCommanderHost(ServerFlow * serverFlow, u32 pokemonSlot, u32 hostSlot) {
    if (hostSlot >= 24 || pokemonSlot >= 24 || hostSlot == pokemonSlot ||
        !MainModule_IsAllyMonID(pokemonSlot, hostSlot)) {
        return false;
    }
    BattleMon* hostMon = PokeCon_GetBattleMon(serverFlow->pokeCon, hostSlot);
    return hostMon && CommanderHostIsListed(hostMon) &&
        Handler_PokeIDToPokePos(serverFlow, hostSlot) != NULL_BATTLE_POS &&
        !BattleMon_IsFainted(hostMon) &&
        !BattleField_IsDondozoPaired(hostSlot) &&
        !BattleMon_GetConditionFlag(hostMon, CONDITIONFLAG_NOACTION);
}
extern "C" u32 FindCommanderAlly(ServerFlow * serverFlow, u32 pokemonSlot) {
    for (u8 i = 0; i < 24; ++i) {
        BattleMon* affectedMon = PokeCon_GetBattleMon(serverFlow->pokeCon, i);
        if (affectedMon) {

            u32 affectedSlot = BattleMon_GetID(affectedMon);
            if (IsValidCommanderHost(serverFlow, pokemonSlot, affectedSlot)) {
                return affectedSlot;
            }
        }
    }

    return BATTLE_MAX_SLOTS;
}
extern "C" void CommanderStart(ServerFlow * serverFlow, u32 pokemonSlot, u32 * work, u32 currentSlot) {
    u32 dondozoSlot = BATTLE_MAX_SLOTS;
    if (pokemonSlot != currentSlot) {
        dondozoSlot = currentSlot;
    }
    else {
        dondozoSlot = FindCommanderAlly(serverFlow, pokemonSlot);
    }

    // Sin anfitrion valido (individuales, ya emparejado, oculto...) o el portador ya es anfitrion: nada
    if (!IsValidCommanderHost(serverFlow, pokemonSlot, dondozoSlot) ||
        BattleField_IsDondozoPaired(pokemonSlot)) {
        return;
    }
    BattleMon* tatsugiriMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
    if (!tatsugiriMon) {
        return;
    }

    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

    // Remove Tatsugiris Substitute
    tatsugiriMon->substituteHP = 0;

    HandlerParam_SetConditionFlag* setConditionFlag;
    // Remove Tatsugiris other hide states if they are set
    CONDITION_FLAG hideFlag = BattleMon_GetHideCondition(tatsugiriMon);
    if (hideFlag != 16) {
        setConditionFlag = (HandlerParam_SetConditionFlag*)BattleHandler_PushWork(serverFlow, EFFECT_RESET_CONDITION_FLAG, pokemonSlot);
        setConditionFlag->pokeID = pokemonSlot;
        setConditionFlag->flag = hideFlag;
        BattleHandler_PopWork(serverFlow, setConditionFlag);
    }

    // Remove Tatsugiris charge move state if it is set
    if (BattleMon_CheckIfMoveCondition(tatsugiriMon, CONDITION_CHARGELOCK)) {
        HandlerParam_CureCondition* cureCondition;
        cureCondition = (HandlerParam_CureCondition*)BattleHandler_PushWork(serverFlow, EFFECT_CURE_STATUS, pokemonSlot);
        cureCondition->condition = CONDITION_CHARGELOCK;
        cureCondition->pokeID[0] = pokemonSlot;
        cureCondition->pokeCount = 1;
        cureCondition->msgDisable = 1;
        BattleHandler_PopWork(serverFlow, cureCondition);
    }

    // Make Tatsugiri semi-invulnerable
    setConditionFlag = (HandlerParam_SetConditionFlag*)BattleHandler_PushWork(serverFlow, EFFECT_SET_CONDITION_FLAG, pokemonSlot);
    setConditionFlag->pokeID = pokemonSlot;
    setConditionFlag->flag = CONDITIONFLAG_SHADOWFORCE;
    BattleHandler_PopWork(serverFlow, setConditionFlag);

    ServerDisplay_AddCommon(serverFlow->serverCommandQueue, SCID_Hide, pokemonSlot, 1);

    // Make Tatsugiri skip the action selection
    setConditionFlag = (HandlerParam_SetConditionFlag*)BattleHandler_PushWork(serverFlow, EFFECT_SET_CONDITION_FLAG, pokemonSlot);
    setConditionFlag->pokeID = pokemonSlot;
    setConditionFlag->flag = CONDITIONFLAG_NOACTION;
    BattleHandler_PopWork(serverFlow, setConditionFlag);

    // Make Tatsugiri unable to switch
    HandlerParam_AddCondition* addCondition;
    addCondition = (HandlerParam_AddCondition*)BattleHandler_PushWork(serverFlow, EFFECT_ADD_CONDITION, pokemonSlot);
    addCondition->pokeID = pokemonSlot;
    addCondition->condition = CONDITION_BLOCK;
    addCondition->condData = ConditionData_MakePoke(dondozoSlot);
    BattleHandler_PopWork(serverFlow, addCondition);

    // Apply omni-boost to Dondozo
    for (u32 stat = STATSTAGE_ATTACK; stat <= STATSTAGE_SPEED; ++stat) {
        HandlerParam_ChangeStatStage* statChange;
        statChange = (HandlerParam_ChangeStatStage*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_STAT_STAGE, pokemonSlot);
        statChange->stat = (StatStage)stat;
        statChange->volume = 2;
        statChange->pokeCount = 1;
        statChange->pokeID[0] = dondozoSlot;
        BattleHandler_PopWork(serverFlow, statChange);
    }

    // Make Dondozo unable to switch
    addCondition = (HandlerParam_AddCondition*)BattleHandler_PushWork(serverFlow, EFFECT_ADD_CONDITION, pokemonSlot);
    addCondition->pokeID = dondozoSlot;
    addCondition->condition = CONDITION_BLOCK;
    addCondition->condData = Condition_MakePermanent();
    BattleHandler_PopWork(serverFlow, addCondition);
    // Force switch prevention handled in [ServerEvent_CheckForceSwitch]

    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);

    work[0] = dondozoSlot;
    BattleField_AddPairedDondozo(dondozoSlot, &work[1]);
    ++work[1];

#if COMMANDER_DEBUG
    DPRINTF("TATSU %d \n", pokemonSlot);
    DPRINTF("   HIDE %d \n", BattleMon_GetHideCondition(tatsugiriMon));
    DPRINTF("   CHARGE %d \n", BattleMon_CheckIfMoveCondition(tatsugiriMon, CONDITION_CHARGELOCK));
    DPRINTF("   NO ACT %d \n", BattleMon_GetConditionFlag(tatsugiriMon, CONDITIONFLAG_NOACTION));
    DPRINTF("   DOZO %d \n", dondozoSlot);
    DPRINTF("   PAIR %d \n", work[1]);
#endif
}
extern "C" void HandlerCommanderSwitchIn(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {

    if (work[1] == 0) {
        u32 currentSlot = BattleEventVar_GetValue(VAR_MON_ID);
        if (pokemonSlot == currentSlot || MainModule_IsAllyMonID(pokemonSlot, currentSlot)) {

            CommanderStart(serverFlow, pokemonSlot, work, currentSlot);
        }
    }
}
extern "C" void HandlerCommanderSwitchInStart(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[1] == 0) {
        CommanderStart(serverFlow, pokemonSlot, work, pokemonSlot);
    }
}
// Libera la pareja; si el anfitrion sigue en el campo le quita el bloqueo permanente que puso Comandar
static void CommanderFreePair(ServerFlow * serverFlow, u32 pokemonSlot, u32 * work, bool hostStays) {
    u32 hostSlot = BattleField_GetDondozoFromPair(work[1] - 1);
    BattleField_RemovePairedDondozo(work[1] - 1);
    if (hostStays && hostSlot < BATTLE_MAX_SLOTS) {
        BattleMon* hostMon = PokeCon_GetBattleMon(serverFlow->pokeCon, hostSlot);
        if (hostMon && !BattleMon_IsFainted(hostMon) && Handler_PokeIDToPokePos(serverFlow, hostSlot) != NULL_BATTLE_POS &&
            BattleMon_CheckIfMoveCondition(hostMon, CONDITION_BLOCK)) {
            HandlerParam_CureCondition* cureCondition;
            cureCondition = (HandlerParam_CureCondition*)BattleHandler_PushWork(serverFlow, EFFECT_CURE_STATUS, pokemonSlot);
            cureCondition->condition = CONDITION_BLOCK;
            cureCondition->pokeID[0] = hostSlot;
            cureCondition->pokeCount = 1;
            cureCondition->msgDisable = 1;
            BattleHandler_PopWork(serverFlow, cureCondition);
        }
    }
    work[0] = BATTLE_MAX_SLOTS;
    work[1] = 0;
}
static void CommanderRelease(ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    // Remove Tatsugiris hide state
    HandlerParam_SetConditionFlag* setConditionFlag;
    setConditionFlag = (HandlerParam_SetConditionFlag*)BattleHandler_PushWork(serverFlow, EFFECT_RESET_CONDITION_FLAG, pokemonSlot);
    setConditionFlag->pokeID = pokemonSlot;
    setConditionFlag->flag = CONDITIONFLAG_SHADOWFORCE;
    BattleHandler_PopWork(serverFlow, setConditionFlag);

    // Remove Tatsugiris No Action state
    setConditionFlag = (HandlerParam_SetConditionFlag*)BattleHandler_PushWork(serverFlow, EFFECT_RESET_CONDITION_FLAG, pokemonSlot);
    setConditionFlag->pokeID = pokemonSlot;
    setConditionFlag->flag = CONDITIONFLAG_NOACTION;
    BattleHandler_PopWork(serverFlow, setConditionFlag);

    ServerDisplay_AddCommon(serverFlow->serverCommandQueue, SCID_Hide, pokemonSlot, 0);

    CommanderFreePair(serverFlow, pokemonSlot, work, false);   // el anfitrion se ha debilitado o ya no esta
}
extern "C" void HandlerCommanderFainted(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[1] > 0) {
        u32 pairIndex = work[1] - 1;

        u32 currentSlot = BattleEventVar_GetValue(VAR_MON_ID);
        if (currentSlot == BattleField_GetDondozoFromPair(pairIndex)) {
            CommanderRelease(serverFlow, pokemonSlot, work);
        }
        else if (currentSlot == pokemonSlot) {
            CommanderFreePair(serverFlow, pokemonSlot, work, true);   // el portador se debilita: libera al anfitrion
        }
    }
}
// Red de seguridad: si el anfitrion ya no esta en el campo (se retiro sin debilitarse) o esta debilitado, el
// portador se libera al final del turno para no quedar oculto para siempre
extern "C" void HandlerCommanderHostGone(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[1] > 0 && pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        u32 hostSlot = BattleField_GetDondozoFromPair(work[1] - 1);
        BattleMon* hostMon = (hostSlot < BATTLE_MAX_SLOTS) ? PokeCon_GetBattleMon(serverFlow->pokeCon, hostSlot) : 0;
        if (!hostMon || BattleMon_IsFainted(hostMon) ||
            Handler_PokeIDToPokePos(serverFlow, hostSlot) == NULL_BATTLE_POS) {
            CommanderRelease(serverFlow, pokemonSlot, work);
        }
    }
}
// El portador sale del campo (Boton Escape, Salida de Emergencia...): libera al anfitrion
extern "C" void HandlerCommanderSelfOut(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[1] > 0 && pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        CommanderFreePair(serverFlow, pokemonSlot, work, true);
    }
}
BattleEventHandlerTableEntry CommanderHandlers[]{
    {EVENT_SWITCH_IN, HandlerCommanderSwitchIn},
    {EVENT_AFTER_LAST_SWITCHIN, HandlerCommanderSwitchInStart},
    {EVENT_NOTIFY_FAINTED, HandlerCommanderFainted},
    {EVENT_TURN_CHECK_DONE, HandlerCommanderHostGone},
    {EVENT_SWITCH_OUT_END, HandlerCommanderSelfOut},
};
extern "C" BattleEventHandlerTableEntry * EventAddCommander(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(CommanderHandlers);
    return CommanderHandlers;
}
#endif // EXPAND_ABILITIES
