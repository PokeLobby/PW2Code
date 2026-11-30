#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

// ZERO TO HERO (Heroismo) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. Cuando se ha retirado del campo una vez, desde que vuelve y el resto
// del combate: Ataque y At. Especial x1,5 (ZERO_TO_HERO_MULT, ratio 6144/4096). La marca "ya se retiro una vez" es
// el flag de campo por Pokemon de Escudo Intrepido (BattleField dauntlessShieldFlag, se reinicia al empezar el
// combate), reutilizado porque BattleUpgrade no se recompila; solo chocaria si el mismo Pokemon tuviera las dos
// habilidades en el mismo combate. No hay mensaje propio de transformacion.
#define ZERO_TO_HERO_MULT 6144

extern "C" void HandlerZeroToHeroSwitchOut(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        BattleField_SetDauntlessShieldFlag(pokemonSlot);
    }
}
extern "C" void HandlerZeroToHeroAttack(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON) &&
        BattleField_CheckDauntlessShieldFlag(pokemonSlot)) {
        BattleEventVar_MulValue(VAR_RATIO, ZERO_TO_HERO_MULT);
    }
}
BattleEventHandlerTableEntry ZeroToHeroHandlers[]{
    {EVENT_SWITCH_OUT_END, HandlerZeroToHeroSwitchOut},
    {EVENT_ATTACKER_POWER, HandlerZeroToHeroAttack},
};
extern "C" BattleEventHandlerTableEntry * EventAddZeroToHero(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(ZeroToHeroHandlers);
    return ZeroToHeroHandlers;
}
#endif // EXPAND_ABILITIES
