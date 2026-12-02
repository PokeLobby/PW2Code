#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

// DISGUISE (Disfraz) como en novena generacion, para cualquier especie y sin cambio de forma
// (streamers-serie-2#26, ajuste #30): el primer golpe de dano que recibe en el combate no le hace dano, el
// disfraz se rompe y el portador pierde 1/8 de sus PS maximos (DivideMaxHPZeroCheck: hacia abajo, min. 1).
// UNA VEZ POR COMBATE: retirarse y volver no lo repone. El estado "roto" es un bit por slot que no se reinicia
// al salir del campo: se reutiliza supersweetSyrupFlag de BattleFieldExt (solo lo usa Dulce Jarabe; se reinicia al
// empezar el combate), asi BattleUpgrade no se recompila. Rompemoldes: lo ignora el motor (ABIL_DISGUISE esta en
// moldBreakerAffectedAbilitiesExt). Golpes multiples: solo el primero se absorbe.
// Un Sustituto activo se come el golpe (salvo Allanamiento, como en CALCDMG_Set): la habilidad no se gasta.
static b32 DisguiseSubstituteTakesHit(ServerFlow * serverFlow, u32 defendingSlot) {
    BattleMon* defendingMon = Handler_GetBattleMon(serverFlow, defendingSlot);
    if (!BattleMon_IsSubstituteActive(defendingMon))
        return 0;
    BattleMon* attackingMon = Handler_GetBattleMon(serverFlow, BattleEventVar_GetValue(VAR_ATTACKING_MON));
    return attackingMon != defendingMon && BattleMon_GetValue(attackingMon, VALUE_EFFECTIVE_ABILITY) != ABIL_INFILTRATOR;
}
extern "C" void HandlerDisguisePreventDamage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot != BattleEventVar_GetValue(VAR_DEFENDING_MON))
        return;
    if (BattleField_CheckSupersweetSyrupFlag(pokemonSlot))
        return;   // ya se rompio en este combate
    if (DisguiseSubstituteTakesHit(serverFlow, pokemonSlot))
        return;

    // General Flag set to 2 [ServerControl_ApplyDamageToRecover]: el golpe cuenta como acertado con dano 0
    // (el objetivo sigue en el conjunto: Ida y Vuelta, Casco Dentado, Vidasfera... se ejecutan)
    BattleEventVar_RewriteValue(VAR_GENERAL_USE_FLAG, 2);
    BattleField_SetSupersweetSyrupFlag(pokemonSlot);

    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
    HandlerParam_Message* message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
    BattleHandler_StrSetup(&message->str, 2u, BATTLE_DISGUISE_MSGID);
    BattleHandler_AddArg(&message->str, pokemonSlot);
    BattleHandler_PopWork(serverFlow, message);
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);

    BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
    HandlerParam_Damage* damage;
    damage = (HandlerParam_Damage*)BattleHandler_PushWork(serverFlow, EFFECT_DAMAGE, pokemonSlot);
    damage->pokeID = pokemonSlot;
    damage->damage = DivideMaxHPZeroCheck(currentMon, 8u);
    BattleHandler_PopWork(serverFlow, damage);
}
BattleEventHandlerTableEntry DisguiseHandlers[]{
    {EVENT_CHECK_DAMAGE_TO_RECOVER, HandlerDisguisePreventDamage},
};
extern "C" BattleEventHandlerTableEntry * EventAddDisguise(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(DisguiseHandlers);
    return DisguiseHandlers;
}
#endif // EXPAND_ABILITIES
