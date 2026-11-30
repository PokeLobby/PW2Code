#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

// POWER CONSTRUCT (Agrupamiento) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. Al final del turno, con el 50 % de PS o menos, recupera la mitad de sus
// PS maximos. UNA VEZ POR COMBATE (no por salida): se guarda en el flag de campo por Pokemon de Espiritu Intrepido
// (BattleField intrepidSwordFlag, se reinicia al empezar el combate), reutilizado porque BattleUpgrade no se
// recompila; solo chocaria si el mismo Pokemon tuviera las dos habilidades en el mismo combate.
extern "C" void HandlerPowerConstruct(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) &&
        !BattleField_CheckIntrepidSwordFlag(pokemonSlot)) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        u32 currentHP = BattleMon_GetValue(currentMon, VALUE_CURRENT_HP);

        if (!BattleMon_IsFainted(currentMon) &&
            currentHP <= DivideMaxHPZeroCheck(currentMon, 2u) &&
            !BattleMon_CheckIfMoveCondition(currentMon, CONDITION_HEALBLOCK)) {

            BattleField_SetIntrepidSwordFlag(pokemonSlot);

            HandlerParam_RecoverHP* recoverHP;
            recoverHP = (HandlerParam_RecoverHP*)BattleHandler_PushWork(serverFlow, EFFECT_RECOVER_HP, pokemonSlot);
            recoverHP->header.flags |= HANDLER_ABILITY_POPUP_FLAG;
            recoverHP->pokeID = pokemonSlot;
            recoverHP->recoverHP = DivideMaxHPZeroCheck(currentMon, 2u);
            BattleHandler_StrSetup(&recoverHP->exStr, 1u, BATTLE_POWER_CONSTRUCT_MSGID);
            BattleHandler_PopWork(serverFlow, recoverHP);
        }
    }
}
BattleEventHandlerTableEntry PowerConstructHandlers[]{
    {EVENT_TURN_CHECK_DONE, HandlerPowerConstruct},
};
extern "C" BattleEventHandlerTableEntry * EventAddPowerConstruct(u32 * handlerAmount)
{
    *handlerAmount = ARRAY_COUNT(PowerConstructHandlers);
    return PowerConstructHandlers;
}
#endif // EXPAND_ABILITIES
