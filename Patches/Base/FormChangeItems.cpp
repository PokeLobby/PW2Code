#include "settings.h"

#if FORM_CHANGE_ITEMS

#if !ADD_INFINITE_RARE_CANDY || !EXPAND_ITEM_IDS
#error FORM_CHANGE_ITEMS necesita ADD_INFINITE_RARE_CANDY y EXPAND_ITEM_IDS
#endif

#include "poke_party.h"
#include "poke_list.h"
#include "RegionalForms.h"

// Hack PokeLobby (PokeLobbyLauncher#149): objetos de cambio de forma regional (Alola, Galar, Hisui, Paldea; ids ITEM_FORM_FIRST..+3).
//
// Cadena: la mochila abre la lista de Pokemon con OpenPokeParty; el gancho de QoLItems.S (+0x94) mete estos ids en el modo 5 (el de la Gracidea y
// el Cristal Revelador). Al elegir un Pokemon, la lista llega al cuerpo de "uso de objeto" (PokeList_ItemOnPokemon) y, tras comprobar que el objeto
// no es de estadisticas, salta a la cadena de objetos especiales. El gancho de FormChangeItems.S entra ahi, ANTES de la comprobacion de la Gracidea,
// y llama a FormChangeItems_Use: 0 = hecho (sigue por el mismo final que la Gracidea), 1 = sin efecto (mensaje generico, sin gastar).
//
// Regla del objeto de la region R sobre un Pokemon de especie E y forma F (tabla regionalForms, generada de la lista cerrada de formas):
//  - F = forma normal (0) o forma regional de OTRA region (Meowth de Galar con el objeto de Alola) y E tiene forma de R -> pasa a la primera forma de R.
//  - F es una forma de R -> pasa a la siguiente forma de R y, tras la ultima, a la forma normal (Tauros de Paldea: combatiente -> ardiente -> acuatica -> normal).
//  - cualquier otro caso (E sin forma de R, huevo, o F no es ni la normal ni una forma regional: Mega, Modo Daruma, Raichu X...) -> sin efecto.
// ChangeForme (el de la Gracidea y el Giratina) conserva nivel, EXP, naturaleza, IV/EV, mote y ataques, recoloca la habilidad en la misma ranura de la
// ficha de la forma nueva y recalcula estadisticas y PS.

extern "C" b32 PokeParty_ChangeForme(PartyPkm* pkm, u32 form);
extern "C" void addPkmToDex(void* dexSave, PartyPkm* pkm);
extern "C" void playSeqFullVol(u32 seq);
extern "C" b32 THUMB_BRANCH_PokeList_SubItem(PokeList* pokeList, u16 itemID);

#define REGIONAL_FORM_COUNT (sizeof(regionalForms) / sizeof(regionalForms[0]))
#define FORM_ITEM_SE 0x56f   // el sonido que la lista pone al usar un objeto

// Forma a la que pasa el Pokemon con el objeto de la region, o -1 si no tiene efecto.
static int FormChangeItems_NextForm(u32 species, u32 form, u32 region)
{
	int first = -1;       // primera forma de la region
	int next = -1;        // la que sigue a la actual dentro de la region
	bool inRegion = false;
	bool known = (form == 0);

	for (u32 i = 0; i < REGIONAL_FORM_COUNT; ++i)
	{
		if (regionalForms[i].species != species)
			continue;
		if (regionalForms[i].form == form)
			known = true;
		if (regionalForms[i].region != region)
			continue;
		if (first < 0)
			first = regionalForms[i].form;
		if (inRegion && next < 0)
			next = regionalForms[i].form;
		if (regionalForms[i].form == form)
			inRegion = true;
	}

	if (!known || first < 0)
		return -1;
	if (!inRegion)
		return first;
	return next < 0 ? 0 : next;
}

// Llamado desde FormChangeItems.S al pintar el rotulo APTO / NO APTO de la lista (modo de piedra evolutiva): 1 = el amuleto le cambiaria la forma.
extern "C" u32 FormChangeItems_CanUse(PartyPkm* pkm, u32 item)
{
	if (PokeParty_GetParam(pkm, PF_IsEgg, 0))
		return 0;
	return FormChangeItems_NextForm(PokeParty_GetParam(pkm, PF_Species, 0), PokeParty_GetParam(pkm, PF_Forme, 0), item - ITEM_FORM_FIRST) >= 0 ? 1 : 0;
}

// Llamado desde FormChangeItems.S con la lista y el objeto elegido (ITEM_FORM_FIRST..+3). 0 = aplicado, 1 = sin efecto.
extern "C" u32 FormChangeItems_Use(PokeList* list, u32 item)
{
	PartyPkm* pkm = list->selectedPkm;
	if (PokeParty_GetParam(pkm, PF_IsEgg, 0))
		return 1;

	int next = FormChangeItems_NextForm(PokeParty_GetParam(pkm, PF_Species, 0), PokeParty_GetParam(pkm, PF_Forme, 0), item - ITEM_FORM_FIRST);
	if (next < 0)
		return 1;

	PokeParty_ChangeForme(pkm, (u32)next);
	addPkmToDex((void*)list->pokeListParty->field_1C, pkm);   // lo mismo que hace la Gracidea: registra la forma en la Pokedex
	playSeqFullVol(FORM_ITEM_SE);
	THUMB_BRANCH_PokeList_SubItem(list, (u16)item);    // descuenta una unidad (o nada si FORM_ITEM_CONSUMED es 0)
	return 0;
}

#endif // FORM_CHANGE_ITEMS
