.thumb

#include "settings.h"

#if ADD_INFINITE_RARE_CANDY

.type THUMB_BRANCH_LINK_OpenPokeParty_0x94, %function

@ This adds the Infinite Rare Candy item to the list of items that have an effect when loading the PokeList
THUMB_BRANCH_LINK_OpenPokeParty_0x94:
    ldr r0, =638 @ ITEM_REVEAL_GLASS
    cmp r7, r0
    beq OpenPokeParty_return
    ldr r0, =ITEM_INFINITE_CANDY
    cmp r7, r0
#if FORM_CHANGE_ITEMS
    beq OpenPokeParty_return
    @ Hack PokeLobby (#149): los 4 objetos de cambio de forma regional (ITEM_FORM_FIRST..+3) tambien van por el modo 5
    ldr r0, =ITEM_FORM_FIRST
    sub r0, r7, r0
    cmp r0, #3
    bhi OpenPokeParty_return   @ fuera del rango: Z = 0
    cmp r0, r0                 @ dentro: Z = 1
#endif
OpenPokeParty_return:
    bx lr
    .size THUMB_BRANCH_LINK_OpenPokeParty_0x94, . - THUMB_BRANCH_LINK_OpenPokeParty_0x94

#endif // ADD_INFINITE_RARE_CANDY
