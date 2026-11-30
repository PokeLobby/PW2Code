#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// TERA SHIFT (Teracambio, id 307; Teraformacion 0 es otra habilidad: TeraformZero) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie: cada vez que entra al campo, +1 Defensa y +1 Def. Especial
// (con cartel de la habilidad). TeraShell y TeraformZero no se tocan.
extern "C" void HandlerTeraShift(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

        HandlerParam_ChangeStatStage* statChange;
        statChange = (HandlerParam_ChangeStatStage*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_STAT_STAGE, pokemonSlot);
        statChange->pokeCount = 1;
        statChange->pokeID[0] = pokemonSlot;
        statChange->stat = STATSTAGE_DEFENSE;
        statChange->volume = 1;
        BattleHandler_PopWork(serverFlow, statChange);

        statChange = (HandlerParam_ChangeStatStage*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_STAT_STAGE, pokemonSlot);
        statChange->pokeCount = 1;
        statChange->pokeID[0] = pokemonSlot;
        statChange->stat = STATSTAGE_SPECIAL_DEFENSE;
        statChange->volume = 1;
        BattleHandler_PopWork(serverFlow, statChange);

        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
    }
}
BattleEventHandlerTableEntry TeraShiftHandlers[]{
    {EVENT_SWITCH_IN, HandlerTeraShift},
};
extern "C" BattleEventHandlerTableEntry * EventAddTeraShift(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(TeraShiftHandlers);
    return TeraShiftHandlers;
}
#endif // EXPAND_ABILITIES
