#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"
#include "server_events.h"

// ICE FACE
// Hack PokeLobby (streamers-serie-2#28): con las habilidades aleatorias, Cara de Hielo le toca a
// cualquier especie, y el manejador original solo valia para Eiscue (y estaba sin terminar). Ahora vale
// para todos y sin cambio de forma: el primer golpe FISICO que recibe no le hace daño (los especiales no
// gastan la cara), con cartel de la habilidad y mensaje. El estado (cara rota o no) vive en el work del
// manejador: se repone al volver a salir al campo y tambien al empezar a granizar.
static void IceFaceMessage(ServerFlow * serverFlow, u32 pokemonSlot) {
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
    HandlerParam_Message* message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
    BattleHandler_StrSetup(&message->str, 2u, BATTLE_DISGUISE_MSGID);
    BattleHandler_AddArg(&message->str, pokemonSlot);
    BattleHandler_PopWork(serverFlow, message);
    BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
}
extern "C" void HandlerIceFacePreventDamage(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot != BattleEventVar_GetValue(VAR_DEFENDING_MON))
        return;
    if (BattleEventVar_GetValue(VAR_MOVE_CATEGORY) != CATEGORY_PHYSICAL)
        return;
    if (*work)
        return;   // la cara ya esta rota

    // General Flag set to 2 [ServerControl_ApplyDamageToRecover]: el golpe no hace daño
    BattleEventVar_RewriteValue(VAR_GENERAL_USE_FLAG, 2);
    *work = 1;
    IceFaceMessage(serverFlow, pokemonSlot);
}
extern "C" void HandlerIceFaceHailCheck(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (*work && ServerEvent_GetWeather(serverFlow) == WEATHER_HAIL) {
        *work = 0;
        IceFaceMessage(serverFlow, pokemonSlot);
    }
}
BattleEventHandlerTableEntry IceFaceHandlers[]{
    {EVENT_CHECK_DAMAGE_TO_RECOVER, HandlerIceFacePreventDamage},
    {EVENT_AFTER_WEATHER_CHANGE, HandlerIceFaceHailCheck},
};
extern "C" BattleEventHandlerTableEntry * EventAddIceFace(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(IceFaceHandlers);
    return IceFaceHandlers;
}
#endif // EXPAND_ABILITIES
