#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"
#include "Patches/BattleUpgrade/include/BattleField.h"

#include "server_flow.h"

// ZERO TO HERO (Heroismo) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. Cuando se ha retirado del campo una vez, cada vez que vuelve a entrar y
// mientras este en el campo: Ataque y At. Especial REALES del BattleMon x1,5 hacia abajo (EFFECT_SET_STAT, como
// Cambio Tactico), asi la ventana de estado los enseña y Niebla/Relevo/Ignorante no los tocan. Se guarda lo SUMADO
// (work[1] = Ataque, work[2] = At. Especial; work se reinicia al entrar) y al retirarse, debilitarse o perder la
// habilidad se RESTA exactamente eso (min. 1): otro efecto que haya tocado la estadistica se respeta. work[0]
// impide aplicarlo dos veces. La ficha (PartyPkm) no se toca. La marca "ya se retiro una vez" es el flag de campo
// por Pokemon de Escudo Intrepido (BattleField dauntlessShieldFlag, se reinicia al empezar el combate), reutilizado
// porque BattleUpgrade no se recompila; solo chocaria si el mismo Pokemon tuviera las dos habilidades en el
// mismo combate. Sin mensaje propio (solo el cartel de la habilidad al entrar).
// MEGAEVOLUCION (decision del dueno, streamers-serie-2#30): al megaevolucionar pierde el efecto. BattleMon_ChangeForm
// recarga las estadisticas del BattleMon desde la ficha de la forma nueva (el bonus desaparece solo), asi que NO se
// resta nada, y mientras este megaevolucionado (CanMegaEvolve == forma actual, la misma prueba del motor) no vuelve a
// aplicarse al volver a entrar, conserve o no la habilidad. Tambien: si las estadisticas actuales son iguales a las de
// la ficha (recarga por otro cambio de forma) no se resta de mas.
extern "C" u8 CanMegaEvolve(BattleMon* battleMon);
static u16 ZthStat(BattleMon* mon, BattleMonValue stat) {
    return (u16)BattleMon_GetRealStat(mon, stat);
}
static bool ZthMega(BattleMon* mon) {
    u8 mega = CanMegaEvolve(mon);
    return mega && mega == mon->form;
}
static bool ZthReloaded(BattleMon* mon) {
    PartyPkm* src = BattleMon_GetSrcData(mon);
    if (!src)
        return false;
    return ZthStat(mon, VALUE_ATTACK_STAT) == PokeParty_GetParam(src, PF_ATK, nullptr) &&
           ZthStat(mon, VALUE_SPECIAL_ATTACK_STAT) == PokeParty_GetParam(src, PF_SPA, nullptr);
}
static void ZthSetStats(ServerFlow* serverFlow, u32 pokemonSlot, BattleMon* mon, u32 newAtk, u32 newSpA, bool popup) {
    HandlerParam_SetStat* setStat;
    setStat = (HandlerParam_SetStat*)BattleHandler_PushWork(serverFlow, EFFECT_SET_STAT, pokemonSlot);
    if (popup) {
        setStat->header.flags |= HANDLER_ABILITY_POPUP_FLAG;
    }
    setStat->battleSlot = (u8)pokemonSlot;
    setStat->attack = (u16)newAtk;
    setStat->spAttack = (u16)newSpA;
    setStat->defense = ZthStat(mon, VALUE_DEFENSE_STAT);
    setStat->spDefense = ZthStat(mon, VALUE_SPECIAL_DEFENSE_STAT);
    setStat->speed = ZthStat(mon, VALUE_SPEED_STAT);
    setStat->flags = 0x05;   // bit 0 = Ataque, bit 2 = At. Especial
    BattleHandler_PopWork(serverFlow, setStat);
}
static void ZthRemove(ServerFlow* serverFlow, u32 pokemonSlot, u32* work) {
    if (!work[0])
        return;
    BattleMon* mon = Handler_GetBattleMon(serverFlow, pokemonSlot);
    if (!ZthMega(mon) && !ZthReloaded(mon)) {
        u32 atk = ZthStat(mon, VALUE_ATTACK_STAT);
        u32 spa = ZthStat(mon, VALUE_SPECIAL_ATTACK_STAT);
        atk = atk > work[1] + 1 ? atk - work[1] : 1;
        spa = spa > work[2] + 1 ? spa - work[2] : 1;
        ZthSetStats(serverFlow, pokemonSlot, mon, atk, spa, false);
    }
    work[0] = 0;
    work[1] = 0;
    work[2] = 0;
}
// Vuelve al campo despues de haberse retirado una vez
extern "C" void HandlerZeroToHeroSwitchIn(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID) && work[0] == 0 &&
        BattleField_CheckDauntlessShieldFlag(pokemonSlot)) {
        BattleMon* mon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        if (ZthMega(mon))
            return;   // megaevolucionado: sin efecto
        u32 atk = ZthStat(mon, VALUE_ATTACK_STAT);
        u32 spa = ZthStat(mon, VALUE_SPECIAL_ATTACK_STAT);
        u32 newAtk = atk + atk / 2;
        u32 newSpA = spa + spa / 2;
        if (newAtk > 0xFFFF) newAtk = 0xFFFF;
        if (newSpA > 0xFFFF) newSpA = 0xFFFF;
        work[1] = newAtk - atk;
        work[2] = newSpA - spa;
        work[0] = 1;
        ZthSetStats(serverFlow, pokemonSlot, mon, newAtk, newSpA, true);
    }
}
// Se retira: devuelve lo sumado y marca "ya se retiro una vez"
extern "C" void HandlerZeroToHeroSwitchOut(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        ZthRemove(serverFlow, pokemonSlot, work);
        BattleField_SetDauntlessShieldFlag(pokemonSlot);
    }
}
// Se debilita o pierde la habilidad: devuelve lo sumado (debilitarse no cuenta como retirada)
extern "C" void HandlerZeroToHeroRestore(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        ZthRemove(serverFlow, pokemonSlot, work);
    }
}
BattleEventHandlerTableEntry ZeroToHeroHandlers[]{
    {EVENT_SWITCH_IN, HandlerZeroToHeroSwitchIn},
    {EVENT_SWITCH_OUT_END, HandlerZeroToHeroSwitchOut},
    {EVENT_NOTIFY_FAINTED, HandlerZeroToHeroRestore},
    {EVENT_BEFORE_ABILITY_CHANGE, HandlerZeroToHeroRestore},
};
extern "C" BattleEventHandlerTableEntry * EventAddZeroToHero(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(ZeroToHeroHandlers);
    return ZeroToHeroHandlers;
}
#endif // EXPAND_ABILITIES
