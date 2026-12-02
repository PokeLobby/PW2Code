#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"
#include "server_events.h"

// ICE FACE (Cara de Hielo) como en novena generacion, para cualquier especie y sin cambio de forma
// (streamers-serie-2#28, ajuste #30): el primer golpe FISICO que recibe no le hace dano (los especiales no gastan la
// cara) y la cara se rompe, sin dano propio. NO se repone al retirarse y volver. Se repone cuando empieza a
// granizar/nevar con el portador en el campo (EVENT_AFTER_WEATHER_CHANGE) y al entrar al campo con granizo/nieve
// activo (EVENT_SWITCH_IN). El estado "rota" es un bit por slot que sobrevive a la salida del campo: se reutiliza
// paradoxAbilityFlag de BattleFieldExt (nadie lo activa en este hack; se reinicia al empezar el combate), asi
// BattleUpgrade no se recompila. Rompemoldes: lo ignora el motor (ABIL_ICE_FACE esta en la lista). Golpes
// multiples: solo el primero (fisico) se absorbe.
static void IceFaceMessage(ServerFlow * serverFlow, u32 pokemonSlot) {
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
    HandlerParam_Message* message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
    BattleHandler_StrSetup(&message->str, 2u, BATTLE_DISGUISE_MSGID);
    BattleHandler_AddArg(&message->str, pokemonSlot);
    BattleHandler_PopWork(serverFlow, message);
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
}
// Un Sustituto activo se come el golpe (salvo Allanamiento, como en CALCDMG_Set): la habilidad no se gasta.
static b32 IceFaceSubstituteTakesHit(ServerFlow * serverFlow, u32 defendingSlot) {
    BattleMon* defendingMon = Handler_GetBattleMon(serverFlow, defendingSlot);
    if (!BattleMon_IsSubstituteActive(defendingMon))
        return 0;
    BattleMon* attackingMon = Handler_GetBattleMon(serverFlow, BattleEventVar_GetValue(VAR_ATTACKING_MON));
    return attackingMon != defendingMon && BattleMon_GetValue(attackingMon, VALUE_EFFECTIVE_ABILITY) != ABIL_INFILTRATOR;
}
extern "C" void HandlerIceFacePreventDamage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot != BattleEventVar_GetValue(VAR_DEFENDING_MON))
        return;
    if (BattleEventVar_GetValue(VAR_MOVE_CATEGORY) != CATEGORY_PHYSICAL)
        return;
    if (BattleField_CheckParadoxAbilityFlag(pokemonSlot))
        return;   // la cara ya esta rota
    if (IceFaceSubstituteTakesHit(serverFlow, pokemonSlot))
        return;

    // General Flag set to 2 [ServerControl_ApplyDamageToRecover]: el golpe cuenta como acertado con dano 0
    // (el objetivo sigue en el conjunto: Ida y Vuelta, Casco Dentado, Vidasfera... se ejecutan)
    BattleEventVar_RewriteValue(VAR_GENERAL_USE_FLAG, 2);
    BattleField_SetParadoxAbilityFlag(pokemonSlot);
    IceFaceMessage(serverFlow, pokemonSlot);
}
// Cara rota y granizo/nieve activo: la repone
extern "C" void HandlerIceFaceHailCheck(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (BattleField_CheckParadoxAbilityFlag(pokemonSlot) && ServerEvent_GetWeather(serverFlow) == WEATHER_HAIL) {
        BattleField_ResetParadoxAbilityFlag(pokemonSlot);
        IceFaceMessage(serverFlow, pokemonSlot);
    }
}
// Entrada al campo con granizo/nieve ya activo
extern "C" void HandlerIceFaceSwitchIn(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID))
        HandlerIceFaceHailCheck(item, serverFlow, pokemonSlot, work);
}
BattleEventHandlerTableEntry IceFaceHandlers[]{
    {EVENT_CHECK_DAMAGE_TO_RECOVER, HandlerIceFacePreventDamage},
    {EVENT_AFTER_WEATHER_CHANGE, HandlerIceFaceHailCheck},
    {EVENT_SWITCH_IN, HandlerIceFaceSwitchIn},
};
extern "C" BattleEventHandlerTableEntry * EventAddIceFace(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(IceFaceHandlers);
    return IceFaceHandlers;
}
#endif // EXPAND_ABILITIES
