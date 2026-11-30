#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// HUNGER SWITCH (Mutapetito) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. work[0] = modo: 0 normal (al entrar), 1 hambriento. Alterna al final
// de cada turno. Sin cambio de estadisticas. Rueda Aural (id 783) usada por el portador es Electrico en modo
// normal y Siniestro en modo hambriento (se reescribe el tipo en EVENT_MOVE_PARAM; el ataque no tiene DLL propia).
#define HUNGER_SWITCH_AURA_WHEEL_ID 783

extern "C" void HandlerHungerSwitch(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        work[0] = work[0] ? 0 : 1;
    }
}
extern "C" void HandlerHungerSwitchAuraWheel(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) &&
        BattleEventVar_GetValue(VAR_MOVE_ID) == HUNGER_SWITCH_AURA_WHEEL_ID) {
        BattleEventVar_RewriteValue(VAR_MOVE_TYPE, work[0] ? TYPE_DARK : TYPE_ELEC);
    }
}
BattleEventHandlerTableEntry HungerSwitchHandlers[]{
    {EVENT_TURN_CHECK_DONE, HandlerHungerSwitch},
    {EVENT_MOVE_PARAM, HandlerHungerSwitchAuraWheel},
};
extern "C" BattleEventHandlerTableEntry * EventAddHungerSwitch(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(HungerSwitchHandlers);
    return HungerSwitchHandlers;
}
#endif // EXPAND_ABILITIES
