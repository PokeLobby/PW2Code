#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// Funcion del juego que usa el ataque Poder Oculto (HandlerHiddenPowerType la llama): tipo segun los IV de la ficha (arm9 0x201d7ed)
extern "C" u32 getHiddenPowerType(PartyPkm * pkm);

// TERA SHIFT (Teracambio, id 307; Teraformacion 0 es otra habilidad: TeraformZero) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie: cada vez que entra al campo cambia a monotipo del tipo de su Poder Oculto
// (el mismo que calcula el ataque, con cartel de la habilidad y el mensaje normal de cambio de tipo).
// Si ya es monotipo de ese tipo no hace nada. TeraShell y TeraformZero no se tocan.
extern "C" void HandlerTeraShift(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        u32 hpType = getHiddenPowerType(BattleMon_GetSrcData(currentMon));
        u16 newType = PokeTypePair_MakeMonotype(hpType);

        if (newType != BattleMon_GetPokeType(currentMon)) {
            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

            HandlerParam_ChangeType* changeType;
            changeType = (HandlerParam_ChangeType*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_TYPE, pokemonSlot);
            changeType->pokeType = newType;
            changeType->pokeID = pokemonSlot;
            BattleHandler_PopWork(serverFlow, changeType);

            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        }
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
