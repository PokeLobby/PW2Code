.thumb

#include "settings.h"

#if EXPAND_ITEM_IDS

@ Hack PokeLobby (PokeLobbyLauncher#148): ids de objeto por encima de 638 (las megapiedras de Leyendas Z-A que no caben en los huecos de 441-536).
@ El juego comprueba "id > 0x27E" (638) en 14 sitios del arm9 y en 14 de los overlays; aqui se suben al nuevo maximo ITEM_MAX_ID (settings.h).
@ Cada FULL_COPY pisa el literal de 32 bits de la comparacion (la instruccion ldr ya apunta a el). Lista (direccion del literal -> funcion):
@   arm9: 0x2008534 BagSave_GetFreeSpaceItemCount (bucle 0..max), 0x2008968 relleno del array de objetos del menu (memset de max+1 bytes),
@         0x2009a34 y 0x2014354/0x20143b8 (objeto equipado/registrado valido), 0x201e3c8 y 0x201e97c (PokeParty_GetParam/SetParam del objeto),
@         0x2026764 / 0x20267b0 / 0x20267e8 / 0x2026818 (lectura de a/0/2/4 y de los textos de nombre y descripcion).
@   GetItemGraphicsDatID (0x202669c) se sustituye entera (ItemExpansion.cpp): el icono sale de una tabla del arm9 de 639 entradas que no se puede ampliar.
@   Se dejan como estan 0x2026cc0 y 0x2026cf0 (tablas de bits de 80 bytes: un id mayor devuelve su valor por defecto) y los literales 0x27E-0x280 que no son objetos
@   (mensajes y especies: ovl 12, 36 @0x21be56c, 167 x3, 168, 169, 182, 195, 214, 262, 293).
@ Los overlays se parchean con el nombre FULL_COPY_<overlay>_0x<direccion>.

#define LIMITE ITEM_MAX_ID

FULL_COPY_BagSave_GetFreeSpaceItemCount_0x28:
    .hword LIMITE, 0
    .size FULL_COPY_BagSave_GetFreeSpaceItemCount_0x28, . - FULL_COPY_BagSave_GetFreeSpaceItemCount_0x28

FULL_COPY_BagSave_ClearItemEntry_0x54:
    .hword LIMITE + 1, 0
    .size FULL_COPY_BagSave_ClearItemEntry_0x54, . - FULL_COPY_BagSave_ClearItemEntry_0x54

FULL_COPY_dword_2009A34_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_2009A34_0x0, . - FULL_COPY_dword_2009A34_0x0

FULL_COPY_dword_2014354_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_2014354_0x0, . - FULL_COPY_dword_2014354_0x0

FULL_COPY_dword_20143B8_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_20143B8_0x0, . - FULL_COPY_dword_20143B8_0x0

FULL_COPY_dword_201E3C8_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_201E3C8_0x0, . - FULL_COPY_dword_201E3C8_0x0

FULL_COPY_dword_201E97C_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_201E97C_0x0, . - FULL_COPY_dword_201E97C_0x0

FULL_COPY_PML_ItemArcHandleReadFile_0xC:
    .hword LIMITE, 0
    .size FULL_COPY_PML_ItemArcHandleReadFile_0xC, . - FULL_COPY_PML_ItemArcHandleReadFile_0xC

FULL_COPY_PML_ItemReadDataFile_0x44:
    .hword LIMITE, 0
    .size FULL_COPY_PML_ItemReadDataFile_0x44, . - FULL_COPY_PML_ItemReadDataFile_0x44

FULL_COPY_setItemNameToStrbuf_0x2C:
    .hword LIMITE, 0
    .size FULL_COPY_setItemNameToStrbuf_0x2C, . - FULL_COPY_setItemNameToStrbuf_0x2C

FULL_COPY_dword_2026818_0x0:
    .hword LIMITE, 0
    .size FULL_COPY_dword_2026818_0x0, . - FULL_COPY_dword_2026818_0x0

@ ---- overlays
FULL_COPY_33_0x2178254:                 @ script: dar objeto (BagSave_AddItem)
    .hword LIMITE, 0
    .size FULL_COPY_33_0x2178254, . - FULL_COPY_33_0x2178254

FULL_COPY_36_0x21A0F08:                 @ objeto de los Pokemon de entrenador
    .hword LIMITE, 0
    .size FULL_COPY_36_0x21A0F08, . - FULL_COPY_36_0x21A0F08

@ Icono de objeto de la tienda (ovl 36, ShopUI_LoadItemSprite 0x21accdc) e icono de objeto de ovl 60 (0x21e73bc): estas dos funciones cargan el literal 0x27E en r4 y
@ lo usan ADEMAS como base de los desplazamientos de su estructura ([r5 + r4 - 0x5e], etc.); subir el literal (como en los demas sitios) desplazaba esos punteros y la
@ tienda se quedaba en blanco y se colgaba. El literal se deja en 0x27E y se cambia la comprobacion "id > 638" (cmp r6, r4 + bhi) por "id >= 1024" (lsrs r7, r6, #10 + bne;
@ r7 esta libre ahi). Un id entre 683 y 1023 llega a GetItemGraphicsDatID, que lo trata como 0 (icono vacio).
FULL_COPY_36_0x21ACCE6:
    .hword 0x0AB7, 0xD132
    .size FULL_COPY_36_0x21ACCE6, . - FULL_COPY_36_0x21ACCE6

FULL_COPY_60_0x21E73C6:                 @ icono de objeto (ovl 60), mismo caso que la tienda
    .hword 0x0AB7, 0xD133
    .size FULL_COPY_60_0x21E73C6, . - FULL_COPY_60_0x21E73C6

FULL_COPY_142_0x21A04A8:                @ menu de la mochila: acciones sobre un objeto
    .hword LIMITE, 0
    .size FULL_COPY_142_0x21A04A8, . - FULL_COPY_142_0x21A04A8

FULL_COPY_142_0x21A0548:
    .hword LIMITE, 0
    .size FULL_COPY_142_0x21A0548, . - FULL_COPY_142_0x21A0548

FULL_COPY_142_0x21A05B4:
    .hword LIMITE, 0
    .size FULL_COPY_142_0x21A05B4, . - FULL_COPY_142_0x21A05B4

FULL_COPY_142_0x21A0678:
    .hword LIMITE, 0
    .size FULL_COPY_142_0x21A0678, . - FULL_COPY_142_0x21A0678

FULL_COPY_142_0x21A0758:
    .hword LIMITE, 0
    .size FULL_COPY_142_0x21A0758, . - FULL_COPY_142_0x21A0758

FULL_COPY_167_0x21BA734:                @ combate: objeto equipado al crear el Pokemon de batalla (si no, se borraba)
    .hword LIMITE, 0
    .size FULL_COPY_167_0x21BA734, . - FULL_COPY_167_0x21BA734

FULL_COPY_197_0x21BE318:
    .hword LIMITE, 0
    .size FULL_COPY_197_0x21BE318, . - FULL_COPY_197_0x21BE318

FULL_COPY_199_0x21B6B50:                @ objetos registrados (20 huecos)
    .hword LIMITE, 0
    .size FULL_COPY_199_0x21B6B50, . - FULL_COPY_199_0x21B6B50

FULL_COPY_199_0x21B6B7C:
    .hword LIMITE, 0
    .size FULL_COPY_199_0x21B6B7C, . - FULL_COPY_199_0x21B6B7C

FULL_COPY_199_0x21B6CD8:
    .hword LIMITE, 0
    .size FULL_COPY_199_0x21B6CD8, . - FULL_COPY_199_0x21B6CD8

FULL_COPY_332_0x21C84A0:                @ comparacion estricta (id < valor): se pone max + 1
    .hword LIMITE + 1, 0
    .size FULL_COPY_332_0x21C84A0, . - FULL_COPY_332_0x21C84A0


@ ---- Estructura de trabajo de la mochila (ovl 142), RIESGO DE LA ETAPA B (analisis estatico, 2026-11-29)
@ El trabajo se reserva de 0x1f54 bytes (alloc en 0x219c498, literal 0x1f54 compartido con el memset); la lista de objetos (subestructura en +0x8c8) tiene:
@   +0x00c: tabla de entradas de 8 B (una por objeto distinto que se posee, max = numero de ids), memset de 0x13f8 = 639 entradas
@   +0x1404: array de flags por id de objeto (0x27F bytes) -> acaba en +0x8c8+0x1683 = 0x1f4b, y los dos ultimos campos del trabajo (0x1f4c, 0x1f50) estan
@   pegados detras: NO hay hueco libre, crecer el array a 659 bytes los pisaria y escribiria 12 bytes fuera de la reserva.
@ Solucion: tabla de entradas a (max+1) entradas, array tras ella, campos finales y tamano del trabajo desplazados lo mismo. Con max = 658:
@   entradas 0x1498 B, array en +0x14a4, campos en 0x2000/0x2004, tamano 0x2008. Todos los accesos son por estos literales (comprobado).
#define ENT_BYTES ((LIMITE + 1) * 8)
#define ARR_OFF (0xC + ENT_BYTES)
#define DESPL (ARR_OFF - 0x1404 + (LIMITE - 0x27E))

FULL_COPY_142_0x21A04A4:                @ tamano del memset de la tabla de entradas
    .word ENT_BYTES
    .size FULL_COPY_142_0x21A04A4, . - FULL_COPY_142_0x21A04A4
FULL_COPY_142_0x21A0754:                @ desplazamiento del array de flags
    .word ARR_OFF
    .size FULL_COPY_142_0x21A0754, . - FULL_COPY_142_0x21A0754
FULL_COPY_142_0x219BD60:
    .word 0x1f4c + DESPL
    .size FULL_COPY_142_0x219BD60, . - FULL_COPY_142_0x219BD60
FULL_COPY_142_0x219CF60:
    .word 0x1f4c + DESPL
    .size FULL_COPY_142_0x219CF60, . - FULL_COPY_142_0x219CF60
FULL_COPY_142_0x219BDA0:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219BDA0, . - FULL_COPY_142_0x219BDA0
FULL_COPY_142_0x219BDB8:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219BDB8, . - FULL_COPY_142_0x219BDB8
FULL_COPY_142_0x219C90C:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219C90C, . - FULL_COPY_142_0x219C90C
FULL_COPY_142_0x219D100:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219D100, . - FULL_COPY_142_0x219D100
FULL_COPY_142_0x219D264:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219D264, . - FULL_COPY_142_0x219D264
FULL_COPY_142_0x219D2F4:
    .word 0x1f50 + DESPL
    .size FULL_COPY_142_0x219D2F4, . - FULL_COPY_142_0x219D2F4
FULL_COPY_142_0x219C6D0:                @ tamano del trabajo (alloc + memset) y campo 0x1f50 (= esta constante - 4)
    .word 0x1f54 + DESPL
    .size FULL_COPY_142_0x219C6D0, . - FULL_COPY_142_0x219C6D0
#endif // EXPAND_ITEM_IDS
