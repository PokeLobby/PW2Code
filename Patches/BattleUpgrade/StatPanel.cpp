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
};
#define GLYPH_COUNT (sizeof(glyphs) / sizeof(glyphs[0]))

static const Glyph* FindGlyph(char c)
{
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

extern "C" void StatPanelHide()
{
    PanelClear();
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
