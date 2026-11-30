// Hack PokeLobby (streamers-serie-2#31): panel de estado en la pantalla tactil del menu principal de
// combate (LUCHAR / BOLSA / POKEMON / HUIR).
//
// Se dibuja con OBJ propios en el motor B (pantalla tactil), en la franja superior, igual que el icono
// de Mega de BattleEngine.cpp: entradas de OAM libres, teselas de VRAM de OBJ a cero y una paleta de
// OBJ sin usar, elegidas leyendo el estado real al empezar a dibujar. Cada "ficha" es un OBJ de 32x8
// (4 teselas, 4 caracteres de 8x8 con una fuente de 5x7 propia):
//   - niveles distintos de cero: AT+1 DF-2 AE+1 DE-1 VE+2 PR-1 EV+1 (verde si sube, azul si baja);
//   - tipo actual si no coincide con el de la especie: FAN (amarillo; dos fichas si es doble tipo);
//   - estadisticas de combate que difieren de la ficha del Pokemon: A185 D 65 S 65 E185 V 80 (blanco).
// No toca la ficha del Pokemon (PartyPkm): solo lee el BattleMon que ya tiene el cliente.
//
// Gancho: la llamada que consulta cada fotograma si se ha elegido algo en el menu principal
// (BattleClient_ActionSelect_Root, estado 4, 0x21b3776 -> 0x21cf070).
#include "settings.h"
#include "BattleEngine.h"
#include "server_flow.h"
#include "battle_core.h"
#include "battle_mon.h"
#include "poke_party.h"
#include "personal.h"
#include "types.h"
#include "main_module.h"

// Resultado de la eleccion del menu principal (0 = todavia nada); es la funcion original de la llamada
// que se sustituye
extern "C" u32 BattleViewCmd_UI_SelectAction_Poll(BtlvCore* btlCore);

// --- Ajustes de posicion (pantalla tactil, 256x192) --------------------------------------------
#define PANEL_X 20         // x de la primera ficha (a la derecha de la flecha de la esquina, que ocupa x 0-15 y 23-38)
#define PANEL_Y 17         // y de la primera fila (debajo de la barra del reloj, que acaba en y ~14, sobre la franja roja)
#define PANEL_ROW_STEP 9   // separacion entre filas
#define PANEL_COL_STEP 34  // separacion entre fichas (32 de ancho + 2)
#define PANEL_COLS 5       // fichas por fila (5 * 34 = hasta x = 174, deja libre la esquina del icono de clima)
#define PANEL_MAX_CHIPS 15 // 3 filas
#define PANEL_READY_FRAMES 20

#define OBJB_OAM  0x07000400
#define OBJB_VRAM 0x06600000
#define OBJB_PAL  0x05000600
#define ENGB_DISPCNT 0x04001000
// Puntero (en el arm9) al gestor de OAM del juego: 0x540 bytes por motor, la OAM empieza en +0x100
#define OAM_MANAGER_PTR 0x2060a80
#define OAM_MANAGER_STRIDE 0x540
#define OAM_MANAGER_OAM_OFFSET 0x100
#define OAM_MANAGER_ENGINE_B 1

// Indices de color de la paleta
#define COL_NONE 0
#define COL_WHITE 1
#define COL_SHADOW 2
#define COL_UP 3
#define COL_DOWN 4
#define COL_TYPE 5

static const u16 panelPal[16] = {
    0x0000, // 0 transparente
    0x7fff, // 1 blanco
    0x1084, // 2 sombra gris oscuro
    0x2bea, // 3 verde claro (sube)
    0x7f4c, // 4 azul claro (baja)
    0x1b9f, // 5 amarillo (tipo)
    0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff,
};

// --- Fuente 5x7 (bit 4 = columna izquierda) ----------------------------------------------------
struct Glyph
{
    char ch;
    u8 rows[7];
};
static const Glyph glyphs[] = {
    {'0', {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}},
    {'1', {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'2', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}},
    {'3', {0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e}},
    {'4', {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}},
    {'5', {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e}},
    {'6', {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}},
    {'9', {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c}},
    {'+', {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00}},
    {'?', {0x0e, 0x11, 0x01, 0x06, 0x04, 0x00, 0x04}},
    {'A', {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'B', {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}},
    {'C', {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e}},
    {'D', {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}},
    {'E', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}},
    {'F', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}},
    {'G', {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f}},
    {'H', {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'I', {0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'P', {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}},
    {'R', {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}},
    {'S', {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}},
    {'T', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}},
};
#define GLYPH_COUNT (sizeof(glyphs) / sizeof(glyphs[0]))

static const u8* GlyphRows(char c)
{
    for (u32 i = 0; i < GLYPH_COUNT; ++i)
        if (glyphs[i].ch == c)
            return glyphs[i].rows;
    return nullptr;   // espacio u otro caracter: casilla vacia
}

// --- Fichas -------------------------------------------------------------------------------------
struct Chip
{
    char ch[4];
    u8 col[4];
};

static Chip chips[PANEL_MAX_CHIPS];
static u32 chipCount = 0;

static void ChipSet(Chip* chip, const char* text, u8 labelCol, u8 valueCol, u32 labelLen)
{
    for (u32 i = 0; i < 4; ++i)
    {
        chip->ch[i] = text[i];
        chip->col[i] = (i < labelLen) ? labelCol : valueCol;
    }
}

static void AddStageChip(const char* label, u8 stage)
{
    if (chipCount >= PANEL_MAX_CHIPS)
        return;
    int level = (int)stage - 6;   // 6 = sin cambio
    if (level == 0)
        return;
    if (level > 6) level = 6;
    if (level < -6) level = -6;
    char text[4];
    text[0] = label[0];
    text[1] = label[1];
    text[2] = level > 0 ? '+' : '-';
    text[3] = (char)('0' + (level > 0 ? level : -level));
    ChipSet(&chips[chipCount++], text, COL_WHITE, level > 0 ? COL_UP : COL_DOWN, 2);
}

static const char* const typeNames[] = {
    "NOR", "LUC", "VOL", "VEN", "TIE", "ROC", "BIC", "FAN", "ACE", // 0-8
    "???",                                                         // 9 (sin uso)
    "FUE", "AGU", "PLA", "ELE", "PSI", "HIE", "DRA", "SIN",        // 10-17 -> indices 0x9-0x10 abajo
    "HAD",
};

static void AddTypeChip(u32 type)
{
    if (chipCount >= PANEL_MAX_CHIPS)
        return;
    const char* name = "???";
    // Tipos del juego: 0 NOR ... 8 ACE, 9 FUE ... 0x10 SIN, 0x11 HAD (con ADD_FAIRY_TYPE)
    if (type <= 8)
        name = typeNames[type];
    else if (type >= 9 && type <= 0x10)
        name = typeNames[type + 1];
#if ADD_FAIRY_TYPE
    else if (type == TYPE_FAIRY)
        name = typeNames[18];
#endif
    char text[4] = {name[0], name[1], name[2], ' '};
    ChipSet(&chips[chipCount++], text, COL_TYPE, COL_TYPE, 4);
}

static void AddStatChip(char label, u32 value)
{
    if (chipCount >= PANEL_MAX_CHIPS)
        return;
    if (value > 999)
        value = 999;
    char text[4];
    text[0] = label;
    text[1] = value >= 100 ? (char)('0' + value / 100) : ' ';
    text[2] = value >= 10 ? (char)('0' + (value / 10) % 10) : ' ';
    text[3] = (char)('0' + value % 10);
    ChipSet(&chips[chipCount++], text, COL_WHITE, COL_WHITE, 1);
}

// Pokemon rival del cliente (hack PokeLobby): en individuales es el unico Pokemon enemigo en el campo.
// PokeCon.activeBattleMon se indexa por id de Pokemon (jugador 0-5, rival 12-17...); un id esta en el
// campo si MainModule_PokeIDToPokePos devuelve una posicion < 6. En dobles (mas de un rival en el campo)
// no se enseña ninguno: no se sabe cual esta apuntando el jugador.
static BattleMon* FindRival(BtlvCore* core)
{
    BattleMon* own = core->activeMon;
    if (!own || !core->pokeCon || !core->mainModule)
        return nullptr;
    u32 ownId = BattleMon_GetID(own);
    BattleMon* found = nullptr;
    u32 count = 0;
    for (u32 id = 0; id < 24; ++id)
    {
        if (MainModule_IsAllyMonID(ownId, id))
            continue;
        BattleMon* m = core->pokeCon->activeBattleMon[id];
        if (!m)
            continue;
        if (MainModule_PokeIDToPokePos(core->mainModule, core->pokeCon, id) >= 6)
            continue;
        found = m;
        ++count;
    }
    return count == 1 ? found : nullptr;
}

static void CollectStageChips(BattleMon* mon)
{
    const StatStageParam* st = &mon->statStageParam;
    AddStageChip("AT", st->AttackStage);
    AddStageChip("DF", st->DefenseStage);
    AddStageChip("AE", st->SpAttackStage);
    AddStageChip("DE", st->SpDefenseStage);
    AddStageChip("VE", st->SpeedStage);
    AddStageChip("PR", st->AccuracyStage);
    AddStageChip("EV", st->EvasionStage);
}

static void CollectChips(BattleMon* mon, BattleMon* rival)
{
    chipCount = 0;

    // (a) niveles
    CollectStageChips(mon);

    // (b) tipo actual si no coincide con el de la especie (monotipo = tipo2 igual al tipo1)
    u32 t1 = mon->type[0];
    u32 t2 = (mon->type[1] == TYPE_NULL) ? t1 : mon->type[1];
    u32 b1 = PML_PersonalGetParamSingle(mon->species, mon->form, Personal_Type1);
    u32 b2 = PML_PersonalGetParamSingle(mon->species, mon->form, Personal_Type2);
    if (b2 == TYPE_NULL)
        b2 = b1;
    if (t1 != b1 || t2 != b2)
    {
        AddTypeChip(t1);
        if (t2 != t1)
            AddTypeChip(t2);
    }

    // (c) estadisticas de combate que difieren de la ficha (Cambio Tactico, Truco Fuerza, Transformar...)
    PartyPkm* src = mon->partySrc;
    if (src)
    {
        u32 sa = PokeParty_GetParam(src, PF_ATK, nullptr);
        u32 sd = PokeParty_GetParam(src, PF_DEF, nullptr);
        u32 ss = PokeParty_GetParam(src, PF_SPA, nullptr);
        u32 se = PokeParty_GetParam(src, PF_SPD, nullptr);
        u32 sv = PokeParty_GetParam(src, PF_SPE, nullptr);
        if (mon->attack != sa) AddStatChip('A', mon->attack);
        if (mon->defense != sd) AddStatChip('D', mon->defense);
        if (mon->specialAttack != ss) AddStatChip('S', mon->specialAttack);
        if (mon->specialDefense != se) AddStatChip('E', mon->specialDefense);
        if (mon->speed != sv) AddStatChip('V', mon->speed);
    }

    // (d) niveles del rival, en una fila nueva
    if (rival)
    {
        u32 start = ((chipCount + PANEL_COLS - 1) / PANEL_COLS) * PANEL_COLS;
        for (; chipCount < start && chipCount < PANEL_MAX_CHIPS; ++chipCount)
            ChipSet(&chips[chipCount], "    ", COL_WHITE, COL_WHITE, 4);
        CollectStageChips(rival);
    }
}

// --- Reserva de OAM, teselas y paleta ----------------------------------------------------------
static u8 panelShown = 0;       // 1 mientras hay OBJ nuestros en la OAM
static u8 panelWarm = 0;        // fotogramas seguidos con el menu listo
static u32 panelCap = 0;        // fichas con sitio reservado
static u32 panelOam[PANEL_MAX_CHIPS];
static u32 panelBlock[4];       // direcciones (desde el inicio de la VRAM de OBJ) de los bloques de 512 B
static u32 panelBlocks = 0;
static u32 panelPalSlot = 15;
static u32 panelTileShift = 5;
static u32 panelDrawnCount = 0xffffffff;
static Chip panelDrawn[PANEL_MAX_CHIPS];

static inline u16 PanelOamRead(u32 idx, u32 k) { return *(volatile u16*)(OBJB_OAM + idx * 8 + k * 2); }

static void PanelOamWrite(u32 idx, u16 a0, u16 a1, u16 a2)
{
    volatile u16* hw = (volatile u16*)(OBJB_OAM + idx * 8);
    hw[0] = a0; hw[1] = a1; hw[2] = a2;
    // Copia tambien en el buffer del gestor de OAM, por si vuelca la OAM entera
    u32 base = *(volatile u32*)OAM_MANAGER_PTR;
    if (base >= 0x02000000 && base < 0x02400000)
    {
        volatile u16* sh = (volatile u16*)(base + OAM_MANAGER_STRIDE * OAM_MANAGER_ENGINE_B + OAM_MANAGER_OAM_OFFSET + idx * 8);
        sh[0] = a0; sh[1] = a1; sh[2] = a2;
    }
}

static bool PanelPick()
{
    u32 dispcnt = *(volatile u32*)ENGB_DISPCNT;
    if (dispcnt & (1u << 31)) return false;     // paletas extendidas de OBJ
    if (!(dispcnt & 0x10)) return false;        // mapeo 1D de teselas (el icono de Mega ya lo exige)
    if (dispcnt & (1u << 21)) return false;
    panelTileShift = 5 + ((dispcnt >> 20) & 1); // 32 o 64 bytes por unidad de tesela

    static const u8 dims[3][4][2] = {
        {{1, 1}, {2, 2}, {4, 4}, {8, 8}},
        {{2, 1}, {4, 1}, {4, 2}, {8, 4}},
        {{1, 2}, {1, 4}, {2, 4}, {4, 8}},
    };

    u32 usedPal = 0;
    u32 refStart[64];
    u32 refEnd[64];
    u32 refCount = 0;
    u32 oamCount = 0;
    for (int e = 127; e >= 0; --e)
    {
        u16 a0 = PanelOamRead(e, 0);
        u16 a1 = PanelOamRead(e, 1);
        u16 a2 = PanelOamRead(e, 2);
        // Libre = desactivada (bit 9) o aparcada fuera de la pantalla (y >= 192): no se dibuja
        if ((a0 & 0x300) == 0x200 || ((a0 & 0x300) == 0 && (a0 & 0xff) >= 192))
        {
            if (e > 0 && oamCount < PANEL_MAX_CHIPS)
                panelOam[oamCount++] = (u32)e;
            continue;
        }
        bool c256 = (a0 & 0x2000) != 0;
        if (!c256)
            usedPal |= 1u << (a2 >> 12);
        u32 shape = a0 >> 14;
        u32 size = a1 >> 14;
        if (shape > 2)
            continue;
        if (refCount >= 64)
            return false;   // demasiados OBJ visibles: no arriesgar
        u32 tiles = dims[shape][size][0] * dims[shape][size][1] * (c256 ? 2 : 1);
        refStart[refCount] = (u32)(a2 & 0x3ff) << panelTileShift;
        refEnd[refCount] = refStart[refCount] + tiles * 32;
        ++refCount;
    }
    if (oamCount == 0)
        return false;

    int pal = -1;
    for (int p = 15; p >= 0; --p)
        if (!(usedPal & (1u << p)))
        {
            pal = p;
            break;
        }
    if (pal < 0)
        return false;

    // Bloques de 512 B (4 fichas) a cero y sin OBJ visible encima, de arriba abajo en los primeros 16 KB
    panelBlocks = 0;
    for (int slot = 31; slot >= 0 && panelBlocks < 4; --slot)
    {
        u32 addr = (u32)slot * 512;
        bool clash = false;
        for (u32 r = 0; r < refCount; ++r)
            if (refStart[r] < addr + 512 && refEnd[r] > addr)
            {
                clash = true;
                break;
            }
        if (clash)
            continue;
        volatile u32* v = (volatile u32*)(OBJB_VRAM + addr);
        bool zero = true;
        for (u32 i = 0; i < 128; ++i)
            if (v[i] != 0)
            {
                zero = false;
                break;
            }
        if (!zero)
            continue;
        panelBlock[panelBlocks++] = addr;
    }
    if (panelBlocks == 0)
        return false;

    panelPalSlot = (u32)pal;
    u32 capByBlocks = panelBlocks * 4;
    panelCap = oamCount < capByBlocks ? oamCount : capByBlocks;
    return true;
}

static void RenderChip(volatile u32* dst, const Chip* chip)
{
    u32 words[32];
    for (u32 i = 0; i < 32; ++i)
        words[i] = 0;
    // Sombra (+1,+1) primero y el caracter encima
    for (u32 pass = 0; pass < 2; ++pass)
        for (u32 i = 0; i < 4; ++i)
        {
            const u8* rows = GlyphRows(chip->ch[i]);
            if (!rows)
                continue;
            for (u32 y = 0; y < 7; ++y)
                for (u32 x = 0; x < 5; ++x)
                    if (rows[y] & (0x10 >> x))
                    {
                        u32 px = pass == 0 ? x + 2 : x + 1;
                        u32 py = pass == 0 ? y + 1 : y;
                        u32 color = pass == 0 ? COL_SHADOW : chip->col[i];
                        u32 w = i * 8 + py;
                        words[w] = (words[w] & ~(0xfu << (px * 4))) | (color << (px * 4));
                    }
        }
    for (u32 i = 0; i < 32; ++i)
        dst[i] = words[i];
}

// Pone en la OAM (hardware y buffer del gestor) la ficha i: 32x8, 16 colores, prioridad 0
static void PanelOamPut(u32 i)
{
    u32 addr = panelBlock[i / 4] + (i % 4) * 128;
    u32 col = i % PANEL_COLS;
    u32 row = i / PANEL_COLS;
    u32 x = PANEL_X + col * PANEL_COL_STEP;
    u32 y = PANEL_Y + row * PANEL_ROW_STEP;
    PanelOamWrite(panelOam[i],
                 (u16)((y & 0xff) | (1 << 14)),
                 (u16)((x & 0x1ff) | (1 << 14)),
                 (u16)(((addr >> panelTileShift) & 0x3ff) | (panelPalSlot << 12)));
}

static void PanelHide()
{
    if (!panelShown)
        return;
    panelShown = 0;
    for (u32 i = 0; i < panelCap; ++i)
        PanelOamWrite(panelOam[i], 0x0200, 0, 0);
    // Deja las teselas a cero: vuelven a estar libres para el icono de Mega y para el propio juego
    for (u32 b = 0; b < panelBlocks; ++b)
    {
        volatile u32* v = (volatile u32*)(OBJB_VRAM + panelBlock[b]);
        for (u32 i = 0; i < 128; ++i)
            v[i] = 0;
    }
    panelDrawnCount = 0xffffffff;
    panelCap = 0;
    panelBlocks = 0;
}

static bool ChipsEqual(const Chip* a, const Chip* b)
{
    for (u32 i = 0; i < 4; ++i)
        if (a->ch[i] != b->ch[i] || a->col[i] != b->col[i])
            return false;
    return true;
}

static void PanelUpdate(BtlvCore* core)
{
    BattleMon* mon = core->activeMon;
    if (!mon)
    {
        PanelHide();
        return;
    }
    CollectChips(mon, FindRival(core));
    if (chipCount == 0)
    {
        PanelHide();
        return;
    }
    if (!panelShown)
    {
        if (!PanelPick())
            return;
        panelShown = 1;
    }

    u32 n = chipCount < panelCap ? chipCount : panelCap;
    bool same = (panelDrawnCount == n);
    for (u32 i = 0; same && i < n; ++i)
        if (!ChipsEqual(&chips[i], &panelDrawn[i]))
            same = false;
    if (same)
    {
        // El gestor de OAM del juego vacia su buffer (y con el la OAM) cada fotograma: lo que se
        // escribio una vez desaparece (savestate de la h7: panelShown = 1, teselas y paleta intactas,
        // OAM 124-127 a y = 192). Hay que volver a poner las entradas en cada llamada, como el icono de Mega.
        for (u32 i = 0; i < n; ++i)
            PanelOamPut(i);
        return;
    }

    // Paleta y teselas de las fichas
    volatile u16* p = (volatile u16*)(OBJB_PAL + panelPalSlot * 32);
    for (u32 i = 0; i < 16; ++i)
        if (p[i] != panelPal[i])
            p[i] = panelPal[i];
    for (u32 i = 0; i < n; ++i)
    {
        u32 addr = panelBlock[i / 4] + (i % 4) * 128;
        RenderChip((volatile u32*)(OBJB_VRAM + addr), &chips[i]);
        panelDrawn[i] = chips[i];
        PanelOamPut(i);
    }
    // Fichas que ya no hacen falta
    for (u32 i = n; i < panelCap; ++i)
        PanelOamWrite(panelOam[i], 0x0200, 0, 0);
    panelDrawnCount = n;
}

extern "C" void StatPanelHide()
{
    PanelHide();
    panelWarm = 0;
}

// Sustituye a la llamada de consulta del menu principal (cada fotograma mientras espera una eleccion)
extern "C" u32 THUMB_BRANCH_LINK_BattleClient_ActionSelect_Root_0x10E(BtlvCore* btlCore)
{
    u32 result = BattleViewCmd_UI_SelectAction_Poll(btlCore);
    if (result != 0)
    {
        // Se ha elegido algo (LUCHAR, BOLSA, POKEMON, HUIR...): fuera el panel
        StatPanelHide();
        return result;
    }
    if (panelWarm < PANEL_READY_FRAMES)
        ++panelWarm;
    else
        PanelUpdate(btlCore);
    return result;
}
