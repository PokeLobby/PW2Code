// Hack PokeLobby (streamers-serie-2#31): aviso de la ventana de estado en la pantalla tactil del menu
// principal de combate (LUCHAR / BOLSA / POKEMON / HUIR).
//
// Una sola pastilla "SELECT: ESTADO" arriba a la izquierda (OBJ propios en el motor B, como el icono de Mega de
// BattleEngine.cpp: entradas de OAM libres, teselas de VRAM de OBJ a cero y una paleta de OBJ sin usar, elegidas
// leyendo el estado real). Texto claro sobre pastilla oscura con borde, siempre legible. Texto y borde blancos si
// todos los niveles de estadistica de todos los Pokemon del campo estan a cero; amarillos si alguno no lo esta
// (los tipos y las estadisticas contra la ficha se ven dentro de la ventana, no aqui). Se pinta UNA vez al
// aparecer (teselas y OAM elegidas una sola vez): cada fotograma solo se repone la OAM, y el cambio de color es
// solo un cambio de paleta cuando el estado cambia de verdad. Se oculta mientras la ventana de estado esta
// abierta y al salir del menu. No toca la ficha del Pokemon (PartyPkm).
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
#include "server_events.h"
#include "poke_party.h"
#include "conditions.h"
#include "nds/fs.h"
#include "nds/hid.h"
#include "system/game_input.h"
#include "include/BattleField.h"

extern BattleFieldExt* g_BattleField;
extern "C" u32 BattleMon_GetUsableItem(BattleMon* battleMon);          // objeto que el motor deja usar (sin Zoquete, Embargo, Zona Magica)
extern "C" u32 CheckEvolution(ServerFlow* serverFlow, u32 slot);       // el Pokemon aun puede evolucionar (Mineral Evolutivo)

// Resultado de la eleccion del menu principal (0 = todavia nada); es la funcion original de la llamada
// que se sustituye
extern "C" u32 BattleViewCmd_UI_SelectAction_Poll(BtlvCore* btlCore);

// --- Ajustes de posicion (pantalla tactil, 256x192) --------------------------------------------
// Flechas de las esquinas: x 0-15 / 240-255, y 23-38 y 129-144. Barra del reloj: y 0-14. Icono de clima: x 209-249,
// y 20-53. La pastilla (x 18-105, y 17-26) no toca ninguno.
#define PANEL_X 18
#define PANEL_Y 17
#define PILL_W 88            // 11 teselas
#define PANEL_READY_FRAMES 20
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
#define COL_EDGE 2   // borde
#define COL_TEXT 3   // texto

#define COL_BODY_RGB 0x1863
#define COL_NORMAL_RGB 0x7fff   // blanco: ningun nivel cambiado
#define COL_LIT_RGB 0x03ff      // amarillo: algun nivel cambiado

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

// --- Dibujo de la pastilla en un lienzo de 96x16 ----------------------------------------------------
#define CANVAS_W 96
#define CANVAS_H 16
#define PILL_H 10            // borde 1 + hueco 1 + texto 6 + hueco 1 + borde 1: el texto NO toca el borde
static void DrawText(u8 (*px)[CANVAS_W], u32 x, const char* text, u8 color)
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
                    px[y + 2][x + b] = color;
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

static void DrawPill(u8 (*px)[CANVAS_W])
{
    const char* label = "SELECT: ESTADO";
    for (u32 y = 0; y < CANVAS_H; ++y)
        for (u32 x = 0; x < CANVAS_W; ++x)
        {
            u8 c = COL_NONE;
            if (x < PILL_W && y < PILL_H)
            {
                bool corner = (y == 0 || y == PILL_H - 1) && (x == 0 || x == PILL_W - 1);
                if (!corner)
                    c = (y == 0 || y == PILL_H - 1 || x == 0 || x == PILL_W - 1) ? COL_EDGE : COL_BODY;
            }
            px[y][x] = c;
        }
    DrawText(px, (PILL_W - TextWidth(label)) / 2, label, COL_TEXT);
}

// --- Reserva de OAM, teselas y paleta ----------------------------------------------------------
static u8 panelShown = 0;       // 1 mientras hay OBJ nuestros en la OAM
static u8 panelLit = 0;         // color actual de la paleta (0 blanco, 1 amarillo)
static u8 panelWarm = 0;        // fotogramas seguidos con el menu listo
static u32 panelPalSlot = 15;

#define PIECES 4
static const u8 pieceTiles[PIECES] = {4, 4, 2, 1};   // anchos en teselas: 11 = 88 px; cada pieza mide 2 teselas de alto (16 px)
static u8 pieceOam[PIECES];
static u16 pieceTile[PIECES];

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
    if (oamFreeCount < PIECES)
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

// Pone en la OAM (hardware y buffer del gestor) las piezas de la pastilla: 32x16 + 32x16 + 16x16 + 8x16
static void PanelOamPut()
{
    u32 x = PANEL_X;
    for (u32 k = 0; k < PIECES; ++k)
    {
        // forma/tamano por ancho en teselas: 4 = 32x16 (forma 1 ancha, tam 2), 2 = 16x16 (forma 0, tam 1),
        // 1 = 8x16 (forma 2 alta, tam 0)
        u32 tn = pieceTiles[k];
        u32 shape = tn == 4 ? 1 : (tn == 2 ? 0 : 2);
        u32 size = tn == 4 ? 2 : (tn == 2 ? 1 : 0);
        PanelOamWrite(pieceOam[k],
                     (u16)((PANEL_Y & 0xff) | (shape << 14)),
                     (u16)((x & 0x1ff) | (size << 14)),
                     (u16)((pieceTile[k] & 0x3ff) | (panelPalSlot << 12)));
        x += tn * 8;
    }
}

static void PanelClear()
{
    if (!panelShown)
        return;
    for (u32 k = 0; k < PIECES; ++k)
    {
        PanelOamWrite(pieceOam[k], 0x0200, 0, 0);
        // Deja las teselas a cero: vuelven a estar libres para el icono de Mega y el propio juego
        volatile u32* v = (volatile u32*)(OBJB_VRAM + pieceTile[k] * 32);
        for (u32 w = 0; w < (u32)pieceTiles[k] * 16; ++w)
            v[w] = 0;
    }
    panelShown = 0;
}

// Escribe en VRAM una pieza de tn teselas de ancho y 2 de alto desde la columna col (en teselas) del lienzo
// (mapeo 1D: las teselas de la pieza van en filas, la segunda fila empieza tn teselas despues)
static void WriteTiles(u32 tile, const u8 (*px)[CANVAS_W], u32 col, u32 tn)
{
    for (u32 r = 0; r < 2; ++r)
        for (u32 t = 0; t < tn; ++t)
        {
            volatile u32* dst = (volatile u32*)(OBJB_VRAM + (tile + r * tn + t) * 32);
            for (u32 y = 0; y < 8; ++y)
            {
                u32 word = 0;
                for (u32 x = 0; x < 8; ++x)
                    word |= (u32)(px[r * 8 + y][(col + t) * 8 + x] & 0xf) << (x * 4);
                dst[y] = word;
            }
        }
}

// Paleta de la pastilla; solo escribe lo que difiere (al aparecer y cuando el estado cambia de verdad)
static void PanelSetPal(bool lit)
{
    u16 c = lit ? COL_LIT_RGB : COL_NORMAL_RGB;
    u16 pal[4] = {0x0000, COL_BODY_RGB, c, c};
    volatile u16* p = (volatile u16*)(OBJB_PAL + panelPalSlot * 32);
    for (u32 i = 0; i < 4; ++i)
        if (p[i] != pal[i])
            p[i] = pal[i];
    panelLit = lit ? 1 : 0;
}

static void PanelBuild(bool lit)
{
    if (!PanelPick())
        return;
    int tile[PIECES];
    for (u32 k = 0; k < PIECES; ++k)
    {
        tile[k] = AllocTiles(pieceTiles[k] * 2u);
        if (tile[k] < 0)
            return;   // no cabe: no se enseña
    }
    PanelSetPal(lit);

    u8 px[CANVAS_H][CANVAS_W];
    DrawPill(px);
    u32 col = 0;
    for (u32 k = 0; k < PIECES; ++k)
    {
        pieceOam[k] = (u8)oamFree[k];
        pieceTile[k] = (u16)tile[k];
        WriteTiles((u32)tile[k], px, col, pieceTiles[k]);
        col += pieceTiles[k];
    }
    panelShown = 1;
}

// Algun nivel de estadistica distinto de cero en algun Pokemon del campo (definida mas abajo, usa la lista de la ventana)
static bool LevelsChanged(BtlvCore* core);

static void PanelUpdate(BtlvCore* core)
{
    if (!core->activeMon)
    {
        PanelClear();
        return;
    }
    bool lit = LevelsChanged(core);
    if (!panelShown)
        PanelBuild(lit);       // una sola vez al aparecer
    else
        PanelSetPal(lit);      // solo la paleta, y solo si el color cambia
    // El gestor de OAM del juego vacia su buffer (y con el la OAM) cada fotograma: lo que se escribio
    // una vez desaparece (savestate de la h7). Hay que volver a poner las entradas en cada llamada,
    // como el icono de Mega.
    if (panelShown)
        PanelOamPut();
}

// =================================================================================================
// VENTANA DE ESTADO (SELECT en el menu principal)
//
// Se pinta en BG3 del motor B (pantalla tactil): modo 0, BG3 de 4 bpp a 256x192 con teselas unicas
// (una por celda, sin buffer en RAM: se escribe directo en VRAM con medias palabras) en zonas de la VRAM
// del banco C que nadie usa (se comprueba al abrir: ningun BG visible las referencia; si no, no se abre ni se
// enseña el aviso). Mientras esta abierta:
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
// La comprobacion de la zona recorre 10240 entradas de mapa (~500 000 instrucciones: casi un fotograma entero). Hecha de golpe
// cada pocos fotogramas, el fotograma largo retrasaba la OAM del aviso y este parpadeaba. Ahora se reparte: WIN_SLICE entradas
// por fotograma (80 fotogramas por pasada); la comprobacion completa solo se hace al pulsar SELECT.
#define WIN_SLICE 128
#define WIN_PASS_END (3 * 4096)
static u16 winScanK = 0;     // siguiente entrada de la pasada: BG = k >> 12, entrada = k & 4095
static u8 winScanBad = 0;    // la pasada en curso ha visto algo en uso
static u8 winBad = 0;        // pasadas seguidas completas con la zona en uso
static u8 winPend = 0;       // fotogramas esperando que la zona quede libre tras pulsar SELECT (0 = nada)
static u8 winPendAt = 0;     // fotograma del proximo reintento (intervalos crecientes: no coinciden con una animacion periodica)
static u8 winPendStep = 0;
#define WIN_HIDE_PASSES 3    // el aviso solo se quita tras 3 pasadas seguidas (~4 s) con la zona en uso
#define WIN_PEND_MAX 60      // SELECT espera como mucho 60 fotogramas a que la zona quede libre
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

// Teselas del BG3: indices 0-511 = 0x14000-0x17fff y 576-... = 0x18800-... (0x18000-0x187ff son del BG2 del
// menu: en la base v12 el juego carga ahi 63 teselas, en la antigua solo 16). Las 30 celdas interiores de la
// ultima fila (y 184-191: solo fondo, iguales entre si) comparten tesela: 675 teselas distintas + la en blanco.
#define WIN_BG2_TILES 64
#define WIN_UNIQUE_CELLS 675
static inline u32 WinTileIdx(u32 cell)
{
    u32 k = cell;
    if (cell >= 21 * 32)
    {
        u32 cx = cell - 21 * 32;
        k = 21 * 32 + (cx == 0 ? 0 : (cx == 31 ? 2 : 1));
    }
    u32 t = k + 1;          // la tesela 0 queda en blanco (filas del reloj)
    if (t >= 512)
        t += WIN_BG2_TILES;
    return t;
}
#define WIN_TILES2_OFF (WIN_TILE_OFF + (512 + WIN_BG2_TILES) * 32)
#define WIN_TILES2_N (WIN_UNIQUE_CELLS + 1 - 512)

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
static u32 WinMultHundredths(int level, bool acc)
{
    u32 num, den;
    u32 base = acc ? 3 : 2;
    if (level >= 0) { num = base + (u32)level; den = base; }
    else { num = base; den = base + (u32)(-level); }
    return (num * 1000 / den + 5) / 10;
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

// --- Linea EFECTO: estado de la habilidad del Pokemon mostrado (streamers-serie-2#31) ---------------------
// Lee flags de campo por slot (g_BattleField, solo lectura) y el `work` del BattleEventItem de la habilidad del
// Pokemon (busca el item con BattleEvent_SeekItem / GetNextItem, solo lectura). No cambia ninguna estructura.
extern "C" BattleEventItem* BattleEvent_SeekItem(u32 factorType, u32 dependID);
extern "C" BattleEventItem* BattleEvent_GetNextItem(BattleEventItem* item);
extern "C" u8 CanMegaEvolve(BattleMon* battleMon);

static BattleEventItem* WinAbilItem(u32 slot, u32 abil)
{
    for (BattleEventItem* it = BattleEvent_SeekItem(EVENTITEM_ABILITY, slot); it; it = BattleEvent_GetNextItem(it))
        if (it->subID == abil)
            return it;
    return nullptr;
}

static char* WinCat(char* d, const char* s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}

// --- Estadisticas efectivas con habilidad (streamers-serie-2#31, tanda 1) ---------------------------------
// ATQ, DEF, A.ESP, D.ESP, PREC y EVA salen de una tabla de datos (sin efectos secundarios: no llama al motor
// para nada que no sea leer); VEL la calcula el propio motor (ServerEvent_CalculateSpeed sobre una COPIA del
// BattleMon con la etapa de velocidad a cero, tercer argumento 0: sin Espacio Raro), asi entran Pañuelo Elegido,
// Viento Afin, paralisis, Inicio Lento, Liviano, Nado Rapido... sin duplicar reglas. Los niveles no cuentan
// (siguen en las marcas y en el multiplicador de la derecha). Solo propios y aliados: el rival no cambia.
#define EF_ATK 0x01
#define EF_DEF 0x02
#define EF_SPA 0x04
#define EF_SPD 0x08
#define EF_SPE 0x10     // la cifra la da el motor; aqui solo el texto y la condicion (y la tabla si no hay servidor)
#define EF_ACC 0x20
#define EF_EVA 0x40

enum EffCond
{
    EC_ALWAYS = 0, EC_STATUS, EC_POISON, EC_BURN, EC_CONFUSED, EC_HP_HALF, EC_SUN, EC_RAIN, EC_SAND, EC_SNOW,
    EC_ELECTRIC, EC_GRASSY, EC_UNBURDEN, EC_SLOWSTART, EC_PARADOX_SUN, EC_PARADOX_ELEC, EC_OVERLORD, EC_BANK, EC_HERO,
    EC_ITEM, EC_EVIOLITE, EC_SP25, EC_SP104, EC_SP366, EC_SP132, EC_SP380       // objetos: de cualquier Pokemon / segun especie
};

#define ITEM_KEY 0x8000      // las filas de objeto llevan en abil ITEM_KEY | objeto (ningun id de habilidad llega a 0x8000)

struct EffRow
{
    u16 abil;
    u8 stats;
    u8 cond;
    u16 mult;       // base 4096
};
// Multiplicadores leidos en los manejadores (vanilla en ovl167 y DLL del hack); Don Floral, Mas/Menos, las
// Ruinas y las de objeto quedan para la tanda 2
static const EffRow effRows[] = {
    {37, EF_ATK, EC_ALWAYS, 8192},                  // Potencia
    {74, EF_ATK, EC_ALWAYS, 8192},                  // Energia Pura
    {55, EF_ATK, EC_ALWAYS, 6144},                  // Entusiasmo
    {55, EF_ACC, EC_ALWAYS, 3277},
    {255, EF_ATK, EC_ALWAYS, 6144},                 // Monotema
    {169, EF_DEF, EC_ALWAYS, 8192},                 // Pelaje Recio (en el hack: dano fisico x0.5)
    {14, EF_ACC, EC_ALWAYS, 5325},                  // Ojocompuesto
    {162, EF_ACC, EC_ALWAYS, 4505},                 // Tinovictoria
    {62, EF_ATK, EC_STATUS, 6144},                  // Agallas
    {63, EF_DEF, EC_STATUS, 6144},                  // Escama Esp.
    {94, EF_SPA, EC_SUN, 6144},                     // Poder Solar
    {137, EF_ATK, EC_POISON, 6144},                 // Im. Toxico
    {138, EF_SPA, EC_BURN, 6144},                   // Im. Ardiente
    {129, EF_ATK | EF_SPA, EC_HP_HALF, 2048},       // Flaqueza
    {8, EF_EVA, EC_SAND, 3277},                     // Velo Arena
    {81, EF_EVA, EC_SNOW, 3277},                    // Manto Niveo
    {77, EF_EVA, EC_CONFUSED, 2048},                // Tumbos
    {179, EF_DEF, EC_GRASSY, 6144},                 // Manto Frondoso
    {288, EF_ATK, EC_SUN, 5461},                    // Latido Oricalco
    {289, EF_SPA, EC_ELECTRIC, 5461},               // Motor Hadronico
    {112, EF_ATK | EF_SPE, EC_SLOWSTART, 2048},     // Inicio Lento
    {33, EF_SPE, EC_RAIN, 8192},                    // Nado Rapido
    {34, EF_SPE, EC_SUN, 8192},                     // Clorofila
    {146, EF_SPE, EC_SAND, 8192},                   // Impetu Arena
    {202, EF_SPE, EC_SNOW, 8192},                   // Quitanieves
    {207, EF_SPE, EC_ELECTRIC, 8192},               // Cola Surf
    {95, EF_SPE, EC_STATUS, 6144},                  // Pies Rapidos
    {84, EF_SPE, EC_UNBURDEN, 8192},                // Liviano
    {281, 0, EC_PARADOX_SUN, 0},                    // Paleosintesis: estadistica y multiplicador del work
    {282, 0, EC_PARADOX_ELEC, 0},                   // Carga Cuark
    {293, EF_ATK | EF_SPA, EC_OVERLORD, 0},         // General Supremo: multiplicador del work
    {208, EF_ATK | EF_SPA, EC_BANK, 6144},          // Banco formado (work[0] = 1), sin megaevolucion
    {278, EF_ATK | EF_SPA, EC_HERO, 6144},          // Heroismo activo (work[0] = 1), sin megaevolucion
    // Objetos (abil = ITEM_KEY | objeto): EVENT_ATTACKER_POWER / EVENT_DEFENDER_GUARD de ovl167 y AssaultVest.cpp; solo cuenta el
    // objeto que el motor deja usar (sin Zoquete, Embargo ni Zona Magica)
    {ITEM_KEY | ITEM_CHOICE_BAND, EF_ATK, EC_ITEM, 6144},          // Cinta Elegida
    {ITEM_KEY | ITEM_CHOICE_SPECS, EF_SPA, EC_ITEM, 6144},         // Gafas Elegidas
    {ITEM_KEY | ITEM_ASSAULT_VEST, EF_SPD, EC_ITEM, 6144},         // Chaleco Asalto
    {ITEM_KEY | ITEM_EVIOLITE, EF_DEF | EF_SPD, EC_EVIOLITE, 6144},   // Mineral Evolutivo: si aun puede evolucionar
    {ITEM_KEY | ITEM_LIGHT_BALL, EF_ATK | EF_SPA, EC_SP25, 8192},     // Bola Luminosa: Pikachu
    {ITEM_KEY | ITEM_THICK_CLUB, EF_ATK, EC_SP104, 8192},             // Hueso Grueso: Cubone y Marowak
    {ITEM_KEY | ITEM_DEEP_SEA_TOOTH, EF_SPA, EC_SP366, 8192},         // Diente Marino: Clamperl
    {ITEM_KEY | ITEM_DEEP_SEA_SCALE, EF_SPD, EC_SP366, 8192},         // Escama Marina: Clamperl
    {ITEM_KEY | ITEM_METAL_POWDER, EF_DEF, EC_SP132, 8192},           // Metal en Polvo: Ditto sin transformar
    {ITEM_KEY | ITEM_SOUL_DEW, EF_SPA | EF_SPD, EC_SP380, 6144},      // Rocio Bondad: Latias y Latios
};
#define EFF_ROW_COUNT (sizeof(effRows) / sizeof(effRows[0]))
#define ABIL_VICTORY_STAR_ID 162

struct EffCtx
{
    BattleMon* mon;
    BattleEventItem* item;     // item de la habilidad (nullptr si no esta registrado)
    ServerFlow* sf;            // nullptr si el cliente no tiene servidor
    int weather;               // -1 = sin leer
    int terrain;
    u8 wx;                     // clima que cambia una defensa: 0 ninguno, 1 arena (D.ESP, Roca), 2 nieve (DEF, Hielo)
    u8 ruin;                   // bit k = Ruina k activa sobre este Pokemon (ATQ, DEF, A.ESP, D.ESP)
    u8 fg;                     // Don Floral: 1 = lo lleva el propio, 2 = un aliado
    u8 plus;                   // Mas/Menos activo
    bool nullified;            // habilidad anulada (Bilis o Gas Reactivo)
};

static BtlvCore* winCore = nullptr;

static ServerFlow* WinServerFlow()
{
    if (!winCore || !winCore->mainModule)
        return nullptr;
    BtlServerWk* sv = winCore->mainModule->server;
    if ((u32)sv < 0x02000000 || (u32)sv >= 0x02400000)
        return nullptr;
    ServerFlow* sf = sv->serverFlow;
    if ((u32)sf < 0x02000000 || (u32)sf >= 0x02400000 || sf->server != sv)
        return nullptr;
    return sf;
}

static u32 EffWeather(EffCtx* c)
{
    if (c->weather < 0)
        c->weather = c->sf ? (int)ServerEvent_GetWeather(c->sf) : (g_BattleField ? (int)g_BattleField->weather : 0);
    return (u32)c->weather;
}

static u32 EffTerrain(EffCtx* c)
{
    if (c->terrain < 0)
        c->terrain = c->sf ? (int)ServerEvent_GetTerrain(c->sf) : (g_BattleField ? (int)g_BattleField->terrain : 0);
    return (u32)c->terrain;
}

// Estadistica y multiplicador de una fila (las de Paleosintesis, Carga Cuark y General Supremo salen del work)
static void EffRowGet(EffCtx* c, const EffRow* r, u8* stats, u32* mult)
{
    *stats = r->stats;
    *mult = r->mult;
    if (r->cond == EC_PARADOX_SUN || r->cond == EC_PARADOX_ELEC)
    {
        u32 st = c->item ? c->item->work[0] : 0;
        *stats = (st >= 1 && st <= 5) ? (u8)(1u << (st - 1)) : 0;    // STATSTAGE_ATTACK..SPEED = bit 0..4
        *mult = st == 5 ? 6144 : 5324;
    }
    else if (r->cond == EC_OVERLORD)
        *mult = 4096 + (c->item ? c->item->work[0] : 0);
}

__attribute__((optimize("no-jump-tables"))) static bool EffRowActive(EffCtx* c, const EffRow* r)
{
    BattleMon* m = c->mon;
    u32 cond = r->cond;
    if (cond == EC_ALWAYS)
        return true;
    if (cond == EC_STATUS)
        return BattleMon_GetStatus(m) != 0;
    if (cond == EC_POISON)
        return BattleMon_CheckIfMoveCondition(m, CONDITION_POISON) != 0;
    if (cond == EC_BURN)
        return BattleMon_CheckIfMoveCondition(m, CONDITION_BURN) != 0;
    if (cond == EC_CONFUSED)
        return BattleMon_CheckIfMoveCondition(m, CONDITION_CONFUSION) != 0;
    if (cond == EC_HP_HALF)
    {
        u32 half = m->maxHP / 2;
        if (half == 0)
            half = 1;
        return m->currentHP <= half;
    }
    if (cond == EC_SUN)
        return EffWeather(c) == WEATHER_SUN;
    if (cond == EC_RAIN)
        return EffWeather(c) == WEATHER_RAIN;
    if (cond == EC_SAND)
        return EffWeather(c) == WEATHER_SANDSTORM;
    if (cond == EC_SNOW)
        return EffWeather(c) == WEATHER_HAIL;
    if (cond == EC_ELECTRIC)
        return EffTerrain(c) == TERRAIN_ELECTRIC;
    if (cond == EC_GRASSY)
        return EffTerrain(c) == TERRAIN_GRASSY;
    if (cond == EC_UNBURDEN)
        return c->item && c->item->work[0] == 1 && m->heldItem == 0;
    if (cond == EC_SLOWSTART)
        return c->item && c->item->work[3] != 0;
    if (cond == EC_PARADOX_SUN || cond == EC_PARADOX_ELEC)
    {
        if (!c->item || c->item->work[0] == 0)
            return false;
        if (c->item->work[1] == 1)
            return true;
        return cond == EC_PARADOX_SUN ? EffWeather(c) == WEATHER_SUN : EffTerrain(c) == TERRAIN_ELECTRIC;
    }
    if (cond == EC_OVERLORD)
        return c->item && c->item->work[0] != 0;
    if (cond == EC_BANK || cond == EC_HERO)
    {
        // x1,5 de Banco / Heroismo (EVENT_ATTACKER_POWER): activo con work[0] = 1 y sin megaevolucion (misma prueba del motor)
        if (!c->item || c->item->work[0] == 0)
            return false;
        u8 mega = CanMegaEvolve(m);
        return !(mega && mega == m->form);
    }
    if (cond >= EC_EVIOLITE)
    {
        if (cond == EC_EVIOLITE)
            return c->sf && CheckEvolution(c->sf, BattleMon_GetID(m));
        u32 sp = m->species;
        if (cond == EC_SP132)
            return sp == 132 && !BattleMon_TransformCheck(m);
        static const u16 spLo[] = {25, 104, 366, 0, 380};      // EC_SP25, SP104, SP366, SP132 (arriba), SP380
        u32 lo = spLo[cond - EC_SP25];
        return sp == lo || (sp == lo + 1 && (cond == EC_SP104 || cond == EC_SP380));
    }
    return true;       // EC_ITEM
}

extern "C" b32 AbilityCantBeNeutralized(u32 ability);
static void EffInit(EffCtx* c, BattleMon* mon)
{
    c->mon = mon;
    c->sf = WinServerFlow();
    c->weather = -1;
    c->terrain = -1;
    c->wx = 0;
    c->ruin = 0;
    c->fg = 0;
    c->plus = 0;
    u32 ab = mon->currentAbility ? mon->currentAbility : mon->ability;
    c->item = WinAbilItem(BattleMon_GetID(mon), ab);
    // Bilis (CONDITION_GASTROACID) o Gas Reactivo: sin item la habilidad no actua (si no hay Gas Reactivo se da por activa)
    c->nullified = BattleMon_CheckIfMoveCondition(mon, CONDITION_GASTROACID) || (!c->item && g_BattleField && g_BattleField->neutralizingGasMons > 0 && !AbilityCantBeNeutralized(ab));
}

// Ruinas: {efecto de campo, habilidad}; el indice es la estadistica que bajan (ATQ Tablillas, DEF Espada, A.ESP Vasija, D.ESP Abalorios)
static const u16 ruinDefs[4][2] = {{FLDEFF_TABLETS_OF_RUIN, ABIL_TABLETS_OF_RUIN}, {FLDEFF_SWORD_OF_RUIN, ABIL_SWORD_OF_RUIN},
                                   {FLDEFF_VESSEL_OF_RUIN, ABIL_VESSEL_OF_RUIN}, {FLDEFF_BEADS_OF_RUIN, ABIL_BEADS_OF_RUIN}};

// ratio[7] (base 4096) en el orden ATQ DEF A.ESP D.ESP VEL PREC EVA con las filas activas de la habilidad
static void EffCompute(EffCtx* c, u32 ab, u32* ratio)
{
    for (u32 i = 0; i < 7; ++i)
        ratio[i] = 4096;
    u32 hi = BattleMon_GetUsableItem(c->mon);
    for (u32 k = 0; k < EFF_ROW_COUNT; ++k)
        {
            const EffRow* r = &effRows[k];
            if (!(r->abil == ab && !c->nullified) && r->abil != (ITEM_KEY | hi))
                continue;
            if (!EffRowActive(c, r))
                continue;
            u8 stats;
            u32 mult;
            EffRowGet(c, r, &stats, &mult);
            for (u32 b = 0; b < 7; ++b)
                if (stats & (1u << b))
                    ratio[b] = (ratio[b] * mult + 2048) >> 12;
        }
    BattleMon* self = c->mon;
    // Clima: la tormenta de arena sube x1,5 la D.ESP de los tipo Roca y la nieve x1,5 la DEF de los tipo Hielo (regla de
    // ServerEvent_GetTargetDefenses, que pide un ataque: aqui va como regla en tabla, con los tipos actuales del
    // Pokemon). Con Cielo Despejado/Aire Libre ServerEvent_GetWeather ya devuelve sin clima.
    u32 wea = EffWeather(c);
    if (wea == WEATHER_SANDSTORM && BattleMon_HasType(self, TYPE_ROCK))
    {
        c->wx = 1;      // x1,5 sobre la estadistica ya con niveles y ANTES de los manejadores (no entra en ratio)
    }
    else if (wea == WEATHER_HAIL && BattleMon_HasType(self, TYPE_ICE))
    {
        c->wx = 2;
    }
    // Ruinas (RuinField.cpp): x0,75 a la estadistica de todos los Pokemon del campo salvo los que llevan esa habilidad
    u32 myab = self->currentAbility ? self->currentAbility : self->ability;
    if (g_BattleField)
        for (u32 k = 0; k < 4; ++k)
            if (g_BattleField->effectEnableFlags[ruinDefs[k][0]] && myab != ruinDefs[k][1])
            {
                ratio[k] = (ratio[k] * 3072 + 2048) >> 12;
                c->ruin |= (u8)(1u << k);
            }
    // Don Floral (vanilla, ovl167): con sol, ATQ y D.ESP x1,5 del que lo lleva (solo Cherrim, especie 421) y de sus aliados
    if (wea == WEATHER_SUN)
        for (u32 i = 0; i < winCount; ++i)
        {
            BattleMon* o = winMons[i];
            if (!winOwnFlag[i] || o->species != 421 || BattleMon_IsFainted(o))
                continue;
            u32 oab = o->currentAbility ? o->currentAbility : o->ability;
            if (oab != ABIL_FLOWER_GIFT || !WinAbilItem(BattleMon_GetID(o), oab))
                continue;
            ratio[0] = (ratio[0] * 6144 + 2048) >> 12;
            ratio[3] = (ratio[3] * 6144 + 2048) >> 12;
            c->fg = o == self ? 1 : 2;
        }
    // Mas / Menos (vanilla): A.ESP x1,5 si el Pokemon lleva una de las dos y un aliado lleva Mas o Menos
    if ((myab == ABIL_PLUS || myab == ABIL_MINUS) && WinAbilItem(BattleMon_GetID(self), myab))
        for (u32 i = 0; i < winCount; ++i)
        {
            BattleMon* o = winMons[i];
            if (o == self || !winOwnFlag[i] || BattleMon_IsFainted(o))
                continue;
            u32 oab = o->currentAbility ? o->currentAbility : o->ability;
            if ((oab == ABIL_PLUS || oab == ABIL_MINUS) && WinAbilItem(BattleMon_GetID(o), oab))
            {
                ratio[2] = (ratio[2] * 6144 + 2048) >> 12;
                c->plus = 1;
                break;
            }
        }
    // Tinovictoria tambien sube la precision de los aliados del campo
    for (u32 i = 0; i < winCount; ++i)
    {
        BattleMon* o = winMons[i];
        if (o == self || !winOwnFlag[i] || BattleMon_IsFainted(o))
            continue;
        u32 oab = o->currentAbility ? o->currentAbility : o->ability;
        if (oab == ABIL_VICTORY_STAR_ID && WinAbilItem(BattleMon_GetID(o), oab))
            ratio[5] = (ratio[5] * 4505 + 2048) >> 12;
    }
}

// Multiplicacion de punto fijo del motor (0x21bd364): redondea hacia abajo si el resto es <= 0.5
static u32 EffMulFx(u32 a, u32 b)
{
    u32 p = a * b;
    u32 r = p >> 12;
    if ((p & 0xfff) > 0x800)
        ++r;
    return r;
}

// VEL que usa el juego ahora, con la etapa de velocidad: el calculo real del motor sobre una copia del BattleMon.
// No empuja nada en la cola del servidor ni saca carteles (ver la entrega); sin servidor devuelve 0.
static BattleMon effCopy;
static u32 EffEngineSpeed(ServerFlow* sf, BattleMon* mon)
{
    if (!sf)
        return 0;
    sys_memcpy(mon, &effCopy, sizeof(BattleMon));
    return ServerEvent_CalculateSpeed(sf, &effCopy, 0);
}

// Estadistica con su nivel como la calcula el motor (BattleMon_GetValue -> 0x21bd138): estadistica * (2+n)/2 o
// 2/(2-n), division entera, truncada a 16 bits
static u32 EffStaged(u32 stat, int level)
{
    u32 num = level > 0 ? 2 + (u32)level : 2;
    u32 den = level < 0 ? 2 + (u32)(-level) : 2;
    return ((stat * num) & 0xffff) / den;
}

static u32 EffFmtMult(char* d, u32 m)
{
    u32 t = (m * 10 + 2048) >> 12;
    char* e = d;
    *e++ = 'X';
    e = WinUtoa(t / 10, e);
    if (t % 10)
    {
        *e++ = '.';
        *e++ = (char)('0' + t % 10);
    }
    *e = 0;
    return (u32)(e - d);
}

static char* EffAppendStats(char* d, u8 stats, u32 mult)
{
    bool first = true;
    for (u32 b = 0; b < 7; ++b)
        if (stats & (1u << b))
        {
            if (!first)
                d = WinCat(d, " Y ");
            d = WinCat(d, winStatNames[b]);
            first = false;
        }
    if (!mult)
        return d;               // sin multiplicador (el llamador lo anade)
    *d++ = ' ';
    d += EffFmtMult(d, mult);
    return d;
}

__attribute__((optimize("no-jump-tables"))) static const char* EffInactiveText(EffCtx* c, u32 cond)
{
    switch (cond)
    {
    case EC_STATUS: return "SIN ESTADO";
    case EC_POISON: return "NO ENVENENADO";
    case EC_BURN: return "NO QUEMADO";
    case EC_CONFUSED: return "NO CONFUSO";
    case EC_HP_HALF: return "PS ALTOS";
    case EC_SUN: case EC_PARADOX_SUN: return "SIN SOL";
    case EC_RAIN: return "SIN LLUVIA";
    case EC_SAND: return "SIN ARENA";
    case EC_SNOW: return "SIN NIEVE";
    case EC_ELECTRIC: case EC_PARADOX_ELEC: return "SIN CAMPO ELECTRICO";
    case EC_GRASSY: return "SIN CAMPO DE HIERBA";
    case EC_UNBURDEN: return c->mon->heldItem ? "CON OBJETO" : "NO HA PERDIDO OBJETO";
    case EC_SLOWSTART: return "TERMINADO";
    case EC_OVERLORD: return "SIN ALIADOS CAIDOS";
    }
    return "";
}

// Linea EFECTO de las habilidades de la tabla (solo propios y aliados). Devuelve el color o 0 si no es de la tabla.
// Texto: "NOMBRE: ATQ X2" en verde si actua, "NOMBRE: SIN LLUVIA" en gris si no; si no cabe, sin el nombre.
__attribute__((optimize("no-jump-tables"))) static u8 WinStatLine(EffCtx* c, u32 ab, const char* name, char* out)
{
    char fx[40];
    char* d = fx;
    fx[0] = 0;
    const EffRow* first = nullptr;
    bool anyActive = false;
    for (u32 k = 0; k < EFF_ROW_COUNT; ++k)
    {
        const EffRow* r = &effRows[k];
        if (r->abil != ab)
            continue;
        if (!first)
            first = r;
        if (!EffRowActive(c, r))
            continue;
        u8 stats;
        u32 mult;
        EffRowGet(c, r, &stats, &mult);
        if (!stats)
            continue;
        if (anyActive)
            d = WinCat(d, ", ");
        d = EffAppendStats(d, stats, mult);
        anyActive = true;
    }
    if (!first)
        return 0;
    if (anyActive && first->cond == EC_SLOWSTART && c->item)
    {
        u32 left = 5u > c->item->work[1] ? 5u - c->item->work[1] : 0;
        d = WinCat(d, ", ");
        d = WinUtoa(left, d);
        d = WinCat(d, left == 1 ? " TURNO" : " TURNOS");
    }
    const char* body = fx;
    if (!anyActive)
        body = EffInactiveText(c, first->cond);
    char* o = out;
    if (name && name[0] && TextWidth(name) + TextWidth(": ") + TextWidth(body) <= 186)
    {
        o = WinCat(o, name);
        o = WinCat(o, ": ");
    }
    WinCat(o, body);
    return anyActive ? W_UP : W_DIM;
}

// Rellena out con el texto de la linea y devuelve el color (0 = sin linea). Rival: solo estados ya publicos
// (los que el juego ya ha ensenado con cartel, mensaje o animacion); nunca "intacto/disponible/sin presa".
// sin tablas de saltos: el switch generaria __gnu_thumb1_case_*, que RPMTool no resuelve (valdria 0)
__attribute__((optimize("no-jump-tables"))) static u8 WinEffectLine(BattleMon* mon, bool own, FSFile* f, b32 isOpen, char* out, EffCtx* ctx, const char* abilName)
{
    out[0] = 0;
    if (!g_BattleField)
        return 0;
    u32 slot = BattleMon_GetID(mon);
    u32 ab = mon->currentAbility ? mon->currentAbility : mon->ability;
    BattleEventItem* it = WinAbilItem(slot, ab);
    u32 w0 = it ? it->work[0] : 0;
    u32 half = mon->maxHP / 2;
    if (half == 0)
        half = 1;

    // Anfitrion de Comandar: no tiene por que llevar la habilidad (Dondozo)
    if (BattleField_IsDondozoPaired(slot))
    {
        for (u32 i = 0; i < winCount; ++i)
        {
            u32 s2 = BattleMon_GetID(winMons[i]);
            if (s2 == slot)
                continue;
            u32 a2 = winMons[i]->currentAbility ? winMons[i]->currentAbility : winMons[i]->ability;
            BattleEventItem* c = a2 == ABIL_COMMANDER ? WinAbilItem(s2, a2) : nullptr;
            if (c && c->work[1] > 0 && c->work[0] == slot)
            {
                char nm[24];
                WinLoadText(f, isOpen, 90, winMons[i]->species, nm, sizeof(nm));
                WinCat(WinCat(out, "LLEVA A "), nm);
                return W_UP;
            }
        }
    }
    // habilidad anulada (Bilis, Gas Reactivo) e Ilusion activa (en la ficha propia se ven los datos reales)
    bool nul = ctx && ab && ctx->nullified;
    if (nul || (own && (mon->flags & 0x40)))
    {
        WinCat(out, nul ? "HABILIDAD ANULADA" : "ILUSION ACTIVA");
        return nul ? W_WARN : W_UP;
    }
    bool mega = false;
    if (ab == ABIL_SCHOOLING || ab == ABIL_ZERO_TO_HERO)
    {
        u8 m = CanMegaEvolve(mon);
        mega = m && m == mon->form;
    }
    switch (ab)
    {
    case ABIL_DISGUISE:
    {
        bool broken = BattleField_CheckSupersweetSyrupFlag(slot) != 0;
        if (!broken && !own) return 0;
        WinCat(out, broken ? "DISFRAZ ROTO" : "DISFRAZ INTACTO");
        return broken ? W_DIM : W_UP;
    }
    case ABIL_ICE_FACE:
    {
        bool broken = BattleField_CheckParadoxAbilityFlag(slot) != 0;
        if (!broken && !own) return 0;
        WinCat(out, broken ? "CARA DE HIELO ROTA" : "CARA DE HIELO INTACTA");
        return broken ? W_DIM : W_UP;
    }
    case ABIL_SHIELDS_DOWN:
    {
        bool fallen = it && it->work[0] != 0;
        if (own)
            fallen = fallen || mon->currentHP <= half;
        else if (!fallen)
            return 0;
        WinCat(out, fallen ? "ESCUDO CAIDO" : "ESCUDO ACTIVO: INMUNE A ESTADOS");
        return fallen ? W_DIM : W_UP;
    }
    case ABIL_POWER_CONSTRUCT:
    {
        bool used = BattleField_CheckIntrepidSwordFlag(slot) != 0;
        if (!used && !own) return 0;
        WinCat(out, used ? "CURA GASTADA" : "CURA DISPONIBLE");
        return used ? W_DIM : W_UP;
    }
    case ABIL_BATTLE_BOND:
    {
        bool used = BattleField_CheckBattleBondFlag(slot) != 0;
        if (!used && !own) return 0;
        WinCat(out, used ? "YA USADO" : "DISPONIBLE");
        return used ? W_DIM : W_UP;
    }
    case ABIL_EMBODY_ASPECT_TEAL:
    case ABIL_EMBODY_ASPECT_HEARTHFLAME:
    case ABIL_EMBODY_ASPECT_WELLSPRING:
    case ABIL_EMBODY_ASPECT_CORNERSTONE:
    {
        bool used = BattleField_CheckEmbodyAspectFlag(slot) != 0;
        if (!used && !own) return 0;
        WinCat(out, used ? "YA USADO" : "DISPONIBLE");
        return used ? W_DIM : W_UP;
    }
    case ABIL_SCHOOLING:
        if (mega)
        {
            if (!own) return 0;
            WinCat(out, "SIN EFECTO: MEGA");
            return W_DIM;
        }
        if (!it || (!own && !w0)) return 0;
        WinCat(out, w0 ? "BANCO FORMADO" : "BANCO DESHECHO");
        return w0 ? W_UP : W_DIM;
    case ABIL_ZERO_TO_HERO:
    {
        if (mega)
        {
            if (!own) return 0;
            WinCat(out, "SIN EFECTO: MEGA");
            return W_DIM;
        }
        bool active = it && w0 != 0;
        if (!active && !own) return 0;
        WinCat(out, active ? "HEROE ACTIVO" : "AUN NO SE HA RETIRADO");
        return active ? W_UP : W_WHITE;
    }
    case ABIL_STANCE_CHANGE:
        if (!it) return 0;
        if (it->work[4] == 2) { WinCat(out, "FORMA FILO"); return W_UP; }
        if (it->work[4] == 1 && own) { WinCat(out, "FORMA ESCUDO"); return W_UP; }
        return 0;
    case ABIL_COMMANDER:
        if (it && it->work[1] > 0 && it->work[0] < 24)
        {
            BattleMon* host = nullptr;
            for (u32 i = 0; i < winCount; ++i)
                if (BattleMon_GetID(winMons[i]) == it->work[0])
                    host = winMons[i];
            char nm[24];
            nm[0] = 0;
            if (host)
                WinLoadText(f, isOpen, 90, host->species, nm, sizeof(nm));
            WinCat(WinCat(out, "DENTRO DE "), nm);
            return W_UP;
        }
        return 0;
    case ABIL_HUNGER_SWITCH:
        if (!own || !it) return 0;
        WinCat(out, w0 ? "RUEDA AURAL: SINIESTRO" : "RUEDA AURAL: ELECTRICO");
        return W_UP;
    case ABIL_GULP_MISSILE:
        if (!own || !it) return 0;
        WinCat(out, w0 == 0 ? "SIN PRESA" : (w0 == 1 ? "PRESA: BAJA DEFENSA" : "PRESA: PARALIZA"));
        return w0 == 0 ? W_DIM : W_UP;
    }
    // grupo D: estados nuevos (PS al maximo, una vez por combate, clima, gas)
    if (ab == ABIL_NEUTRALIZING_GAS)
    {
        if (!it) return 0;
        WinCat(out, "ANULA LAS HABILIDADES DEL CAMPO");
        return W_UP;
    }
    if (own && ctx)
    {
        if (ab == ABIL_STURDY || ab == ABIL_MULTISCALE || ab == ABIL_SHADOW_SHIELD || ab == ABIL_TERA_SHELL || ab == ABIL_GALE_WINGS)
        {
            bool full = mon->currentHP >= mon->maxHP;
            WinCat(out, !full ? "PS NO AL MAXIMO"
                       : ab == ABIL_STURDY ? "AGUANTA UN GOLPE: PS AL MAXIMO"
                       : ab == ABIL_GALE_WINGS ? "PRIORIDAD +1: PS AL MAXIMO" : "DANO REDUCIDO: PS AL MAXIMO");
            return full ? W_UP : W_DIM;
        }
        if (ab == ABIL_INTREPID_SWORD || ab == ABIL_DAUNTLESS_SHIELD || ab == ABIL_SUPERSWEET_SYRUP)
        {
            bool used = ab == ABIL_INTREPID_SWORD ? BattleField_CheckIntrepidSwordFlag(slot) != 0
                      : ab == ABIL_DAUNTLESS_SHIELD ? BattleField_CheckDauntlessShieldFlag(slot) != 0
                      : BattleField_CheckSupersweetSyrupFlag(slot) != 0;
            WinCat(out, used ? "YA USADO" : "DISPONIBLE");
            return used ? W_DIM : W_UP;
        }
        u32 wea = EffWeather(ctx);
        if (ab == ABIL_LEAF_GUARD)
        {
            WinCat(out, wea == WEATHER_SUN ? "SOL: INMUNE A ESTADOS" : "SIN SOL");
            return wea == WEATHER_SUN ? W_UP : W_DIM;
        }
        if (ab == ABIL_RAIN_DISH || ab == ABIL_DRY_SKIN || ab == ABIL_HYDRATION)
        {
            if (wea == WEATHER_RAIN)
            {
                WinCat(out, ab == ABIL_HYDRATION ? (BattleMon_GetStatus(mon) ? "LLUVIA: CURARA EL ESTADO" : "LLUVIA: SIN ESTADO QUE CURAR")
                                                 : "LLUVIA: RECUPERA PS");
                return W_UP;
            }
            if (ab == ABIL_DRY_SKIN && wea == WEATHER_SUN)
            {
                WinCat(out, "SOL: PIERDE PS");
                return W_DOWN;
            }
            WinCat(out, ab == ABIL_DRY_SKIN ? "SIN LLUVIA NI SOL" : "SIN LLUVIA");
            return W_DIM;
        }
        if (ab == ABIL_ICE_BODY)
        {
            WinCat(out, wea == WEATHER_HAIL ? "NIEVE: RECUPERA PS" : "SIN NIEVE");
            return wea == WEATHER_HAIL ? W_UP : W_DIM;
        }
        if (ab == ABIL_POISON_HEAL)
        {
            bool poisoned = BattleMon_CheckIfMoveCondition(mon, CONDITION_POISON) != 0;
            WinCat(out, poisoned ? "ENVENENADO: RECUPERA PS" : "NO ENVENENADO");
            return poisoned ? W_UP : W_DIM;
        }
    }
    // habilidades de la tabla de estadisticas efectivas (solo propios y aliados)
    if (own && ctx)
        return WinStatLine(ctx, ab, abilName, out);
    return 0;
}

// --- Pagina CAMPO (streamers-serie-2#31, tanda 2): clima, campo y lados, solo lectura ---------------------------
// Datos (todos de lectura): g_BattleField (BattleFieldExt: clima y weatherTurns, terreno y terrainTurns, effectEnableFlags,
// conditionData y turnCount de cada efecto de campo, extremeWeatherMons) y g_SideManager (BattleEngine.cpp: por lado y
// efecto, count y turnCounter y condData con el maximo de turnos); quien puso el clima/campo (g_Panel*Setter, BattleEngine.cpp).
// Regla del rival: lo que dura un efecto del rival puede delatar un objeto oculto (Refleluz, rocas de clima, Prolongacampo),
// asi que cuando lo puso el rival se ensena el turno en curso del efecto ("TURNO 3") y no los que quedan.
extern u8 g_PanelWeatherSetter;
extern u8 g_PanelWeatherInit;
extern u8 g_PanelTerrainSetter;
struct PanelSideEff
{
    BattleEventItem* item;
    ConditionData cd;
    u32 turnCounter;
    u32 count;
};
extern PanelSideEff g_SideManager[2 * SIDE_EFFECT_AMOUNT];

static u32 fieldY;
static u32 fieldLines;
static u32 fieldHidden;

static const char* const fWeatherNames[6] = {"", "SOL", "LLUVIA", "NIEVE", "TORMENTA DE ARENA", "VIENTOS FUERTES"};
static const char* const fTerrainNames[5] = {"", "CAMPO ELECTRICO", "CAMPO DE HIERBA", "CAMPO DE NIEBLA", "CAMPO PSIQUICO"};
struct FieldRowDef
{
    u8 id;
    const char* name;
};
static const FieldRowDef fieldRows[] = {
    {FLDEFF_TRICK_ROOM, "ESPACIO RARO"}, {FLDEFF_GRAVITY, "GRAVEDAD"}, {FLDEFF_WONDER_ROOM, "ZONA EXTRANA"},
    {FLDEFF_MAGIC_ROOM, "ZONA MAGICA"}, {FLDEFF_WATER_SPORT, "HIDROCHORRO"}, {FLDEFF_MUD_SPORT, "CHAPOTEOLODO"}};
// Efectos de campo de habilidades (auras y ruinas): el nombre sale del banco de habilidades
static const u16 fieldAbilRows[6][2] = {{FLDEFF_DARK_AURA, ABIL_DARK_AURA}, {FLDEFF_FAIRY_AURA, ABIL_FAIRY_AURA},
                                        {FLDEFF_VESSEL_OF_RUIN, ABIL_VESSEL_OF_RUIN}, {FLDEFF_SWORD_OF_RUIN, ABIL_SWORD_OF_RUIN},
                                        {FLDEFF_TABLETS_OF_RUIN, ABIL_TABLETS_OF_RUIN}, {FLDEFF_BEADS_OF_RUIN, ABIL_BEADS_OF_RUIN}};
struct SideRowDef
{
    u8 eff;
    u8 kind;            // 0 turnos, 1 pantalla (el rival no enseña lo que queda), 2 trampa (capas)
    const char* name;
};
static const SideRowDef sideRowDefs[] = {
    {SIDEEFF_REFLECT, 1, "REFLEJO"}, {SIDEEFF_LIGHT_SCREEN, 1, "PANT. LUZ"}, {SIDEEFF_TAILWIND, 0, "VTO. AFIN"},
    {SIDEEFF_SPIKES, 2, "PUAS"}, {SIDEEFF_TOXIC_SPIKES, 2, "PUAS TOX."}, {SIDEEFF_STEALTH_ROCK, 2, "TRAMPA ROCAS"},
    {SIDEEFF_STICKY_WEB, 2, "RED VISCOSA"}, {SIDEEFF_SAFEGUARD, 0, "V. SAGRADO"}, {SIDEEFF_MIST, 0, "NEBLINA"},
    {SIDEEFF_LUCKY_CHANT, 0, "CONJURO"}, {SIDEEFF_WIDE_GUARD, 0, "VASTAGUARDIA"}, {SIDEEFF_QUICK_GUARD, 0, "ANTICIPO"},
    {SIDEEFF_RAINBOW, 0, "ARCOIRIS"}, {SIDEEFF_SEA_OF_FIRE, 0, "MAR DE LLAMAS"}, {SIDEEFF_SWAMP, 0, "PANTANO"}};
#define SIDE_ROW_COUNT (sizeof(sideRowDefs) / sizeof(sideRowDefs[0]))
#define FIELD_Y_LAST 155        // ultima fila que cabe (la leyenda va en y 166 y el pie en 176)

// Ficha de turnos a la derecha: "3 TURNOS" (quedan, verde) o "TURNO 3" (en curso, naranja) o texto suelto
static void FieldTurns(int xr, int y, u32 n, bool elapsed)
{
    char b[16];
    char* e;
    if (elapsed)
    {
        e = WinCat(b, "TURNO ");
        WinUtoa(n, e);
        fieldHidden = 1;
    }
    else
    {
        e = WinUtoa(n, b);
        WinCat(e, n == 1 ? " TURNO" : " TURNOS");
    }
    WinText(xr - (int)TextWidth(b), y, b, elapsed ? W_WARN : W_UP);
}

static bool FieldRivalSet(u8 setterPlus1, u32 ownId)
{
    if (!setterPlus1)
        return false;
    return ((u32)(setterPlus1 - 1) >= 12) != (ownId >= 12);
}

// Una fila de ancho completo. kind: 0 sin ficha, 1 quedan n, 2 turno en curso n, 3 sin limite, 4 anulado
static void FieldRow(const char* label, const char* name, u32 kind, u32 n)
{
    int y = (int)fieldY;
    if (y > FIELD_Y_LAST)
        return;
    WinFill(14, y, 228, 9, W_ROW);
    if (label)
        WinText(18, y + 1, label, W_DIM);
    WinText(66, y + 1, name, W_WHITE);
    if (kind == 1 || kind == 2)
        FieldTurns(240, y + 1, n, kind == 2);
    else if (kind == 3)
        WinText(240 - (int)TextWidth("SIN LIMITE"), y + 1, "SIN LIMITE", W_UP);
    else if (kind == 4)
        WinText(240 - (int)TextWidth("ANULADO"), y + 1, "ANULADO", W_DIM);
    fieldY += 9;
    ++fieldLines;
}

// Una columna de lado (propio o rival): efectos con sus turnos o capas
static void FieldSideCol(u32 side, bool rivalSide, int x0, int y0)
{
    int y = y0;
    u32 total = 0, shown = 0;
    for (u32 k = 0; k < SIDE_ROW_COUNT; ++k)
    {
        const SideRowDef* d = &sideRowDefs[k];
        const PanelSideEff* e = &g_SideManager[side * SIDE_EFFECT_AMOUNT + d->eff];
        if (!e->count)
            continue;
        ++total;
        if (y > FIELD_Y_LAST)
            continue;
        WinFill(x0, y, 114, 9, W_ROW);
        char nm[24];
        char* t = WinCat(nm, d->name);
        if (d->kind == 2 && e->count > 1)
        {
            t = WinCat(t, " X");
            WinUtoa(e->count, t);
        }
        WinText(x0 + 3, y + 1, nm, W_WHITE);
        u32 mx = Condition_GetTurnMax(e->cd);
        if (mx)
        {
            if (rivalSide && d->kind == 1)
                FieldTurns(x0 + 111, y + 1, e->turnCounter + 1, true);
            else
                FieldTurns(x0 + 111, y + 1, mx > e->turnCounter ? mx - e->turnCounter : 0, false);
        }
        ++shown;
        y += 9;
    }
    if (!total)
        WinText(x0 + 3, y + 1, "SIN EFECTOS", W_GREY);
    else if (shown < total)
        WinText(x0 + 3, y + 1, "...", W_DIM);
}

static void WinDrawField()
{
    u32 ownId = BattleMon_GetID(winMons[0]);
    FSFile f;
    finit(&f);
    b32 isOpen = romfs_fopen(&f, "a/0/0/2");
    WinSetPal(true, 0xff, 0xff, 100);
    WinPutPal();
    WinFill(0, 16, 256, 176, W_DARK);
    WinFill(6, 17, 244, 172, W_ACCENT);
    WinFill(7, 18, 242, 170, W_BODY);
    WinFill(7, 18, 242, 11, W_HEAD);
    WinText(12, 21, "CAMPO", W_WHITE);
    WinText(244 - (int)TextWidth("PUBLICO"), 21, "PUBLICO", W_ACCENT);

    fieldY = 32;
    fieldLines = 0;
    fieldHidden = 0;
    BattleFieldExt* bf = g_BattleField;
    if (bf)
    {
        // Clima (con quien lo sostiene si es permanente)
        u32 w = bf->weather;
        if (w && w < 6)
        {
            bool ext = bf->extremeWeatherMons && (w == WEATHER_SUN || w == WEATHER_RAIN || w == WEATHER_STRONGWINDS);
            const char* nm = fWeatherNames[w];
            if (ext && w == WEATHER_SUN)
                nm = "SOL INTENSO";
            else if (ext && w == WEATHER_RAIN)
                nm = "LLUVIA INTENSA";
            ServerFlow* sf = WinServerFlow();
            u32 kind = 1, n = bf->weatherTurns;
            if (sf && ServerEvent_GetWeather(sf) != w)
                kind = 4;
            else if (n == INFINITE_FIELD_TURNS)
                kind = 3;
            else if (FieldRivalSet(g_PanelWeatherSetter, ownId) && g_PanelWeatherInit >= n)
            {
                kind = 2;
                n = (u32)g_PanelWeatherInit - n + 1;
            }
            FieldRow("CLIMA", nm, kind, n);
            if (ext)
                for (u32 i = 0; i < winCount; ++i)
                {
                    u32 ab = winMons[i]->currentAbility ? winMons[i]->currentAbility : winMons[i]->ability;
                    if (ab == ABIL_DESOLATE_LAND || ab == ABIL_PRIMORDIAL_SEA || ab == ABIL_DELTA_STREAM)
                    {
                        char who[40];
                        char* e = WinCat(who, "SOSTENIDO POR ");
                        WinLoadText(&f, isOpen, 90, winMons[i]->species, e, 20);
                        FieldRow(nullptr, who, 0, 0);
                        break;
                    }
                }
        }
        // Terreno
        u32 t = bf->terrain;
        if (t >= 1 && t <= 4)
        {
            u32 kind = 1, n = 0;
            u32 tm = Condition_GetTurnMax(bf->conditionData[FLDEFF_TERRAIN]);
            u32 tc = bf->turnCount[FLDEFF_TERRAIN];
            if (bf->terrainTurns == INFINITE_FIELD_TURNS || !tm)
                kind = 3;
            else if (FieldRivalSet(g_PanelTerrainSetter, ownId))
            {
                kind = 2;
                n = tc + 1;
            }
            else
                n = tm > tc ? tm - tc : 0;
            FieldRow("TERRENO", fTerrainNames[t], kind, n);
        }
        // Resto del campo entero
        const char* label = "CAMPO";
        for (u32 k = 0; k < sizeof(fieldRows) / sizeof(fieldRows[0]); ++k)
        {
            u32 id = fieldRows[k].id;
            if (!bf->effectEnableFlags[id])
                continue;
            u32 tm = Condition_GetTurnMax(bf->conditionData[id]);
            u32 tc = bf->turnCount[id];
            FieldRow(label, fieldRows[k].name, tm ? 1 : 0, tm > tc ? tm - tc : 0);
            label = nullptr;
        }
        for (u32 k = 0; k < 6; ++k)
        {
            if (!bf->effectEnableFlags[fieldAbilRows[k][0]])
                continue;
            char nm[28];
            WinLoadText(&f, isOpen, 374, fieldAbilRows[k][1], nm, sizeof(nm));
            FieldRow(label, nm, 0, 0);
            label = nullptr;
        }
    }
    if (isOpen)
        romfs_fclose(&f);

    // Lados: TU LADO / LADO RIVAL
    u32 ownSide = ownId >= 12 ? 1 : 0;
    bool anySide = false;
    for (u32 i = 0; i < 2 * SIDE_EFFECT_AMOUNT; ++i)
        if (g_SideManager[i].count)
            anySide = true;
    if (anySide)
    {
        int y = (int)fieldY + (fieldLines ? 3 : 0);
        WinText(14, y, "TU LADO", W_ACCENT);
        WinText(134, y, "LADO RIVAL", W_ACCENT);
        WinFill(128, y, 1, FIELD_Y_LAST + 9 - y, W_GREY);
        FieldSideCol(ownSide, false, 14, y + 10);
        FieldSideCol(1 - ownSide, true, 132, y + 10);
    }
    else if (!fieldLines)
        WinText(128 - (int)TextWidth("SIN EFECTOS EN EL CAMPO") / 2, 90, "SIN EFECTOS EN EL CAMPO", W_DIM);
    if (fieldHidden)
        WinText(12, 166, "TURNO N: DURACION OCULTA DEL RIVAL", W_DIM);

    WinText(12, 176, "SELECT: CERRAR", W_DIM);
    WinText(170, 176, "L R: CAMBIAR", W_DIM);
}
// --- Linea LADO: pantallas del bando (streamers-serie-2#31) ------------------------------------------------
// Reflejo, Pantalla de Luz y Velo Aurora (= las dos a la vez, no se distinguen) NO cambian la estadistica: bajan el dano
// recibido (no en golpe critico). Factor del motor (EventAddSideReflect/LightScreen, ovl169 0x6898e54): x0,5 (2048/4096)
// en individual y rotacion; 2703/4096 (0xA8F) en dobles y triples (BtlSetup_GetBattleStyle). Se lee g_SideManager.
// Devuelve el texto en out; mask = bits de las filas afectadas (1 << 1 DEF, 1 << 3 D.ESP); turns/elapsed para la ficha de la derecha.
static bool WinScreens(BattleMon* mon, bool own, char* out, u32* mask, u32* turns, bool* elapsed)
{
    u32 side = BattleMon_GetID(mon) >= 12 ? 1 : 0;
    const PanelSideEff* rf = &g_SideManager[side * SIDE_EFFECT_AMOUNT + SIDEEFF_REFLECT];
    const PanelSideEff* ls = &g_SideManager[side * SIDE_EFFECT_AMOUNT + SIDEEFF_LIGHT_SCREEN];
    bool r = rf->count != 0, l = ls->count != 0;
    if (!r && !l)
        return false;
    u32 style = (winCore && winCore->mainModule) ? (u32)BtlSetup_GetBattleStyle(winCore->mainModule) : 0;
    bool multi = style == BTL_STYLE_DOUBLE || style == BTL_STYLE_TRIPLE;
    char* e;
    if (r && l)
        e = WinCat(out, "REFLEJO Y PANT. LUZ: DANO ");
    else if (r)
        e = WinCat(out, "REFLEJO: DANO FISICO ");
    else
        e = WinCat(out, "PANT. LUZ: DANO ESPECIAL ");
    WinCat(e, multi ? "X0.66" : "X0.5");
    *mask = (r ? 2u : 0u) | (l ? 8u : 0u);
    // turnos: solo si las dos pantallas coinciden (o hay una); en el rival, el turno en curso (la duracion delata Arcilla Luminosa)
    const PanelSideEff* a = r ? rf : ls;
    *turns = 0;
    *elapsed = false;
    if (!(r && l) || (rf->turnCounter == ls->turnCounter && Condition_GetTurnMax(rf->cd) == Condition_GetTurnMax(ls->cd)))
    {
        u32 mx = Condition_GetTurnMax(a->cd);
        if (mx)
        {
            *elapsed = !own;
            *turns = own ? (mx > a->turnCounter ? mx - a->turnCounter : 0) : a->turnCounter + 1;
        }
    }
    return true;
}

// --- Linea ATACA: pantallas del bando contrario (streamers-serie-2#31) --------------------------------------
// Las pantallas del bando CONTRARIO al del Pokemon mostrado bajan el dano que este hace (no en critico). Ninguna habilidad
// las salta salvo Allanamiento (ver abajo).
// mask = bits de las filas del atacante afectadas (1 << 0 ATQ, 1 << 2 A.ESP). Mismo factor que WinScreens.
static bool WinAttackScreens(BattleMon* mon, bool own, char* out, u32* mask)
{
    // Quemadura: el motor reduce a la mitad el DANO fisico del quemado (CalcDamage), salvo con Agallas; en el rival se
    // ensena siempre (su habilidad no se delata). Reflejo + quemadura: una sola linea
    bool burn = BattleMon_GetStatus(mon) == CONDITION_BURN && !(own && BattleMon_GetValue(mon, VALUE_EFFECTIVE_ABILITY) == ABIL_GUTS);
    // Allanamiento (151) atraviesa Reflejo/Pantalla de Luz (skip check de EventAddInfiltrator, ovl167 0x21c20ad): en la ficha propia
    // sobra la linea; en la del rival se deja para no delatar la habilidad
    u32 foe = BattleMon_GetID(mon) >= 12 ? 0 : 1;
    bool r = false, l = false;
    if (!(own && (mon->currentAbility ? mon->currentAbility : mon->ability) == 151))
    {
        r = g_SideManager[foe * SIDE_EFFECT_AMOUNT + SIDEEFF_REFLECT].count != 0;
        l = g_SideManager[foe * SIDE_EFFECT_AMOUNT + SIDEEFF_LIGHT_SCREEN].count != 0;
    }
    if (!r && !l && !burn)
        return false;
    u32 style = (winCore && winCore->mainModule) ? (u32)BtlSetup_GetBattleStyle(winCore->mainModule) : 0;
    bool multi = style == BTL_STYLE_DOUBLE || style == BTL_STYLE_TRIPLE;
    char* e;
    if (burn)
        e = WinCat(out, r ? "QUEMADO Y REFLEJO: FISICO " : "QUEMADO: FISICO ");
    else if (r && l)
        e = WinCat(out, "CONTRA PANTALLAS: DANO ");
    else if (r)
        e = WinCat(out, "CONTRA REFLEJO: DANO FISICO ");
    else
        e = WinCat(out, "CONTRA PANT. LUZ: DANO ESP. ");
    WinCat(e, !burn || !r ? (burn ? "X0.5" : multi ? "X0.66" : "X0.5") : (multi ? "X0.33" : "X0.25"));
    *mask = (burn || r ? 1u : 0u) | (l && !burn ? 4u : 0u);
    return true;
}

static void WinDrawPage()
{
    if (winSel >= winCount)
    {
        WinDrawField();
        return;
    }
    BattleMon* mon = winMons[winSel];
    bool own = winOwnFlag[winSel] != 0;
    PartyPkm* src = BattleMon_GetSrcData(mon);

    char name[24], abil[28], item[28], tn0[16], tn1[16];
    FSFile f;
    finit(&f);
    b32 isOpen = romfs_fopen(&f, "a/0/0/2");
    // Ilusion en un rival: la ficha enseña lo que el juego enseña arriba (especie, nivel y tipos del disfraz)
    PartyPkm* dis = (!own && (mon->flags & 0x40)) ? mon->disguiseSrc : nullptr;
    u32 spc = dis ? PokeParty_GetParam(dis, PF_Species, nullptr) : mon->species;
    u32 lvl = dis ? PokeParty_GetParam(dis, PF_Level, nullptr) : mon->level;
    u32 t0 = dis ? PokeParty_GetParam(dis, PF_Type1, nullptr) : mon->type[0];
    u32 t1 = dis ? PokeParty_GetParam(dis, PF_Type2, nullptr) : mon->type[1];
    WinLoadText(&f, isOpen, 90, spc, name, sizeof(name));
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
    EffCtx ctx;
    u32 ratio[7] = {4096, 4096, 4096, 4096, 4096, 4096, 4096};
    if (own)
    {
        EffInit(&ctx, mon);
        EffCompute(&ctx, mon->currentAbility ? mon->currentAbility : mon->ability, ratio);
    }
    char eff[64];
    u8 effCol = WinEffectLine(mon, own, &f, isOpen, eff, own ? &ctx : nullptr, abil);
    if (isOpen)
        romfs_fclose(&f);
    if (!name[0])
        WinUtoa(spc, name);   // sin texto: el numero de especie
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
    WinUtoa(lvl, buf + 2);
    WinText(x + 6, 21, buf, W_DIM);
    const char* side = own ? (winSel == 0 ? "TUYO" : "ALIADO") : "RIVAL";
    WinText(244 - (int)TextWidth(side), 21, side, W_ACCENT);

    // PS: barra (y numero solo en los propios)
    WinText(12, 33, "PS", W_WHITE);
    // el rival: 48 pasos de 2 px como la barra del juego (floor, minimo 1 con PS); los propios llevan el numero y 100 pasos
    int steps = own ? 100 : 48, pw = own ? 1 : 2;
    WinFill(28, 33, steps * pw, 6, W_GREY);
    int fill = mon->maxHP ? (int)((u32)mon->currentHP * steps / mon->maxHP) : 0;
    if (mon->currentHP && fill == 0)
        fill = 1;
    WinFill(28, 33, fill * pw, 6, W_HP);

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

    // Valor que el juego usa (sin niveles): estadistica del BattleMon (ya incluye Banco, Cambio Tactico...) por el
    // multiplicador de la habilidad; VEL la da el motor
    u32 effv[5] = {real[0], real[1], real[2], real[3], real[4]};
    bool modif[5] = {false, false, false, false, false};   // hay habilidad, clima o campo que toca la cifra
    if (own)
    {
        // Orden del motor (GetAttackPower / GetTargetDefenses): nivel sobre la estadistica, luego el clima de
        // arena/nieve (x1,5, redondeado aparte) y despues el producto de los manejadores (habilidades, Ruinas...)
        for (u32 k = 0; k < 4; ++k)
        {
            int lv = (int)stages[k] - 6;
            u32 v = EffStaged(real[k], lv);
            if ((ctx.wx == 1 && k == 3) || (ctx.wx == 2 && k == 1))
            {
                v = EffMulFx(v, 6144);
                modif[k] = true;
            }
            if (ratio[k] != 4096)
            {
                v = EffMulFx(v, ratio[k]);
                modif[k] = true;
            }
            effv[k] = v;
        }
        u32 sp = EffEngineSpeed(ctx.sf, mon);
        if (sp)
            effv[4] = sp;
        else
            effv[4] = EffMulFx(EffStaged(real[4], (int)stages[4] - 6), ratio[4]);
        modif[4] = ratio[4] != 4096 || effv[4] != EffStaged(real[4], (int)stages[4] - 6);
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
        if (src && !dis)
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

    char scrTxt[40];
    u32 scrMask = 0, scrTurns = 0;
    bool scrElapsed = false;
    bool scr = WinScreens(mon, own, scrTxt, &scrMask, &scrTurns, &scrElapsed);
    char atkTxt[40];
    u32 atkMask = 0;
    bool atk = WinAttackScreens(mon, own, atkTxt, &atkMask);

    for (int i = 0; i < 7; ++i)
    {
        int y = 74 + i * 10;
        int level = (int)stages[i] - 6;
        if (level > 6) level = 6;
        if (level < -6) level = -6;
        WinFill(14, y, 228, 9, W_ROW);
        WinText(18, y + 1, winStatNames[i], ((scrMask >> i) & 1) ? W_UP : (((atkMask >> i) & 1) ? W_STATUS : W_WHITE));
        if (own && i < 5)
        {
            char num[8];
            WinUtoa(effv[i], num);
            // ficha > valor final (con niveles); neutro si coinciden. Solo la ficha si no hay nivel ni modificador
            if (fic[i] != effv[i] || level != 0 || modif[i] || real[i] != fic[i])
            {
                char old[8];
                WinUtoa(fic[i], old);
                int vx = WinText(62, y + 1, old, W_DIM);
                vx = WinText(vx + 1, y + 1, ">", W_WHITE);
                WinText(vx + 1, y + 1, num, effv[i] > fic[i] ? W_UP : (effv[i] < fic[i] ? W_DOWN : W_WHITE));
            }
            else
                WinText(62, y + 1, num, W_WHITE);
        }
        else if (own && ratio[i] != 4096)
        {
            // PREC y EVA: 100 de base; PREC = lo que acierta, EVA = lo dificil que es acertarle
            u32 cur = i == 5 ? (100 * ratio[i] + 2048) >> 12 : (100 * 4096 + ratio[i] / 2) / ratio[i];
            char num[8];
            WinUtoa(cur, num);
            int vx = WinText(62, y + 1, "100", W_DIM);
            vx = WinText(vx + 1, y + 1, ">", W_WHITE);
            WinText(vx + 1, y + 1, num, cur > 100 ? W_UP : W_DOWN);
        }
        for (int k = 0; k < 6; ++k)
        {
            bool on = k < (level < 0 ? -level : level);
            u8 col = on ? (level > 0 ? W_UP : W_DOWN) : W_GREY;
            WinTri(118 + k * 8, y + 3, level >= 0, col);
        }
        char mult[8];
        u32 m = WinMultHundredths(level, i >= 5);
        char* e = WinUtoa(m / 100, mult + 1);
        mult[0] = 'x';
        *e++ = '.';
        *e++ = (char)('0' + (m / 10) % 10);
        if (m % 10)
            *e++ = (char)('0' + m % 10);
        *e = 0;
        WinText(242 - (int)TextWidth(mult), y + 1, mult, level > 0 ? W_UP : (level < 0 ? W_DOWN : W_DIM));
    }

    // hasta tres lineas (y 147, 155, 163; la cuarta pisaria el pie). Prioridad: EFECTO (habilidad), LADO (pantallas), ATACA (pantallas contrarias), CLIMA,
    // y despues Don Floral, Mas/Menos y Ruinas: si coinciden mas de tres, las ultimas se caen
    const char* nLab[3];
    char nTxt[3][40];
    u8 nCol[3];
    u32 nTurn[3] = {0, 0, 0};
    bool nEl[3] = {false, false, false};
    u32 nn = 0;
    if (effCol && eff[0])
    {
        nLab[nn] = "EFECTO";
        WinCat(nTxt[nn], eff);
        nCol[nn++] = effCol;
    }
    if (scr && nn < 3)
    {
        nLab[nn] = "LADO";
        WinCat(nTxt[nn], scrTxt);
        nTurn[nn] = scrTurns;
        nEl[nn] = scrElapsed;
        nCol[nn++] = own ? W_UP : W_DOWN;
    }
    if (atk && nn < 3)
    {
        nLab[nn] = "ATACA";
        WinCat(nTxt[nn], atkTxt);
        nCol[nn++] = W_STATUS;
    }
    if (own && ctx.wx && nn < 3)
    {
        nLab[nn] = "CLIMA";
        WinCat(nTxt[nn], ctx.wx == 1 ? "ARENA Y TIPO ROCA: D.ESP X1.5" : "NIEVE Y TIPO HIELO: DEF X1.5");
        nCol[nn++] = W_UP;
    }
    if (own && ctx.fg && nn < 3)
    {
        nLab[nn] = ctx.fg == 1 ? "EFECTO" : "ALIADO";
        WinCat(nTxt[nn], "DON FLORAL: ATQ Y D.ESP X1.5");
        nCol[nn++] = W_UP;
    }
    if (own && ctx.plus && nn < 3)
    {
        nLab[nn] = "EFECTO";
        WinCat(nTxt[nn], "MAS/MENOS: A.ESP X1.5");
        nCol[nn++] = W_UP;
    }
    if (own && ctx.ruin && nn < 3)
    {
        nLab[nn] = "RUINAS";
        WinCat(EffAppendStats(nTxt[nn], ctx.ruin, 0), " X0.75");
        nCol[nn++] = W_DOWN;
    }
    for (u32 i = 0; i < nn; ++i)
    {
        int ly = 147 + (int)i * 8;
        WinText(12, ly, nLab[i], W_DIM);
        int ex = WinText(56, ly, nTxt[i], nCol[i]);
        if (nTurn[i])
        {
            // turnos a la derecha solo si caben
            char tb[16];
            char* te;
            if (nEl[i])
            {
                te = WinCat(tb, "TURNO ");
                WinUtoa(nTurn[i], te);
            }
            else
            {
                te = WinUtoa(nTurn[i], tb);
                WinCat(te, nTurn[i] == 1 ? " TURNO" : " TURNOS");
            }
            int tw = (int)TextWidth(tb);
            if (ex + 6 + tw <= 244)
                WinText(244 - tw, ly, tb, nEl[i] ? W_WARN : W_UP);
        }
    }

    WinText(12, 176, "SELECT: CERRAR", W_DIM);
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

// La VRAM que escribe la ventana (teselas, mapa) y la paleta 14 estan "libres" si nadie las usa: BG3 apagado y
// ningun BG visible del motor B (BG0-2, de texto) las referencia. Se mira el mapa de cada BG visible: su bloque de
// mapa, el rango de cada tesela que nombra y su numero de paleta. Lo que haya debajo son restos de pantallas
// anteriores (mochila, C-Gear...) que no se ven ni se volveran a leer sin cargarse de nuevo: se pisan.
#define ENGB_BG0CNT 0x04001008
static inline b32 WinOverlap(u32 a, u32 n, u32 b, u32 m)
{
    return a < b + m && b < a + n;
}

static b32 WinTouchesZones(u32 a, u32 n)
{
    return WinOverlap(a, n, WIN_TILE_OFF, 512 * 32) || WinOverlap(a, n, WIN_TILES2_OFF, WIN_TILES2_N * 32) ||
           WinOverlap(a, n, WIN_MAP_OFF, 24 * 32 * 2);
}

// Comprueba las entradas [from, to) del mapa del BG b (y, si from == 0, el DISPCNT, el modo y el bloque del mapa).
// Devuelve 1 si algo cae en las zonas de la ventana o en la paleta 14.
static u32 WinScanRange(u32 dispcnt, u32 b, u32 from, u32 to)
{
    if (dispcnt & ((1u << 30) | (1u << 11)))
        return 1;                       // paletas extendidas de BG o BG3 ya encendido
    if (!(dispcnt & (0x100u << b)))
        return 0;
    u32 mode = dispcnt & 7;
    if (b == 2 && mode != 0 && mode != 1 && mode != 3)
        return 1;                       // BG2 visible que no es de texto: no se sabe leer
    u32 cnt = *(volatile u16*)(ENGB_BG0CNT + b * 2);
    u32 cb = ((cnt >> 2) & 15) * 0x4000, sb = ((cnt >> 8) & 31) * 0x800;
    u32 tsz = (cnt & 0x80) ? 64 : 32;
    u32 sizeBits = cnt >> 14;
    u32 n = (sizeBits == 0 ? 1 : (sizeBits == 3 ? 4 : 2)) * 1024;
    if (from == 0 && WinTouchesZones(sb, n * 2))
        return 1;
    if (to > n)
        to = n;
    volatile u16* map = (volatile u16*)(WIN_BGVRAM + sb);
    for (u32 i = from; i < to && sb + i * 2 < 0x20000; ++i)
    {
        u32 e = map[i];
        if (tsz == 32 && (e >> 12) == WIN_PALNUM)
            return 1;
        if (WinTouchesZones(cb + (e & 0x3ff) * tsz, tsz))
            return 1;
    }
    return 0;
}

// Comprobacion completa (solo al pulsar SELECT): 1 = zona libre
static b32 WinZonesUnused(u32 dispcnt)
{
    for (u32 b = 0; b < 3; ++b)
        if (WinScanRange(dispcnt, b, 0, 4096))
            return 0;
    return 1;
}

// Un trozo de la comprobacion, cada fotograma del menu; al acabar la pasada actualiza winBad
static void WinScanStep()
{
    u32 k = winScanK;
    if (WinScanRange(*(volatile u32*)ENGB_DISPCNT, k >> 12, k & 4095, (k & 4095) + WIN_SLICE))
        winScanBad = 1;
    k += WIN_SLICE;
    if (k >= WIN_PASS_END)
    {
        k = 0;
        if (!winScanBad)
            winBad = 0;
        else if (winBad < 255)
            ++winBad;
        winScanBad = 0;
    }
    winScanK = (u16)k;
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

// Algun Pokemon del campo con algun nivel de estadistica distinto de cero (solo lee los BattleMon; sin
// comparar con la ficha: eso se ve dentro de la ventana).
static bool LevelsChanged(BtlvCore* core)
{
    if (!core->activeMon || !core->pokeCon || !core->mainModule)
        return false;
    WinBuildList(core);
    for (u32 i = 0; i < winCount; ++i)
    {
        const StatStageParam* st = &winMons[i]->statStageParam;
        if (st->AttackStage != 6 || st->DefenseStage != 6 || st->SpAttackStage != 6 || st->SpDefenseStage != 6 ||
            st->SpeedStage != 6 || st->AccuracyStage != 6 || st->EvasionStage != 6)
            return true;
    }
    return false;
}

static void WinOpen(BtlvCore* core)
{
    if (!core->activeMon || !core->pokeCon || !core->mainModule)
        return;
    u32 dispcnt = *(volatile u32*)ENGB_DISPCNT;
    if (dispcnt & (1u << 30))
        return;                       // paletas extendidas de BG: no es el modo que usa el juego
    if (!WinZonesUnused(dispcnt))
        return;                       // algun BG visible usa esa VRAM o la paleta 14: no se abre
    {
        // la tesela 0 (filas del reloj, transparentes) no se escribe despues: que no tenga restos
        volatile u32* t0 = (volatile u32*)(WIN_BGVRAM + WIN_TILE_OFF);
        for (u32 i = 0; i < 8; ++i)
            t0[i] = 0;
    }
    WinBuildList(core);
    PanelClear();                     // fuera el aviso mientras dure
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
    winCore = core;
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
    t = (volatile u32*)(WIN_BGVRAM + WIN_TILES2_OFF);
    for (u32 i = 0; i < WIN_TILES2_N * 8; ++i)
        t[i] = 0;
    volatile u16* p = (volatile u16*)(ENGB_BGPAL + WIN_PALNUM * 32);
    for (u32 i = 0; i < 16; ++i)
        p[i] = winSavedPal[i];
    winScanK = 0;
    winScanBad = 0;
    winBad = 0;
    winPend = 0;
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
    if (keys & (KEY_L | KEY_R))
    {
        u32 pages = (u32)winCount + 1;     // los Pokemon del campo y despues CAMPO
        if (keys & KEY_R)
            winSel = (u8)(((u32)winSel + 1) % pages);
        else
            winSel = (u8)(((u32)winSel + pages - 1) % pages);
        WinDrawPage();
    }
}

extern "C" void StatPanelHide()
{
    winScanK = 0;
    winScanBad = 0;
    winBad = 0;
    winPend = 0;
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
        // Aviso estable: se pinta una vez y solo se quita si la zona esta en uso de forma continua (3 pasadas seguidas);
        // una zona que se libera y se ocupa a ratos NO lo hace parpadear. El coste por fotograma es pequeno y constante.
        WinScanStep();
        // SELECT abre en cualquier fotograma: si la zona esta en uso justo ahora, reintenta en los fotogramas 3, 6, 10, 15, 21...
        // (hasta 60); cada intento es una comprobacion completa (~un fotograma largo), por eso no se hace cada fotograma
        bool want = (GCTX_HIDGetPressedKeys() & KEY_SELECT) != 0;
        if (winPend)
        {
            if (++winPend > WIN_PEND_MAX)
                winPend = 0;
            else if (winPend == winPendAt)
            {
                want = true;
                winPendAt += ++winPendStep;
            }
        }
        if (want)
        {
            WinOpen(btlCore);             // si la zona esta en uso no hace nada
            if (winOpen)
            {
                winPend = 0;
                return result;
            }
            if (!winPend)
            {
                winPend = 1;
                winPendAt = 3;
                winPendStep = 2;
            }
        }
        if (winBad >= WIN_HIDE_PASSES)
            PanelClear();
        else
            PanelUpdate(btlCore);
    }
    return result;
}
