// d3d9.dll propio para el BFME1 (32 bits). Carga el d3d9 real de SysWOW64 y engancha la tabla
// virtual del dispositivo. Fase 1: diagnostico (anota quien dibuja y con que transformaciones).
// Se activa poniendolo en la carpeta del juego; se deshace borrandolo.
#include <windows.h>
#include <d3d9.h>
#include <intrin.h>
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <share.h>

static HMODULE g_real;
static float g_uiK = 1.0f;  // ver InstallUiFix
static float g_hudK = 1.0f; // proporcion de la interfaz en partida ([menus] hud_aspecto)
static float g_sxFactor = 1.0f; // ver h_CreateDevice y InstallSxRecalc (juegos.inc)
static bool g_uiFix;
static float g_fontFactor = 1.0f;  // sin uso (la letra sigue a la escala global)
static int AnchoPantalla();
static float EscalaX();
static D3DMATRIX g_world;
static bool g_worldPixel;
static int g_logFranjas;  // [diag] franjas=N: anota las primeras N decisiones
static FILE* g_log;
static DWORD g_frame;
static DWORD g_logFrom = 0xFFFFFFFF, g_logTo = 0;
static DWORD g_fvf;
static void* g_vdecl;
static void* g_vs;

// Donde va la interfaz 4:3 dentro de la pantalla ancha: en los menus al centro; en la partida (hay una camara 3D
// que no es la del fondo del menu) pegada a la izquierda, para que el palantir quede en la esquina. [menus] hud=izquierda|centro
#include <vector>
#include <algorithm>
static DWORD g_tJuego3D, g_tMenu3D;
// proyeccion del fondo 3D del menu que el juego pidio (sin achicar) y si es la activa: el fundido a blanco del BFME2
// es un cuadro -1..1 dibujado con esa proyeccion, y con la achicada quedaba en 4:3
static D3DMATRIX g_proyMenuOrig; static bool g_proyMenuActiva;
static int g_hud = 2;  // 0 centro, 1 izquierda, 2 completo (como el juego original: estirado a todo el ancho)
static bool g_diagProy, g_diagLogica, g_diagFps;
// Modo de la logica del juego (BFME1 2.22): TheGameLogic = *(0x12F0898), m_gameMode en +0x10C
// (como en el SAGE: 0 un jugador, 1 LAN, 2 escaramuza, 3 repeticion, 4 menu/"shell", 5 internet). El fondo animado
// del menu es un mapa 3D con la misma camara que una batalla, asi que hace falta el modo para distinguirlos.
static bool g_esBfme1;
static uintptr_t g_logica2;  // TheGameLogic (modo en +0x110): Rey Brujo 2.02 y Age of the Ring DE412C, BFME2 1.06 DFE78C
static bool g_modoUi;        // solo Age of the Ring usa el modo para saber si esta en el menu; BFME2 y Rey Brujo siguen con g_tMenu3D
static int ModoJuego() {
    if (!g_esBfme1 && !g_logica2) return -1;
    __try {
        if (g_logica2) { uintptr_t g = *(uintptr_t*)g_logica2; return g ? *(int*)(g + 0x110) : -1; }
        uintptr_t gl = *(uintptr_t*)0x12F0898;
        return gl ? *(int*)(gl + 0x10C) : -1;
    } __except (1) { return -1; }
}
// Cuadro de la logica (+0x40): vuelve a 0 al cargar un mapa y avanza recien cuando arranca la partida
static uint32_t CuadroLogica() {
    __try { uintptr_t g = g_logica2 ? *(uintptr_t*)g_logica2 : 0; return g ? *(uint32_t*)(g + 0x40) : 0; } __except (1) { return 0; }
}
static LONG g_menu3DLlamadas;
// borde derecho (en la pelicula) de la zona del HUD de abajo a la izquierda: BFME1 340 (nodos de Poderes), BFME2 560
// (retratos de heroes con k=1), RotWK 350 (con k=4/3 la ventana de ayuda de construccion empieza en ~375)
static float g_hudMaxX = 340.0f;
static float g_mousePx, g_mouseMx;  // puntero: x en pixeles de pantalla y x en la pelicula que se le paso al juego
static bool g_mouseEnHud, g_mouseEnDer;
static bool g_diagAyuda;  // [diag] ayuda=si
// rectangulo (origenes de las formas, en la pelicula) de la ventana de ayuda en este cuadro y en el anterior
static float g_tipAccMinX = 1e9f, g_tipAccMaxX = -1e9f, g_tipAccMinY = 1e9f, g_tipAccMaxY = -1e9f;
static float g_tipRefMinX = 1e9f, g_tipRefMaxX = -1e9f, g_tipRefMinY = 1e9f, g_tipRefMaxY = -1e9f;
// Medida real de la ventana de ayuda: mientras se dibujan sus formas (g_tipDraw), los vertices (ya en pixeles) se
// juntan en g_tipB*Acc, pasados a coordenadas de pelicula sin el traslado aplicado (g_tipOff, g_tipDy, g_tipSx2, g_tipSy).
static bool g_tipDraw;
static float g_tipOff, g_tipDy, g_tipSx2 = 1.0f, g_tipSy = 1.0f;
static float g_tipBAccX0 = 1e9f, g_tipBAccX1 = -1e9f, g_tipBAccY0 = 1e9f, g_tipBAccY1 = -1e9f;
static float g_tipBX0 = 1e9f, g_tipBX1 = -1e9f, g_tipBY0 = 1e9f, g_tipBY1 = -1e9f;
static void TipMedir(float x0, float x1, float y0, float y1) {
    if (!g_tipDraw || g_tipSx2 <= 0.0f || g_tipSy <= 0.0f) return;
    float a0 = (x0 - g_tipOff) / g_tipSx2, a1 = (x1 - g_tipOff) / g_tipSx2;
    float b0 = (y0 - g_tipDy) / g_tipSy, b1 = (y1 - g_tipDy) / g_tipSy;
    if (a0 < g_tipBAccX0) g_tipBAccX0 = a0; if (a1 > g_tipBAccX1) g_tipBAccX1 = a1;
    if (b0 < g_tipBAccY0) g_tipBAccY0 = b0; if (b1 > g_tipBAccY1) g_tipBAccY1 = b1;
}
static bool g_diagEstudio;
static struct { short x, y; float a, d; } g_estudio[120];
static int g_estudioN;
static void EstudioForma(float mx, float my, float a, float d) {
    short x = (short)lroundf(mx), y = (short)lroundf(my);
    for (int i = 0; i < g_estudioN; i++) if (g_estudio[i].x == x && g_estudio[i].y == y) return;
    if (g_estudioN < 120) { g_estudio[g_estudioN].x = x; g_estudio[g_estudioN].y = y; g_estudio[g_estudioN].a = a; g_estudio[g_estudioN].d = d; g_estudioN++; }
}
static bool EnPartida();
static int ModoJuego();
static void Log(const char* fmt, ...);
static void EstudioCuadro() {
    if (!g_diagEstudio) return;
    static DWORD t0;
    DWORD t = GetTickCount();
    static int lineas;  // como mucho ~10 minutos, para no llenar el disco
    if (t - t0 >= 500 && lineas < 1200 && EnPartida()) {
        t0 = t; lineas++;
        POINT pt; GetCursorPos(&pt);
        Log("estudio t=%lu modo=%d partida=%d 3d=%lu ms cursor=%ld,%ld formas=%d:", t, ModoJuego(), EnPartida() ? 1 : 0,
            g_tJuego3D ? t - g_tJuego3D : 0, pt.x, pt.y, g_estudioN);
        for (int i = 0; i < g_estudioN; i++) Log(" %d,%d(%.2f)", g_estudio[i].x, g_estudio[i].y, g_estudio[i].a);
        Log("\n");
    }
    g_estudioN = 0;
}
#include "bfme1_partida.inc"
#include "bfme1_costados.inc"
#include "bfme1_suelo.inc"
// Age of the Ring: con una ventana abierta en la partida (Poderes, pausa...) hay muchas formas en el centro de la pelicula,
// y algunas caen donde iria el cartel de ayuda (x 512): se cuentan por cuadro y, si hay varias, el cartel no se mueve.
// Orden de dibujo (registro del 07/12): primero el HUD, despues las formas fijas 256,0 276,27 276,113 y recien ahi las ventanas y
// los carteles. Asi el HUD queda en su lugar con una ventana abierta, y las ventanas nunca se toman como HUD.
static bool g_pasoHud;
// Despues de las ventanas siempre vienen 512,50 y 515,72 (entre las dos, el aviso de arriba de la mision si lo hay: 517,42...).
// Lo que sigue es el resto del aviso y el cartel con el nombre de lo que hay bajo el mouse: nada de eso es una ventana.
static bool g_paso50, g_pasoAviso, g_pasoNombre, g_nombreVisto;
static float g_nombreOff;
static int g_centroN, g_centroAntes;
static bool VentanaMod() { return g_modoUi && g_centroAntes >= 6; }
static DWORD g_tModal;
static bool MenuEnPartida();
static void TipNuevoCuadro() {
    if (g_modoUi) {
        static bool antes;
        g_centroAntes = g_centroN; g_centroN = 0; g_pasoHud = g_paso50 = g_pasoAviso = g_pasoNombre = g_nombreVisto = false;
        // costados oscuros con una ventana abierta (Poderes...), como en el BFME1 pero parejos: ver CostadosDibujar
        DWORD t = GetTickCount();
        float paso = (t - g_cosT) / 180.0f; g_cosT = t;
        g_cosVisto = g_costadosOn && VentanaMod() && EnPartida();
        g_cosAlfa = !g_cosVisto ? 0.0f : g_cosAlfa + paso > 1.0f ? 1.0f : g_cosAlfa + paso;
        if (g_cosVisto) CostadosLimites(&g_cosX0, &g_cosX1);
        g_cosHubo = false;
        if (VentanaMod() != antes) { antes = !antes; Log("ui: ventana de la partida %s (%d formas en el centro)\n", antes ? "abierta" : "cerrada", g_centroAntes); }
    }
    if (!g_esBfme1 && !g_modoUi) {  // BFME2 y Rey Brujo: pausa y otras ventanas de pantalla completa
        static bool antes;
        DWORD t = GetTickCount();
        float paso = (t - g_cosT) / 180.0f; g_cosT = t;
        // Poderes no dibuja una forma de pantalla entera: se reconoce por la cantidad de formas en el centro (la partida sola tiene 0 a 2)
        g_centroAntes = g_centroN; g_centroN = 0;
        if (g_centroAntes >= 15 && g_logica2 && EnPartida() && CuadroLogica() >= 2) g_tModal = t;
        g_cosVisto = g_costadosOn && g_logica2 && EnPartida() && CuadroLogica() >= 2 && MenuEnPartida();
        g_cosAlfa = !g_cosVisto ? 0.0f : g_cosAlfa + paso > 1.0f ? 1.0f : g_cosAlfa + paso;
        if (g_cosVisto) CostadosLimites(&g_cosX0, &g_cosX1);
        g_cosHubo = g_centroAntes >= 15;
        static int nl;
        if ((g_cosVisto != 0) != antes) { antes = !antes; if (nl++ < 60) Log("ui: ventana de pantalla completa en la partida: %s (%d formas en el centro)\n", antes ? "abierta" : "cerrada", g_centroAntes); }
    }
    EstudioCuadro();
    CartelB1Cuadro();
    VentanaB1Cuadro();
    if (g_esBfme1) CostadosCuadro(g_costadosOn && !g_vb1Carga && EnPartida());
    if (g_tipBAccX1 > g_tipBAccX0) { g_tipBX0 = g_tipBAccX0; g_tipBX1 = g_tipBAccX1; g_tipBY0 = g_tipBAccY0; g_tipBY1 = g_tipBAccY1; }
    g_tipBAccX0 = g_tipBAccY0 = 1e9f; g_tipBAccX1 = g_tipBAccY1 = -1e9f;
    g_tipDraw = false;
    if (g_tipAccMaxX < g_tipAccMinX) { g_tipRefMinX = g_tipRefMinY = 1e9f; g_tipRefMaxX = g_tipRefMaxY = -1e9f; return; }  // sin ayuda este cuadro
    g_tipRefMinX = g_tipAccMinX; g_tipRefMaxX = g_tipAccMaxX; g_tipRefMinY = g_tipAccMinY; g_tipRefMaxY = g_tipAccMaxY;
    g_tipAccMinX = g_tipAccMinY = 1e9f; g_tipAccMaxX = g_tipAccMaxY = -1e9f;
}  // el puntero esta sobre el HUD de la izquierda / la columna derecha (h_AptMouse)
static bool EnPartida() {
    DWORD t = GetTickCount();
    if (!(g_tJuego3D && t - g_tJuego3D < 500)) return false;
    // BFME2/RotWK: el fondo 3D del menu se arma una vez al cargar el menu (h_ToScreen); desde ahi es menu hasta que
    // haya una carga (un cuadro de mas de 1.5 s, ver h_EndScene), que es cuando arranca la partida.
    if (!g_esBfme1 && !g_modoUi && g_tMenu3D) return false;
    if (g_modoUi && CuadroLogica() < 2) return false;  // pantalla de carga: sus piezas no son HUD ni carteles
    int m = g_esBfme1 || g_logica2 ? ModoJuego() : -1;
    return m < 0 || (m != 4 && m <= 5);
}
// Menus de pantalla completa en partida (Poderes, pausa, objetivos...): mientras se dibuja una forma que cubre toda
// la pelicula, la interfaz va centrada aunque el HUD este a la izquierda (si no, el menu queda pegado a la izquierda).
static bool MenuEnPartida() { return g_tModal && GetTickCount() - g_tModal < (g_esBfme1 || g_modoUi ? 250u : 100u); }
static float Ancla() { return 0.5f; }  // menus y todo lo que no es HUD: centrado
static void CostadosLimites(float* x0, float* x1) {
    float w = 1024.0f * EscalaX();
    *x0 = ((float)AnchoPantalla() - w) * Ancla(); *x1 = *x0 + w;
}
static float AnclaHud() { return g_hud == 1 ? 0.0f : 0.5f; }
// HUD de la partida = formas en el cuarto de abajo a la izquierda de la pelicula 1024x768, en partida y sin un menu
// de pantalla completa abierto
// Columna de construccion/poderes del BFME2/RotWK pegada al borde derecho de la pelicula: va contra el borde derecho.
static bool EsHudDerecha(float mx, float my) {
    return g_hud == 1 && !g_esBfme1 && EnPartida() && (g_modoUi || !MenuEnPartida()) && mx > 900.0f && my < 700.0f;
}
static bool EsHud(float mx, float my) {
    // minimapa + anillo de botones: x < ~320, y > ~517 (los nodos de Poderes empiezan en y ~460)
    // BFME2/RotWK: los retratos de heroes junto al minimapa llegan a x ~430
    // Age of the Ring: la fila de retratos de heroes sigue hacia la derecha (281,700, 375,700...), toda a la izquierda de la pantalla
    if (g_modoUi && g_hud == 1 && mx >= g_hudMaxX && mx < 900.0f && my > 680.0f) return EnPartida();
    // La fila de retratos de heroes sigue hacia la derecha (Santiago, 08/12: Grima quedaba en el medio de la pantalla). El cartel de ayuda llega a y 682.
    if (!g_modoUi && g_hud == 1 && mx >= g_hudMaxX && mx < 900.0f && my > 685.0f) return EnPartida() && !MenuEnPartida() && (g_esBfme1 || CuadroLogica() >= 2);
    // Age of the Ring: columna de iconos (camaras de cine) contra el borde izquierdo de la pelicula, arriba del minimapa
    if (g_modoUi && g_hud == 1 && mx > -40.0f && mx < 60.0f && my > 200.0f && my <= 490.0f) return EnPartida();
    return g_hud != 2 && EnPartida() && (g_modoUi || !MenuEnPartida()) && mx < g_hudMaxX && my > 490.0f;
}
static bool HudCompleto() { return g_hud == 2 && EnPartida(); }
static void Log(const char* fmt, ...) {
    if (!g_log) return;
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fflush(g_log);
}
static DWORD g_scenesMax;
static bool Logging() { return g_frame >= 1 && g_frame <= g_scenesMax; }

typedef HRESULT(__stdcall* PFN_Present)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
typedef HRESULT(__stdcall* PFN_SetTransform)(IDirect3DDevice9*, D3DTRANSFORMSTATETYPE, const D3DMATRIX*);
typedef HRESULT(__stdcall* PFN_SetViewport)(IDirect3DDevice9*, const D3DVIEWPORT9*);
typedef HRESULT(__stdcall* PFN_DrawPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT(__stdcall* PFN_DrawIndexedPrimitive)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
typedef HRESULT(__stdcall* PFN_DrawPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
typedef HRESULT(__stdcall* PFN_DrawIndexedPrimitiveUP)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*, D3DFORMAT, const void*, UINT);
typedef HRESULT(__stdcall* PFN_SetFVF)(IDirect3DDevice9*, DWORD);
typedef HRESULT(__stdcall* PFN_SetVertexDeclaration)(IDirect3DDevice9*, IDirect3DVertexDeclaration9*);
typedef HRESULT(__stdcall* PFN_SetVertexShader)(IDirect3DDevice9*, IDirect3DVertexShader9*);
typedef HRESULT(__stdcall* PFN_SetVSConstF)(IDirect3DDevice9*, UINT, const float*, UINT);
typedef HRESULT(__stdcall* PFN_SetStreamSource)(IDirect3DDevice9*, UINT, IDirect3DVertexBuffer9*, UINT, UINT);
typedef HRESULT(__stdcall* PFN_CreateDevice)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);

static PFN_Present o_Present;
static PFN_SetTransform o_SetTransform;
static PFN_SetViewport o_SetViewport;
static PFN_DrawPrimitive o_DrawPrimitive;
static PFN_DrawIndexedPrimitive o_DrawIndexedPrimitive;
static PFN_DrawPrimitiveUP o_DrawPrimitiveUP;
static PFN_DrawIndexedPrimitiveUP o_DrawIndexedPrimitiveUP;
static PFN_SetFVF o_SetFVF;
static PFN_SetVertexDeclaration o_SetVertexDeclaration;
static PFN_SetVertexShader o_SetVertexShader;
static PFN_SetVSConstF o_SetVSConstF;
static PFN_SetStreamSource o_SetStreamSource;
static PFN_CreateDevice o_CreateDevice;

static UINT g_stride0;
static IDirect3DVertexBuffer9* g_vb0;
static bool g_franjasOn = true;  // [menus] franjas=si|no
static UINT g_vbOffset0;

// Copia en memoria de los vertex buffers dinamicos (los que usa la interfaz): leerlos con Lock(READONLY)
// frena la placa en cada dibujo (el menu se trababa). Se copia lo escrito al hacer Unlock.
#include <unordered_map>
#include <vector>
struct Sombra { std::vector<uint8_t> datos; void* ptr = nullptr; UINT off = 0, len = 0; bool escribiendo = false; };
static std::unordered_map<IDirect3DVertexBuffer9*, Sombra> g_sombras;
static CRITICAL_SECTION g_csSombras;
typedef HRESULT(__stdcall* PFN_VBLock)(IDirect3DVertexBuffer9*, UINT, UINT, void**, DWORD);
typedef HRESULT(__stdcall* PFN_VBUnlock)(IDirect3DVertexBuffer9*);
static PFN_VBLock o_VBLock;
static PFN_VBUnlock o_VBUnlock;
static HRESULT __stdcall h_VBLock(IDirect3DVertexBuffer9* vb, UINT off, UINT size, void** pp, DWORD fl) {
    HRESULT hr = o_VBLock(vb, off, size, pp, fl);
    // Solo buffers dinamicos chicos y escrituras chicas (las formas de los menus); copiar los grandes
    // (particulas, terreno) en cada Unlock frenaba el juego entero.
    if (SUCCEEDED(hr) && g_franjasOn && !(fl & D3DLOCK_READONLY) && size != 0 && size <= 65536) {
        D3DVERTEXBUFFER_DESC d;
        if (SUCCEEDED(vb->GetDesc(&d)) && (d.Usage & D3DUSAGE_DYNAMIC) && d.Size <= (2u << 20)) {
            EnterCriticalSection(&g_csSombras);
            Sombra& s = g_sombras[vb];
            if (s.datos.size() != d.Size) s.datos.assign(d.Size, 0);
            s.ptr = *pp; s.off = off; s.len = (size == 0 || off + size > d.Size) ? d.Size - off : size; s.escribiendo = true;
            LeaveCriticalSection(&g_csSombras);
        }
    }
    return hr;
}
static HRESULT __stdcall h_VBUnlock(IDirect3DVertexBuffer9* vb) {
    EnterCriticalSection(&g_csSombras);
    auto it = g_sombras.find(vb);
    if (it != g_sombras.end() && it->second.escribiendo) {
        Sombra& s = it->second;
        __try { memcpy(s.datos.data() + s.off, s.ptr, s.len); } __except (1) {}
        s.escribiendo = false;
    }
    LeaveCriticalSection(&g_csSombras);
    return o_VBUnlock(vb);
}
// Lee n vertices desde 'start' del stream 0 sin tocar la placa (solo buffers dinamicos con copia).
static const uint8_t* LeerVertices(UINT start, UINT n) {
    auto it = g_sombras.find(g_vb0);
    if (it == g_sombras.end()) return nullptr;
    size_t ini = (size_t)g_vbOffset0 + (size_t)start * g_stride0, fin = ini + (size_t)n * g_stride0;
    if (fin > it->second.datos.size()) return nullptr;
    return it->second.datos.data() + ini;
}
static void DumpVerts(const void* p, UINT stride, UINT n) {
    // primeros vertices: x y z w (si es XYZRHW) o x y z
    const uint8_t* b = (const uint8_t*)p;
    for (UINT i = 0; i < n && i < 4; i++) {
        const float* f = (const float*)(b + i * stride);
        Log("      v%u %.2f %.2f %.3f %.3f\n", i, f[0], f[1], f[2], f[3]);
    }
}

static void DumpVB(UINT startVertex, UINT n) {
    if (!g_vb0 || !g_stride0) return;
    void* p = nullptr;
    UINT off = g_vbOffset0 + startVertex * g_stride0;
    if (SUCCEEDED(g_vb0->Lock(off, g_stride0 * (n < 4 ? n : 4), &p, D3DLOCK_READONLY))) {
        DumpVerts(p, g_stride0, n);
        g_vb0->Unlock();
    }
}

// El juego no llama a IDirect3DDevice9::Present (usa la cadena de intercambio): se cuentan las escenas.
// El registro empieza en la primera escena despues de "desde" segundos y dura "hasta" escenas.
static DWORD g_t0, g_secs, g_scenes;
static LONG g_presents;  // cuadros mostrados de verdad (Present del dispositivo o de la cadena de intercambio)
static HRESULT __stdcall h_Present(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) {
    InterlockedIncrement(&g_presents);
    TipNuevoCuadro();
    if (g_esBfme1) SueloCuadro(d);
    return o_Present(d, a, b, c, e);
}
typedef HRESULT(__stdcall* PFN_SCPresent)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
static PFN_SCPresent o_SCPresent;
static HRESULT __stdcall h_SCPresent(IDirect3DSwapChain9* s, const RECT* a, const RECT* b, HWND c, const RGNDATA* e, DWORD f) {
    InterlockedIncrement(&g_presents);
    TipNuevoCuadro();
    IDirect3DDevice9* d = nullptr;
    if (g_esBfme1 && g_sueloOn && SUCCEEDED(s->GetDevice(&d)) && d) { SueloCuadro(d); d->Release(); }
    return o_SCPresent(s, a, b, c, e, f);
}
typedef HRESULT(__stdcall* PFN_EndScene)(IDirect3DDevice9*);
static void o_SetTextureCostados(IDirect3DDevice9* d);  // SetTexture(0, nullptr) sin pasar por el gancho
static PFN_EndScene o_EndScene;
static void MouseNuevoCuadro();
static void StartMuestreo();
static bool g_muestreo;
static HANDLE g_mainThread;
static LONG g_escenas; static DWORD g_escenaMax, g_escenaUlt;
// [diag] anchos=si (BFME1): engancha TheDisplay->getWidth() (vtable +0x2c, TheDisplay en 0x12F1270) y anota cada
// 10 s quien lo llamo y cuantas veces, para encontrar que escala la letra con el ancho de la pantalla.
static bool g_diagAnchos;
static struct { uintptr_t ra; LONG n; } g_anchoCallers[64];
typedef int(__fastcall* PFN_GetWidth)(void*, void*);
static PFN_GetWidth o_GetWidth;
static int __fastcall h_GetWidth(void* self, void* edx) {
    uintptr_t ra = (uintptr_t)_ReturnAddress();
    for (int i = 0; i < 64; i++) {
        if (g_anchoCallers[i].ra == ra) { InterlockedIncrement(&g_anchoCallers[i].n); break; }
        if (!g_anchoCallers[i].ra) { g_anchoCallers[i].ra = ra; g_anchoCallers[i].n = 1; break; }
    }
    return o_GetWidth(self, edx);
}
static uintptr_t g_displayAddr; static int g_displayIdx;
static void DiagAnchos() {
    static bool hecho; static DWORD t;
    // TheDisplay y el indice de getWidth (los pone InstallUiFix): BFME1 0x12F1270 / +0x2C; RotWK 0xDE4418 / +0x40
    uintptr_t dispAddr = g_displayAddr;
    int idx = g_displayIdx;
    if (!g_diagAnchos || !dispAddr) return;
    if (!hecho) {
        __try {
            void** disp = *(void***)dispAddr;
            if (!disp) return;
            void** vt = *(void***)disp;
            DWORD old;
            VirtualProtect(&vt[idx], 4, PAGE_EXECUTE_READWRITE, &old);
            o_GetWidth = (PFN_GetWidth)vt[idx];
            vt[idx] = (void*)h_GetWidth;
            VirtualProtect(&vt[idx], 4, old, &old);
            hecho = true; t = GetTickCount();
            Log("anchos: getWidth enganchado (%p)\n", o_GetWidth);
        } __except (1) { return; }
    }
    if (GetTickCount() - t < 10000) return;
    t = GetTickCount();
    Log("anchos (%s):", EnPartida() ? "partida" : "menu");
    for (int i = 0; i < 64 && g_anchoCallers[i].ra; i++) {
        LONG n = InterlockedExchange(&g_anchoCallers[i].n, 0);
        if (n) Log(" %x=%ld", (unsigned)g_anchoCallers[i].ra, n);
    }
    Log("\n");
}
// Oscurecido de los costados (bfme1_costados.inc): encima de todo, al final de la escena de la pantalla.
static void CostadosDibujar(IDirect3DDevice9* d) {
    if (g_cosAlfa <= 0.0f) return;
    IDirect3DSurface9 *rt = nullptr, *bb = nullptr;
    D3DSURFACE_DESC sd = {};
    bool pantalla = SUCCEEDED(d->GetRenderTarget(0, &rt)) && rt && SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &bb)) && rt == bb && SUCCEEDED(rt->GetDesc(&sd));
    if (rt) rt->Release();
    if (bb) bb->Release();
    if (!pantalla || g_cosX0 < 8.0f || g_cosX1 > (float)sd.Width - 8.0f || !CostadosToca()) return;
    IDirect3DStateBlock9* sb = nullptr;
    if (FAILED(d->CreateStateBlock(D3DSBT_ALL, &sb)) || !sb) return;
    D3DVIEWPORT9 vp = {0, 0, sd.Width, sd.Height, 0.0f, 1.0f};
    o_SetViewport(d, &vp);
    o_SetVertexShader(d, nullptr); d->SetPixelShader(nullptr);
    o_SetTextureCostados(d);
    o_SetFVF(d, D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
    static const DWORD rs[][2] = {{D3DRS_ZENABLE, 0}, {D3DRS_ZWRITEENABLE, 0}, {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_ALPHABLENDENABLE, 1}, {D3DRS_SEPARATEALPHABLENDENABLE, 0},
        {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FOGENABLE, 0},
        {D3DRS_STENCILENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_LIGHTING, 0}, {D3DRS_SPECULARENABLE, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD},
        {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_CLIPPLANEENABLE, 0}};
    for (auto& r : rs) d->SetRenderState((D3DRENDERSTATETYPE)r[0], r[1]);
    d->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
    d->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1); d->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    d->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); d->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    CostadoV v[12]; CostadosTira(v, (float)sd.Width, (float)sd.Height);
    if (!g_esBfme1) {  // debajo de la franja del titulo; la franja de afuera, apenas oscurecida como la de adentro
        bool b2 = g_logica2 == 0xDFE78C;  // la franja del BFME2 es mas baja y transparente: se oscurece mas, para que quede como en el centro
        float yf = (b2 ? 0.0655f : 0.078f) * (float)sd.Height;
        CostadoV f[8];
        for (int i = 0; i < 12; i++) {
            if (i % 6 < 4) {
                CostadoV& q = f[i / 6 * 4 + i % 6];
                q = v[i]; if (i & 1) q.y = yf;
                q.c = D3DCOLOR_ARGB((int)((b2 ? 0.7f : 0.35f) * g_cosAlfa * 255.0f + 0.5f), 0, 0, 0);
            }
            if (!(i & 1)) v[i].y = yf;
            v[i].c = (v[i].c & 0xFF000000) | 0x020408;
        }
        o_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2, f, sizeof(CostadoV));
        o_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2, f + 4, sizeof(CostadoV));
    }
    o_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 4, v, sizeof(CostadoV));
    o_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 4, v + 6, sizeof(CostadoV));
    sb->Apply(); sb->Release();
}
static void SombrasCuadro();
static HRESULT __stdcall h_EndScene(IDirect3DDevice9* d) {
    SombrasCuadro();
    MouseNuevoCuadro();
    DiagAnchos();
    {
        static int antes = -1;
        int ahora = EnPartida() ? 1 : 0;
        if (ahora != antes) { antes = ahora; Log("ui: %s (modo de juego %d, cuadro %u)\n", ahora ? "en partida" : "en menu", ModoJuego(), CuadroLogica()); }
        // [diag] logica=si: cada 10 s vuelca los primeros 0x400 bytes de TheGameLogic (para encontrar el indicador de menu)
        static DWORD tv;
        if (g_diagLogica && g_esBfme1 && GetTickCount() - tv > 10000) {
            tv = GetTickCount();
            __try {
                uint32_t* gl = *(uint32_t**)0x12F0898;
                if (gl) {
                    Log("logica t=%lu:", tv / 1000);
                    for (int i = 0; i < 256; i++) Log(" %x", gl[i]);
                    Log("\n");
                }
            } __except (1) {}
        }
    }
    {
        DWORD t = timeGetTime();
        if (g_escenaUlt && t - g_escenaUlt > g_escenaMax) g_escenaMax = t - g_escenaUlt;
        if (g_escenaUlt && t - g_escenaUlt > 1500 && g_tMenu3D && t - g_tMenu3D > 3000) { g_tMenu3D = 0; Log("ui: carga larga, fin del menu\n"); }
        // carga en pocos tirones: 2 s seguidos a menos de 12 escenas por segundo tambien es una carga
        {
            static DWORD tv; static LONG nv;
            if (!tv) tv = t;
            nv++;
            if (t - tv >= 2000) {
                if (nv < 24 && g_tMenu3D && t - g_tMenu3D > 3000) { g_tMenu3D = 0; Log("ui: carga lenta, fin del menu\n"); }
                tv = t; nv = 0;
            }
        }
        g_escenaUlt = t; g_escenas++;
        // [diag] fps=si: cada 5 s anota escenas por segundo (cuadros reales) y el cuadro mas largo
        if (g_diagFps) {
            static DWORD t0, ult, maxGap; static LONG n;
            if (!t0) t0 = t;
            if (ult && t - ult > maxGap) maxGap = t - ult;
            ult = t; n++;
            if (t - t0 >= 5000) {
                LONG pr = InterlockedExchange(&g_presents, 0);
                Log("fps: %.1f cuadros mostrados (%ld), %.1f escenas/s, escena mas larga %lu ms, %s\n", pr * 1000.0 / (t - t0), pr, n * 1000.0 / (t - t0), maxGap, EnPartida() ? "partida" : "menu");
                t0 = t; n = 0; maxGap = 0;
            }
        }
    }
    if (Logging()) Log("=== fin escena %lu caller=%p\n", g_frame, _ReturnAddress());
    // [diag] estudio: en el menu de pausa, con el mouse quieto, vuelca los dibujos de 3 escenas (hasta 5 veces)
    if (g_diagEstudio && !g_secs) {
        static DWORD tq, ult; static POINT pa; static int nv;
        POINT pc; GetCursorPos(&pc); DWORD ah = GetTickCount();
        if (pc.x != pa.x || pc.y != pa.y || !tq) { pa = pc; tq = ah; }
        if (g_frame >= 1 && g_frame <= 3) { if (++g_frame > 3) { g_frame = 0xFFFFFFF0; g_scenesMax = 0; } }
        else if (nv < 5 && MenuEnPartida() && ah - tq > 700 && ah - ult > 4000) { nv++; ult = ah; g_scenesMax = 3; g_frame = 1; Log("=== pausa %d: cursor %ld,%ld\n", nv, pc.x, pc.y); }
    } else {
    // Captura "escenas" escenas cada "segundos" segundos, hasta 5 veces.
    static int caps;
    if (g_frame == 0) {
        if (!g_t0) g_t0 = GetTickCount();
        if (caps < 5 && GetTickCount() - g_t0 >= g_secs * 1000) { g_frame = 1; caps++; Log("=== inicio registro %d (%lu s)\n", caps, (GetTickCount() - g_t0) / 1000); }
    } else if (g_frame <= g_scenes) {
        g_frame++;
        if (g_frame > g_scenes) { g_frame = 0; g_t0 = GetTickCount(); }
    }
    }
    CostadosDibujar(d);
    return o_EndScene(d);
}
static float g_ndcSqueeze = 1.0f;  // escala X para imagenes 2D en coordenadas -1..1 (logo, pantallas de carga)
static bool g_ndcFix = false;      // pantallas de carga: en vez de achicarlas se reemplazan por versiones anchas
static bool g_ndcProj;             // la proyeccion actual es la identidad de las imagenes 2D (0xD34D7C)
static D3DMATRIX g_ndcMat;
static bool g_fix3d = true;        // camara 4:3 del fondo del menu
static DWORD g_vpW, g_vpH;
static HRESULT __stdcall h_SetTransform(IDirect3DDevice9* d, D3DTRANSFORMSTATETYPE t, const D3DMATRIX* m) {
    // El motor dibuja algunas imagenes 2D (logo del menu, pantallas de carga) con proyeccion identidad
    // y vertices en -1..1, asi que se estiran a todo el ancho: se achican en X alrededor del centro.
    // Solo las imagenes que ocupan todo -1..1 (pantallas de carga, 4:3) se achican, al dibujarlas (ver NdcDraw);
    // el logo del menu ya viene con la proporcion bien.
    if (t == D3DTS_WORLD) {
        g_world = *m;
        int W = AnchoPantalla();
        g_worldPixel = W > 0 && fabsf(m->_11 * (float)W - 2.0f) < 0.01f && m->_22 < 0.0f && m->_12 == 0.0f && m->_44 == 1.0f;
    }
    if (t == D3DTS_PROJECTION && g_diagProy) {
        // [diag] proyecciones=si: anota cada proyeccion distinta (una vez) con quien la pide y el viewport
        static std::vector<std::pair<uintptr_t, float>> vistas;
        std::pair<uintptr_t, float> k = {(uintptr_t)_ReturnAddress(), m->_11 * 1000.0f + m->_22};
        bool nueva = vistas.size() < 64 && std::find(vistas.begin(), vistas.end(), k) == vistas.end();
        if (nueva) {
            vistas.push_back(k);
            Log("proy: t=%lu caller=%p vp=%lux%lu [%.4f %.4f %.4f %.4f | %.4f %.4f | %.4f %.4f %.4f %.4f]\n", GetTickCount(), _ReturnAddress(), g_vpW, g_vpH,
                m->_11, m->_12, m->_21, m->_22, m->_33, m->_34, m->_41, m->_42, m->_43, m->_44);
        }
    }
    // La camara de la batalla tiene la proporcion de la pantalla (_22/_11 = ancho/alto); el fondo del menu y el
    // mapa de campania usan 4:3 y otras camaras auxiliares (sombras, reflejos) tambien 4:3 o cuadradas.
    if (t == D3DTS_PROJECTION && m->_34 != 0.0f && m->_44 == 0.0f && m->_11 > 0.0f && g_vpW > 0 && g_vpH > 0) {
        float asp = (float)g_vpW / (float)g_vpH;
        if (asp > 1.5f && fabsf(m->_22 / m->_11 - asp) < 0.05f) g_tJuego3D = GetTickCount();
    }
    if (t == D3DTS_PROJECTION) g_proyMenuActiva = false;
    if (t == D3DTS_PROJECTION) {
        g_ndcProj = (_ReturnAddress() == (void*)0xD34D7C || g_modoUi) && m->_11 == 1.0f && m->_22 == 1.0f && m->_33 == 1.0f &&
                    m->_44 == 1.0f && m->_41 == 0.0f && m->_34 == 0.0f;
        if (g_ndcProj) g_ndcMat = *m;
    }
    // Camara 3D del fondo del menu: proyeccion de 90 grados pensada para 4:3 (_11=1, _22=4/3). Con la
    // ventana a todo el ancho se estira: se corrige _11 con la proporcion real de la ventana.
    if (t == D3DTS_PROJECTION && g_uiFix && g_fix3d && m->_11 == 1.0f && fabsf(m->_22 - 4.0f / 3.0f) < 1e-4f &&
        m->_34 == -1.0f && g_vpW > 0 && g_vpW == (DWORD)AnchoPantalla() && g_vpH > 0) {
        D3DMATRIX q = *m;
        q._11 = m->_22 * (float)g_vpH / (float)g_vpW;
        if (Logging()) Log("  SetTransform 3 (3D del menu %.3f)\n", q._11);
        g_proyMenuOrig = *m; g_proyMenuActiva = true;
        return o_SetTransform(d, t, &q);
    }
    if (Logging())
        Log("  SetTransform %d caller=%p  [%.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f]\n",
            (int)t, _ReturnAddress(), m->_11, m->_12, m->_13, m->_14, m->_21, m->_22, m->_23, m->_24,
            m->_31, m->_32, m->_33, m->_34, m->_41, m->_42, m->_43, m->_44);
    return o_SetTransform(d, t, m);
}
static HRESULT __stdcall h_SetViewport(IDirect3DDevice9* d, const D3DVIEWPORT9* v) {
    g_vpW = v->Width; g_vpH = v->Height;
    if (Logging()) Log("  SetViewport caller=%p %lu %lu %lu %lu\n", _ReturnAddress(), v->X, v->Y, v->Width, v->Height);
    return o_SetViewport(d, v);
}
static HRESULT __stdcall h_SetFVF(IDirect3DDevice9* d, DWORD f) { g_fvf = f; g_vdecl = nullptr; return o_SetFVF(d, f); }
static HRESULT __stdcall h_SetVertexDeclaration(IDirect3DDevice9* d, IDirect3DVertexDeclaration9* v) { g_vdecl = v; return o_SetVertexDeclaration(d, v); }
static HRESULT __stdcall h_SetVertexShader(IDirect3DDevice9* d, IDirect3DVertexShader9* v) { g_vs = v; return o_SetVertexShader(d, v); }
static HRESULT __stdcall h_SetVSConstF(IDirect3DDevice9* d, UINT r, const float* f, UINT n) {
    if (Logging() && r < 8)
        Log("  VSConst r%u n%u caller=%p  %.4f %.4f %.4f %.4f\n", r, n, _ReturnAddress(), f[0], f[1], f[2], f[3]);
    return o_SetVSConstF(d, r, f, n);
}
static HRESULT __stdcall h_SetStreamSource(IDirect3DDevice9* d, UINT s, IDirect3DVertexBuffer9* vb, UINT off, UINT stride) {
    if (s == 0) { g_vb0 = vb; g_vbOffset0 = off; g_stride0 = stride; }
    return o_SetStreamSource(d, s, vb, off, stride);
}
// Direcciones de codigo del juego que aparecen en la pila (posibles direcciones de vuelta).
static void StackScan(void* from) {
    const uint32_t* p = (const uint32_t*)from;
    const uint32_t* top = (const uint32_t*)(uintptr_t)__readfsdword(4);  // TEB StackBase
    int n = 0;
    Log("      pila:");
    for (int i = 0; i < 1024 && n < 24 && p + i < top; i++) {
        uint32_t v = p[i];
        if (v >= 0x401000 && v < 0x1073000) { Log(" %x", v); n++; }
    }
    Log("\n");
}
// Imagen 2D a pantalla completa (-1..1) con textura de proporcion 4:3: se dibuja achicada en X.
static IDirect3DBaseTexture9* g_tex0;
typedef HRESULT(__stdcall* PFN_SetTexture)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);
static PFN_SetTexture o_SetTexture;
static HRESULT __stdcall h_SetTexture(IDirect3DDevice9* d, DWORD s, IDirect3DBaseTexture9* t) {
    if (s == 0) g_tex0 = t;
    if (s < 4 && g_esBfme1) {
        IDirect3DBaseTexture9* q = SueloTextura(t);
        g_sueloEtapas = q != t ? g_sueloEtapas | 1u << s : g_sueloEtapas & ~(1u << s);
        t = q;
    }
    return o_SetTexture(d, s, t);
}
static void o_SetTextureCostados(IDirect3DDevice9* d) { o_SetTexture(d, 0, nullptr); }
// Age of the Ring: la pantalla de titulo y el fondo del menu son imagenes 16:9 que el juego estira a toda la pantalla.
// Se deja la proporcion: llenan el ancho y se recorta arriba y abajo. El video no se toca.
static bool ShellActivo();
static bool g_diagCuadros;
static bool Cuadro169(IDirect3DDevice9* d, UINT start, UINT n, D3DMATRIX* q) {
    if (!g_modoUi || !g_vb0 || !g_stride0 || n < 3 || n > 64 || !g_vpW || !g_vpH || EnPartida()) return false;
    float k = 16.0f / 9.0f * (float)g_vpH / (float)g_vpW;
    if (k >= 0.99f) return false;
    if (!g_diagCuadros && (!g_ndcProj || g_worldPixel)) return false;
    D3DSURFACE_DESC sd = {}; DWORD niv = 0;
    if (g_tex0 && g_tex0->GetType() == D3DRTYPE_TEXTURE) { ((IDirect3DTexture9*)g_tex0)->GetLevelDesc(0, &sd); niv = g_tex0->GetLevelCount(); }
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    EnterCriticalSection(&g_csSombras);
    const uint8_t* p = LeerVertices(start, n);
    if (p) for (UINT i = 0; i < n; i++) {
        const float* f = (const float*)(p + i * g_stride0);
        if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0];
        if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1];
    }
    LeaveCriticalSection(&g_csSombras);
    if (!p) return false;
    if (g_diagCuadros) {
        static uint32_t vistos[150]; static int nv;
        uint32_t h = sd.Width * 31 + sd.Height * 17 + (uint32_t)sd.Format * 7 + (uint32_t)(int)(x0 * 50) * 101 + (uint32_t)(int)(x1 * 50) * 1009 + (uint32_t)(int)(y1 * 50) * 10007 + (uint32_t)(uintptr_t)g_tex0 * 13 + g_ndcProj * 3 + g_worldPixel * 5;
        int i = 0; while (i < nv && vistos[i] != h) i++;
        if (i == nv && nv < 150) {
            vistos[nv++] = h;
            Log("cuadro: t=%lu tex=%p modo=%d ndc=%d pixel=%d n=%u x %.3f..%.3f y %.3f..%.3f tex %ux%u fmt=%x uso=%lx pool=%d niveles=%lu fvf=%lx vs=%d w11=%.4f\n", GetTickCount(), g_tex0, ModoJuego(), g_ndcProj, g_worldPixel, n,
                x0, x1, y0, y1, sd.Width, sd.Height, sd.Format, sd.Usage, sd.Pool, niv, g_fvf, g_vs != nullptr, g_world._11);
        }
        if (!g_ndcProj || g_worldPixel) return false;
    }
    if (!g_tex0 || g_world._11 != 1.0f) return false;
    *q = g_ndcMat;
    if (x0 > -0.98f || x1 < 0.98f || y0 > -0.98f || y1 < 0.98f) return false;
    if (sd.Width <= 1024) return false;  // video: el juego ya lo agranda parejo y recorta arriba y abajo
    q->_22 = 1.0f / k;
    if (!ShellActivo()) q->_42 = -0.5f * (1.0f / k - 1.0f);  // titulo: el logo viene un poco arriba del centro
    return true;
}
static bool NdcFullScreen4x3(UINT start, UINT n) {
    if (!g_ndcProj || g_ndcSqueeze >= 1.0f || !g_vb0 || !g_stride0 || !g_tex0 || n == 0 || n > 64) return false;
    if (g_tex0->GetType() != D3DRTYPE_TEXTURE) return false;
    D3DSURFACE_DESC sd;
    if (FAILED(((IDirect3DTexture9*)g_tex0)->GetLevelDesc(0, &sd)) || !sd.Height) return false;
    float ta = (float)sd.Width / (float)sd.Height;
    if (ta < 0.95f || ta > 1.45f) return false;  // 4:3 o potencia de 2 cuadrada
    void* p = nullptr;
    if (FAILED(g_vb0->Lock(g_vbOffset0 + start * g_stride0, n * g_stride0, &p, D3DLOCK_READONLY))) return false;
    float mn = 1e9f, mx = -1e9f;
    for (UINT i = 0; i < n; i++) {
        float x = *(const float*)((const uint8_t*)p + i * g_stride0);
        if (x < mn) mn = x;
        if (x > mx) mx = x;
    }
    g_vb0->Unlock();
    return mn <= -0.98f && mx >= 0.98f;
}
// Menus: las franjas que ocupan todo el ancho de la pelicula (banda oscura detras de los botones,
// oscurecidos) quedaban cortadas en el 4:3 centrado. Si una forma en pixeles (matriz de mundo = pixel->NDC)
// cubre todo el 4:3 y es una franja (alto <= 25 %) o no tiene textura, se estira a todo el ancho.
static UINT VertCount(D3DPRIMITIVETYPE t, UINT pc) {
    switch (t) { case D3DPT_TRIANGLELIST: return pc * 3; case D3DPT_TRIANGLESTRIP: case D3DPT_TRIANGLEFAN: return pc + 2;
                 case D3DPT_LINELIST: return pc * 2; case D3DPT_LINESTRIP: return pc + 1; default: return pc; }
}
static bool g_noDibujar;  // la forma que se acaba de medir no se dibuja (VerdesOpciones)
static UINT g_texChicaMax = 256;  // 512 si esta el paquete HD de la interfaz (todas al doble)
// El juego junta en un solo dibujo formas seguidas sin textura: el oscurecido de pantalla entera puede venir pegado al fondo de
// un cartel o de una pregunta, y al estirar todo quedaban recuadros negros corridos (menu Pausa de Age of the Ring, 08/12).
// Si en el lote hay triangulos que solos cubren el ancho y otros que no tocan los bordes, se dibujan por separado.
static bool g_loteAncho[171];
static UINT g_loteN;  // triangulos del lote a separar (0 = dibujo entero)
static void LoteMedir(const uint8_t* p, UINT n, UINT paso, float izq, float der) {
    g_loteN = 0;
    if (n < 9 || n > 512 || n % 3) return;
    bool entero = false, suelto = false;
    for (UINT i = 0; i < n / 3; i++) {
        float a = 1e9f, b = -1e9f;
        for (UINT k = 0; k < 3; k++) { float x = *(const float*)(p + (i * 3 + k) * paso); if (x < a) a = x; if (x > b) b = x; }
        bool ti = a <= izq + 3.0f, td = b >= der - 3.0f;
        g_loteAncho[i] = ti || td;
        if (ti && td) entero = true;
        if (!ti && !td) suelto = true;
    }
    if (entero && suelto) g_loteN = n / 3;
}
// Cada vertice se usa una sola vez (triangulos x 3 = vertices): se dibuja sin la lista de indices, en el mismo orden.
static HRESULT LoteDibujar(IDirect3DDevice9* d, UINT sv, const D3DMATRIX* q) {
    HRESULT hr = D3D_OK;
    for (UINT i = 0, j; i < g_loteN; i = j) {
        for (j = i + 1; j < g_loteN && g_loteAncho[j] == g_loteAncho[i]; j++) {}
        o_SetTransform(d, D3DTS_WORLD, g_loteAncho[i] ? q : &g_world);
        hr = o_DrawPrimitive(d, D3DPT_TRIANGLELIST, sv + i * 3, j - i);
    }
    o_SetTransform(d, D3DTS_WORLD, &g_world);
    static int nl; if (nl < 10) { nl++; Log("franja: lote de %u triangulos separado\n", g_loteN); }
    return hr;
}
static bool FranjaAnotar() { return g_logFranjas > 0 && EnPartida() && MenuEnPartida(); }  // [diag] franjas: solo con una ventana abierta en la partida
static bool FranjaAncha(UINT start, UINT n, D3DMATRIX* q) {
    g_noDibujar = false;
    g_loteN = 0;
    if (!g_franjasOn || !g_uiFix || !g_worldPixel || !g_vb0 || !g_stride0 || n == 0 || n > 512) return false;
    if (g_esBfme1 && g_vb1Carga && EnPartida()) return false;  // pantalla de carga: nada que estirar
    int W = AnchoPantalla();
    float sx = EscalaX();
    if (W <= 0 || sx <= 0.0f) return false;
    float w43 = 1024.0f * sx, off = ((float)W - w43) * Ancla();
    if ((float)W - w43 < 1.0f) return false;
    EnterCriticalSection(&g_csSombras);
    const uint8_t* p = LeerVertices(start, n);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    if (p) {
        for (UINT i = 0; i < n; i++) {
            const float* f = (const float*)(p + i * g_stride0);
            if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0];
            if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1];
        }
        if (!g_esBfme1 && !g_tex0) LoteMedir(p, n, g_stride0, off, off + w43);
    }
    LeaveCriticalSection(&g_csSombras);
    if (!p) return false;
    float altoP = (float)(g_vpH ? g_vpH : 1);
    if (g_esBfme1 && VerdesOpciones(x0, x1, y0, y1, off, sx, altoP / 768.0f)) { g_noDibujar = true; return false; }
    if (g_diagEstudio && VentanaMod() && EnPartida() && x1 - x0 > 0.2f * w43) {
        static uint32_t vistos[80]; static int nv;
        uint32_t h = (uint32_t)(int)x0 * 31 + (uint32_t)(int)x1 * 1009 + (uint32_t)(int)y0 * 10007 + (uint32_t)(int)y1 * 100003;
        int i = 0; while (i < nv && vistos[i] != h) i++;
        if (i == nv && nv < 80) { vistos[nv++] = h; Log("forma ancha: n=%u x %.0f..%.0f y %.0f..%.0f tex=%p\n", n, x0, x1, y0, y1, g_tex0); }
    }
    // BFME2: en la partida la franja del titulo (Pausa, Poderes) se pasa 4 a 7 puntos de la pelicula (753..2683 por 760..2680)
    float tol = !g_esBfme1 && !g_modoUi && y1 < 0.1f * altoP && MenuEnPartida() && EnPartida() ? 8.0f : 3.0f;
    if (x0 > off + tol || x1 < off + w43 - tol || x0 < off - tol || x1 > off + w43 + tol) {
        if (FranjaAnotar() && x1 - x0 > 0.8f * w43) { g_logFranjas--; Log("franja descartada: x %.0f..%.0f y %.0f..%.0f (4:3 %.0f..%.0f) tex=%p\n", x0, x1, y0, y1, off, off + w43, g_tex0); }
        return false;
    }
    if (Logging()) Log("  ancha: start=%u n=%u x %.0f..%.0f y %.0f..%.0f tex=%p lote=%u\n", start, n, x0, x1, y0, y1, g_tex0, g_loteN);
    float H = (float)(g_vpH ? g_vpH : 1);
    // imagenes grandes de pantalla completa (fondos con dibujo) se dejan en 4:3; franjas, oscurecidos y
    // texturas chicas (degradados, bordes que se repiten) se estiran
    bool texChica = true;
    if (g_tex0 && g_tex0->GetType() == D3DRTYPE_TEXTURE) {
        D3DSURFACE_DESC sd;
        if (SUCCEEDED(((IDirect3DTexture9*)g_tex0)->GetLevelDesc(0, &sd))) texChica = sd.Width <= g_texChicaMax && sd.Height <= g_texChicaMax;
    }
    bool franja = (y1 - y0) <= 0.25f * H;
    // una forma que cubre toda la pelicula de alto a alto en partida = menu de pantalla completa abierto
    if (EnPartida() && (y1 - y0) >= 0.9f * H) g_tModal = GetTickCount(), g_cosHubo = true;
    if (FranjaAnotar()) {
        g_logFranjas--;
        Log("franja: x %.0f..%.0f y %.0f..%.0f tex=%p chica=%d -> %s\n", x0, x1, y0, y1, g_tex0, texChica, (franja || texChica) ? "estirar" : "dejar");
    }
    if (!franja && !texChica) return false;
    // x' = (x - off) * W / w43  ->  ndc = x' * _11 + _41
    float k = (float)W / w43;
    *q = g_world;
    q->_41 = g_world._41 - off * k * g_world._11;
    q->_11 = g_world._11 * k;
    return true;
}
static void TipMedirVB(UINT start, UINT n) {
    if (!g_tipDraw || !g_worldPixel || !g_vb0 || !g_stride0 || n == 0 || n > 4096) return;
    EnterCriticalSection(&g_csSombras);
    const uint8_t* p = LeerVertices(start, n);
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    if (p) for (UINT i = 0; i < n; i++) {
        const float* f = (const float*)(p + i * g_stride0);
        if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0];
        if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1];
    }
    LeaveCriticalSection(&g_csSombras);
    if (p) TipMedir(x0, x1, y0, y1);
}
static HRESULT __stdcall h_DrawPrimitive(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT sv, UINT pc) {
    SueloFiltro sueloF(d);
    TipMedirVB(sv, VertCount(t, pc));
    {
        D3DMATRIX q;
        if (FranjaAncha(sv, VertCount(t, pc), &q)) {
            if (g_loteN && t == D3DPT_TRIANGLELIST) return LoteDibujar(d, sv, &q);
            o_SetTransform(d, D3DTS_WORLD, &q);
            HRESULT hr = o_DrawPrimitive(d, t, sv, pc);
            o_SetTransform(d, D3DTS_WORLD, &g_world);
            return hr;
        }
        if (g_noDibujar) return D3D_OK;
    }
    { D3DMATRIX q;
      if (Cuadro169(d, sv, VertCount(t, pc), &q)) {
        o_SetTransform(d, D3DTS_PROJECTION, &q);
        HRESULT hr = o_DrawPrimitive(d, t, sv, pc);
        o_SetTransform(d, D3DTS_PROJECTION, &g_ndcMat);
        return hr;
    } }
    if (NdcFullScreen4x3(sv, pc + 2)) {
        D3DMATRIX q = g_ndcMat; q._11 = g_ndcSqueeze;
        o_SetTransform(d, D3DTS_PROJECTION, &q);
        HRESULT hr = o_DrawPrimitive(d, t, sv, pc);
        o_SetTransform(d, D3DTS_PROJECTION, &g_ndcMat);
        return hr;
    }
    if (Logging()) {
        Log("  DP caller=%p fvf=%lx decl=%p vs=%p t=%d sv=%u pc=%u stride=%u\n", _ReturnAddress(), g_fvf, g_vdecl, g_vs, t, sv, pc, g_stride0);
        DumpVB(sv, 4);
        StackScan(_AddressOfReturnAddress());
    }
    return o_DrawPrimitive(d, t, sv, pc);
}
// Fundido a blanco del fondo del menu (BFME2, 15/12 visto en el juego): DIP desde 52054B con 6 vertices (dos triangulos
// sueltos, fvf 142 de 24 bytes, x e y en +-1) que SUMA su color. Antes se buscaban 4 vertices y nunca coincidia. El juego
// cambia el color unas 5 veces por segundo ("nada smooth") y lo dibuja con la camara del menu, que aca se achica (4:3).
// Se dibuja un cuadro propio a toda la pantalla, con el color acercandose de a poco al que pide el juego.
struct VertFundido { float x, y, z; uint8_t c[4]; float u, v; };
static bool FundidoLeer(UINT start, UINT n, VertFundido* v) {
    if (!g_vb0 || n != 6 || g_stride0 != sizeof(VertFundido) || g_fvf != 0x142 || g_vs) return false;
    void* p = nullptr;
    if (FAILED(g_vb0->Lock(g_vbOffset0 + start * g_stride0, n * g_stride0, &p, D3DLOCK_READONLY))) return false;
    memcpy(v, p, n * g_stride0);
    g_vb0->Unlock();
    for (UINT i = 0; i < n; i++)
        if (fabsf(fabsf(v[i].x) - 1.0f) > 1e-3f || fabsf(fabsf(v[i].y) - 1.0f) > 1e-3f || memcmp(v[i].c, v[0].c, 4)) return false;
    return true;
}
static HRESULT FundidoDibujar(IDirect3DDevice9* d, VertFundido* v) {
    static LARGE_INTEGER fr, antes; static float a1[4], a2[4]; float col[4];
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!fr.QuadPart) { QueryPerformanceFrequency(&fr); Log("fundido: blanco del menu a toda la pantalla y parejo\n"); }
    double dt = antes.QuadPart ? (double)(t.QuadPart - antes.QuadPart) / (double)fr.QuadPart : 9.0;
    antes = t;
    // Doble promedio: la diferencia entre los dos adelanta el color, asi no queda atrasado y cuando el juego deja de
    // dibujar el fundido casi no se ve.
    float k = 1.0f - expf((float)(-dt / 0.12));
    for (int i = 0; i < 4; i++) {
        float c = (float)v[0].c[i];
        if (dt > 0.5) a1[i] = a2[i] = c;  // empieza un fundido
        a1[i] += (c - a1[i]) * k;
        a2[i] += (a1[i] - a2[i]) * k;
        float m = a1[i] + 1.5f * (a1[i] - a2[i]);
        col[i] = m < 0.0f ? 0.0f : m > 255.0f ? 255.0f : m;
    }
    for (int n = 0; n < 6; n++) for (int i = 0; i < 4; i++) v[n].c[i] = (uint8_t)(col[i] + 0.5f);
    o_SetTransform(d, D3DTS_PROJECTION, &g_proyMenuOrig);
    HRESULT hr = o_DrawPrimitiveUP(d, D3DPT_TRIANGLELIST, 2, v, sizeof(VertFundido));
    D3DMATRIX q = g_proyMenuOrig; q._11 = q._22 * (float)g_vpH / (float)(g_vpW ? g_vpW : 1);
    o_SetTransform(d, D3DTS_PROJECTION, &q);
    o_SetStreamSource(d, 0, g_vb0, g_vbOffset0, g_stride0);  // DrawPrimitiveUP la deja vacia
    return hr;
}
// BFME1: que formas de dibujar usa el juego en la partida (para redondear personajes). Anota una vez cada combinacion de
// llamador, formato y tipo de buffer, hasta 150 y durante los primeros 10 minutos de partida. [diag] dibujos=no lo apaga.
static bool g_diagDibujos;
static void AnotarDibujo(void* ra, UINT nv, UINT pc) {
    static struct { void* ra; DWORD fvf; UINT st; bool vs; IDirect3DVertexBuffer9* vb; } k[150];
    static int n; static DWORD t0;
    if (!EnPartida() || g_vb1Carga || !g_vb0 || nv < 60) return;
    if (!t0) t0 = GetTickCount();
    if (n >= 150 || GetTickCount() - t0 > 600000) { g_diagDibujos = false; return; }
    for (int i = 0, m = 0; i < n; i++) if (k[i].ra == ra && k[i].fvf == g_fvf && k[i].st == g_stride0 && k[i].vs == (g_vs != nullptr) && (k[i].vb == g_vb0 || ++m >= 4)) return;
    k[n].ra = ra; k[n].fvf = g_fvf; k[n].st = g_stride0; k[n].vs = g_vs != nullptr; k[n].vb = g_vb0; n++;
    D3DVERTEXBUFFER_DESC q = {}; g_vb0->GetDesc(&q);
    Log("dibujo: ra=%p fvf=%lx paso=%u vs=%d uso=%lx pool=%d tam=%u nv=%u pc=%u\n", ra, g_fvf, g_stride0, g_vs != nullptr, q.Usage, q.Pool, q.Size, nv, pc);
}
static HRESULT __stdcall h_DrawIndexedPrimitive(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc) {
    SueloFiltro sueloF(d);
    if (g_diagDibujos) AnotarDibujo(_ReturnAddress(), nv, pc);
    if (bv >= 0) TipMedirVB((UINT)bv + mi, nv);
    if (g_proyMenuActiva && bv >= 0 && t == D3DPT_TRIANGLELIST && pc == 2) {
        VertFundido v[6];
        if (FundidoLeer((UINT)bv + mi, nv, v)) return FundidoDibujar(d, v);
    }
    if (bv >= 0) {
        D3DMATRIX q;
        if (FranjaAncha((UINT)bv + mi, nv, &q)) {
            if (g_loteN && t == D3DPT_TRIANGLELIST && nv == pc * 3) return LoteDibujar(d, (UINT)bv + mi, &q);
            o_SetTransform(d, D3DTS_WORLD, &q);
            HRESULT hr = o_DrawIndexedPrimitive(d, t, bv, mi, nv, si, pc);
            o_SetTransform(d, D3DTS_WORLD, &g_world);
            return hr;
        }
        if (g_noDibujar) return D3D_OK;
    }
    { D3DMATRIX q;
      if (bv >= 0 && Cuadro169(d, (UINT)bv + mi, nv, &q)) {
        o_SetTransform(d, D3DTS_PROJECTION, &q);
        HRESULT hr = o_DrawIndexedPrimitive(d, t, bv, mi, nv, si, pc);
        o_SetTransform(d, D3DTS_PROJECTION, &g_ndcMat);
        return hr;
    } }
    if (bv >= 0 && NdcFullScreen4x3((UINT)bv + mi, nv)) {
        D3DMATRIX q = g_ndcMat; q._11 = g_ndcSqueeze;
        o_SetTransform(d, D3DTS_PROJECTION, &q);
        HRESULT hr = o_DrawIndexedPrimitive(d, t, bv, mi, nv, si, pc);
        o_SetTransform(d, D3DTS_PROJECTION, &g_ndcMat);
        return hr;
    }
    if (Logging()) {
        Log("  DIP caller=%p fvf=%lx decl=%p vs=%p t=%d bv=%d mi=%u nv=%u pc=%u stride=%u\n", _ReturnAddress(), g_fvf, g_vdecl, g_vs, t, bv, mi, nv, pc, g_stride0);
        DumpVB(bv + mi, nv);
        StackScan(_AddressOfReturnAddress());
    }
    return o_DrawIndexedPrimitive(d, t, bv, mi, nv, si, pc);
}
// Lo mismo que FranjaAncha para formas dibujadas desde memoria (DrawPrimitiveUP): el fundido a blanco del menu del
// BFME2 llega por aca. Si cubre toda la pelicula (4:3) y no tiene textura o es una franja, se estira a todo el ancho.
static bool FranjaAnchaUP(const void* v, UINT stride, UINT n, D3DMATRIX* q) {
    if (!g_franjasOn || !g_uiFix || !g_worldPixel || !v || stride < 8 || n == 0 || n > 64) return false;
    int W = AnchoPantalla();
    float sx = EscalaX();
    if (W <= 0 || sx <= 0.0f) return false;
    float w43 = 1024.0f * sx, off = ((float)W - w43) * Ancla();
    if ((float)W - w43 < 1.0f) return false;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (UINT i = 0; i < n; i++) {
        const float* f = (const float*)((const uint8_t*)v + i * stride);
        if (f[0] < x0) x0 = f[0]; if (f[0] > x1) x1 = f[0];
        if (f[1] < y0) y0 = f[1]; if (f[1] > y1) y1 = f[1];
    }
    if (x0 > off + 3.0f || x1 < off + w43 - 3.0f || x0 < off - 3.0f || x1 > off + w43 + 3.0f) return false;
    float H = (float)(g_vpH ? g_vpH : 1);
    bool texChica = true;
    if (g_tex0 && g_tex0->GetType() == D3DRTYPE_TEXTURE) {
        D3DSURFACE_DESC sd;
        if (SUCCEEDED(((IDirect3DTexture9*)g_tex0)->GetLevelDesc(0, &sd))) texChica = sd.Width <= g_texChicaMax && sd.Height <= g_texChicaMax;
    }
    bool franja = (y1 - y0) <= 0.25f * H;
    if (FranjaAnotar()) { g_logFranjas--; Log("franja UP: x %.0f..%.0f y %.0f..%.0f tex=%p chica=%d\n", x0, x1, y0, y1, g_tex0, texChica); }
    if (!franja && !texChica) return false;
    float k = (float)W / w43;
    *q = g_world;
    q->_41 = g_world._41 - off * k * g_world._11;
    q->_11 = g_world._11 * k;
    return true;
}
static HRESULT __stdcall h_DrawPrimitiveUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT pc, const void* v, UINT stride) {
    {
        D3DMATRIX q;
        if (FranjaAnchaUP(v, stride, VertCount(t, pc), &q)) {
            o_SetTransform(d, D3DTS_WORLD, &q);
            HRESULT hr = o_DrawPrimitiveUP(d, t, pc, v, stride);
            o_SetTransform(d, D3DTS_WORLD, &g_world);
            return hr;
        }
    }
    if (Logging()) { Log("  DPUP caller=%p fvf=%lx t=%d pc=%u stride=%u\n", _ReturnAddress(), g_fvf, t, pc, stride); DumpVerts(v, stride, 4); }
    return o_DrawPrimitiveUP(d, t, pc, v, stride);
}
static HRESULT __stdcall h_DrawIndexedPrimitiveUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT mi, UINT nv, UINT pc, const void* i, D3DFORMAT f, const void* v, UINT stride) {
    if (Logging()) { Log("  DIPUP caller=%p fvf=%lx t=%d nv=%u pc=%u stride=%u\n", _ReturnAddress(), g_fvf, t, nv, pc, stride); DumpVerts((const uint8_t*)v + mi * stride, stride, nv); }
    return o_DrawIndexedPrimitiveUP(d, t, mi, nv, pc, i, f, v, stride);
}

static void** g_devVt;  // tabla virtual del dispositivo (ver ReengancharDispositivo)
static void** g_scVt;   // tabla virtual de la cadena de intercambio
// Alt+F4: los juegos no lo atienden en pantalla completa. Un hilo mira el teclado y, si la ventana del juego esta
// al frente, cierra el proceso.
static void EngancharDispositivo();
static DWORD WINAPI HiloAltF4(void*) {
    for (int i = 0;; i++) {
        Sleep(50);
        if (i % 20 == 0) EngancharDispositivo();
        if ((GetAsyncKeyState(VK_F4) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &pid);
            if (pid == GetCurrentProcessId()) {
                Log("altf4: cerrando el juego\n");
                TerminateProcess(GetCurrentProcess(), 0);
            }
        }
    }
}
template <typename T>
static void Hook(void** vt, int idx, T hook, T* orig) {
    DWORD old;
    VirtualProtect(&vt[idx], sizeof(void*), PAGE_EXECUTE_READWRITE, &old);
    if (vt[idx] != (void*)hook) { *orig = (T)vt[idx]; vt[idx] = (void*)hook; }
    VirtualProtect(&vt[idx], sizeof(void*), old, &old);
}

// Pone (o vuelve a poner) todos los ganchos del dispositivo. SAGE-Unlocked (BFME2/RotWK) pisa la tabla virtual con
// los suyos y llama a d3d9 directo, asi que se repite cada segundo desde HiloAltF4: los nuestros quedan delante.
static void EngancharDispositivo() {
    void** vt = g_devVt;
    if (!vt) return;
    void* antes = vt[42];
    Hook(vt, 17, h_Present, &o_Present);
    Hook(vt, 42, h_EndScene, &o_EndScene);
    Hook(vt, 44, h_SetTransform, &o_SetTransform);
    Hook(vt, 47, h_SetViewport, &o_SetViewport);
    Hook(vt, 65, h_SetTexture, &o_SetTexture);
    Hook(vt, 81, h_DrawPrimitive, &o_DrawPrimitive);
    Hook(vt, 82, h_DrawIndexedPrimitive, &o_DrawIndexedPrimitive);
    Hook(vt, 83, h_DrawPrimitiveUP, &o_DrawPrimitiveUP);
    Hook(vt, 84, h_DrawIndexedPrimitiveUP, &o_DrawIndexedPrimitiveUP);
    Hook(vt, 87, h_SetVertexDeclaration, &o_SetVertexDeclaration);
    Hook(vt, 89, h_SetFVF, &o_SetFVF);
    Hook(vt, 92, h_SetVertexShader, &o_SetVertexShader);
    Hook(vt, 94, h_SetVSConstF, &o_SetVSConstF);
    Hook(vt, 100, h_SetStreamSource, &o_SetStreamSource);
    if (g_scVt) Hook(g_scVt, 3, h_SCPresent, &o_SCPresent);
    static bool primera = true;
    if (!primera && antes != (void*)h_EndScene) Log("dispositivo: ganchos repuestos (EndScene estaba en %p)\n", antes);
    primera = false;
}
static HRESULT __stdcall h_CreateDevice(IDirect3D9* self, UINT a, D3DDEVTYPE t, HWND w, DWORD f, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** out) {
    HRESULT hr = o_CreateDevice(self, a, t, w, f, pp, out);
    Log("CreateDevice hr=%lx %ux%u ventana=%d\n", hr, pp ? pp->BackBufferWidth : 0, pp ? pp->BackBufferHeight : 0, pp ? pp->Windowed : -1);
    if (pp && pp->BackBufferWidth && pp->BackBufferHeight) {
        // factor para la escala X global de APT cuando el juego la recalcula (ancho/1024): queda alto/768 * k
        float f = (float)pp->BackBufferHeight / (float)pp->BackBufferWidth * (4.0f / 3.0f) * g_uiK;
        g_sxFactor = f < 1.0f ? f : 1.0f;
        Log("ui: escala X de APT al recalcular x%.3f\n", g_sxFactor);
    }
    if (g_uiFix && pp && pp->BackBufferWidth && pp->BackBufferHeight) {
        float s = (4.0f / 3.0f) * g_uiK * (float)pp->BackBufferHeight / (float)pp->BackBufferWidth;
        g_ndcSqueeze = (g_ndcFix && s < 1.0f) ? s : 1.0f;
        Log("ui: imagenes 2D a %.3f del ancho\n", g_ndcSqueeze);
    }
    if (SUCCEEDED(hr) && g_muestreo && !g_mainThread) {
        StartMuestreo();
    }
    if (SUCCEEDED(hr) && *out) {
        void** vt = *(void***)*out;
        if (!g_devVt) CloseHandle(CreateThread(nullptr, 0, HiloAltF4, nullptr, 0, nullptr));
        g_devVt = vt;
        IDirect3DSwapChain9* sc = nullptr;
        if (SUCCEEDED((*out)->GetSwapChain(0, &sc)) && sc) {
            g_scVt = *(void***)sc;
            Hook(g_scVt, 3, h_SCPresent, &o_SCPresent);
            sc->Release();
        }
        EngancharDispositivo();
        // Lock/Unlock de los vertex buffers (todos comparten la tabla virtual): se engancha con uno de prueba.
        IDirect3DVertexBuffer9* tvb = nullptr;
        if (g_franjasOn)
        if (SUCCEEDED((*out)->CreateVertexBuffer(64, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &tvb, nullptr)) && tvb) {
            void** vvt = *(void***)tvb;
            Hook(vvt, 11, h_VBLock, &o_VBLock);
            Hook(vvt, 12, h_VBUnlock, &o_VBUnlock);
            tvb->Release();
        }
    }
    return hr;
}

#include "juegos.inc"

// ---------------------------------------------------------------------------------------------
// Mouse de muchos Hz (1000 o mas): el bucle de mensajes del juego (PeekMessage NOREMOVE + GetMessage hasta
// vaciar la cola) encuentra un WM_MOUSEMOVE nuevo en cada vuelta y cada uno le cuesta caro (cursor, APT,
// seleccion): el cuadro no termina nunca y los fps caen casi a cero mientras se mueve el mouse.
// Se deja pasar un solo WM_MOUSEMOVE por cuadro (entre dos EndScene, o cada 8 ms si no hay escenas):
// si el siguiente mensaje es otro movimiento, PeekMessage dice "cola vacia" y el juego dibuja. El
// movimiento no se pierde: Windows junta los WM_MOUSEMOVE y el proximo cuadro recibe la posicion final.
// [mouse] filtro=si|no
typedef BOOL(WINAPI* PFN_PeekMessageA)(LPMSG, HWND, UINT, UINT, UINT);
typedef BOOL(WINAPI* PFN_GetMessageA)(LPMSG, HWND, UINT, UINT);
static PFN_PeekMessageA o_PeekMessageA;
static PFN_GetMessageA o_GetMessageA;
static volatile LONG g_moveEnCuadro;  // ya paso un WM_MOUSEMOVE en este cuadro
static DWORD g_moveTick;
static LONG g_movPasados, g_movFrenados;
static DWORD g_movLogTick;
static void MouseNuevoCuadro() { g_moveEnCuadro = 0; }
static void MovePasado() {
    g_moveEnCuadro = 1;
    g_moveTick = GetTickCount();
    g_movPasados++;
}
static void MouseStats() {
    DWORD t = GetTickCount();
    if (!g_movLogTick) g_movLogTick = t;
    if (t - g_movLogTick >= 10000) {
        if (g_movFrenados) Log("mouse: %ld movimientos pasados y %ld postergados en %lu s\n", g_movPasados, g_movFrenados, (t - g_movLogTick) / 1000);
        g_movPasados = g_movFrenados = 0;
        g_movLogTick = t;
    }
}
static BOOL WINAPI h_PeekMessageA(LPMSG m, HWND w, UINT mn, UINT mx, UINT fl) {
    if (g_moveEnCuadro && GetTickCount() - g_moveTick < 8) {
        MSG q;
        if (o_PeekMessageA(&q, w, mn, mx, PM_NOREMOVE | (fl & PM_NOYIELD)) && q.message == WM_MOUSEMOVE) {
            g_movFrenados++;
            MouseStats();
            return FALSE;
        }
    }
    BOOL r = o_PeekMessageA(m, w, mn, mx, fl);
    if (r && m->message == WM_MOUSEMOVE && (fl & PM_REMOVE)) MovePasado();
    return r;
}
static BOOL WINAPI h_GetMessageA(LPMSG m, HWND w, UINT mn, UINT mx) {
    BOOL r = o_GetMessageA(m, w, mn, mx);
    if (r > 0 && m->message == WM_MOUSEMOVE) MovePasado();
    return r;
}
// Cambia una funcion importada por el .exe del juego (tabla de importaciones del modulo principal).
static bool HookImport(const char* dll, const char* fn, void* hook, void** orig) {
    uint8_t* base = (uint8_t*)GetModuleHandleA(nullptr);
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_DATA_DIRECTORY dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dd.VirtualAddress) return false;
    void* real = (void*)GetProcAddress(GetModuleHandleA(dll), fn);
    for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*)(base + dd.VirtualAddress); d->Name; d++) {
        if (_stricmp((char*)(base + d->Name), dll)) continue;
        IMAGE_THUNK_DATA* th = (IMAGE_THUNK_DATA*)(base + d->FirstThunk);
        IMAGE_THUNK_DATA* nm = d->OriginalFirstThunk ? (IMAGE_THUNK_DATA*)(base + d->OriginalFirstThunk) : nullptr;
        for (int i = 0; th[i].u1.Function; i++) {
            bool ok = (real && (void*)th[i].u1.Function == real);
            if (!ok && nm && !(nm[i].u1.Ordinal & IMAGE_ORDINAL_FLAG))
                ok = !strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(base + nm[i].u1.AddressOfData))->Name, fn);
            if (!ok) continue;
            DWORD old;
            VirtualProtect(&th[i].u1.Function, sizeof(void*), PAGE_READWRITE, &old);
            *orig = (void*)th[i].u1.Function;
            th[i].u1.Function = (uintptr_t)hook;
            VirtualProtect(&th[i].u1.Function, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}
// ---------------------------------------------------------------------------------------------
// El juego recorre la lista de modulos del proceso (CreateToolhelp32Snapshot + Module32First/Next) muchas veces
// por cuadro (y mas al pasar el mouse por los botones del menu); cada recorrido mapea y desmapea memoria del
// sistema y con la compatibilidad de Windows XP es todavia mas caro: el menu bajaba a ~3 fps. Se responde con
// una copia de la lista que se renueva cada 2 s. [rendimiento] modulos=si|no
#include <tlhelp32.h>
typedef HANDLE(WINAPI* PFN_Snap)(DWORD, DWORD);
typedef BOOL(WINAPI* PFN_Mod32)(HANDLE, LPMODULEENTRY32);
typedef BOOL(WINAPI* PFN_Close)(HANDLE);
static PFN_Snap o_Snap; static PFN_Mod32 o_ModFirst, o_ModNext; static PFN_Close o_Close;
static std::vector<MODULEENTRY32> g_modCache;
static DWORD g_modCacheTick;
static CRITICAL_SECTION g_csMods;
static std::unordered_map<uintptr_t, size_t> g_snapFalsos;  // handle falso -> proximo indice
static uintptr_t g_snapSig = 0x7E000004;
static LONG g_snapsServidos;
static HANDLE WINAPI h_Snap(DWORD fl, DWORD pid) {
    if (fl != TH32CS_SNAPMODULE || (pid && pid != GetCurrentProcessId())) return o_Snap(fl, pid);
    EnterCriticalSection(&g_csMods);
    DWORD t = GetTickCount();
    if (g_modCache.empty() || t - g_modCacheTick > 2000) {
        HANDLE s = o_Snap(fl, pid);
        if (s != INVALID_HANDLE_VALUE) {
            g_modCache.clear();
            MODULEENTRY32 me = {sizeof(me)};
            for (BOOL ok = o_ModFirst(s, &me); ok; ok = o_ModNext(s, &me)) { g_modCache.push_back(me); me.dwSize = sizeof(me); }
            o_Close(s);
            g_modCacheTick = t;
        }
    }
    uintptr_t h = g_snapSig; g_snapSig += 4; if (g_snapSig > 0x7EFFFFF0) g_snapSig = 0x7E000004;
    g_snapFalsos[h] = 0;
    g_snapsServidos++;
    LeaveCriticalSection(&g_csMods);
    return (HANDLE)h;
}
static BOOL ModSiguiente(HANDLE h, LPMODULEENTRY32 me, bool primero) {
    EnterCriticalSection(&g_csMods);
    auto it = g_snapFalsos.find((uintptr_t)h);
    BOOL r = FALSE;
    if (it != g_snapFalsos.end()) {
        if (primero) it->second = 0;
        if (it->second < g_modCache.size() && me && me->dwSize >= sizeof(MODULEENTRY32)) {
            *me = g_modCache[it->second++]; me->dwSize = sizeof(MODULEENTRY32); r = TRUE;
        } else SetLastError(ERROR_NO_MORE_FILES);
    }
    LeaveCriticalSection(&g_csMods);
    return r;
}
static bool EsFalso(HANDLE h) {
    EnterCriticalSection(&g_csMods);
    bool f = g_snapFalsos.count((uintptr_t)h) != 0;
    LeaveCriticalSection(&g_csMods);
    return f;
}
static BOOL WINAPI h_ModFirst(HANDLE h, LPMODULEENTRY32 me) { return EsFalso(h) ? ModSiguiente(h, me, true) : o_ModFirst(h, me); }
static BOOL WINAPI h_ModNext(HANDLE h, LPMODULEENTRY32 me) { return EsFalso(h) ? ModSiguiente(h, me, false) : o_ModNext(h, me); }
static BOOL WINAPI h_Close(HANDLE h) {
    if ((uintptr_t)h >= 0x7E000000 && (uintptr_t)h < 0x7F000000) {
        EnterCriticalSection(&g_csMods);
        bool f = g_snapFalsos.erase((uintptr_t)h) != 0;
        LeaveCriticalSection(&g_csMods);
        if (f) return TRUE;
    }
    return o_Close(h);
}
typedef void(WINAPI* PFN_Sleep)(DWORD);
static PFN_Sleep o_Sleep;
static LONG g_sleeps; static DWORD g_sleepMs;
static void WINAPI h_Sleep(DWORD ms) {
    DWORD t = timeGetTime();
    o_Sleep(ms);
    g_sleeps++; g_sleepMs += timeGetTime() - t;
}
// El parche 2.22 del BFME1 engancha LoadLibraryA/W/ExA/ExW (stubs en 0xC81FB0..0xC82040) y despues de CADA carga
// vuelve a enganchar todas sus funciones en todos los modulos (0xC821D0 -> 0xC82140 x N, cada uno recorre la lista
// de modulos y reserva memoria). Algo llama a LoadLibrary cientos de veces por segundo (con modulos ya cargados), asi
// que el juego tardaba minutos en arrancar y el menu se trababa. Se vuelve a enganchar solo si el modulo es nuevo.
static const uintptr_t kRehook = 0xC821D0;
static std::unordered_map<uintptr_t, int> g_modsVistos;
static LONG g_rehookSaltados, g_rehookHechos;
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
static DWORD g_cantMods;
static void __cdecl RehookSiNuevo(uintptr_t m) {
    // tambien si cambio la cantidad de modulos cargados (dependencias nuevas que trajo la carga)
    HMODULE lista[1]; DWORD need = 0;
    K32EnumProcessModules(GetCurrentProcess(), lista, sizeof(lista), &need);
    bool cambio = need != g_cantMods;
    g_cantMods = need;
    if (m && !cambio && g_modsVistos.count(m)) { g_rehookSaltados++; return; }
    if (m) g_modsVistos[m] = 1;
    g_rehookHechos++;
    ((void(__cdecl*)())kRehook)();
}
static __declspec(naked) void h_Rehook() {
    __asm {
        push eax
        push ecx
        push edx
        push esi
        call RehookSiNuevo
        add esp, 4
        pop edx
        pop ecx
        pop eax
        ret
    }
}
// [diag] motor=si: anota la tabla virtual del GameEngine y la funcion update (vtable+0x14) que llama execute.
static void __fastcall MiUpdate(void* self) {
    void** vt = *(void***)self;
    static bool una;
    if (!una) {
        una = true;
        Log("motor: this=%p vtable=%p update=%p", self, vt, vt[5]);
        for (int i = -2; i < 14; i++) Log(" [%d]=%p", i, vt[i]);
        Log("\n");
    }
    ((void(__thiscall*)(void*))vt[5])(self);
}
static void InstallMotorDiag(const char* ini) {
    char k[16];
    GetPrivateProfileStringA("diag", "motor", "no", k, sizeof(k), ini);
    if (_stricmp(k, "si")) return;
    uint8_t* p = (uint8_t*)0x46BC2B;
    static const uint8_t orig[] = {0x8B, 0x03, 0x8B, 0xCB, 0xC7, 0x45, 0xFC, 0, 0, 0, 0, 0xFF, 0x50, 0x14, 0xE9};
    if (IsBadReadPtr(p, 19) || memcmp(p, orig, sizeof(orig))) { Log("motor: el ciclo no coincide\n"); return; }
    DWORD old; VirtualProtect(p, 19, PAGE_EXECUTE_READWRITE, &old);
    uint8_t n[19] = {0x8B, 0xCB, 0xC7, 0x45, 0xFC, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0xE9, 0, 0, 0, 0};
    *(int32_t*)(n + 10) = (int32_t)((uintptr_t)MiUpdate - ((uintptr_t)p + 14));
    *(int32_t*)(n + 15) = (int32_t)(0x46BD3C - ((uintptr_t)p + 19));
    memcpy(p, n, 19);
    VirtualProtect(p, 19, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 19);
    Log("motor: ciclo enganchado\n");
}
// [camara] altura=N: altura maxima de la camara. El juego la lee de gamedata.ini (DefaultCameraMinHeight 120 /
// DefaultCameraMaxHeight 300) a TheGlobalData al arrancar; cambiar el .ini en un .big no alcanzo, asi que se busca
// en la memoria el par de floats (120, 300) y se cambia el segundo. Se repite cada 10 s por si se recarga.
static float g_camAltura;
static DWORD WINAPI HiloCamara(void*) {
    const float minH = 120.0f, maxH = 300.0f;
    for (int vuelta = 0;; vuelta++) {
        Sleep(vuelta == 0 ? 15000 : 10000);
        int hits = 0;
        SYSTEM_INFO si; GetSystemInfo(&si);
        uint8_t* p = (uint8_t*)si.lpMinimumApplicationAddress;
        MEMORY_BASIC_INFORMATION mi;
        while (p < (uint8_t*)si.lpMaximumApplicationAddress && VirtualQuery(p, &mi, sizeof(mi))) {
            if (mi.State == MEM_COMMIT && (mi.Type == MEM_PRIVATE || mi.Type == MEM_IMAGE) &&
                (mi.Protect & (PAGE_READWRITE)) && !(mi.Protect & PAGE_GUARD)) {
                float* f = (float*)mi.BaseAddress;
                size_t n = mi.RegionSize / 4;
                __try {
                    for (size_t i = 0; i + 1 < n; i++) {
                        // tercer valor = angulo de la camara (37.5 / 31.25); los pares 120/300 de otras estructuras
                        // (con 100 u otra cosa ahi) no se tocan: en el BFME1 2.22 cambiarlos trababa el zoom
                        // 540 = DefaultCameraMaxHeight del gamedata.ini del 2.22 v7.0.22
                        if (f[i] == minH && (f[i + 1] == maxH || f[i + 1] == g_camAltura || f[i + 1] == 450.0f || f[i + 1] == 540.0f) &&
                            i + 2 < n && f[i + 2] == 37.5f) {
                            // 30/11: solo TheGlobalData (angulo por defecto 37.5). Las copias con 31.25 y basura despues
                            // (camaras del fondo, efectos) tambien tenian 120/300 y cambiarlas trababa el zoom del BFME1.
                            if (vuelta < 2) Log("camara: %p = %.1f %.1f %.2f %.2f %.2f\n", &f[i], f[i], f[i + 1], f[i + 2], f[i + 3], f[i + 4]);
                            f[i + 1] = g_camAltura;
                            hits++;
                        }
                    }
                } __except (1) {}
            }
            p = (uint8_t*)mi.BaseAddress + mi.RegionSize;
        }
        if (vuelta < 2) Log("camara: %d lugares con la altura maxima (puesta en %.0f)\n", hits, g_camAltura);
        // SAGE-Unlocked (BFME2/RotWK) pisa la tabla virtual del dispositivo con sus ganchos y llama a d3d9 directo:
        // se vuelven a poner los nuestros encima (llaman a los suyos).
        if (vuelta < 30) Log("diag: escenas %ld, 3D de la partida hace %lu ms, fondo de menu %ld llamadas, en partida %d\n", g_escenas, g_tJuego3D ? GetTickCount() - g_tJuego3D : 0, InterlockedExchange(&g_menu3DLlamadas, 0), EnPartida() ? 1 : 0);
        if (vuelta > 1000000) break;
    }
    return 0;
}
#include "bfme1_teclado.inc"
#include "rotwk_camara.inc"
static void InstallCamara(const char* ini) {
    char k[16];
    bool b1 = !IsBadReadPtr((void*)0xB42E60, 5) && !memcmp((void*)0xB42E60, "\xA1\x64\x14\x2F\x01", 5);
    GetPrivateProfileStringA("camara", "motor2", "no", k, sizeof(k), ini);  // lo prenden los paquetes de BFME2, Rey Brujo y AotR
    bool rw = !b1 && _stricmp(k, "no") && (EsRotwk() || EsBfme2());
    if (rw) {
        bool b2 = EsBfme2();
        g_dc = b2 ? &kDirBfme2 : &kDirRotwk;
        g_logica2 = b2 ? 0xDFE78C : 0xDE412C;
        g_modoUi = !_stricmp(k, "aotr");
    }
    if (b1 || rw) {
        GetPrivateProfileStringA("teclado", "giro", "1.5", k, sizeof(k), ini);
        float g = (float)atof(k);
        if (fabsf(g) >= 0.1f && fabsf(g) <= 10.0f) g_giroVel = g;
        GetPrivateProfileStringA("teclado", "velocidad", "1.0", k, sizeof(k), ini);
        g = (float)atof(k);
        if (g >= 0.2f && g <= 5.0f) g_wasdVel = g;
        GetPrivateProfileStringA("teclado", "suavidad", "0.07", k, sizeof(k), ini);
        g = (float)atof(k);
        if (g >= 0.005f && g <= 0.5f) g_suave = g;
        GetPrivateProfileStringA("teclado", "wasd", "si", k, sizeof(k), ini);
        if (_stricmp(k, "no")) InstallTeclado();
    }
    GetPrivateProfileStringA("camara", "altura", "450", k, sizeof(k), ini);
    g_camAltura = (float)atof(k);
    if (g_camAltura <= 300.0f || g_camAltura > 2000.0f) { Log("camara: altura sin cambiar\n"); return; }
    // BFME1: el tope lo pone cada mapa; se cambia en el codigo (bfme1_partida.inc) y no hace falta buscar en la memoria
    if (b1) { InstallTopeZoom(g_camAltura); return; }
    if (rw) { InstallTopeZoomRotwk(g_camAltura); InstallPisoZoomRotwk(ini); InstallSombras(ini); return; }
    CreateThread(nullptr, 0, HiloCamara, nullptr, 0, nullptr);
}
static void InstallRehookFix(const char* ini) {
    InstallMotorDiag(ini);
    InstallCamara(ini);
    char k[16];
    GetPrivateProfileStringA("rendimiento", "loadlibrary", "si", k, sizeof(k), ini);
    if (!_stricmp(k, "no")) { Log("loadlibrary: arreglo apagado\n"); return; }
    uint8_t* f = (uint8_t*)kRehook;
    static const uint8_t pro[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0x9C, 0x00, 0x00, 0x00};
    if (IsBadReadPtr(f, sizeof(pro)) || memcmp(f, pro, sizeof(pro))) { Log("loadlibrary: no es el BFME1 2.22, no se toca\n"); return; }
    int n = 0;
    for (uint8_t* p = (uint8_t*)0xC81FB0; p < (uint8_t*)0xC82050; p++) {
        if (p[0] == 0xE8 && (uintptr_t)(p + 5 + *(int32_t*)(p + 1)) == kRehook && p[-2] == 0x8B && p[-1] == 0xF0) {
            DWORD old;
            VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
            *(int32_t*)(p + 1) = (int32_t)((uintptr_t)h_Rehook - ((uintptr_t)p + 5));
            VirtualProtect(p, 5, old, &old);
            n++;
        }
    }
    FlushInstructionCache(GetCurrentProcess(), (void*)0xC81FB0, 0xA0);
    Log("loadlibrary: %d llamadas al reenganche cambiadas (solo con modulos nuevos)\n", n);
}
static void InstallModulosFix(const char* ini) {
    if (g_muestreo) { void* d; o_Sleep = (PFN_Sleep)GetProcAddress(GetModuleHandleA("kernel32.dll"), "Sleep"); HookImport("kernel32.dll", "Sleep", (void*)h_Sleep, &d); }
    char k[16];
    GetPrivateProfileStringA("rendimiento", "modulos", "si", k, sizeof(k), ini);
    if (!_stricmp(k, "no")) { Log("modulos: copia de la lista apagada\n"); return; }
    InitializeCriticalSection(&g_csMods);
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    // los originales: los del sistema (no los de la compatibilidad, que son los lentos)
    o_Snap = (PFN_Snap)GetProcAddress(k32, "CreateToolhelp32Snapshot");
    o_ModFirst = (PFN_Mod32)GetProcAddress(k32, "Module32First");
    o_ModNext = (PFN_Mod32)GetProcAddress(k32, "Module32Next");
    o_Close = (PFN_Close)GetProcAddress(k32, "CloseHandle");
    void* d;
    bool a = HookImport("kernel32.dll", "CreateToolhelp32Snapshot", (void*)h_Snap, &d);
    bool b = HookImport("kernel32.dll", "Module32First", (void*)h_ModFirst, &d);
    bool c = HookImport("kernel32.dll", "Module32Next", (void*)h_ModNext, &d);
    bool e = HookImport("kernel32.dll", "CloseHandle", (void*)h_Close, &d);
    Log("modulos: copia de la lista de modulos %s (%d %d %d %d)\n", (a && b && c && e) ? "instalada" : "INCOMPLETA", a, b, c, e);
}

static void InstallMouseFix(const char* ini) {
    char k[16];
    GetPrivateProfileStringA("mouse", "filtro", "si", k, sizeof(k), ini);
    if (!_stricmp(k, "no")) { Log("mouse: filtro apagado\n"); return; }
    bool a = HookImport("user32.dll", "PeekMessageA", (void*)h_PeekMessageA, (void**)&o_PeekMessageA);
    bool b = HookImport("user32.dll", "GetMessageA", (void*)h_GetMessageA, (void**)&o_GetMessageA);
    if (!a && o_PeekMessageA == nullptr) o_PeekMessageA = (PFN_PeekMessageA)GetProcAddress(GetModuleHandleA("user32.dll"), "PeekMessageA");
    if (!b && o_GetMessageA == nullptr) o_GetMessageA = (PFN_GetMessageA)GetProcAddress(GetModuleHandleA("user32.dll"), "GetMessageA");
    Log("mouse: filtro de movimientos %s (PeekMessageA %d, GetMessageA %d)\n", a ? "instalado" : "NO instalado", a, b);
}

// ---------------------------------------------------------------------------------------------
// [diag] muestreo=si: un hilo mira cada 1 ms donde esta el hilo principal y quien lo llamo (direcciones de
// vuelta validas en la pila) y cada 10 s anota en el log los modulos/funciones mas vistos.
#include <map>
#include <string>
#include <algorithm>
static DWORD g_mainTid;
static std::string ModNombre(uintptr_t a) {
    HMODULE m = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m) || !m) {
        char b[32]; sprintf_s(b, "%08X", (unsigned)a); return b;
    }
    char p[MAX_PATH]; GetModuleFileNameA(m, p, MAX_PATH);
    const char* s = strrchr(p, '\\'); s = s ? s + 1 : p;
    char b[300]; sprintf_s(b, "%s+%X", s, (unsigned)(a - (uintptr_t)m));
    return b;
}
static bool EsSistema(const std::string& n) {
    static const char* sis[] = {"ntdll", "KERNEL", "kernel", "win32u", "USER32", "user32", "GDI32", "gdi32", "Kernel"};
    for (auto s : sis) if (n.compare(0, strlen(s), s) == 0) return true;
    return false;
}
// direccion de vuelta valida: los bytes de antes son un call
static bool PareceVuelta(uintptr_t a) {
    if (a < 0x10000 || a > 0x7FFF0000) return false;
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery((void*)(a - 7), &mi, sizeof(mi)) || !(mi.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE))) return false;
    const uint8_t* p = (const uint8_t*)a;
    __try {
        if (p[-5] == 0xE8) return true;
        if (p[-6] == 0xFF && (p[-5] & 0x38) == 0x10) return true;
        if (p[-2] == 0xFF && (p[-1] & 0x38) == 0x10) return true;
        if (p[-3] == 0xFF && (p[-2] & 0x38) == 0x10) return true;
    } __except (1) {}
    return false;
}
static int LeerPila(uintptr_t esp, uintptr_t* pila, int max) {
    int np = 0;
    __try {
        const uintptr_t* sp = (const uintptr_t*)esp;
        for (int i = 0; i < 4096 && np < max; i++) if (PareceVuelta(sp[i])) pila[np++] = sp[i];
    } __except (1) {}
    return np;
}
// CPU de cada hilo del proceso en los ultimos 10 s; devuelve el mas ocupado que no sea el principal ni este
#include <tlhelp32.h>
static std::map<DWORD, ULONGLONG> g_cpuAntes;
static DWORD RepasarHilos() {
    typedef LONG(WINAPI * PFN_NtQIT)(HANDLE, int, void*, ULONG, ULONG*);
    static PFN_NtQIT q = (PFN_NtQIT)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te = {sizeof(te)};
    std::vector<std::pair<ULONGLONG, DWORD>> v;
    std::map<DWORD, std::string> inicio;
    std::map<DWORD, ULONGLONG> ahora;
    for (BOOL ok = Thread32First(s, &te); ok; ok = Thread32Next(s, &te)) {
        if (te.th32OwnerProcessID != GetCurrentProcessId()) continue;
        HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
        if (!h) continue;
        FILETIME a, b, k, u;
        if (GetThreadTimes(h, &a, &b, &k, &u)) {
            ULONGLONG t = (((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) + (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime);
            ahora[te.th32ThreadID] = t;
            ULONGLONG d = t - (g_cpuAntes.count(te.th32ThreadID) ? g_cpuAntes[te.th32ThreadID] : 0);
            v.push_back({d, te.th32ThreadID});
            void* st = nullptr;
            if (q) q(h, 9, &st, sizeof(st), nullptr);
            inicio[te.th32ThreadID] = ModNombre((uintptr_t)st);
        }
        CloseHandle(h);
    }
    CloseHandle(s);
    g_cpuAntes = ahora;
    std::sort(v.rbegin(), v.rend());
    Log("  hilos (CPU en la ventana):\n");
    DWORD otro = 0;
    for (int i = 0; i < (int)v.size() && i < 8; i++) {
        Log("    %6llu ms  hilo %lu%s  inicio %s\n", v[i].first / 10000, v[i].second, v[i].second == g_mainTid ? " (principal)" : "", inicio[v[i].second].c_str());
        if (!otro && v[i].second != g_mainTid && v[i].second != GetCurrentThreadId()) otro = v[i].second;
    }
    return otro;
}
static DWORD WINAPI HiloMuestreo(void*) {
    std::map<std::string, int> eip, llamador, modulos;
    int n = 0; DWORD t0 = GetTickCount();
    HANDLE objetivo = g_mainThread; DWORD objTid = g_mainTid; int ventana = 0;
    for (;;) {
        Sleep(1);
        if (!objetivo) continue;
        if (SuspendThread(objetivo) == (DWORD)-1) continue;
        CONTEXT c = {}; c.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
        BOOL ok = GetThreadContext(objetivo, &c);
        uintptr_t pila[48]; int np = 0;
        if (ok) np = LeerPila(c.Esp, pila, 48);
        ResumeThread(objetivo);
        if (!ok) continue;
        n++;
        std::string e = ModNombre(c.Eip);
        eip[e]++;
        std::map<std::string, int> vistos;
        std::string mod0 = e.substr(0, e.find('+'));
        vistos[mod0] = 1;
        bool primero = !EsSistema(e);
        if (primero) llamador[e]++;
        for (int i = 0; i < np; i++) {
            std::string s = ModNombre(pila[i]);
            vistos[s.substr(0, s.find('+'))] = 1;
            if (!primero && !EsSistema(s)) { llamador[s + "  (eip " + mod0 + ")"]++; primero = true; }
        }
        for (auto& v : vistos) modulos[v.first]++;
        if (GetTickCount() - t0 >= 10000) {
            auto top = [](std::map<std::string, int>& m, const char* tit, int k) {
                std::vector<std::pair<int, std::string>> v;
                for (auto& x : m) v.push_back({x.second, x.first});
                std::sort(v.rbegin(), v.rend());
                Log("  %s:\n", tit);
                for (int i = 0; i < (int)v.size() && i < k; i++) Log("    %5d  %s\n", v[i].first, v[i].second.c_str());
            };
            Log("muestreo: hilo %lu%s, %d muestras en 10 s (movimientos de mouse %ld, listas de modulos servidas %ld)\n", objTid, objTid == g_mainTid ? " (principal)" : "", n, g_movPasados, g_snapsServidos);
            g_snapsServidos = 0;
            Log("  escenas: %ld en 10 s, la mas larga %lu ms; Sleep: %ld llamadas, %lu ms dentro; reenganches %ld hechos, %ld salteados\n", g_escenas, g_escenaMax, g_sleeps, g_sleepMs, g_rehookHechos, g_rehookSaltados);
            g_rehookHechos = g_rehookSaltados = 0;
            g_escenas = 0; g_escenaMax = 0; g_sleeps = 0; g_sleepMs = 0;
            top(modulos, "modulos en la pila", 15);
            top(eip, "eip", 12);
            top(llamador, "primer llamador fuera del sistema", 15);
            DWORD otro = RepasarHilos();
            // ventanas alternadas: principal / hilo mas ocupado
            if (objetivo != g_mainThread) CloseHandle(objetivo);
            objetivo = g_mainThread; objTid = g_mainTid;
            if ((++ventana & 1) && otro) {
                HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, otro);
                if (h) { objetivo = h; objTid = otro; }
            }
            eip.clear(); llamador.clear(); modulos.clear(); n = 0; t0 = GetTickCount();
        }
    }
}
static void StartMuestreo() {
    g_mainTid = GetCurrentThreadId();
    g_mainThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, g_mainTid);
    CreateThread(nullptr, 0, HiloMuestreo, nullptr, 0, nullptr);
    Log("muestreo: hilo principal %lu\n", g_mainTid);
}

static void Init() {
    if (g_real) return;
    InitializeCriticalSection(&g_csSombras);
    char lp[MAX_PATH];
    GetModuleFileNameA(nullptr, lp, MAX_PATH);
    char* s = strrchr(lp, '\\');
    if (s) strcpy_s(s + 1, MAX_PATH - (s + 1 - lp), "bfme_fix.log");
    g_log = _fsopen(lp, "w", _SH_DENYNO);
    char ini[MAX_PATH];
    strcpy_s(ini, lp);
    s = strrchr(ini, '\\');
    strcpy_s(s + 1, MAX_PATH - (s + 1 - ini), "bfme_fix.ini"); strcpy_s(g_iniRuta, ini);
    // d3d9 real: el de Windows, o DXVK (d3d9_dxvk.dll en la carpeta del juego, [render] dxvk=si) para dibujar
    // con Vulkan y poder usar la generacion de cuadros de NVIDIA (Smooth Motion).
    // [render] traductor = no | dxvk (d3d9_dxvk.dll, Vulkan) | dgvoodoo (d3d9_dgvoodoo.dll + dgVoodoo.conf, DirectX 11)
    char path[MAX_PATH], v[16];
    GetPrivateProfileStringA("render", "traductor", "", v, sizeof(v), ini);
    if (!v[0]) {
        GetPrivateProfileStringA("render", "dxvk", "no", v, sizeof(v), ini);
        strcpy_s(v, !_stricmp(v, "si") ? "dxvk" : "no");
    }
    if (_stricmp(v, "no")) {
        strcpy_s(path, lp);
        char* q = strrchr(path, '\\');
        sprintf_s(q + 1, MAX_PATH - (q + 1 - path), "d3d9_%s.dll", v);
        g_real = LoadLibraryA(path);
    }
    if (!g_real) {
        GetSystemDirectoryA(path, MAX_PATH);  // en un proceso de 32 bits es SysWOW64
        strcat_s(path, "\\d3d9.dll");
        g_real = LoadLibraryA(path);
    }
    g_secs = GetPrivateProfileIntA("diag", "segundos", 0, ini);
    g_scenes = GetPrivateProfileIntA("diag", "escenas", 0, ini);
    g_scenesMax = g_scenes;
    g_logFranjas = GetPrivateProfileIntA("diag", "franjas", 0, ini);
    if (!g_secs) g_frame = 0xFFFFFFF0;  // sin [diag]: no registrar nada
    Log("bfme_fix: d3d9 real=%p registro a los %lu s, %lu escenas\n", g_real, g_secs, g_scenes);
    {
        char m[16];
        GetPrivateProfileStringA("diag", "muestreo", "no", m, sizeof(m), ini);
        g_muestreo = !_stricmp(m, "si");
        if (g_muestreo) Log("muestreo: activo\n");
        GetPrivateProfileStringA("diag", "fps", "no", m, sizeof(m), ini);
        g_diagFps = !_stricmp(m, "si");
        if (g_diagFps) Log("fps: medicion activa\n");
        GetPrivateProfileStringA("diag", "estudio", "no", m, sizeof(m), ini);
        g_diagEstudio = !_stricmp(m, "si");
        GetPrivateProfileStringA("diag", "ayuda", "no", m, sizeof(m), ini);
        g_diagAyuda = !_stricmp(m, "si");
        GetPrivateProfileStringA("diag", "anchos", "no", m, sizeof(m), ini);
        g_diagAnchos = !_stricmp(m, "si");
    }
    InstallFps(ini);
    InstallMouseFix(ini);
    InstallModulosFix(ini);
    InstallRehookFix(ini);
    char k[32];
    GetPrivateProfileStringA("menus", "aspecto", "4:3", k, sizeof(k), ini);
    if (!_stricmp(k, "no")) { Log("ui: correccion apagada\n"); return; }
    g_uiK = !_stricmp(k, "16:9") ? (4.0f / 3.0f) : 1.0f;
    {
        char h[16];
        GetPrivateProfileStringA("menus", "hud_aspecto", k, h, sizeof(h), ini);
        g_hudK = !_stricmp(h, "16:9") ? (4.0f / 3.0f) : !_stricmp(h, "4:3") ? 1.0f : (float)atof(h);
        if (g_hudK < 0.5f || g_hudK > 3.0f) g_hudK = g_uiK;
        Log("ui: proporcion en partida %.3f\n", g_hudK);
    }
    GetPrivateProfileStringA("menus", "letra", "1.0", k, sizeof(k), ini);
    g_fontFactor = (float)atof(k);
    if (g_fontFactor < 0.5f || g_fontFactor > 1.5f) g_fontFactor = 1.0f;
    g_fix3d = GetPrivateProfileIntA("menus", "fondo3d", 1, ini) != 0;
    GetPrivateProfileStringA("menus", "hud", "izquierda", k, sizeof(k), ini);
    g_hud = !_stricmp(k, "centro") ? 0 : !_stricmp(k, "izquierda") ? 1 : 2;
    Log("ui: interfaz de la partida %s\n", g_hud == 0 ? "al centro" : g_hud == 1 ? "a la izquierda" : "a todo el ancho");
    g_diagCuadros = GetPrivateProfileIntA("diag", "cuadros", 0, ini) != 0;
    g_diagProy = GetPrivateProfileIntA("diag", "proyecciones", 0, ini) != 0;
    {
        char l[8];
        GetPrivateProfileStringA("diag", "logica", "no", l, sizeof(l), ini);
        g_diagLogica = !_stricmp(l, "si");
    }
    GetPrivateProfileStringA("menus", "franjas", "si", k, sizeof(k), ini);
    g_franjasOn = _stricmp(k, "no") != 0;
    GetPrivateProfileStringA("menus", "costados", "si", k, sizeof(k), ini);
    g_costadosOn = _stricmp(k, "no") != 0;
    InstallUiFix();
    if (g_esBfme1 && g_costadosOn) InstallCostados();
    GetPrivateProfileStringA("diag", "dibujos", "si", k, sizeof(k), ini);
    g_diagDibujos = g_esBfme1 && _stricmp(k, "no") != 0;
    if (g_esBfme1) {
        char r[MAX_PATH + 40]; strcpy(r, ini);
        char* b = strrchr(r, '\\'); strcpy(b ? b + 1 : r, "!!bfme_texturas_hd_interfaz.big");
        if (GetFileAttributesA(r) != INVALID_FILE_ATTRIBUTES) { g_texChicaMax = 512; Log("ui: interfaz HD\n"); }
    }
    GetPrivateProfileStringA("menus", "suelo_hd", "si", k, sizeof(k), ini);
    g_sueloOn = g_esBfme1 && _stricmp(k, "no") != 0;
    if (g_sueloOn) {  // el paquete va al lado del exe, con las Texturas HD
        char r[MAX_PATH + 32]; strcpy(r, ini);
        char* b = strrchr(r, '\\'); strcpy(b ? b + 1 : r, "bfme_suelo_hd.dat");
        InstallSuelo(r);
    }
}

extern "C" IDirect3D9* WINAPI Direct3DCreate9(UINT sdk) {
    Init();
    typedef IDirect3D9*(WINAPI * F)(UINT);
    F f = (F)GetProcAddress(g_real, "Direct3DCreate9");
    IDirect3D9* d = f ? f(sdk) : nullptr;
    if (d) {
        // Una sola vez: el Tacitus de Age of the Ring pone su gancho encima y llama al nuestro; volver a ponernos delante
        // haria un circulo sin fin (el nuestro llama al suyo y el suyo al nuestro).
        void** vt = *(void***)d;
        Log("Direct3DCreate9: CreateDevice en %p (el nuestro %p, guardado %p)\n", vt[16], (void*)h_CreateDevice, (void*)o_CreateDevice);
        if (!o_CreateDevice) Hook(vt, 16, h_CreateDevice, &o_CreateDevice);
    }
    return d;
}
extern "C" HRESULT WINAPI Direct3DCreate9Ex(UINT sdk, IDirect3D9Ex** out) {
    Init();
    typedef HRESULT(WINAPI * F)(UINT, IDirect3D9Ex**);
    F f = (F)GetProcAddress(g_real, "Direct3DCreate9Ex");
    return f ? f(sdk, out) : E_FAIL;
}
extern "C" int WINAPI D3DPERF_BeginEvent(D3DCOLOR c, LPCWSTR n) { Init(); typedef int(WINAPI * F)(D3DCOLOR, LPCWSTR); F f = (F)GetProcAddress(g_real, "D3DPERF_BeginEvent"); return f ? f(c, n) : 0; }
extern "C" int WINAPI D3DPERF_EndEvent() { Init(); typedef int(WINAPI * F)(); F f = (F)GetProcAddress(g_real, "D3DPERF_EndEvent"); return f ? f() : 0; }
extern "C" void WINAPI D3DPERF_SetMarker(D3DCOLOR c, LPCWSTR n) { Init(); typedef void(WINAPI * F)(D3DCOLOR, LPCWSTR); F f = (F)GetProcAddress(g_real, "D3DPERF_SetMarker"); if (f) f(c, n); }
extern "C" void WINAPI D3DPERF_SetRegion(D3DCOLOR c, LPCWSTR n) { Init(); typedef void(WINAPI * F)(D3DCOLOR, LPCWSTR); F f = (F)GetProcAddress(g_real, "D3DPERF_SetRegion"); if (f) f(c, n); }
extern "C" BOOL WINAPI D3DPERF_QueryRepeatFrame() { Init(); typedef BOOL(WINAPI * F)(); F f = (F)GetProcAddress(g_real, "D3DPERF_QueryRepeatFrame"); return f ? f() : FALSE; }
extern "C" void WINAPI D3DPERF_SetOptions(DWORD o) { Init(); typedef void(WINAPI * F)(DWORD); F f = (F)GetProcAddress(g_real, "D3DPERF_SetOptions"); if (f) f(o); }
extern "C" DWORD WINAPI D3DPERF_GetStatus() { Init(); typedef DWORD(WINAPI * F)(); F f = (F)GetProcAddress(g_real, "D3DPERF_GetStatus"); return f ? f() : 0; }

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }


