.thumb

#include "settings.h"

#if FORM_EVOLUTIONS

.type THUMB_BRANCH_LINK_CheckEvolveSpecies_0xBA, %function

@ CheckEvolveSpecies (0x20207b4), en +0xBA: bl getEvolutionInfoFile(r0 = especie, r1 = buffer de 7 entradas).
@ Se redirige a FormEvolutions_Load(especie, buffer, Pokemon): el Pokemon esta en r7 (callee-saved), asi que hace falta esta shim.
.balign 4
THUMB_BRANCH_LINK_CheckEvolveSpecies_0xBA:
    push    {lr}
    movs    r2, r7
    bl      FormEvolutions_Load
    pop     {pc}
    .size THUMB_BRANCH_LINK_CheckEvolveSpecies_0xBA, . - THUMB_BRANCH_LINK_CheckEvolveSpecies_0xBA

#endif // FORM_EVOLUTIONS
