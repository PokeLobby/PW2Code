#include "settings.h"
#if EXPAND_ABILITIES

#include "Patches/BattleUpgrade/BattleEngine.h"

#include "server_flow.h"

// SCHOOLING (Banco) para cualquier especie (streamers-serie-2#30)
// Sin cambio de forma ni comprobar especie. "En banco" (work[0] = 1) cuando PS > 50 % (se deshace con PS <= 50 %) y nivel >= 20;
// se evalua al entrar y al final de cada turno (como la forma original).
// EN BANCO: Ataque y At. Especial x1,5 como MODIFICADOR DEL DANO (EVENT_ATTACKER_POWER, igual que Potencia o Monotema),
// NO como estadistica escrita. Asi no hay estadistica que corromper: Truco Fuerza/Isofuerza/Isoguardia, Relevo,
// Transformacion, Bilis, Gas Reactivo y la megaevolucion se resuelven solos (nadie guarda ni resta nada). La ventana de
// estado lo enseña por tabla como Potencia (StatPanel: EC_BANK, lee work[0] de este mismo item).
// work[0] = 1 en banco; es lo unico que se guarda. La ficha (PartyPkm) y el BattleMon no se tocan.
// Mensajes 1186 / 1189 al cruzar el umbral.
// MEGAEVOLUCION (decision del dueno, streamers-serie-2#30): mientras este megaevolucionado (CanMegaEvolve == forma
// actual, la misma prueba del motor) no se forma ni aplica el x1,5, conserve o no la habilidad.
extern "C" u8 CanMegaEvolve(BattleMon* battleMon);
static bool SchoolingMega(BattleMon* mon) {
    u8 mega = CanMegaEvolve(mon);
    return mega && mega == mon->form;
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
            work[0] = school;

            HandlerParam_Message* message;
            message = (HandlerParam_Message*)BattleHandler_PushWork(serverFlow, EFFECT_MESSAGE, pokemonSlot);
            BattleHandler_StrSetup(&message->str, 2u, msgID);
            BattleHandler_AddArg(&message->str, pokemonSlot);
            BattleHandler_PopWork(serverFlow, message);

            BattleHandler_PushRun(serverFlow, EFFECT_ABILITY_POPUP_REMOVE, pokemonSlot);
        }
    }
}
// x1,5 al Ataque y At. Especial del portador en banco (ataques fisicos y especiales)
extern "C" void HandlerSchoolingPower(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (work[0] && pokemonSlot == BattleEventVar_GetValue(VAR_ATTACKING_MON)) {
        u32 category = BattleEventVar_GetValue(VAR_MOVE_CATEGORY);
        if ((category == CATEGORY_PHYSICAL || category == CATEGORY_SPECIAL) &&
            !SchoolingMega(Handler_GetBattleMon(serverFlow, pokemonSlot))) {
            BattleEventVar_MulValue(VAR_RATIO, 6144);
        }
    }
}
// Retirarse, debilitarse, perder o que le anulen la habilidad: ya no esta en banco (no hay nada que devolver)
extern "C" void HandlerSchoolingRestore(BattleEventItem * item, ServerFlow * serverFlow, u32 pokemonSlot, u32 * work) {
    if (pokemonSlot == BattleEventVar_GetValue(VAR_MON_ID)) {
        work[0] = 0;
    }
}
BattleEventHandlerTableEntry SchoolingHandlers[]{
    {EVENT_SWITCH_IN, HandlerSchooling},
    {EVENT_TURN_CHECK_DONE, HandlerSchooling},
    {EVENT_ATTACKER_POWER, HandlerSchoolingPower},
    {EVENT_SWITCH_OUT_END, HandlerSchoolingRestore},
    {EVENT_NOTIFY_FAINTED, HandlerSchoolingRestore},
    {EVENT_BEFORE_ABILITY_CHANGE, HandlerSchoolingRestore},
    {EVENT_ABILITY_NULLIFIED, HandlerSchoolingRestore},
};
extern "C" BattleEventHandlerTableEntry * EventAddSchooling(u32 * handlerAmount) {
    *handlerAmount = ARRAY_COUNT(SchoolingHandlers);
    return SchoolingHandlers;
}
#endif // EXPAND_ABILITIES
