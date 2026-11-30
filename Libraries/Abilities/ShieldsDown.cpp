#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// SHIELDS DOWN (Escudo Limitado) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie.
// - Con mas del 50 % de PS: inmune a problemas de estado (paralisis, sueno, congelacion, quemadura, veneno) y a
//   Bostezo (como la forma Meteoro).
// - Al quedar al 50 % o menos (se mira al entrar y al final de cada turno): +1 Atq, +1 AtEsp, +1 Vel, -1 Def,
//   -1 DefEsp, una vez por salida al campo (work[0]). Por debajo del 50 % ya no hay inmunidad.
// work[0] = bonus ya aplicado; work[1] = aviso de inmunidad pendiente.
static bool ShieldsDownAboveHalf(BattleMon * mon) {
    return BattleMon_GetValue(mon, VALUE_CURRENT_HP) > DivideMaxHPZeroCheck(mon, 2u);
}
extern "C" void HandlerShieldsDownPrevent(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_DEFENDING_MON)) {
        u32 condition = BattleEventVar_GetValue(VAR_CONDITION_ID);
        if (condition == CONDITION_PARALYSIS || condition == CONDITION_SLEEP || condition == CONDITION_FREEZE ||
            condition == CONDITION_BURN || condition == CONDITION_POISON || condition == CONDITION_YAWN) {
            BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
            if (ShieldsDownAboveHalf(currentMon)) {
                work[1] = BattleEventVar_RewriteValue(VAR_MOVE_FAIL_FLAG, FORCE_FAIL_MESSAGE);
            }
        }
    }
}
extern "C" void HandlerShieldsDownFailMessage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_DEFENDING_MON) && work[1]) {
        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

        HandlerParam_Message* message;
        message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
        BattleHandler_StrSetup(&message->str, 1u, 68); // mensaje por defecto de "no afecta"
        BattleHandler_AddArg(&message->str, pokemonSlot);
        BattleHandler_PopWork(serverFlow, message);

        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        work[1] = 0;
    }
}
static void ShieldsDownChange(ServerFlow * serverFlow, u32 pokemonSlot, StatStage stat, s8 volume) {
    HandlerParam_ChangeStatStage* statChange;
    statChange = (HandlerParam_ChangeStatStage*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_STAT_STAGE, pokemonSlot);
    statChange->pokeCount = 1;
    statChange->pokeID[0] = pokemonSlot;
    statChange->stat = stat;
    statChange->volume = volume;
    BattleHandler_PopWork(serverFlow, statChange);
}
extern "C" void HandlerShieldsDownCheck(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) && work[0] == 0) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        if (!BattleMon_IsFainted(currentMon) && !ShieldsDownAboveHalf(currentMon)) {
            work[0] = 1;
            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
            ShieldsDownChange(serverFlow, pokemonSlot, STATSTAGE_ATTACK, 1);
            ShieldsDownChange(serverFlow, pokemonSlot, STATSTAGE_SPECIAL_ATTACK, 1);
            ShieldsDownChange(serverFlow, pokemonSlot, STATSTAGE_SPEED, 1);
            ShieldsDownChange(serverFlow, pokemonSlot, STATSTAGE_DEFENSE, -1);
            ShieldsDownChange(serverFlow, pokemonSlot, STATSTAGE_SPECIAL_DEFENSE, -1);
            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        }
    }
}
BattleEventHandlerTableEntry ShieldsDownHandlers[]{
    {EVENT_ADD_CONDITION_CHECK_FAIL, HandlerShieldsDownPrevent},
    {EVENT_ADD_CONDITION_FAIL, HandlerShieldsDownFailMessage},
    {EVENT_SWITCH_IN, HandlerShieldsDownCheck},
    {EVENT_TURN_CHECK_DONE, HandlerShieldsDownCheck},
};
extern "C" BattleEventHandlerTableEntry * EventAddShieldsDown(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(ShieldsDownHandlers);
    return ShieldsDownHandlers;
}
#endif // EXPAND_ABILITIES
