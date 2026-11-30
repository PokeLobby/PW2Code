#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// SCHOOLING (Banco) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. "En banco" (work[0] = 1) cuando PS > 25 % y nivel >= 20; se evalua al
// entrar y al final de cada turno (como la forma original). En banco: Ataque y At. Especial x1,5 (SCHOOLING_MULT,
// ratio 6144/4096 sobre la estadistica ofensiva). Fuera de banco, nada. Mensajes 1186 / 1189 al cruzar el umbral.
#define SCHOOLING_MULT 6144

extern "C" void HandlerSchooling(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        if (BattleMon_IsFainted(currentMon)) {
            return;
        }
        u32 school = 0;
        u16 msgID = BATTLE_SCHOOLING_INACTIVE_MSGID;
        if (currentMon->level >= 20 &&
            BattleMon_GetValue(currentMon, VALUE_CURRENT_HP) > DivideMaxHPZeroCheck(currentMon, 4u)) {
            school = 1;
            msgID = BATTLE_SCHOOLING_ACTIVE_MSGID;
        }

        if (school != work[0]) {
            work[0] = school;
            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

            HandlerParam_Message* message;
            message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
            BattleHandler_StrSetup(&message->str, 2u, msgID);
            BattleHandler_AddArg(&message->str, pokemonSlot);
            BattleHandler_PopWork(serverFlow, message);

            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        }
    }
}
extern "C" void HandlerSchoolingAttack(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON) && work[0]) {
        BattleEventVar_MulValue(VAR_RATIO, SCHOOLING_MULT);
    }
}
BattleEventHandlerTableEntry SchoolingHandlers[]{
    {EVENT_SWITCH_IN, HandlerSchooling},
    {EVENT_TURN_CHECK_DONE, HandlerSchooling},
    {EVENT_ATTACKER_POWER, HandlerSchoolingAttack},
};
extern "C" BattleEventHandlerTableEntry * EventAddSchooling(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(SchoolingHandlers);
    return SchoolingHandlers;
}
#endif // EXPAND_ABILITIES
