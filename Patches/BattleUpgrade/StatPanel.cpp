// Hack PokeLobby (streamers-serie-2#31): niveles de estadisticas en la pantalla tactil del menu principal
// de combate (LUCHAR / BOLSA / POKEMON / HUIR).
//
// OBJ propios en el motor B (pantalla tactil), como el icono de Mega de BattleEngine.cpp: entradas de OAM
// libres, teselas de VRAM de OBJ a cero y una paleta de OBJ sin usar, elegidas leyendo el estado real.
// Dos bloques en la zona roja, entre las flechas de las esquinas:
//   - TUYO (izquierda) y RIVAL (derecha), cada uno con cabecera;
//   - una pastilla oscura de 56x8 por nivel distinto de cero: ATQ +6, DEF -1, A.ESP +2, D.ESP -1, VEL +2,
//     PREC -1, EVA +1 (borde y valor verdes si sube, azules si baja).
// Un bloque sin niveles no se pinta (ni su cabecera). El rival solo se enseña en individuales.
// Tipo y estadisticas reales NO se pintan aqui (iran en la ventana de estado).
// No toca la ficha del Pokemon (PartyPkm): solo lee el BattleMon que ya tiene el cliente.
//
// Gancho: la llamada que consulta cada fotograma si se ha elegido algo en el menu principal
// (BattleClient_ActionSelect_Root, estado 4, 0x21b3776 -> 0x21cf070).
#include "settings.h"
#include "BattleEngine.h"
#include "server_flow.h"
#include "battle_core.h"
#include "battle_mon.h"
#include "types.h"
#include "main_module.h"
#include "poke_party.h"
#include "conditions.h"
#include "nds/fs.h"
#include "nds/hid.h"
#include "system/game_input.h"

// Resultado de la eleccion del menu principal (0 = todavia nada); es la funcion original de la llamada
// que se sustituye
extern "C" u32 BattleViewCmd_UI_SelectAction_Poll(BtlvCore* btlCore);
// Clima actual del campo (0 = ninguno); lo lee el icono de clima de la pantalla tactil
extern "C" u32 BattleClient_GetWeather(BtlClientWk* client);

// --- Ajustes de posicion (pantalla tactil, 256x192) --------------------------------------------
// Flechas de las esquinas: x 0-15 / 240-255, y 23-38 y 129-144. Barra del reloj: y 0-14. El hexagono de
// LUCHAR empieza en x ~83 (izquierda) y ~172 (derecha) a la altura y 80-90.
#define PANEL_OWN_X 18     // bloque propio (56 de ancho: x 18-73)
#define PANEL_RIVAL_X 182  // bloque rival (x 182-237)
#define PANEL_Y 17         // primera fila, debajo de la barra del reloj
#define PANEL_ROW_STEP 9   // 8 de alto + 1 de separacion
// Icono de clima (OBJ del juego, x 209-249, y 20-53 en el savestate de la h10): con clima el bloque RIVAL
// empieza justo debajo (3 px de margen); hasta 8 filas -> acaba en y 128, a la derecha de las Poke Balls
#define PANEL_RIVAL_Y_WEATHER 56
#define CHIP_W 56
#define HEAD_W 40
#define PANEL_READY_FRAMES 20
#define PANEL_MAX_ITEMS 18 // 2 cabeceras + 14 pastillas (+ holgura)
#define PANEL_MAX_OAM 64

#define OBJB_OAM  0x07000400
#define OBJB_VRAM 0x06600000
#define OBJB_PAL  0x05000600
#define OBJB_TILES 512     // 16 KB / 32 B
#define ENGB_DISPCNT 0x04001000
// Puntero (en el arm9) al gestor de OAM del juego: 0x540 bytes por motor, la OAM empieza en +0x100
#define OAM_MANAGER_PTR 0x2060a80
#define OAM_MANAGER_STRIDE 0x540
#define OAM_MANAGER_OAM_OFFSET 0x100
#define OAM_MANAGER_ENGINE_B 1

// Indices de color de la paleta
#define COL_NONE 0
#define COL_BODY 1
#define COL_WHITE 2
#define COL_UP 3
#define COL_DOWN 4
#define COL_OWN 5
#define COL_RIVAL 6

static const u16 panelPal[16] = {
    0x0000, // 0 transparente
    0x1863, // 1 cuerpo oscuro de la pastilla
    0x7fff, // 2 blanco (etiqueta)
    0x2bea, // 3 verde claro (sube)
    0x7f4c, // 4 azul claro (baja)
    0x7f90, // 5 cabecera TUYO (cian claro)
    0x31df, // 6 cabecera RIVAL (salmon)
    0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff, 0x7fff,
};

// --- Fuente 5x6 (bit 4 = columna izquierda) ----------------------------------------------------
struct Glyph
{
    char ch;
    u8 w;       // avance en pixeles
    u8 rows[6];
};
static const Glyph glyphs[] = {
    {'0', 6, {0x0e, 0x11, 0x13, 0x15, 0x19, 0x0e}},
    {'1', 6, {0x04, 0x0c, 0x04, 0x04, 0x04, 0x0e}},
    {'2', 6, {0x0e, 0x11, 0x02, 0x04, 0x08, 0x1f}},
    {'3', 6, {0x1e, 0x01, 0x0e, 0x01, 0x01, 0x1e}},
    {'4', 6, {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02}},
    {'5', 6, {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x1e}},
    {'6', 6, {0x0e, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', 6, {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08}},
    {'8', 6, {0x0e, 0x11, 0x0e, 0x11, 0x11, 0x0e}},
    {'9', 6, {0x0e, 0x11, 0x0f, 0x01, 0x01, 0x0e}},
    {'+', 6, {0x00, 0x04, 0x04, 0x1f, 0x04, 0x04}},
    {'-', 6, {0x00, 0x00, 0x00, 0x1f, 0x00, 0x00}},
    {'.', 3, {0x00, 0x00, 0x00, 0x00, 0x00, 0x10}},
    {'A', 6, {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11}},
    {'C', 6, {0x0e, 0x11, 0x10, 0x10, 0x11, 0x0e}},
    {'D', 6, {0x1e, 0x11, 0x11, 0x11, 0x11, 0x1e}},
    {'E', 6, {0x1f, 0x10, 0x1e, 0x10, 0x10, 0x1f}},
    {'F', 6, {0x1f, 0x10, 0x1e, 0x10, 0x10, 0x10}},
    {'I', 6, {0x0e, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'L', 6, {0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}},
    {'O', 6, {0x0e, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'P', 6, {0x1e, 0x11, 0x1e, 0x10, 0x10, 0x10}},
    {'Q', 6, {0x0e, 0x11, 0x11, 0x15, 0x12, 0x0d}},
    {'R', 6, {0x1e, 0x11, 0x1e, 0x14, 0x12, 0x11}},
    {'S', 6, {0x0f, 0x10, 0x0e, 0x01, 0x01, 0x1e}},
    {'T', 6, {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', 6, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'V', 6, {0x11, 0x11, 0x11, 0x0a, 0x0a, 0x04}},
    {'Y', 6, {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04}},
    {'B', 6, {0x1e, 0x11, 0x1e, 0x11, 0x11, 0x1e}},
    {'G', 6, {0x0e, 0x10, 0x17, 0x11, 0x11, 0x0e}},
    {'H', 6, {0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'J', 6, {0x07, 0x02, 0x02, 0x02, 0x12, 0x0c}},
    {'K', 6, {0x11, 0x12, 0x1c, 0x12, 0x11, 0x11}},
    {'M', 6, {0x11, 0x1b, 0x15, 0x11, 0x11, 0x11}},
    {'N', 6, {0x11, 0x19, 0x15, 0x13, 0x11, 0x11}},
    {'W', 6, {0x11, 0x11, 0x11, 0x15, 0x1b, 0x11}},
    {'X', 6, {0x11, 0x0a, 0x04, 0x04, 0x0a, 0x11}},
    {'Z', 6, {0x1f, 0x02, 0x04, 0x08, 0x10, 0x1f}},
    {'x', 6, {0x00, 0x11, 0x0a, 0x04, 0x0a, 0x11}},
    {'/', 6, {0x01, 0x02, 0x04, 0x04, 0x08, 0x10}},
    {':', 3, {0x00, 0x10, 0x00, 0x00, 0x10, 0x00}},
    {'>', 6, {0x08, 0x0c, 0x0e, 0x0c, 0x08, 0x00}},
    {'\'', 3, {0x10, 0x10, 0x00, 0x00, 0x00, 0x00}},
    {'!', 3, {0x10, 0x10, 0x10, 0x10, 0x00, 0x10}},
    {'?', 6, {0x0e, 0x11, 0x02, 0x04, 0x00, 0x04}},
    {',', 3, {0x00, 0x00, 0x00, 0x00, 0x10, 0x08}},
    {'\x01', 6, {0x07, 0x03, 0x0d, 0x12, 0x12, 0x0c}},
    {'\x02', 6, {0x0e, 0x11, 0x0e, 0x04, 0x1f, 0x04}},
};
#define GLYPH_COUNT (sizeof(glyphs) / sizeof(glyphs[0]))

static const Glyph* FindGlyph(char c)
{
    if (c == 3)
        c = 'N';   // N con tilde (la tilde la pone WinText)
    for (u32 i = 0; i < GLYPH_COUNT; ++i)
        if (glyphs[i].ch == c)
            return &glyphs[i];
    return nullptr;
}

// --- Contenido ----------------------------------------------------------------------------------
// kind 0 = cabecera (side 0 TUYO, 1 RIVAL); kind 1 = pastilla de nivel (stat 0-6, level -6..+6)
struct Item
{
    u8 kind;
    u8 side;
    u8 stat;
    s8 level;
};

static Item items[PANEL_MAX_ITEMS];
static u32 itemCount = 0;

static const char* const statNames[7] = {"ATQ", "DEF", "A.ESP", "D.ESP", "VEL", "PREC", "EVA"};

static void AddItem(u8 kind, u8 side, u8 stat, int level)
{
    if (itemCount >= PANEL_MAX_ITEMS)
        return;
    Item* it = &items[itemCount++];
    it->kind = kind;
    it->side = side;
    it->stat = stat;
    it->level = (s8)level;
}

// Un bloque: cabecera + una pastilla por nivel distinto de cero. Sin niveles no se pinta nada.
static void AddSide(u8 side, BattleMon* mon)
{
    if (!mon)
        return;
    const StatStageParam* st = &mon->statStageParam;
    const u8 stages[7] = {st->AttackStage, st->DefenseStage, st->SpAttackStage, st->SpDefenseStage,
                          st->SpeedStage,  st->AccuracyStage, st->EvasionStage};
    bool any = false;
    for (u32 i = 0; i < 7; ++i)
        if (stages[i] != 6)
            any = true;
    if (!any)
        return;
    AddItem(0, side, 0, 0);
    for (u32 i = 0; i < 7; ++i)
    {
        int level = (int)stages[i] - 6;   // 6 = sin cambio
        if (level == 0)
            continue;
        if (level > 6) level = 6;
        if (level < -6) level = -6;
        AddItem(1, side, (u8)i, level);
    }
}

// Pokemon rival del cliente: en individuales es el unico Pokemon enemigo en el campo.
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

static void CollectItems(BtlvCore* core)
{
    itemCount = 0;
    AddSide(0, core->activeMon);
    AddSide(1, FindRival(core));
}

// --- Dibujo de una pastilla en un lienzo de 64x8 --------------------------------------------------
static void DrawText(u8 (*px)[64], u32 x, const char* text, u8 color)
{
    for (; *text; ++text)
    {
        const Glyph* g = FindGlyph(*text);
        if (!g)
        {
            x += 3;
            continue;
        }
        for (u32 y = 0; y < 6; ++y)
            for (u32 b = 0; b < 5; ++b)
                if (g->rows[y] & (0x10 >> b))
                    px[y + 1][x + b] = color;
        x += g->w;
    }
}

static u32 TextWidth(const char* text)
{
    u32 w = 0;
    for (; *text; ++text)
    {
        const Glyph* g = FindGlyph(*text);
        w += g ? g->w : 3;
    }
    return w;
}

static u32 ItemWidth(const Item* it) { return it->kind == 0 ? HEAD_W : CHIP_W; }

static void DrawItem(u8 (*px)[64], const Item* it)
{
    u32 w = ItemWidth(it);
    u8 accent;
    if (it->kind == 0)
        accent = it->side ? COL_RIVAL : COL_OWN;
    else
        accent = it->level > 0 ? COL_UP : COL_DOWN;

    for (u32 y = 0; y < 8; ++y)
        for (u32 x = 0; x < 64; ++x)
        {
            u8 c = COL_NONE;
            if (x < w)
            {
                bool corner = (y == 0 || y == 7) && (x == 0 || x == w - 1);
                if (!corner)
                    c = (x < 2 || x >= w - 2) ? accent : COL_BODY;
            }
            px[y][x] = c;
        }

    if (it->kind == 0)
    {
        DrawText(px, 5, it->side ? "RIVAL" : "TUYO", accent);
        return;
    }
    DrawText(px, 4, statNames[it->stat], COL_WHITE);
    char value[3] = {it->level > 0 ? '+' : '-', (char)('0' + (it->level > 0 ? it->level : -it->level)), 0};
    DrawText(px, w - 4 - TextWidth(value), value, accent);
}

// --- Reserva de OAM, teselas y paleta ----------------------------------------------------------
static u8 panelShown = 0;       // 1 mientras hay OBJ nuestros en la OAM
static u8 panelWarm = 0;        // fotogramas seguidos con el menu listo
static u32 panelPalSlot = 15;
static u32 panelRivalY = PANEL_Y;          // el bloque RIVAL baja bajo el icono de clima
static u32 panelDrawnCount = 0xffffffff;   // numero de elementos que habia al construir
static u32 panelShownItems = 0;            // elementos con sitio reservado y dibujados (prefijo)
static Item panelDrawn[PANEL_MAX_ITEMS];

#define PIECES_MAX 3
struct Placed
{
    u8 pieces;
    u8 oam[PIECES_MAX];
    u16 tile[PIECES_MAX];
    u8 tiles[PIECES_MAX];   // teselas de cada pieza (4, 2, 1)
};
static Placed placed[PANEL_MAX_ITEMS];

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

// Estado de la reserva (se rellena en PanelPick)
static u8 tileFree[OBJB_TILES];
static u32 oamFree[PANEL_MAX_OAM];
static u32 oamFreeCount = 0;
static u32 oamFreeUsed = 0;

static bool PanelPick()
{
    u32 dispcnt = *(volatile u32*)ENGB_DISPCNT;
    if (dispcnt & (1u << 31)) return false;     // paletas extendidas de OBJ
    if (!(dispcnt & 0x10)) return false;        // mapeo 1D de teselas (el icono de Mega ya lo exige)
    if (dispcnt & (1u << 21)) return false;
    if ((dispcnt >> 20) & 1) return false;      // teselas de 32 B por unidad (el modo que usa el juego)

    static const u8 dims[3][4][2] = {
        {{1, 1}, {2, 2}, {4, 4}, {8, 8}},
        {{2, 1}, {4, 1}, {4, 2}, {8, 4}},
        {{1, 2}, {1, 4}, {2, 4}, {4, 8}},
    };

    for (u32 i = 0; i < OBJB_TILES; ++i)
        tileFree[i] = 1;
    u32 usedPal = 0;
    oamFreeCount = 0;
    oamFreeUsed = 0;
    for (int e = 127; e >= 0; --e)
    {
        u16 a0 = PanelOamRead(e, 0);
        u16 a1 = PanelOamRead(e, 1);
        u16 a2 = PanelOamRead(e, 2);
        // Libre = desactivada (bit 9) o aparcada fuera de la pantalla (y >= 192): no se dibuja
        if ((a0 & 0x300) == 0x200 || ((a0 & 0x300) == 0 && (a0 & 0xff) >= 192))
        {
            if (e > 0 && oamFreeCount < PANEL_MAX_OAM)
                oamFree[oamFreeCount++] = (u32)e;
            continue;
        }
        bool c256 = (a0 & 0x2000) != 0;
        if (!c256)
            usedPal |= 1u << (a2 >> 12);
        u32 shape = a0 >> 14;
        u32 size = a1 >> 14;
        if (shape > 2)
            continue;
        u32 tiles = dims[shape][size][0] * dims[shape][size][1] * (c256 ? 2 : 1);
        u32 start = a2 & 0x3ff;
        for (u32 t = 0; t < tiles && start + t < OBJB_TILES; ++t)
            tileFree[start + t] = 0;
    }
    if (oamFreeCount == 0)
        return false;

    // Una tesela solo es libre si esta a cero (nadie la usa aunque su OBJ este aparcado)
    for (u32 t = 0; t < OBJB_TILES; ++t)
    {
        if (!tileFree[t])
            continue;
        volatile u32* v = (volatile u32*)(OBJB_VRAM + t * 32);
        for (u32 i = 0; i < 8; ++i)
            if (v[i] != 0)
            {
                tileFree[t] = 0;
                break;
            }
    }

    int pal = -1;
    for (int p = 15; p >= 0; --p)
        if (!(usedPal & (1u << p)))
        {
            pal = p;
            break;
        }
    if (pal < 0)
        return false;
    panelPalSlot = (u32)pal;
    return true;
}

// Busca n teselas libres seguidas (de arriba abajo) y las marca como usadas; -1 si no hay
static int AllocTiles(u32 n)
{
    for (int start = OBJB_TILES - (int)n; start >= 0; --start)
    {
        bool ok = true;
        for (u32 k = 0; k < n; ++k)
            if (!tileFree[start + k])
            {
                ok = false;
                break;
            }
        if (!ok)
            continue;
        for (u32 k = 0; k < n; ++k)
            tileFree[start + k] = 0;
        return start;
    }
    return -1;
}

// Pone en la OAM (hardware y buffer del gestor) las piezas del elemento i: 32x8 + 16x8 + 8x8
// (la cabecera, 32x8 + 8x8)
static void PanelOamPut(u32 i)
{
    const Item* it = &panelDrawn[i];
    const Placed* pl = &placed[i];
    // Posicion: bloque segun el lado, fila segun el orden dentro del bloque
    u32 row = 0;
    for (u32 j = 0; j < i; ++j)
        if (panelDrawn[j].side == it->side)
            ++row;
    u32 x = it->side ? PANEL_RIVAL_X : PANEL_OWN_X;
    u32 y = (it->side ? panelRivalY : PANEL_Y) + row * PANEL_ROW_STEP;
    for (u32 k = 0; k < pl->pieces; ++k)
    {
        // forma/tamano por numero de teselas: 4 = 32x8 (forma 1, tam 1), 2 = 16x8 (1, 0), 1 = 8x8 (0, 0)
        u32 tn = pl->tiles[k];
        u32 shape = tn == 1 ? 0 : 1;
        u32 size = tn == 4 ? 1 : 0;
        PanelOamWrite(pl->oam[k],
                     (u16)((y & 0xff) | (shape << 14)),
                     (u16)((x & 0x1ff) | (size << 14)),
                     (u16)((pl->tile[k] & 0x3ff) | (panelPalSlot << 12)));
        x += tn * 8;
    }
}

static void PanelClear()
{
    if (!panelShown)
        return;
    for (u32 i = 0; i < panelShownItems; ++i)
        for (u32 k = 0; k < placed[i].pieces; ++k)
        {
            PanelOamWrite(placed[i].oam[k], 0x0200, 0, 0);
            // Deja las teselas a cero: vuelven a estar libres para el icono de Mega y el propio juego
            volatile u32* v = (volatile u32*)(OBJB_VRAM + placed[i].tile[k] * 32);
            for (u32 w = 0; w < (u32)placed[i].tiles[k] * 8; ++w)
                v[w] = 0;
        }
    panelShown = 0;
    panelShownItems = 0;
    panelDrawnCount = 0xffffffff;
}

static bool ItemsEqual(const Item* a, const Item* b)
{
    return a->kind == b->kind && a->side == b->side && a->stat == b->stat && a->level == b->level;
}

// Escribe en VRAM tn teselas desde la columna col (en teselas) del lienzo
static void WriteTiles(u32 tile, const u8 (*px)[64], u32 col, u32 tn)
{
    for (u32 t = 0; t < tn; ++t)
    {
        volatile u32* dst = (volatile u32*)(OBJB_VRAM + (tile + t) * 32);
        for (u32 y = 0; y < 8; ++y)
        {
            u32 word = 0;
            for (u32 x = 0; x < 8; ++x)
                word |= (u32)(px[y][(col + t) * 8 + x] & 0xf) << (x * 4);
            dst[y] = word;
        }
    }
}

static void PanelBuild()
{
    if (!PanelPick())
        return;
    volatile u16* p = (volatile u16*)(OBJB_PAL + panelPalSlot * 32);
    for (u32 i = 0; i < 16; ++i)
        if (p[i] != panelPal[i])
            p[i] = panelPal[i];

    static const u8 chipTiles[3] = {4, 2, 1};   // 56 de ancho
    static const u8 headTiles[2] = {4, 1};      // 40 de ancho
    u32 n = 0;
    for (u32 i = 0; i < itemCount; ++i)
    {
        bool head = items[i].kind == 0;
        u32 npieces = head ? 2 : 3;
        u32 piece[PIECES_MAX];
        bool ok = (oamFreeUsed + npieces <= oamFreeCount);
        for (u32 k = 0; ok && k < npieces; ++k)
        {
            int t = AllocTiles(head ? headTiles[k] : chipTiles[k]);
            if (t < 0)
                ok = false;
            else
                piece[k] = (u32)t;
        }
        if (!ok)
            break;   // no cabe: lo que falte no se enseña (primero se pierde el final del rival)

        u8 px[8][64];
        DrawItem(px, &items[i]);
        Placed* pl = &placed[i];
        pl->pieces = (u8)npieces;
        u32 col = 0;
        for (u32 k = 0; k < npieces; ++k)
        {
            u32 tn = head ? headTiles[k] : chipTiles[k];
            pl->oam[k] = (u8)oamFree[oamFreeUsed++];
            pl->tile[k] = (u16)piece[k];
            pl->tiles[k] = (u8)tn;
            WriteTiles(piece[k], px, col, tn);
            col += tn;
        }
        panelDrawn[i] = items[i];
        n = i + 1;
    }
    panelDrawnCount = itemCount;
    panelShownItems = n;
    panelShown = n ? 1 : 0;
}

static void PanelUpdate(BtlvCore* core)
{
    if (!core->activeMon)
    {
        PanelClear();
        return;
    }
    panelRivalY = (core->client && BattleClient_GetWeather(core->client) != 0) ? PANEL_RIVAL_Y_WEATHER : PANEL_Y;
    CollectItems(core);
    if (itemCount == 0)
    {
        PanelClear();
        return;
    }
    bool same = (panelShown && panelDrawnCount == itemCount);
    for (u32 i = 0; same && i < panelShownItems; ++i)
        if (!ItemsEqual(&items[i], &panelDrawn[i]))
            same = false;
    if (!same)
    {
        PanelClear();
        PanelBuild();
    }
    // El gestor de OAM del juego vacia su buffer (y con el la OAM) cada fotograma: lo que se escribio
    // una vez desaparece (savestate de la h7). Hay que volver a poner las entradas en cada llamada,
    // como el icono de Mega.
    if (panelShown)
        for (u32 i = 0; i < panelShownItems; ++i)
            PanelOamPut(i);
}

// =================================================================================================
// VENTANA DE ESTADO (SELECT en el menu principal)
//
// Se pinta en BG3 del motor B (pantalla tactil): modo 0, BG3 de 4 bpp a 256x192 con teselas unicas
// (una por celda, sin buffer en RAM: se escribe directo en VRAM con medias palabras) en zonas de la VRAM
// del banco C que estan a cero (se comprueba al abrir; si no lo estan, no se abre). Mientras esta abierta:
//   - BG2 baja su prioridad (el BG3 de prioridad 0 queda por encima de BG0-2, que siguen activos: las filas 0-1
//     de teselas del BG3 son transparentes y dejan ver el reloj), los OBJ y las ventanas del motor se apagan;
//   - el menu de debajo no recibe nada: no se llama a la consulta original (ni botones ni tactil);
//   - cada fotograma se reponen DISPCNT, BG2CNT, BG3CNT y la paleta 14 por si el juego los reescribe.
// Al cerrar se restauran los registros y la paleta guardados, y las teselas y el mapa vuelven a cero.
// No toca PartyPkm (solo lee). Textos: se leen de a/0/0/2 con romfs (bancos 90 especie, 374 habilidad,
// 64 objeto, 398 tipo), se pasan a mayusculas sin tilde y se dibujan con la fuente propia.
// =================================================================================================
#define WIN_BGVRAM 0x06200000
#define WIN_TILE_OFF 0x14000          // base de teselas 5 (BGCNT bits 2-5)
#define WIN_MAP_OFF 0x5000            // mapa 32x32 en el bloque 10 (BGCNT bits 8-12)
#define WIN_CELLS (22 * 32)           // filas de teselas 2..23 (y 16-191); las filas 0-1 (reloj) quedan transparentes
#define WIN_BG3CNT_VALUE ((5 << 2) | (10 << 8))
#define ENGB_BG2CNT 0x0400100C
#define ENGB_BG3CNT 0x0400100E
#define ENGB_BG3HOFS 0x0400101C
#define ENGB_BG3VOFS 0x0400101E
#define ENGB_BGPAL 0x05000400
#define WIN_PALNUM 14
#define WIN_MAX_MONS 8

#define W_BODY 1
#define W_WHITE 2
#define W_DIM 3
#define W_UP 4
#define W_DOWN 5
#define W_GREY 6
#define W_ROW 7
#define W_ACCENT 8
#define W_HEAD 9
#define W_PILL1 10
#define W_PILL2 11
#define W_STATUS 12
#define W_HP 13
#define W_WARN 14
#define W_DARK 15

static u8 winOpen = 0;
static u8 winSel = 0;
static u8 winCount = 0;
static u8 winOwnFlag[WIN_MAX_MONS];
static BattleMon* winMons[WIN_MAX_MONS];
static u32 winSavedDispcnt;
static u16 winSavedBg2cnt;
static u16 winSavedBg3cnt;
static u16 winSavedHofs;
static u16 winSavedVofs;
static u16 winSavedPal[16];
static u16 winPal[16];

static u16 WinScale(u16 c, u32 pct)
{
    u32 r = (c & 31) * pct / 100, g = ((c >> 5) & 31) * pct / 100, b = ((c >> 10) & 31) * pct / 100;
    return (u16)(r | (g << 5) | (b << 10));
}

// Colores de tipo en RGB555 (indice = id de tipo del juego 0-17) y si el texto va oscuro
static const u16 winTypeCol[18] = {
    0x3e95, 0x14b8, 0x7a35, 0x50f4, 0x32fc, 0x1a96, 0x0ef4, 0x494e, 0x66d6, 0x1a1d, 0x7a4c, 0x270f, 0x175e, 0x415f, 0x6b72, 0x7ccd, 0x214e, 0x561a};

static inline u32 WinTileIdx(u32 cell)
{
    u32 t = cell + 1;       // la tesela 0 queda en blanco (filas del reloj)
    if (t >= 512)
        t += 16;            // 0x18000-0x181ff (16 teselas) las usa BG2
    return t;
}

static inline volatile u16* WinHalf(u32 x, u32 y)
{
    u32 cell = ((y >> 3) - 2) * 32 + (x >> 3);
    return (volatile u16*)(WIN_BGVRAM + WIN_TILE_OFF + WinTileIdx(cell) * 32 + (y & 7) * 4 + ((x & 7) >> 2) * 2);
}

static void WinPix(int x, int y, u8 c)
{
    if (x < 0 || x > 255 || y < 16 || y > 191)
        return;
    volatile u16* h = WinHalf((u32)x, (u32)y);
    u32 sh = ((u32)x & 3) * 4;
    *h = (u16)((*h & ~(0xf << sh)) | ((u32)c << sh));
}

static void WinFill(int x0, int y0, int w, int h, u8 c)
{
    int x1 = x0 + w, y1 = y0 + h;
    if (x0 < 0) x0 = 0;
    if (x1 > 256) x1 = 256;
    if (y0 < 16) y0 = 16;
    if (y1 > 192) y1 = 192;
    u16 quad = (u16)((u32)c * 0x1111);
    for (int y = y0; y < y1; ++y)
    {
        int x = x0;
        while (x < x1)
        {
            if (!(x & 3) && x + 4 <= x1)
            {
                *WinHalf((u32)x, (u32)y) = quad;
                x += 4;
            }
            else
            {
                WinPix(x, y, c);
                ++x;
            }
        }
    }
}

static int WinText(int x, int y, const char* s, u8 col)
{
    for (; *s; ++s)
    {
        const Glyph* g = FindGlyph(*s);
        if (!g)
        {
            x += 3;
            continue;
        }
        for (int r = 0; r < 6; ++r)
            for (int b = 0; b < 5; ++b)
                if (g->rows[r] & (0x10 >> b))
                    WinPix(x + b, y + r, col);
        if (*s == 3)
        {
            WinPix(x + 1, y - 2, col); WinPix(x + 2, y - 2, col);
            WinPix(x, y - 1, col); WinPix(x + 3, y - 1, col);
        }
        x += g->w;
    }
    return x;
}

static char* WinUtoa(u32 v, char* out)
{
    char tmp[11];
    u32 n = 0;
    do
    {
        tmp[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 10);
    while (n)
        *out++ = tmp[--n];
    *out = 0;
    return out;
}

// --- Lectura de textos de a/0/0/2 -----------------------------------------------------------------
// Caracter del juego -> ASCII de la fuente (mayusculas, sin tildes). \x01 = macho, \x02 = hembra.
static char WinNormChar(u16 c)
{
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return (char)c;
    switch (c)
    {
    case ' ': case '.': case '-': case ':': case '!': case '?': case ',': case '/': return (char)c;
    case 0x2019: case 0x2018: case 0x27: return '\'';
    case 0x2015: case 0x2013: return '-';
    case 0x246d: return '\x01';
    case 0x246e: return '\x02';
    case 0xd1: case 0xf1: return '\x03';   // N con tilde
    }
    if ((c >= 0xc0 && c <= 0xc5) || (c >= 0xe0 && c <= 0xe5)) return 'A';
    if (c == 0xc7 || c == 0xe7) return 'C';
    if ((c >= 0xc8 && c <= 0xcb) || (c >= 0xe8 && c <= 0xeb)) return 'E';
    if ((c >= 0xcc && c <= 0xcf) || (c >= 0xec && c <= 0xef)) return 'I';
    if ((c >= 0xd2 && c <= 0xd6) || (c >= 0xf2 && c <= 0xf6)) return 'O';
    if ((c >= 0xd9 && c <= 0xdc) || (c >= 0xf9 && c <= 0xfc)) return 'U';
    if (c == 0xdd || c == 0xfd || c == 0xff) return 'Y';
    return ' ';
}

static b32 WinReadAt(FSFile* f, u32 off, void* buf, u32 n)
{
    return romfs_fseek(f, (int)off, IO_SEEK_SET) && romfs_fread(f, buf, n) == n;
}

// Lee la linea id del fichero bank del NARC de textos. El texto sale normalizado en out (max-1 caracteres).
static void WinLoadText(FSFile* f, b32 isOpen, u32 bank, u32 id, char* out, u32 max)
{
    out[0] = 0;
    if (!isOpen)
        return;
    u16 count;
    u32 ent[2], fntLen, hdr[2], line[2];
    if (!WinReadAt(f, 0x18, &count, 2) || bank >= count)
        return;
    if (!WinReadAt(f, 0x1c + bank * 8, ent, 8))
        return;
    u32 fntb = 0x1c + (u32)count * 8;
    if (!WinReadAt(f, fntb + 4, &fntLen, 4))
        return;
    u32 file = fntb + fntLen + 8 + ent[0];             // inicio del fichero dentro del NARC
    u16 lines;
    if (!WinReadAt(f, file + 2, &lines, 2) || id >= lines)
        return;
    if (!WinReadAt(f, file + 0xc, hdr, 4))
        return;
    u32 block = file + hdr[0];                         // el bloque empieza en su propio offset
    if (!WinReadAt(f, block + 4 + id * 8, line, 8))
        return;
    u32 chars = line[1] & 0xffff;
    if (chars > 40)
        chars = 40;
    u16 raw[40];
    if (!WinReadAt(f, block + line[0], raw, chars * 2))
        return;
    u32 key = (0x7c89 + 0x2983 * id) & 0xffff;
    u32 n = 0;
    for (u32 i = 0; i < chars && n + 1 < max; ++i)
    {
        u32 c = raw[i] ^ key;
        key = ((key << 3) | (key >> 13)) & 0xffff;
        if (c == 0xffff)
            break;
        if (c < 0x20 || c >= 0xe000)
            continue;
        out[n++] = WinNormChar((u16)c);
    }
    out[n] = 0;
}

// --- Contenido ----------------------------------------------------------------------------------
static const char* WinStatusName(u32 cond)
{
    switch (cond)
    {
    case CONDITION_PARALYSIS: return "PARALIZADO";
    case CONDITION_SLEEP: return "DORMIDO";
    case CONDITION_FREEZE: return "CONGELADO";
    case CONDITION_BURN: return "QUEMADO";
    case CONDITION_POISON: return "ENVENENADO";
    }
    return nullptr;
}

static const char* const winStatNames[7] = {"ATQ", "DEF", "A.ESP", "D.ESP", "VEL", "PREC", "EVA"};

// Multiplicador de una etapa en decimas: niveles 2/2..8/2 y 2/8; precision y evasion 3/3..9/3
static u32 WinMultTenths(int level, bool acc)
{
    u32 num, den;
    u32 base = acc ? 3 : 2;
    if (level >= 0) { num = base + (u32)level; den = base; }
    else { num = base; den = base + (u32)(-level); }
    return (num * 100 / den + 5) / 10;
}

static void WinTri(int x, int y, bool up, u8 col)
{
    static const u8 upRows[3] = {0x04, 0x0e, 0x1f};
    for (int r = 0; r < 3; ++r)
    {
        u8 bits = up ? upRows[r] : upRows[2 - r];
        for (int b = 0; b < 5; ++b)
            if (bits & (0x10 >> b))
                WinPix(x + b, y + r, col);
    }
}

static void WinPill(int x, int y, int w, u8 body, const char* label, u8 ink)
{
    WinFill(x, y, w, 8, body);
    WinPix(x, y, W_BODY); WinPix(x + w - 1, y, W_BODY);
    WinPix(x, y + 7, W_BODY); WinPix(x + w - 1, y + 7, W_BODY);
    WinText(x + (w - (int)TextWidth(label) + 1) / 2, y + 1, label, ink);
}

static void WinSetPal(bool own, u32 typeA, u32 typeB, u32 hpPct)
{
    u16 accent = own ? 0x7f90 : 0x31df;
    winPal[0] = 0;
    winPal[W_BODY] = 0x1863;
    winPal[W_WHITE] = 0x7fff;
    winPal[W_DIM] = 0x5a52;
    winPal[W_UP] = 0x2bea;
    winPal[W_DOWN] = 0x7f4c;
    winPal[W_GREY] = 0x3128;
    winPal[W_ROW] = 0x1463;
    winPal[W_ACCENT] = accent;
    winPal[W_HEAD] = WinScale(accent, 45);
    winPal[W_PILL1] = typeA < 18 ? winTypeCol[typeA] : 0x3def;
    winPal[W_PILL2] = typeB < 18 ? winTypeCol[typeB] : 0x3def;
    winPal[W_STATUS] = 0x0d1a;
    winPal[W_HP] = hpPct > 50 ? 0x2bea : (hpPct > 20 ? 0x175f : 0x191e);
    winPal[W_WARN] = 0x175f;
    winPal[W_DARK] = 0x0c42;
}

static u8 WinInk(u16 c)
{
    // texto oscuro sobre colores claros (suma de canales alta)
    u32 lum = 2 * (c & 31) + 5 * ((c >> 5) & 31) + ((c >> 10) & 31);
    return lum >= 175 ? W_DARK : W_WHITE;
}

static void WinPutPal()
{
    volatile u16* p = (volatile u16*)(ENGB_BGPAL + WIN_PALNUM * 32);
    for (u32 i = 0; i < 16; ++i)
        if (p[i] != winPal[i])
            p[i] = winPal[i];
}

static void WinDrawPage()
{
    BattleMon* mon = winMons[winSel];
    bool own = winOwnFlag[winSel] != 0;
    PartyPkm* src = BattleMon_GetSrcData(mon);

    char name[24], abil[28], item[28], tn0[16], tn1[16];
    FSFile f;
    finit(&f);
    b32 isOpen = romfs_fopen(&f, "a/0/0/2");
    WinLoadText(&f, isOpen, 90, mon->species, name, sizeof(name));
    u32 t0 = mon->type[0], t1 = mon->type[1];
    if (t1 == t0)
        t1 = 0xff;
    WinLoadText(&f, isOpen, 398, t0, tn0, sizeof(tn0));
    tn1[0] = 0;
    if (t1 < 18)
        WinLoadText(&f, isOpen, 398, t1, tn1, sizeof(tn1));
    abil[0] = 0;
    item[0] = 0;
    if (own)
    {
        u32 ab = mon->currentAbility ? mon->currentAbility : mon->ability;
        if (ab)
            WinLoadText(&f, isOpen, 374, ab, abil, sizeof(abil));
        if (mon->heldItem)
            WinLoadText(&f, isOpen, 64, mon->heldItem, item, sizeof(item));
    }
    if (isOpen)
        romfs_fclose(&f);
    if (!name[0])
        WinUtoa(mon->species, name);   // sin texto: el numero de especie
    if (!tn0[0])
        WinUtoa(t0, tn0);

    u32 hpPct = mon->maxHP ? (u32)mon->currentHP * 100 / mon->maxHP : 0;
    WinSetPal(own, t0, t1, hpPct);
    WinPutPal();

    // Fondo y marco
    WinFill(0, 16, 256, 176, W_DARK);
    WinFill(6, 17, 244, 172, W_ACCENT);
    WinFill(7, 18, 242, 170, W_BODY);
    WinFill(7, 18, 242, 11, W_HEAD);

    // Cabecera: nombre, nivel y a quien pertenece
    int x = WinText(12, 21, name, W_WHITE);
    char buf[16];
    buf[0] = 'N'; buf[1] = 'V';
    WinUtoa(mon->level, buf + 2);
    WinText(x + 6, 21, buf, W_DIM);
    const char* side = own ? (winSel == 0 ? "TUYO" : "ALIADO") : "RIVAL";
    WinText(244 - (int)TextWidth(side), 21, side, W_ACCENT);

    // PS: barra (y numero solo en los propios)
    WinText(12, 33, "PS", W_WHITE);
    WinFill(28, 33, 100, 6, W_GREY);
    int fill = mon->maxHP ? (int)((u32)mon->currentHP * 100 / mon->maxHP) : 0;
    if (mon->currentHP && fill == 0)
        fill = 1;
    WinFill(28, 33, fill, 6, W_HP);

    // Tipos actuales
    int ty = 43;
    int tx = 12;
    if (!own)
    {
        WinText(12, 44, "TIPOS", W_DIM);
        tx = 44;
    }
    int w0 = (int)TextWidth(tn0) + 8;
    WinPill(tx, ty, w0, W_PILL1, tn0, WinInk(winPal[W_PILL1]));
    tx += w0 + 4;
    if (tn1[0])
    {
        int w1 = (int)TextWidth(tn1) + 8;
        WinPill(tx, ty, w1, W_PILL2, tn1, WinInk(winPal[W_PILL2]));
        tx += w1 + 4;
    }

    // Estadisticas: valor real (propios) con la de la ficha si cambia; marcas y multiplicador
    const StatStageParam* st = &mon->statStageParam;
    const u8 stages[7] = {st->AttackStage, st->DefenseStage, st->SpAttackStage, st->SpDefenseStage,
                          st->SpeedStage,  st->AccuracyStage, st->EvasionStage};
    u32 real[5] = {mon->attack, mon->defense, mon->specialAttack, mon->specialDefense, mon->speed};
    u32 fic[5] = {real[0], real[1], real[2], real[3], real[4]};
    if (src)
    {
        fic[0] = PokeParty_GetParam(src, PF_ATK, nullptr);
        fic[1] = PokeParty_GetParam(src, PF_DEF, nullptr);
        fic[2] = PokeParty_GetParam(src, PF_SPA, nullptr);
        fic[3] = PokeParty_GetParam(src, PF_SPD, nullptr);
        fic[4] = PokeParty_GetParam(src, PF_SPE, nullptr);
    }

    if (own)
    {
        char num[16];
        char* e = WinUtoa(mon->currentHP, num);
        *e++ = '/';
        WinUtoa(mon->maxHP, e);
        WinText(134, 33, num, W_WHITE);
        WinText(tx + 4, 44, "TIPOS ACTUALES", W_DIM);
        WinText(12, 54, "HABILIDAD", W_DIM);
        WinText(72, 54, abil[0] ? abil : "-", W_WHITE);
        WinText(12, 63, "OBJETO", W_DIM);
        WinText(72, 63, item[0] ? item : "-", W_WHITE);
    }
    else
    {
        // estado alterado y aviso de tipos cambiados (comparados con la ficha)
        const char* sn = WinStatusName(BattleMon_GetStatus(mon));
        if (sn)
        {
            WinText(134, 33, "ESTADO", W_DIM);
            WinPill(176, 32, (int)TextWidth(sn) + 8, W_STATUS, sn, W_WHITE);
        }
        if (src)
        {
            u32 a0 = PokeParty_GetParam(src, PF_Type1, nullptr);
            u32 a1 = PokeParty_GetParam(src, PF_Type2, nullptr);
            u32 b0 = mon->type[0], b1 = mon->type[1];
            if (a1 == a0) a1 = 0xff;
            if (b1 == b0) b1 = 0xff;
            bool same = (a0 == b0 && a1 == b1) || (a0 == b1 && a1 == b0);
            if (!same)
                WinText(tx + 4, 44, "CAMBIADO", W_WARN);
        }
        WinText(12, 56, "HABILIDAD Y OBJETO: OCULTOS", W_GREY);
    }

    for (int i = 0; i < 7; ++i)
    {
        int y = 74 + i * 10;
        int level = (int)stages[i] - 6;
        if (level > 6) level = 6;
        if (level < -6) level = -6;
        WinFill(14, y, 228, 9, W_ROW);
        WinText(18, y + 1, winStatNames[i], W_WHITE);
        if (own && i < 5)
        {
            char num[8];
            WinUtoa(real[i], num);
            if (fic[i] != real[i])
            {
                char old[8];
                WinUtoa(fic[i], old);
                int vx = WinText(62, y + 1, old, W_DIM);
                vx = WinText(vx + 1, y + 1, ">", W_WHITE);
                WinText(vx + 1, y + 1, num, real[i] > fic[i] ? W_UP : W_DOWN);
            }
            else
                WinText(62, y + 1, num, W_WHITE);
        }
        for (int k = 0; k < 6; ++k)
        {
            bool on = k < (level < 0 ? -level : level);
            u8 col = on ? (level > 0 ? W_UP : W_DOWN) : W_GREY;
            WinTri(118 + k * 8, y + 3, level >= 0, col);
        }
        char mult[8];
        u32 m = WinMultTenths(level, i >= 5);
        char* e = WinUtoa(m / 10, mult + 1);
        mult[0] = 'x';
        *e++ = '.';
        *e++ = (char)('0' + m % 10);
        *e = 0;
        WinText(242 - (int)TextWidth(mult), y + 1, mult, level > 0 ? W_UP : (level < 0 ? W_DOWN : W_DIM));
    }

    WinText(12, 176, "SELECT: CERRAR", W_DIM);
    if (winCount > 1)
        WinText(170, 176, "L R: CAMBIAR", W_DIM);
}

static void WinWriteMap(b32 show)
{
    volatile u16* map = (volatile u16*)(WIN_BGVRAM + WIN_MAP_OFF);
    for (u32 cy = 0; cy < 24; ++cy)
        for (u32 cx = 0; cx < 32; ++cx)
        {
            u16 e = 0;
            if (show && cy >= 2)
                e = (u16)(WinTileIdx((cy - 2) * 32 + cx) | (WIN_PALNUM << 12));
            map[cy * 32 + cx] = e;
        }
}

// Fuerza los registros que necesita la ventana (el juego puede reescribirlos)
static void WinAssertRegs()
{
    volatile u32* disp = (volatile u32*)ENGB_DISPCNT;
    u32 want = (winSavedDispcnt & ~(0x7u | 0x1000u | 0xe000u)) | 0x0800u;   // modo 0, OBJ y ventanas fuera, BG3 dentro
    if (*disp != want)
        *disp = want;
    volatile u16* b2 = (volatile u16*)ENGB_BG2CNT;
    u16 w2 = (u16)((winSavedBg2cnt & ~3) | 1);
    if (*b2 != w2)
        *b2 = w2;
    volatile u16* b3 = (volatile u16*)ENGB_BG3CNT;
    if (*b3 != WIN_BG3CNT_VALUE)
        *b3 = WIN_BG3CNT_VALUE;
    *(volatile u16*)ENGB_BG3HOFS = 0;
    *(volatile u16*)ENGB_BG3VOFS = 0;
    WinPutPal();
}

static b32 WinRangeZero(u32 off, u32 bytes)
{
    volatile u32* v = (volatile u32*)(WIN_BGVRAM + off);
    for (u32 i = 0; i < bytes / 4; ++i)
        if (v[i] != 0)
            return 0;
    return 1;
}

static void WinBuildList(BtlvCore* core)
{
    winCount = 0;
    BattleMon* own = core->activeMon;
    winMons[winCount] = own;
    winOwnFlag[winCount++] = 1;
    u32 ownId = BattleMon_GetID(own);
    // primero los aliados, luego los rivales; solo los que estan en el campo
    for (u32 pass = 0; pass < 2; ++pass)
        for (u32 id = 0; id < 24 && winCount < WIN_MAX_MONS; ++id)
        {
            BattleMon* m = core->pokeCon->activeBattleMon[id];
            if (!m || m == own)
                continue;
            bool ally = MainModule_IsAllyMonID(ownId, id) != 0;
            if (ally != (pass == 0))
                continue;
            if (MainModule_PokeIDToPokePos(core->mainModule, core->pokeCon, id) >= 6)
                continue;
            winMons[winCount] = m;
            winOwnFlag[winCount++] = ally ? 1 : 0;
        }
}

static void WinOpen(BtlvCore* core)
{
    if (!core->activeMon || !core->pokeCon || !core->mainModule)
        return;
    u32 dispcnt = *(volatile u32*)ENGB_DISPCNT;
    if (dispcnt & (1u << 30))
        return;                       // paletas extendidas de BG: no es el modo que usa el juego
    if (!WinRangeZero(WIN_TILE_OFF, 512 * 32) || !WinRangeZero(WIN_TILE_OFF + 528 * 32, 193 * 32) ||
        !WinRangeZero(WIN_MAP_OFF, 24 * 32 * 2))
        return;                       // la VRAM necesaria no esta libre: no se abre
    WinBuildList(core);
    PanelClear();                     // fuera las pastillas siempre visibles mientras dure
    panelWarm = 0;
    winSavedDispcnt = dispcnt;
    winSavedBg2cnt = *(volatile u16*)ENGB_BG2CNT;
    winSavedBg3cnt = *(volatile u16*)ENGB_BG3CNT;
    winSavedHofs = *(volatile u16*)ENGB_BG3HOFS;
    winSavedVofs = *(volatile u16*)ENGB_BG3VOFS;
    volatile u16* p = (volatile u16*)(ENGB_BGPAL + WIN_PALNUM * 32);
    for (u32 i = 0; i < 16; ++i)
        winSavedPal[i] = p[i];
    winSel = 0;
    winOpen = 1;
    WinDrawPage();
    WinWriteMap(1);
    WinAssertRegs();
}

static void WinClose()
{
    if (!winOpen)
        return;
    winOpen = 0;
    // 1) fuera del BG3 (registros como estaban), 2) teselas y mapa a cero, 3) paleta
    *(volatile u32*)ENGB_DISPCNT = winSavedDispcnt;
    *(volatile u16*)ENGB_BG2CNT = winSavedBg2cnt;
    *(volatile u16*)ENGB_BG3CNT = winSavedBg3cnt;
    *(volatile u16*)ENGB_BG3HOFS = winSavedHofs;
    *(volatile u16*)ENGB_BG3VOFS = winSavedVofs;
    WinWriteMap(0);
    volatile u32* t = (volatile u32*)(WIN_BGVRAM + WIN_TILE_OFF);
    for (u32 i = 0; i < 512 * 8; ++i)
        t[i] = 0;
    t = (volatile u32*)(WIN_BGVRAM + WIN_TILE_OFF + 528 * 32);
    for (u32 i = 0; i < 193 * 8; ++i)
        t[i] = 0;
    volatile u16* p = (volatile u16*)(ENGB_BGPAL + WIN_PALNUM * 32);
    for (u32 i = 0; i < 16; ++i)
        p[i] = winSavedPal[i];
    panelWarm = PANEL_READY_FRAMES;   // las pastillas vuelven en el acto
}

// Un fotograma con la ventana abierta: SELECT (o B) cierra, L/R cambian de Pokemon
static void WinFrame()
{
    WinAssertRegs();
    u32 keys = GCTX_HIDGetPressedKeys();
    if (keys & (KEY_SELECT | KEY_B))
    {
        WinClose();
        return;
    }
    if (winCount > 1 && (keys & (KEY_L | KEY_R)))
    {
        if (keys & KEY_R)
            winSel = (u8)(((u32)winSel + 1) % (u32)winCount);
        else
            winSel = (u8)(((u32)winSel + (u32)winCount - 1) % (u32)winCount);
        WinDrawPage();
    }
}

extern "C" void StatPanelHide()
{
    WinClose();
    PanelClear();
    panelWarm = 0;
}

// Sustituye a la llamada de consulta del menu principal (cada fotograma mientras espera una eleccion)
extern "C" u32 THUMB_BRANCH_LINK_BattleClient_ActionSelect_Root_0x10E(BtlvCore* btlCore)
{
    if (winOpen)
    {
        // Ventana abierta: el menu de debajo no recibe nada (no se consulta ni se llama a la original)
        WinFrame();
        return 0;
    }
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
    {
        PanelUpdate(btlCore);
        if (GCTX_HIDGetPressedKeys() & KEY_SELECT)
            WinOpen(btlCore);
    }
    return result;
}
