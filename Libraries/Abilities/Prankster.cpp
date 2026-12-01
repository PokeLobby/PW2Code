#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// PRANKSTER
extern "C" void HandlerPranksterUpdated(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON)) {
        work[0] = 0;
        MOVE_ID moveID = BattleEventVar_GetValue(VAR_MOVE_ID);
        if (!PML_MoveGetCategory(moveID)) {
            u8 priority = BattleEventVar_GetValue(VAR_MOVE_PRIORITY);
            BattleEventVar_RewriteValue(VAR_MOVE_PRIORITY, priority + 1);
            work[0] = 1;
        }
    }
}
// Inmunidad Siniestro (Gen 7+): solo para rivales. Sobre uno mismo (Relajo), el companero o ataques de campo/bando
// el ataque funciona. work[0] se conserva para ataques de varios objetivos y se limpia al acabar el turno.
extern "C" void HandlerPranksterImmune(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[0] == 1 &&
        pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON)) {
        // la categoria no se mira aqui: un ataque de dano llamado por un ataque de estado con prioridad (Metronomo, Ayuda)
        // tambien falla contra rivales Siniestro, como en los juegos
        MOVE_ID moveID = BattleEventVar_GetValue(VAR_MOVE_ID);

        MoveTarget moveTarget = (MoveTarget)PML_MoveGetParam(moveID, MVDATA_TARGET);
        if (moveTarget == TARGET_USER || moveTarget == TARGET_ALL || moveTarget == TARGET_FIELD ||
            moveTarget == TARGET_SIDE_ENEMY || moveTarget == TARGET_SIDE_ALLY)
            return;

        u32 defendingSlot = BattleEventVar_GetValue(VAR_DEFENDING_MON);
        if (defendingSlot == pokemonSlot || MainModule_IsAllyMonID(pokemonSlot, defendingSlot))
            return;

        BattleMon* defendingMon = Handler_GetBattleMon(serverFlow, defendingSlot);
        if (BattleMon_HasType(defendingMon, TYPE_DARK)) {
            BattleEventVar_RewriteValue(VAR_NO_EFFECT_FLAG, 1);
        }
    }
}
extern "C" void HandlerPranksterTurnEnd(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    work[0] = 0;
}
BattleEventHandlerTableEntry PranksterHandlers[]{
    {EVENT_GET_MOVE_PRIORITY, HandlerPranksterUpdated},
    {EVENT_ABILITY_CHECK_NO_EFFECT, HandlerPranksterImmune},
    {EVENT_TURN_CHECK_END, HandlerPranksterTurnEnd},
};
extern "C" BattleEventHandlerTableEntry * EventAddPranksterUpdated(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(PranksterHandlers);
    return PranksterHandlers;
}
#endif // EXPAND_ABILITIES