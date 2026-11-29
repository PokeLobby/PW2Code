#include "settings.h"
#if EXPAND_ABILITIES

#include "server_flow.h"

// GULP MISSILE (cualquier especie, sin cambio de forma; streamers-serie-2#29)
// work[0]: presa atrapada (0 = ninguna, 1 = con mas del 50 % de PS, 2 = con el 50 % o menos)
extern "C" void HandlerGulpMissileCatch(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    u32 currentSlot = BattleEventVar_GetValue(VAR_MON_ID);
    MOVE_ID moveID = BattleEventVar_GetValue(VAR_MOVE_ID);
    if (pokemonSlot == currentSlot &&
        (moveID == MOVE_SURF || moveID == MOVE_DIVE) &&
        work[0] == 0) {

        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, currentSlot);
        u32 currentHP = BattleMon_GetValue(currentMon, VALUE_CURRENT_HP);
        if (currentHP > DivideMaxHPZeroCheck(currentMon, 2u)) {
            work[0] = 1;
        }
        else {
            work[0] = 2;
        }
    }
}
extern "C" void HandlerGulpMissileDamage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    u32 defendingSlot = BattleEventVar_GetValue(VAR_DEFENDING_MON);
    if (pokemonSlot == defendingSlot && work[0] != 0) {
        u32 prey = work[0];
        work[0] = 0;

        u32 attackingSlot = BattleEventVar_GetValue(VAR_ATTACKING_MON);
        BattleMon* attackingMon = Handler_GetBattleMon(serverFlow, attackingSlot);

        HandlerParam_Damage* damage;
        damage = (HandlerParam_Damage*)BattleHandler_PushWork(serverFlow, EFFECT_DAMAGE, pokemonSlot);
        damage->pokeID = attackingSlot;
        damage->damage = DivideMaxHPZeroCheck(attackingMon, 4u);
        BattleHandler_PopWork(serverFlow, damage);

        if (prey == 1) {
            HandlerParam_ChangeStatStage* statChange;
            statChange = (HandlerParam_ChangeStatStage*)BattleHandler_PushWork(serverFlow, EFFECT_CHANGE_STAT_STAGE, pokemonSlot);
            statChange->pokeCount = 1;
            statChange->pokeID[0] = attackingSlot;
            statChange->stat = STATSTAGE_DEFENSE;
            statChange->volume = -1;
            BattleHandler_PopWork(serverFlow, statChange);
        }
        else {
            HandlerParam_AddCondition* addCondition;
            addCondition = (HandlerParam_AddCondition*)BattleHandler_PushWork(serverFlow, EFFECT_ADD_CONDITION, pokemonSlot);
            addCondition->condition = CONDITION_PARALYSIS;
            addCondition->condData = MakeBasicStatus(CONDITION_PARALYSIS);
            addCondition->almost = 0;
            addCondition->pokeID = attackingSlot;
            BattleHandler_PopWork(serverFlow, addCondition);
        }
    }
}
BattleEventHandlerTableEntry GulpMissileHandlers[]{
    {EVENT_MOVE_EXECUTE_START, HandlerGulpMissileCatch},
    {EVENT_MOVE_DAMAGE_REACTION_1, HandlerGulpMissileDamage},
};
extern "C" BattleEventHandlerTableEntry * EventAddGulpMissile(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(GulpMissileHandlers);
    return GulpMissileHandlers;
}
#endif // EXPAND_ABILITIES