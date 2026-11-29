.thumb

#include "settings.h"

#if FORM_CHANGE_ITEMS

.type THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x13a, %function

@ PokeList_ItemOnPokemon (0x219b30c, overlay 165), en +0x13a = 0x219b446: rama de "el objeto no es de estadisticas" del modo 5, antes de comparar con la Gracidea.
@ Sustituye las dos instrucciones originales (ldr r0, [r4, r5]; adds r0, #0x54: r0 = &objeto elegido), de 4 bytes como el bl.
@ r4 = lista, r5 = 0x28c (offset del PokeList_Party). Si el objeto es uno de los cuatro, llama a FormChangeItems_Use y SALTA al final correspondiente
@ (descartando este marco); si no, deja r0 = &objeto y vuelve para que siga la comprobacion de la Gracidea.
.balign 4
THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x13a:
    push    {r3, lr}
    ldr     r0, [r4, r5]
    add     r0, #0x54
    ldrh    r1, [r0]
    ldr     r2, =ITEM_FORM_FIRST
    sub     r2, r1, r2
    cmp     r2, #3
    bhi     FormChangeItems_NotMine
    movs    r0, r4
    bl      FormChangeItems_Use
    pop     {r1, r2}
    cmp     r0, #0
    bne     FormChangeItems_NoEffect
    ldr     r1, =0x219b469      @ tras el bl de la Gracidea: ldr r0, [r4, r5]; fija el estado de la lista y termina
    bx      r1
FormChangeItems_NoEffect:
    ldr     r1, =0x219b58d      @ el final generico "no tendria efecto"
    bx      r1
FormChangeItems_NotMine:
    pop     {r3, pc}
    .size THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x13a, . - THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x13a

.type THUMB_BRANCH_LINK_PokeList_DrawPartyStatus_0x210, %function
.type THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x28e, %function

@ Launcher#149: la mochila trata los amuletos como una piedra evolutiva (el ItemData es el de la Piedra Fuego): la lista se abre en el modo 16, pinta
@ APTO / NO APTO con la comprobacion de evolucion (0x219dc08(lista, Pokemon, objeto) -> CheckEvolveSpecies) y, al elegir, la usa para decidir entre evolucionar y
@ el mensaje de "no tendria efecto". Dos ganchos en esa cadena hacen que para los cuatro amuletos el APTO salga de la tabla de formas regionales.

@ PokeList_DrawPartyStatus (0x219eb40, overlay 165), en +0x210 = 0x219ed50: bl 0x219dc08 (r0 = lista, r1 = Pokemon, r2 = objeto) del rotulo de cada Pokemon.
@ Amuleto: r0 = 1 si la tabla le deja cambiar de forma. Otro objeto: salta a la funcion original con los mismos registros (lr intacto).
.balign 4
THUMB_BRANCH_LINK_PokeList_DrawPartyStatus_0x210:
    ldr     r3, =ITEM_FORM_FIRST
    sub     r3, r2, r3
    cmp     r3, #3
    bhi     FormChangeItems_DrawOriginal
    push    {lr}
    movs    r0, r1
    movs    r1, r2
    bl      FormChangeItems_CanUse
    pop     {pc}
FormChangeItems_DrawOriginal:
    ldr     r3, =0x219dc09
    bx      r3
    .size THUMB_BRANCH_LINK_PokeList_DrawPartyStatus_0x210, . - THUMB_BRANCH_LINK_PokeList_DrawPartyStatus_0x210

@ PokeList_ItemOnPokemon (0x219b30c), en +0x28e = 0x219b59a: bl 0x219dc08 de la rama del modo 16 (piedras). r0 = lista, r1 = Pokemon elegido, r2 = objeto.
@ Amuleto: si FormChangeItems_Use lo aplica (0), termina por el final de la Gracidea (descartando este marco); si no, devuelve 0 y la rama original muestra
@ "no tendria efecto". Otro objeto: salta a la funcion original.
.balign 4
THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x28e:
    ldr     r3, =ITEM_FORM_FIRST
    sub     r3, r2, r3
    cmp     r3, #3
    bhi     FormChangeItems_SelectOriginal
    push    {r3, lr}
    movs    r1, r2
    bl      FormChangeItems_Use
    cmp     r0, #0
    bne     FormChangeItems_SelectNoEffect
    pop     {r1, r2}
    ldr     r1, =0x219b469
    bx      r1
FormChangeItems_SelectNoEffect:
    movs    r0, #0
    pop     {r3, pc}
FormChangeItems_SelectOriginal:
    ldr     r3, =0x219dc09
    bx      r3
    .size THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x28e, . - THUMB_BRANCH_LINK_PokeList_ItemOnPokemon_0x28e

#endif // FORM_CHANGE_ITEMS
