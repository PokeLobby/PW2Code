#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// STANCE CHANGE (cualquier especie, intercambio real de estadisticas y sin cambio de forma; streamers-serie-2#29)
// work[0..3]: Atq, Def, AtEsp, DefEsp originales al entrar; work[4]: 0 = sin iniciar, 1 = escudo, 2 = filo

// Guarda las estadisticas originales la primera vez (no escribe nada)
static void StanceSnapshot(BattleMon* mon, u32* work) {
    if (work[4] == 0) {
        work[0] = BattleMon_GetRealStat(mon, VALUE_ATTACK_STAT);
        work[1] = BattleMon_GetRealStat(mon, VALUE_DEFENSE_STAT);
        work[2] = BattleMon_GetRealStat(mon, VALUE_SPECIAL_ATTACK_STAT);
        work[3] = BattleMon_GetRealStat(mon, VALUE_SPECIAL_DEFENSE_STAT);
    }
}
// Un unico SET_STAT. filo: Atq/AtEsp = mayor y Def/DefEsp = menor; escudo: al reves
static void StanceApply(ServerFlow* serverFlow, u32 pokemonSlot, BattleMon* mon, bool blade, bool popup, u16 msgID) {
    u32 attack = BattleMon_GetRealStat(mon, VALUE_ATTACK_STAT);
    u32 defense = BattleMon_GetRealStat(mon, VALUE_DEFENSE_STAT);
    u32 spAttack = BattleMon_GetRealStat(mon, VALUE_SPECIAL_ATTACK_STAT);
    u32 spDefense = BattleMon_GetRealStat(mon, VALUE_SPECIAL_DEFENSE_STAT);

    u32 physHigh = attack > defense ? attack : defense;
    u32 physLow = attack > defense ? defense : attack;
    u32 specHigh = spAttack > spDefense ? spAttack : spDefense;
    u32 specLow = spAttack > spDefense ? spDefense : spAttack;

    HandlerParam_SetStat* setStat;
    setStat = (HandlerParam_SetStat*)BattleHandler_PushWork(serverFlow, EFFECT_SET_STAT, pokemonSlot);
    if (popup) {
        setStat->header.flags |= HANDLER_ABILITY_POPUP_FLAG;
    }
    setStat->battleSlot = (u8)pokemonSlot;
    setStat->attack = (u16)(blade ? physHigh : physLow);
    setStat->defense = (u16)(blade ? physLow : physHigh);
    setStat->spAttack = (u16)(blade ? specHigh : specLow);
    setStat->spDefense = (u16)(blade ? specLow : specHigh);
    setStat->flags = 0x0F;
    if (msgID) {
        BattleHandler_StrSetup(&setStat->exStr, 1u, msgID);
        BattleHandler_AddArg(&setStat->exStr, pokemonSlot);
    }
    BattleHandler_PopWork(serverFlow, setStat);
}
// Al salir al campo: posicion escudo
extern "C" void HandlerStanceChangeSwitchIn(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) && work[4] == 0) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        StanceSnapshot(currentMon, work);
        StanceApply(serverFlow, pokemonSlot, currentMon, false, false, 0);
        work[4] = 1;
    }
}
extern "C" void HandlerStanceChange(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON)) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        MOVE_ID moveID = BattleEventVar_GetValue(VAR_MOVE_ID);
        MoveCategory category = PML_MoveGetCategory(moveID);

        if (category == CATEGORY_PHYSICAL || category == CATEGORY_SPECIAL) {
            if (work[4] != 2) {
                StanceSnapshot(currentMon, work); // habilidad recibida con el Pokemon ya en el campo
                StanceApply(serverFlow, pokemonSlot, currentMon, true, true, BATTLE_BLADE_FORME_MSGID);
                work[4] = 2;
            }
        }
        else if (getMoveFlag(moveID, FLAG_PROTECT)) { // cualquier movimiento de proteccion (streamers-serie-2#29)
            if (work[4] != 1) {
                StanceSnapshot(currentMon, work);
                StanceApply(serverFlow, pokemonSlot, currentMon, false, true, BATTLE_SHIELD_FORME_MSGID);
                work[4] = 1;
            }
        }
    }
}
// Al retirarse (o perder la habilidad) recupera las estadisticas originales
extern "C" void HandlerStanceChangeRestore(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) && work[4] != 0) {
        HandlerParam_SetStat* setStat;
        setStat = (HandlerParam_SetStat*)BattleHandler_PushWork(serverFlow, EFFECT_SET_STAT, pokemonSlot);
        setStat->battleSlot = (u8)pokemonSlot;
        setStat->attack = (u16)work[0];
        setStat->defense = (u16)work[1];
        setStat->spAttack = (u16)work[2];
        setStat->spDefense = (u16)work[3];
        setStat->flags = 0x0F;
        BattleHandler_PopWork(serverFlow, setStat);
        work[4] = 0;
    }
}
BattleEventHandlerTableEntry StanceChangeHandlers[]{
    {EVENT_SWITCH_IN, HandlerStanceChangeSwitchIn},
    {EVENT_MOVE_SEQUENCE_START, HandlerStanceChange},
    {EVENT_SWITCH_OUT_END, HandlerStanceChangeRestore},
    {EVENT_BEFORE_ABILITY_CHANGE, HandlerStanceChangeRestore},
};
extern "C" BattleEventHandlerTableEntry * EventAddStanceChange(u32 * handlerAmount)
{
    *handlerAmount = ARRAY_COUNT(StanceChangeHandlers);
    return StanceChangeHandlers;
}
#endif // EXPAND_ABILITIES