#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

// ZERO TO HERO (Heroismo) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. Cuando se ha retirado del campo una vez, cada vez que vuelve a entrar y
// mientras este en el campo: Ataque y At. Especial x1,5 como MODIFICADOR DEL DANO (EVENT_ATTACKER_POWER, igual que
// Potencia o Banco), NO como estadistica escrita: sin estadistica mutada no hay nada que corromper (Truco Fuerza,
// Relevo, Transformacion, Bilis, Gas Reactivo y megaevolucion se resuelven solos). La ventana de estado lo ensena
// por tabla (StatPanel EC_HERO) leyendo work[0] de este mismo item. work[0] = 1 = heroe activo (se reinicia al entrar).
// La marca "ya se retiro una vez" es el flag de campo por Pokemon de Escudo Intrepido (BattleField dauntlessShieldFlag,
// se reinicia al empezar el combate), reutilizado porque el flag no necesita BattleUpgrade nuevo; solo chocaria si el
// mismo Pokemon tuviera las dos habilidades en el mismo combate. Solo el cartel de la habilidad al entrar.
// MEGAEVOLUCION (decision del dueno, streamers-serie-2#30): megaevolucionado (CanMegaEvolve == forma actual, la
// misma prueba del motor) no tiene efecto ni lo recupera al volver a entrar, conserve o no la habilidad.
extern "C" u8 CanMegaEvolve(BattleMon* battleMon);
static bool ZthMega(BattleMon* mon) {
    u8 mega = CanMegaEvolve(mon);
    return mega && mega == mon->form;
}
// Vuelve al campo despues de haberse retirado una vez
extern "C" void HandlerZeroToHeroSwitchIn(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) && work[0] == 0 &&
        BattleField_CheckDauntlessShieldFlag(pokemonSlot)) {
        BattleMon* mon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        if (ZthMega(mon))
            return;   // megaevolucionado: sin efecto
        work[0] = 1;
        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);
        BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
    }
}
// x1,5 al Ataque y At. Especial del portador mientras es heroe (ataques fisicos y especiales)
extern "C" void HandlerZeroToHeroPower(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[0] && pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON)) {
        u32 category = BattleEventVar_GetValue(VAR_MOVE_CATEGORY);
        if ((category == CATEGORY_PHYSICAL || category == CATEGORY_SPECIAL) &&
            !ZthMega(Handler_GetBattleMon(serverFlow, pokemonSlot))) {
            BattleEventVar_MulValue(VAR_RATIO, 6144);
        }
    }
}
// Se retira: deja de ser heroe y marca "ya se retiro una vez"
extern "C" void HandlerZeroToHeroSwitchOut(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        work[0] = 0;
        BattleField_SetDauntlessShieldFlag(pokemonSlot);
    }
}
// Se debilita, pierde la habilidad o se la anulan: deja de ser heroe (debilitarse no cuenta como retirada)
extern "C" void HandlerZeroToHeroRestore(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        work[0] = 0;
    }
}
BattleEventHandlerTableEntry ZeroToHeroHandlers[]{
    {EVENT_SWITCH_IN, HandlerZeroToHeroSwitchIn},
    {EVENT_ATTACKER_POWER, HandlerZeroToHeroPower},
    {EVENT_SWITCH_OUT_END, HandlerZeroToHeroSwitchOut},
    {EVENT_NOTIFY_FAINTED, HandlerZeroToHeroRestore},
    {EVENT_BEFORE_ABILITY_CHANGE, HandlerZeroToHeroRestore},
    {EVENT_ABILITY_NULLIFIED, HandlerZeroToHeroRestore},
};
extern "C" BattleEventHandlerTableEntry * EventAddZeroToHero(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(ZeroToHeroHandlers);
    return ZeroToHeroHandlers;
}
#endif // EXPAND_ABILITIES
