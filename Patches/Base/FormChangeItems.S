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

#endif // FORM_CHANGE_ITEMS
