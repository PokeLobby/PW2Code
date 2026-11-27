#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// DISGUISE
// Hack PokeLobby (streamers-serie-2#26): con las habilidades aleatorias, Disfraz le toca a cualquier
// especie, y el manejador original solo valia para Mimikyu (y estaba sin terminar: no hacia nada para
// nadie). Ahora vale para todos y sin cambio de forma: el primer ataque de daño que recibe en el
// combate no le hace daño (el disfraz lo absorbe), sale el cartel de la habilidad y el mensaje, y a
// partir de ahi es un Pokemon normal. El estado (roto o no) vive en el work del manejador: se rehace
// al volver a salir al campo, asi que si se retira y vuelve, tiene disfraz otra vez.
extern "C" void HandlerDisguisePreventDamage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot != BattleEventVar_GetValue(VAR_DEFENDING_MON))
        return;
    if (*work)
        return;   // ya se rompio en este combate

    // General Flag set to 2 [ServerControl_ApplyDamageToRecover]: el golpe no hace daño
    BattleEventVar_RewriteValue(VAR_GENERAL_USE_FLAG, 2);
    *work = 1;

    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
    HandlerParam_Message* message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
    BattleHandler_StrSetup(&message->str, 2u, BATTLE_DISGUISE_MSGID);
    BattleHandler_AddArg(&message->str, pokemonSlot);
    BattleHandler_PopWork(serverFlow, message);
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);

#if GEN7_DISGUISE
    BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
    HandlerParam_Damage* damage;
    damage = (HandlerParam_Damage*)BattleHandler_PushWork(serverFlow, EFFECT_DAMAGE, pokemonSlot);
    damage->pokeID = pokemonSlot;
    damage->damage = DivideMaxHPZeroCheck(currentMon, 8u);
    BattleHandler_PopWork(serverFlow, damage);
#endif
}
BattleEventHandlerTableEntry DisguiseHandlers[]{
    {EVENT_CHECK_DAMAGE_TO_RECOVER, HandlerDisguisePreventDamage},
};
extern "C" BattleEventHandlerTableEntry * EventAddDisguise(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(DisguiseHandlers);
    return DisguiseHandlers;
}
#endif // EXPAND_ABILITIES
