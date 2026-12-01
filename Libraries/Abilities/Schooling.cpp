#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// SCHOOLING (Banco) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. "En banco" (work[0] = 1) cuando PS > 50 % (se deshace con PS <= 50 %) y nivel >= 20; se evalua al
// entrar y al final de cada turno (como la forma original). En banco: Ataque y At. Especial REALES del BattleMon
// x1,5 hacia abajo (EFFECT_SET_STAT, como Cambio Tactico), asi la ventana de estado los enseña (170 > 255) y
// Niebla/Relevo/Ignorante no los tocan. Se guarda lo SUMADO (work[1] = Ataque, work[2] = At. Especial) y al salir
// del banco, retirarse, debilitarse o cambiar de habilidad se RESTA exactamente eso (min. 1), no "vuelve al valor de
// la ficha": otro efecto que haya tocado la estadistica entre medias (Truco Fuerza, Isofuerza) se respeta.
// work[0] impide aplicarlo dos veces. La ficha (PartyPkm) no se toca.
// Mensajes 1186 / 1189 al cruzar el umbral.
// MEGAEVOLUCION (decision del dueno, streamers-serie-2#30): al megaevolucionar pierde el efecto. BattleMon_ChangeForm
// recarga las estadisticas del BattleMon desde la ficha de la forma nueva (el bonus desaparece solo), asi que NO se
// resta nada, y mientras este megaevolucionado (CanMegaEvolve == forma actual, la misma prueba del motor) no vuelve a
// aplicarse (ni al entrar ni al fin de turno), conserve o no la habilidad. Tambien: si las estadisticas actuales son
// iguales a las de la ficha (recarga por otro cambio de forma) no se resta de mas.
extern "C" u8 CanMegaEvolve(BattleMon* battleMon);
static bool SchoolingMega(BattleMon* mon) {
    u8 mega = CanMegaEvolve(mon);
    return mega && mega == mon->form;
}
// true si el BattleMon se ha recargado de la ficha (Ataque y At. Especial actuales = los de la ficha): el bonus ya no esta
static bool SchoolingReloaded(BattleMon* mon);
static u16 SchoolingStat(BattleMon* mon, BattleMonValue stat) {
    return (u16)BattleMon_GetRealStat(mon, stat);
}
static bool SchoolingReloaded(BattleMon* mon) {
    PartyPkm* src = BattleMon_GetSrcData(mon);
    if (!src)
        return false;
    return SchoolingStat(mon, VALUE_ATTACK_STAT) == PokeParty_GetParam(src, PF_ATK, nullptr) &&
           SchoolingStat(mon, VALUE_SPECIAL_ATTACK_STAT) == PokeParty_GetParam(src, PF_SPA, nullptr);
}
static void SchoolingSetStats(ServerFlow* serverFlow, u32 pokemonSlot, BattleMon* mon, u32 newAtk, u32 newSpA) {
    HandlerParam_SetStat* setStat;
    setStat = (HandlerParam_SetStat*)BattleHandler_PushWork(serverFlow, EFFECT_SET_STAT, pokemonSlot);
    setStat->battleSlot = (u8)pokemonSlot;
    setStat->attack = (u16)newAtk;
    setStat->spAttack = (u16)newSpA;
    // las que no se tocan se reenvian tal cual, por si el motor lee todos los campos aunque la mascara no los marque
    setStat->defense = SchoolingStat(mon, VALUE_DEFENSE_STAT);
    setStat->spDefense = SchoolingStat(mon, VALUE_SPECIAL_DEFENSE_STAT);
    setStat->speed = SchoolingStat(mon, VALUE_SPEED_STAT);
    setStat->flags = 0x05;   // bit 0 = Ataque, bit 2 = At. Especial
    BattleHandler_PopWork(serverFlow, setStat);
}
// Quita lo sumado (si estaba en banco). Devuelve true si habia algo que quitar.
static bool SchoolingRemove(ServerFlow* serverFlow, u32 pokemonSlot, u32* work) {
    if (!work[0])
        return false;
    BattleMon* mon = Handler_GetBattleMon(serverFlow, pokemonSlot);
    if (!SchoolingMega(mon) && !SchoolingReloaded(mon)) {
        u32 atk = SchoolingStat(mon, VALUE_ATTACK_STAT);
        u32 spa = SchoolingStat(mon, VALUE_SPECIAL_ATTACK_STAT);
        atk = atk > work[1] + 1 ? atk - work[1] : 1;
        spa = spa > work[2] + 1 ? spa - work[2] : 1;
        SchoolingSetStats(serverFlow, pokemonSlot, mon, atk, spa);
    }
    work[0] = 0;
    work[1] = 0;
    work[2] = 0;
    return true;
}
extern "C" void HandlerSchooling(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        BattleMon* currentMon = Handler_GetBattleMon(serverFlow, pokemonSlot);
        if (BattleMon_IsFainted(currentMon) || SchoolingMega(currentMon)) {
            return;   // megaevolucionado: sin efecto
        }
        u32 school = 0;
        u16 msgID = BATTLE_SCHOOLING_INACTIVE_MSGID;
        if (currentMon->level >= 20 &&
            BattleMon_GetValue(currentMon, VALUE_CURRENT_HP) > DivideMaxHPZeroCheck(currentMon, 2u)) {
            school = 1;
            msgID = BATTLE_SCHOOLING_ACTIVE_MSGID;
        }

        if (school != work[0]) {
            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_ADD, pokemonSlot);

            if (school) {
                u32 atk = SchoolingStat(currentMon, VALUE_ATTACK_STAT);
                u32 spa = SchoolingStat(currentMon, VALUE_SPECIAL_ATTACK_STAT);
                u32 newAtk = atk + atk / 2;
                u32 newSpA = spa + spa / 2;
                if (newAtk > 0xFFFF) newAtk = 0xFFFF;
                if (newSpA > 0xFFFF) newSpA = 0xFFFF;
                work[1] = newAtk - atk;
                work[2] = newSpA - spa;
                work[0] = 1;
                SchoolingSetStats(serverFlow, pokemonSlot, currentMon, newAtk, newSpA);
            }
            else {
                SchoolingRemove(serverFlow, pokemonSlot, work);
            }

            HandlerParam_Message* message;
            message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
            BattleHandler_StrSetup(&message->str, 2u, msgID);
            BattleHandler_AddArg(&message->str, pokemonSlot);
            BattleHandler_PopWork(serverFlow, message);

            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        }
    }
}
// Retirarse, debilitarse o perder la habilidad: devuelve lo sumado (sin mensaje)
extern "C" void HandlerSchoolingRestore(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        SchoolingRemove(serverFlow, pokemonSlot, work);
    }
}
BattleEventHandlerTableEntry SchoolingHandlers[]{
    {EVENT_SWITCH_IN, HandlerSchooling},
    {EVENT_TURN_CHECK_DONE, HandlerSchooling},
    {EVENT_SWITCH_OUT_END, HandlerSchoolingRestore},
    {EVENT_NOTIFY_FAINTED, HandlerSchoolingRestore},
    {EVENT_BEFORE_ABILITY_CHANGE, HandlerSchoolingRestore},
};
extern "C" BattleEventHandlerTableEntry * EventAddSchooling(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(SchoolingHandlers);
    return SchoolingHandlers;
}
#endif // EXPAND_ABILITIES
