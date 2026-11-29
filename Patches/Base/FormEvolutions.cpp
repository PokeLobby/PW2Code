#include "settings.h"

#if FORM_EVOLUTIONS

#include "poke_party.h"
#include "pml/poke_data.h"

// Hack PokeLobby (PokeLobbyLauncher#149): evoluciones de las formas regionales.
//
// El juego lee las evoluciones por ESPECIE (a/0/1/9, fichero = n.o de especie), nunca por forma: una forma regional
// evolucionaba con las reglas de su especie base y arrastraba su n.o de forma a la especie nueva (Meowth de Galar daba
// Persian "forma 2", Slowpoke de Galar daba la Mega de Slowbro...).
//
// Dos ganchos en el arm9 y una tabla (especie + forma -> destino):
//  1. CheckEvolveSpecies (0x20207b4) llama a getEvolutionInfoFile(especie, buffer) en +0xBA. Tras cargar el fichero de la
//     especie, si el Pokemon tiene una forma con filas en la tabla, las 7 entradas (metodo, parametro, especie) del buffer se
//     sustituyen por las de la tabla. El resto del motor (niveles, piedras, intercambio, amistad, dia/noche) no cambia.
//  2. setChangedPkmSpecies (0x201c7e0, el unico sitio donde se aplica la evolucion) llama en +0x12 a setNameChangedPkm(pkm,
//     especie nueva). Antes de eso se escribe la FORMA del destino segun la tabla (p. ej. Slowpoke de Galar forma 1 -> Slowbro
//     de Galar forma 2; Meowth de Galar -> Perrserker forma 0). Si no hay fila, la forma no se toca (como siempre).
// Las evoluciones exclusivas de una forma (Perrserker, Sirfetch'd, Mr. Rime, Cursola, Obstagoon, Runerigus, Overqwil,
// Sneasler, Clodsire) se quitan de los ficheros de las especies base en a/0/1/9 (formas-regionales/evoluciones.py).
//
// Metodos de evolucion (los del motor de Gen 5): 1 amistad, 4 nivel, 5 intercambio, 6 intercambio con objeto, 8 piedra,
// 19 nivel de dia con objeto. Condiciones oficiales que no existen en Gen 5 se sustituyen como ya hace el hack con las
// evoluciones de Gen 6-9 (auditoria de Launcher#47): nivel 36 (objeto inexistente, golpes criticos, dano recibido...).

// Objetos nuevos (PokeLobbyLauncher#149/#47), ids de ItemExpansionIcons.h / tools/montaje/objetos-evo/objetos_evo_lib.py
#define ITEM_ICE_STONE 659
#define ITEM_GALARICA_CUFF 660
#define ITEM_GALARICA_WREATH 661

enum
{
	EVO_FRIENDSHIP = 1,
	EVO_LEVEL = 4,
	EVO_TRADE = 5,
	EVO_TRADE_ITEM = 6,
	EVO_ITEM = 8,
	EVO_ITEM_DAY = 19
};

struct EvolutionEntry
{
	u16 method;
	u16 param;
	u16 species;
};

#define EVO_ENTRIES 7 // el motor recorre 7 entradas de 6 bytes

struct FormEvolutionRow
{
	u16 species;   // especie de origen
	u8 form;       // forma de origen
	u8 destForm;   // forma del destino
	u16 method;
	u16 param;
	u16 dest;      // especie de destino
};

#define FE(species, form, method, param, dest, destForm) { species, form, destForm, method, param, dest }

static const FormEvolutionRow formEvolutions[] = {
	// ---- Alola
	FE(19, 1, EVO_LEVEL, 20, 20, 1),            // Rattata  -> Raticate        (oficial: nivel 20 de noche)
	FE(27, 1, EVO_ITEM, ITEM_ICE_STONE, 28, 1), // Sandshrew -> Sandslash      (Piedra Hielo, id 659)
	FE(37, 1, EVO_ITEM, ITEM_ICE_STONE, 38, 1), // Vulpix   -> Ninetales       (Piedra Hielo)
	FE(50, 1, EVO_LEVEL, 26, 51, 1),            // Diglett  -> Dugtrio
	FE(52, 1, EVO_FRIENDSHIP, 0, 53, 1),        // Meowth   -> Persian         (oficial: amistad)
	FE(74, 1, EVO_LEVEL, 25, 75, 1),            // Geodude  -> Graveler
	FE(75, 1, EVO_TRADE, 0, 76, 1),             // Graveler -> Golem           (intercambio)
	FE(88, 1, EVO_LEVEL, 38, 89, 1),            // Grimer   -> Muk
	// ---- Galar
	FE(52, 2, EVO_LEVEL, 28, 863, 0),           // Meowth   -> Perrserker
	FE(77, 1, EVO_LEVEL, 40, 78, 1),            // Ponyta   -> Rapidash
	FE(79, 1, EVO_ITEM, ITEM_GALARICA_CUFF, 80, 2),   // Slowpoke -> Slowbro (Brazal Galanuez, id 660; la forma 1 de Slowbro es la Mega)
	FE(79, 1, EVO_ITEM, ITEM_GALARICA_WREATH, 199, 1), // Slowpoke -> Slowking (Corona Galanuez, id 661)
	FE(83, 1, EVO_LEVEL, 36, 865, 0),           // Farfetch'd -> Sirfetch'd    (oficial: 3 golpes criticos en un combate)
	FE(122, 1, EVO_LEVEL, 42, 866, 0),          // Mr. Mime -> Mr. Rime
	FE(222, 1, EVO_LEVEL, 38, 864, 0),          // Corsola  -> Cursola
	FE(263, 1, EVO_LEVEL, 20, 264, 1),          // Zigzagoon -> Linoone
	FE(264, 1, EVO_LEVEL, 35, 862, 0),          // Linoone  -> Obstagoon       (oficial: nivel 35 de noche)
	FE(554, 1, EVO_ITEM, ITEM_ICE_STONE, 555, 2), // Darumaka -> Darmanitan    (Piedra Hielo; la forma 1 de Darmanitan es el Modo Daruma)
	FE(562, 1, EVO_LEVEL, 36, 867, 0),          // Yamask   -> Runerigus       (oficial: 49 de dano recibido y pasar bajo el arco)
	// ---- Hisui
	FE(58, 1, EVO_ITEM, 82, 59, 1),             // Growlithe -> Arcanine       (Piedra Fuego)
	FE(100, 1, EVO_ITEM, 85, 101, 1),           // Voltorb  -> Electrode       (Piedra Hoja)
	FE(211, 1, EVO_LEVEL, 36, 904, 0),          // Qwilfish -> Overqwil        (oficial: usar Mil Puas en estilo fuerte 20 veces)
	FE(215, 1, EVO_ITEM_DAY, 326, 903, 0),      // Sneasel  -> Sneasler        (Garrafilada de dia)
	FE(570, 1, EVO_LEVEL, 30, 571, 1),          // Zorua    -> Zoroark
	FE(705, 1, EVO_LEVEL, 50, 706, 1),          // Sliggoo  -> Goodra          (oficial: nivel 50 con lluvia)
	// ---- Paldea
	FE(194, 1, EVO_LEVEL, 20, 980, 0),          // Wooper   -> Clodsire

#if FORM_EVOLUTIONS_BASE_TO_REGIONAL
	// Base normal -> forma regional. En los juegos depende de la region; aqui NO se usan (FORM_EVOLUTIONS_BASE_TO_REGIONAL 0).
	// Con la opcion a 1, estas filas SUSTITUYEN la evolucion de la especie base (el forma 0 pasa siempre a la regional).
	FE(25, 0, EVO_ITEM, 83, 26, 3),             // Pikachu  -> Raichu de Alola (Piedra Trueno)
	FE(102, 0, EVO_ITEM, 85, 103, 1),           // Exeggcute -> Exeggutor de Alola
	FE(104, 0, EVO_LEVEL, 28, 105, 1),          // Cubone   -> Marowak de Alola
	FE(109, 0, EVO_LEVEL, 35, 110, 1),          // Koffing  -> Weezing de Galar
	FE(156, 0, EVO_LEVEL, 36, 157, 1),          // Quilava  -> Typhlosion de Hisui
	FE(502, 0, EVO_LEVEL, 36, 503, 1),          // Dewott   -> Samurott de Hisui
	FE(548, 0, EVO_ITEM, 80, 549, 1),           // Petilil  -> Lilligant de Hisui (Piedra Solar)
	FE(627, 0, EVO_LEVEL, 54, 628, 1),          // Rufflet  -> Braviary de Hisui
	FE(704, 0, EVO_LEVEL, 40, 705, 1),          // Goomy    -> Sliggoo de Hisui
	FE(712, 0, EVO_LEVEL, 37, 713, 1),          // Bergmite -> Avalugg de Hisui
	FE(723, 0, EVO_LEVEL, 34, 724, 1),          // Dartrix  -> Decidueye de Hisui
#endif
};

extern "C" void getEvolutionInfoFile(u32 species, void* buffer);   // 0x2020c68: lee el fichero de a/0/1/9 de la especie
extern "C" void setNameChangedPkm(PartyPkm* pkm, u32 species);      // 0x201c808: cambia la especie (y recalcula la habilidad)

static u32 PkmGet(PartyPkm* pkm, PkmField field)
{
	return PML_PkmGetParam(&pkm->Base, field, 0);
}

// Llamado desde CheckEvolveSpecies en lugar de getEvolutionInfoFile (la shim de FormEvolutions.S pasa el Pokemon, r7).
extern "C" void FormEvolutions_Load(u32 species, EvolutionEntry* buffer, PartyPkm* pkm)
{
	getEvolutionInfoFile(species, buffer);

	u32 form = PkmGet(pkm, PF_Forme);
	u32 count = 0;
	for (u32 i = 0; i < (sizeof(formEvolutions) / sizeof(formEvolutions[0])); ++i)
	{
		const FormEvolutionRow* row = &formEvolutions[i];
		if (row->species != species || row->form != form)
			continue;
		if (count == 0)
			for (u32 j = 0; j < EVO_ENTRIES; ++j)
				buffer[j].method = buffer[j].param = buffer[j].species = 0;
		if (count < EVO_ENTRIES)
		{
			buffer[count].method = row->method;
			buffer[count].param = row->param;
			buffer[count].species = row->dest;
			++count;
		}
	}
}

// Sustituye al bl setNameChangedPkm de setChangedPkmSpecies: fija la forma del destino y cambia la especie.
extern "C" void THUMB_BRANCH_LINK_setChangedPkmSpecies_0x12(PartyPkm* pkm, u32 newSpecies)
{
	u32 oldSpecies = PkmGet(pkm, PF_Species);
	u32 oldForm = PkmGet(pkm, PF_Forme);
	for (u32 i = 0; i < (sizeof(formEvolutions) / sizeof(formEvolutions[0])); ++i)
	{
		const FormEvolutionRow* row = &formEvolutions[i];
		if (row->species == oldSpecies && row->form == oldForm && row->dest == newSpecies)
		{
			PML_PkmSetParam(&pkm->Base, PF_Forme, row->destForm);
			break;
		}
	}
	setNameChangedPkm(pkm, newSpecies);
}

#endif // FORM_EVOLUTIONS
