#include "settings.h"

#if EXPAND_ITEM_IDS

#include "poke_party.h"
#include "ItemExpansionIcons.h"

// Hack PokeLobby (PokeLobbyLauncher#148): ids de objeto 639..ITEM_MAX_ID. Ver ItemExpansion.S.
//
// GetItemGraphicsDatID(objeto, tipo) (arm9 0x202669c) devuelve, segun el tipo: 0 = n.o de fichero del objeto, 1 = NCGR del icono, 2 = NCLR del icono,
// 3 y 4 = ficheros del icono de bolsillo (mediante sub_2035970). Los iconos salen de una tabla del arm9 (RAM 0x2090d7c, 4 bytes por objeto: NCGR, NCLR)
// que acaba justo antes de otra tabla y no se puede ampliar; aqui se lee esa tabla para los ids originales y una propia (ItemExpansionIcons.h) para los nuevos.
// Misma logica que el original: un id mayor que el maximo se trata como 0.

extern "C" u32 sub_2035970(u32 value);

extern "C" u32 THUMB_BRANCH_GetItemGraphicsDatID(u32 item, u32 kind)
{
    if (item > ITEM_MAX_ID)
        item = 0;
    const u16* arm9Icons = (const u16*)0x2090d7c;
    switch (kind)
    {
    case 0:
        return item;
    case 1:
    case 2:
        if (item == 0)
            return kind == 1 ? 0x3FD : 0x3FE;
        if (item >= ITEM_FIRST_NEW)
            return newItemIcons[item - ITEM_FIRST_NEW][kind - 1];
        return arm9Icons[item * 2 + (kind - 1)];
    case 3:
        return ((const u16*)0x2090bf8)[sub_2035970(item) * 2];
    case 4:
        return ((const u16*)0x2090bfa)[sub_2035970(item) * 2];
    default:
        return 0;
    }
}

#endif // EXPAND_ITEM_IDS
