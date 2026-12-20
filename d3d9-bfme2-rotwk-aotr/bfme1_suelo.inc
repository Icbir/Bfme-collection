// BFME1 2.22: suelo en alta definicion. Lo incluyen d3d9proxy.cpp y prueba_partida.cpp.
// El juego (FlatHeightMap, tabla 0x111DC88, TheTerrainRenderObject 0x12F7FE0) divide el mapa en cuadros de 16x16 casillas y
// a cada uno le arma en la CPU una textura con las baldosas de terrain.big ya mezcladas: 16 pixeles por casilla (DXT1), o 32
// (A1R5G5B5) si esta muy cerca de la camara. La baldosa original tiene 32 por casilla: casi siempre se ve a la mitad.
// Aca se arma la misma textura con baldosas agrandadas (bfme_suelo_hd.dat, herramientas\bfme\suelo_hd.py) a 32, 64 o 128
// pixeles por casilla segun lo cerca que este, en hilos aparte, y en SetTexture se pone en lugar de la del juego. Mientras
// no esta lista (o si algo no coincide) se ve la del juego. No se toca nada de la memoria del juego.
// Armado original: B4C920 (casilla) = baldosa 8C[], mezcla 90[] (salvo acantilado 94[]), mezcla extra 98[] si gd+40;
// B4A240/B47A30 (mascara de la mezcla, 12 rampas de B47AC0). La fila 0 de la memoria va ABAJO en la textura.
#include <algorithm>
#include <unordered_map>
#include <vector>
static bool g_sueloOn = true;
static float g_sueloFoco = 20000.0f;  // pixeles por casilla a distancia 1 (10 unidades * alto / (2 tan(fov/2)))
static const uint32_t kSueloTope = 100u << 20;

struct SueloIdx { uint64_t h; uint32_t n, cero; };
static HANDLE g_sueloArch = INVALID_HANDLE_VALUE;
static std::vector<SueloIdx> g_sueloIdx;
static uint64_t g_sueloDatos;
static const uint32_t kSueloBaldosa = 32768 + 8192 + 2048;  // BC1 de 256, 128 y 64 (filas ya dadas vuelta)
struct SueloCelda { int baldosa[3]; uint8_t masc[3]; };     // base, mezcla, mezcla extra (-1 = no hay)
struct SueloPropia { uint8_t px[64 * 64 * 4]; };            // baldosa sin version HD: copia de la original
struct SueloTrabajo {
    int cuadro = 0, n = 0, px = 0; uint32_t gen = 0; float dist = 0; void* base = nullptr;
    std::vector<SueloCelda> celdas;
    std::vector<std::vector<uint8_t>> mips;
};
struct SueloCuadroHd { IDirect3DTexture9* t = nullptr; int px = 0; uint32_t bytes = 0; DWORD visto = 0; void* base = nullptr; bool pendiente = false; };

static uint64_t SueloHash(const uint8_t* bgra) {
    uint64_t h = 0xCBF29CE484222325ull;
    const uint32_t* p = (const uint32_t*)bgra;
    for (int i = 0; i < 4096; i++) h = (h ^ (p[i] & 0xFFFFFF)) * 0x100000001B3ull;
    return h;
}
static int SueloBuscar(uint64_t h) {
    auto it = std::lower_bound(g_sueloIdx.begin(), g_sueloIdx.end(), h, [](const SueloIdx& a, uint64_t b) { return a.h < b; });
    return it != g_sueloIdx.end() && it->h == h ? (int)it->n : -1;
}
static bool SueloAbrir(const char* ruta) {
    g_sueloArch = CreateFileA(ruta, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr);
    if (g_sueloArch == INVALID_HANDLE_VALUE) return false;
    uint32_t c[4] = {}; DWORD r = 0;
    LARGE_INTEGER tam = {};
    if (ReadFile(g_sueloArch, c, 16, &r, nullptr) && r == 16 && c[0] == 0x31445348 && c[1] && c[1] < 100000 && c[2] == kSueloBaldosa) {
        g_sueloIdx.resize(c[1]);
        g_sueloDatos = 16 + (uint64_t)c[1] * sizeof(SueloIdx);
        GetFileSizeEx(g_sueloArch, &tam);
        if (ReadFile(g_sueloArch, g_sueloIdx.data(), c[1] * sizeof(SueloIdx), &r, nullptr) && r == c[1] * sizeof(SueloIdx) &&
            (uint64_t)tam.QuadPart >= g_sueloDatos + (uint64_t)c[3] * kSueloBaldosa) return true;
    }
    Log("suelo: %s no es valido\n", ruta);
    g_sueloIdx.clear();
    CloseHandle(g_sueloArch); g_sueloArch = INVALID_HANDLE_VALUE;
    return false;
}
// --- BC1 ---
static void Bc1Colores(const uint8_t* b, uint8_t c[4][3]) {
    uint16_t a = *(const uint16_t*)b, d = *(const uint16_t*)(b + 2);
    const uint16_t v[2] = {a, d};
    for (int i = 0; i < 2; i++) {
        int r = v[i] >> 11, g = (v[i] >> 5) & 63, z = v[i] & 31;
        c[i][0] = (uint8_t)((z << 3) | (z >> 2)); c[i][1] = (uint8_t)((g << 2) | (g >> 4)); c[i][2] = (uint8_t)((r << 3) | (r >> 2));
    }
    for (int k = 0; k < 3; k++) {
        if (a > d) { c[2][k] = (uint8_t)((2 * c[0][k] + c[1][k]) / 3); c[3][k] = (uint8_t)((c[0][k] + 2 * c[1][k]) / 3); }
        else { c[2][k] = (uint8_t)((c[0][k] + c[1][k]) / 2); c[3][k] = 0; }
    }
}
static void Bc1Abrir(const uint8_t* b, uint8_t* o, int paso) {  // o: BGR
    uint8_t c[4][3]; Bc1Colores(b, c);
    uint32_t ix = *(const uint32_t*)(b + 4);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++, ix >>= 2) memcpy(o + y * paso + x * 3, c[ix & 3], 3);
}
static void Bc1Cerrar(const uint8_t* o, int paso, uint8_t* b) {
    int px[16][3], mn[3] = {255, 255, 255}, mx[3] = {}, s[3] = {};
    for (int i = 0; i < 16; i++) for (int k = 0; k < 3; k++) {
        int v = o[(i >> 2) * paso + (i & 3) * 3 + k];
        px[i][k] = v; s[k] += v; if (v < mn[k]) mn[k] = v; if (v > mx[k]) mx[k] = v;
    }
    // eje principal (4 pasadas sobre la covarianza) y extremos por proyeccion
    float m[3] = {s[0] / 16.0f, s[1] / 16.0f, s[2] / 16.0f}, cv[6] = {}, e[3] = {(float)(mx[0] - mn[0]), (float)(mx[1] - mn[1]), (float)(mx[2] - mn[2])};
    for (int i = 0; i < 16; i++) {
        float a = px[i][0] - m[0], g = px[i][1] - m[1], r = px[i][2] - m[2];
        cv[0] += a * a; cv[1] += a * g; cv[2] += a * r; cv[3] += g * g; cv[4] += g * r; cv[5] += r * r;
    }
    for (int t = 0; t < 4; t++) {
        float a = e[0] * cv[0] + e[1] * cv[1] + e[2] * cv[2], g = e[0] * cv[1] + e[1] * cv[3] + e[2] * cv[4], r = e[0] * cv[2] + e[1] * cv[4] + e[2] * cv[5];
        float q = fabsf(a) > fabsf(g) ? fabsf(a) : fabsf(g); if (fabsf(r) > q) q = fabsf(r);
        if (q < 1e-6f) break;
        e[0] = a / q; e[1] = g / q; e[2] = r / q;
    }
    float l = e[0] * e[0] + e[1] * e[1] + e[2] * e[2], pmn = 1e9f, pmx = -1e9f;
    if (l < 1e-9f) { pmn = pmx = 0; l = 1; }
    else for (int i = 0; i < 16; i++) {
        float p = ((px[i][0] - m[0]) * e[0] + (px[i][1] - m[1]) * e[1] + (px[i][2] - m[2]) * e[2]) / l;
        if (p < pmn) pmn = p; if (p > pmx) pmx = p;
    }
    float in = (pmx - pmn) / 16.0f; pmn += in; pmx -= in;
    uint16_t v[2];
    for (int i = 0; i < 2; i++) {
        float p = i ? pmn : pmx; int q[3];
        for (int k = 0; k < 3; k++) { int mxv = k == 1 ? 63 : 31; float f = (m[k] + e[k] * p) * mxv / 255.0f + 0.5f; q[k] = f < 0 ? 0 : f > mxv ? mxv : (int)f; }
        v[i] = (uint16_t)((q[2] << 11) | (q[1] << 5) | q[0]);
    }
    if (v[0] < v[1]) { uint16_t t = v[0]; v[0] = v[1]; v[1] = t; }
    *(uint16_t*)b = v[0]; *(uint16_t*)(b + 2) = v[1];
    uint32_t ix = 0;
    if (v[0] != v[1]) {
        uint8_t c[4][3]; Bc1Colores(b, c);
        for (int i = 0; i < 16; i++) {
            int mejor = 1 << 30, k = 0;
            for (int j = 0; j < 4; j++) {
                int a = px[i][0] - c[j][0], g = px[i][1] - c[j][1], r = px[i][2] - c[j][2], d = a * a + g * g + r * r;
                if (d < mejor) { mejor = d; k = j; }
            }
            ix |= (uint32_t)k << (i * 2);
        }
    }
    *(uint32_t*)(b + 4) = ix;
}
// --- armado (hilos) ---
static CRITICAL_SECTION g_sueloCs;
static HANDLE g_sueloSem;
static std::vector<SueloTrabajo*> g_sueloCola, g_sueloListos;  // con g_sueloCs
static std::vector<SueloPropia*> g_sueloPropias;               // con g_sueloCs; nunca se borran (indice -2-n)
static volatile uint32_t g_sueloGen = 1;

// Mascara de mezcla (B47AC0), 0..1 en (x, y) de la casilla, y = fila de memoria. k = 0..11
static float SueloMascara(int k, float x, float y) {
    bool inv = k >= 6; int t = inv ? k - 6 : k;
    float X = x, Y = y, v;  // rampas de 0 a 1
    switch (t) {
        case 0: v = inv ? X : 1 - X; break;
        case 1: v = inv ? Y : 1 - Y; break;
        case 2: v = (inv ? Y : 1 - Y) + X; break;
        case 3: v = (inv ? Y : 1 - Y) + (1 - X); break;
        case 4: v = (inv ? Y : 1 - Y) + X - 64.0f / 63.0f; break;
        default: v = (inv ? Y : 1 - Y) + (1 - X) - 64.0f / 63.0f; break;
    }
    v = v < 0 ? 0 : v > 1 ? 1 : v;
    return 1 - v;
}
// Un cuarto de baldosa (una casilla) en BC1 a px por casilla, ya dado vuelta. false si no hay version HD
static bool SueloCuarto(int ndx, int tile, int px, std::vector<uint8_t>& tmp, uint8_t* bc) {
    if (ndx < 0) return false;
    int nivel = px == 128 ? 0 : px == 64 ? 1 : 2, lado = px * 2, bf = lado / 4 * 8;
    uint64_t pos = g_sueloDatos + (uint64_t)ndx * kSueloBaldosa + (nivel == 0 ? 0 : nivel == 1 ? 32768 : 40960);
    uint32_t tam = (uint32_t)(lado / 4 * bf); DWORD r = 0;
    OVERLAPPED o = {}; o.Offset = (DWORD)pos; o.OffsetHigh = (DWORD)(pos >> 32);
    if (!ReadFile(g_sueloArch, tmp.data(), tam, &r, &o) || r != tam) { memset(bc, 0, px / 4 * (px / 4) * 8); return true; }
    const uint8_t* s = tmp.data() + ((tile & 1) ? bf / 2 : 0) + ((tile & 2) ? 0 : px / 4 * bf);
    for (int y = 0; y < px / 4; y++) memcpy(bc + y * (bf / 2), s + y * bf, bf / 2);
    return true;
}
static void SueloCuartoRgb(int ndx, int tile, int px, std::vector<uint8_t>& tmp, std::vector<uint8_t>& bc, uint8_t* rgb) {
    if (SueloCuarto(ndx, tile, px, tmp, bc.data())) {
        for (int y = 0; y < px / 4; y++) for (int x = 0; x < px / 4; x++) Bc1Abrir(&bc[(y * (px / 4) + x) * 8], rgb + y * 4 * px * 3 + x * 12, px * 3);
        return;
    }
    SueloPropia* p = nullptr;
    EnterCriticalSection(&g_sueloCs);
    if (-2 - ndx >= 0 && -2 - ndx < (int)g_sueloPropias.size()) p = g_sueloPropias[-2 - ndx];
    LeaveCriticalSection(&g_sueloCs);
    if (!p) { memset(rgb, 0, px * px * 3); return; }
    float e = 32.0f / px; int ox = (tile & 1) ? 32 : 0, oy = (tile & 2) ? 32 : 0;
    for (int y = 0; y < px; y++) for (int x = 0; x < px; x++) {
        float fx = ox + (x + 0.5f) * e - 0.5f, fy = oy + (px - 1 - y + 0.5f) * e - 0.5f;
        fx = fx < 0 ? 0 : fx > 63 ? 63 : fx; fy = fy < 0 ? 0 : fy > 63 ? 63 : fy;
        int x0 = (int)fx, y0 = (int)fy, x1 = x0 < 63 ? x0 + 1 : 63, y1 = y0 < 63 ? y0 + 1 : 63;
        float u = fx - x0, v = fy - y0;
        for (int k = 0; k < 3; k++) {
            float a = p->px[(y0 * 64 + x0) * 4 + k] * (1 - u) + p->px[(y0 * 64 + x1) * 4 + k] * u;
            float b = p->px[(y1 * 64 + x0) * 4 + k] * (1 - u) + p->px[(y1 * 64 + x1) * 4 + k] * u;
            rgb[(y * px + x) * 3 + k] = (uint8_t)(a * (1 - v) + b * v + 0.5f);
        }
    }
}
static void SueloArmar(SueloTrabajo& t, std::vector<uint8_t>* ultimoRgb = nullptr) {
    static thread_local std::vector<uint8_t> tmp(32768), bc(8192), a(128 * 128 * 3), b(128 * 128 * 3);
    std::vector<uint8_t> rgb;
    t.mips.clear();
    for (int px = t.px; px >= 32; px /= 2) {
        int lado = t.n * px, bf = lado / 4 * 8, cb = px / 4 * 8;
        std::vector<uint8_t> m(lado / 4 * bf);
        if (px == 32) rgb.resize(lado * lado * 3);
        for (int cy = 0; cy < t.n; cy++) for (int cx = 0; cx < t.n; cx++) {
            const SueloCelda& c = t.celdas[cy * t.n + cx];
            uint8_t* d = &m[(size_t)(t.n - 1 - cy) * (px / 4) * bf + cx * cb];
            bool solo = c.baldosa[1] == -1 && c.baldosa[2] == -1;
            auto ndx = [&](int i) { int v = c.baldosa[i]; return v >= 0 ? v >> 2 : v == -1 ? -1 : -2 - ((-2 - v) >> 2); };
            auto cuarto = [&](int i) { int v = c.baldosa[i]; return v >= 0 ? v & 3 : (-2 - v) & 3; };
            if (solo && px > 32 && SueloCuarto(ndx(0), cuarto(0), px, tmp, bc.data())) {
                for (int y = 0; y < px / 4; y++) memcpy(d + y * bf, &bc[y * cb], cb);
                continue;
            }
            SueloCuartoRgb(ndx(0), cuarto(0), px, tmp, bc, a.data());
            for (int i = 1; i < 3; i++) {
                if (c.baldosa[i] == -1) continue;
                SueloCuartoRgb(ndx(i), cuarto(i), px, tmp, bc, b.data());
                for (int y = 0; y < px; y++) for (int x = 0; x < px; x++) {
                    float w = SueloMascara(c.masc[i], (float)x / (px - 1), (float)(px - 1 - y) / (px - 1));
                    int q = (int)(w * 256 + 0.5f); uint8_t* o = &a[(y * px + x) * 3]; const uint8_t* s = &b[(y * px + x) * 3];
                    for (int k = 0; k < 3; k++) o[k] = (uint8_t)((s[k] * q + o[k] * (256 - q) + 128) >> 8);
                }
            }
            for (int y = 0; y < px / 4; y++) for (int x = 0; x < px / 4; x++) Bc1Cerrar(&a[(y * 4 * px + x * 4) * 3], px * 3, d + y * bf + x * 8);
            if (px == 32) for (int y = 0; y < px; y++) memcpy(&rgb[((size_t)((t.n - 1 - cy) * px + y) * lado + cx * px) * 3], &a[y * px * 3], px * 3);
        }
        t.mips.push_back(std::move(m));
    }
    if (ultimoRgb) *ultimoRgb = rgb;
    for (int lado = t.n * 16; lado >= 1; lado /= 2) {
        std::vector<uint8_t> r(lado * lado * 3);
        for (int y = 0; y < lado; y++) for (int x = 0; x < lado; x++) for (int k = 0; k < 3; k++) {
            const uint8_t* s = &rgb[((size_t)y * 2 * lado * 2 + x * 2) * 3 + k];
            r[(y * lado + x) * 3 + k] = (uint8_t)((s[0] + s[3] + s[lado * 6] + s[lado * 6 + 3] + 2) >> 2);
        }
        int bl = (lado + 3) / 4;
        std::vector<uint8_t> m(bl * bl * 8);
        for (int y = 0; y < bl; y++) for (int x = 0; x < bl; x++) {
            if (lado >= 4) { Bc1Cerrar(&r[(y * 4 * lado + x * 4) * 3], lado * 3, &m[(y * bl + x) * 8]); continue; }
            uint8_t z[48];
            for (int i = 0; i < 16; i++) memcpy(z + i * 3, &r[((i >> 2) % lado * lado + (i & 3) % lado) * 3], 3);
            Bc1Cerrar(z, 12, m.data());
        }
        t.mips.push_back(std::move(m));
        rgb.swap(r);
    }
}
static DWORD WINAPI HiloSuelo(void*) {
    for (;;) {
        WaitForSingleObject(g_sueloSem, INFINITE);
        for (;;) {
            SueloTrabajo* t = nullptr;
            EnterCriticalSection(&g_sueloCs);
            size_t m = 0;
            for (size_t i = 1; i < g_sueloCola.size(); i++) if (g_sueloCola[i]->dist < g_sueloCola[m]->dist) m = i;
            // no acumular trabajos terminados (memoria) si el juego no los esta tomando
            if (!g_sueloCola.empty() && g_sueloListos.size() < 8) { t = g_sueloCola[m]; g_sueloCola.erase(g_sueloCola.begin() + m); }
            LeaveCriticalSection(&g_sueloCs);
            if (!t) break;
            if (t->gen == g_sueloGen) { try { SueloArmar(*t); } catch (...) { t->mips.clear(); } }  // sin memoria: queda el del juego
            EnterCriticalSection(&g_sueloCs);
            g_sueloListos.push_back(t);
            LeaveCriticalSection(&g_sueloCs);
        }
    }
}
static void SueloHilos() {
    InitializeCriticalSection(&g_sueloCs);
    g_sueloSem = CreateSemaphoreA(nullptr, 0, 1000, nullptr);
    for (int i = 0; i < 3; i++) {
        HANDLE h = CreateThread(nullptr, 256 << 10, HiloSuelo, nullptr, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
        if (h) { SetThreadPriority(h, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(h); }
    }
}
// --- lectura del mapa (hilo del juego) ---
struct SueloTileVista { const uint8_t* p; uint64_t h; int ndx; };
static std::unordered_map<int, SueloTileVista> g_sueloTiles;  // numero de baldosa del mapa -> version HD (se vacia por mapa)
static std::unordered_map<uint64_t, int> g_sueloPropiaPorHash;
static int SueloBaldosa(uint8_t* mapa, int tile) {  // devuelve ndx * 4 + cuarto, negativo (-2 - ...) si es propia, -1 si no hay
    int i = tile / 4;
    if (tile < 0 || i >= 0x1000) return -1;
    const uint8_t* td = *(const uint8_t**)(mapa + 0xA4 + i * 4);
    if (!td) return -1;
    auto it = g_sueloTiles.find(i);
    if (it == g_sueloTiles.end() || it->second.p != td) {
        SueloTileVista v = {td, SueloHash(td + 8), -1};
        v.ndx = SueloBuscar(v.h);
        if (v.ndx < 0) {
            auto q = g_sueloPropiaPorHash.find(v.h);
            if (q == g_sueloPropiaPorHash.end()) {
                SueloPropia* s = new SueloPropia;
                memcpy(s->px, td + 8, sizeof(s->px));
                EnterCriticalSection(&g_sueloCs);
                g_sueloPropias.push_back(s);
                int n = (int)g_sueloPropias.size() - 1;
                LeaveCriticalSection(&g_sueloCs);
                q = g_sueloPropiaPorHash.emplace(v.h, n).first;
            }
            v.ndx = -2 - q->second;
        }
        g_sueloTiles[i] = v;
        it = g_sueloTiles.find(i);
    }
    int n = it->second.ndx;
    return n >= 0 ? n * 4 + (tile & 3) : -2 - ((-2 - n) * 4 + (tile & 3));
}
static uint8_t SueloTipoMascara(const uint8_t* b) {  // B47A30
    int k = b[4] ? 0 : b[5] ? 1 : b[6] ? (b[9] ? 5 : 3) : b[7] ? (b[9] ? 4 : 2) : 0;
    return (uint8_t)(b[8] ? k + 6 : k);
}
static bool SueloLeer(uint8_t* mapa, int ox, int oy, int n, bool extra, std::vector<SueloCelda>& out) {
    int an = *(int*)(mapa + 8), al = *(int*)(mapa + 0xC), tam = *(int*)(mapa + 0x20);
    const int16_t* base = *(const int16_t**)(mapa + 0x8C);
    const int *mez = *(const int**)(mapa + 0x90), *acant = *(const int**)(mapa + 0x94), *ext = *(const int**)(mapa + 0x98);
    const uint8_t *i0 = *(const uint8_t**)(mapa + 0x80A4), *i1 = *(const uint8_t**)(mapa + 0x80A8);
    int corr = *(int*)(mapa + 0x120E4) * an + *(int*)(mapa + 0x120E0), ninfo = (int)((i1 - i0) / 16);
    if (!base || !mez || !acant || !ext || an <= 0 || al <= 0) return false;
    out.resize(n * n);
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
        SueloCelda& c = out[y * n + x];
        c.baldosa[0] = c.baldosa[1] = c.baldosa[2] = -1; c.masc[0] = c.masc[1] = c.masc[2] = 0;
        int X = ox + x, Y = oy + y, i = Y * an + X;
        if (X < 0 || Y < 0 || X >= an || Y >= al || i >= tam) continue;  // fuera del mapa: negro (no se dibuja)
        c.baldosa[0] = SueloBaldosa(mapa, base[i]);
        if (c.baldosa[0] == -1) continue;
        int j = i + corr, m = mez[i], e = ext[i];
        bool ac = j >= 0 && j < tam && acant[j] != 0;
        if (!ac && m > 0 && m < ninfo) { const uint8_t* b = i0 + m * 16; c.baldosa[1] = SueloBaldosa(mapa, *(const uint16_t*)b); c.masc[1] = SueloTipoMascara(b); }
        if (extra && e > 0 && e < ninfo) { const uint8_t* b = i0 + e * 16; c.baldosa[2] = SueloBaldosa(mapa, *(const uint16_t*)b); c.masc[2] = SueloTipoMascara(b); }
    }
    return true;
}
// --- por cuadro de imagen ---
static std::vector<SueloCuadroHd> g_sueloHd;
static std::unordered_map<IDirect3DBaseTexture9*, IDirect3DTexture9*> g_sueloCambio;  // textura del juego -> HD
static uint32_t g_sueloBytes;
static void* g_sueloMapa; static void* g_sueloCuadros;
static void SueloVaciar() {
    g_sueloGen++;
    g_sueloCambio.clear();
    for (auto& h : g_sueloHd) if (h.t) h.t->Release();
    g_sueloHd.clear(); g_sueloBytes = 0; g_sueloTiles.clear(); g_sueloMapa = g_sueloCuadros = nullptr;
    EnterCriticalSection(&g_sueloCs);
    for (auto* t : g_sueloCola) delete t;
    g_sueloCola.clear();
    LeaveCriticalSection(&g_sueloCs);
}
static IDirect3DBaseTexture9* SueloD3d(uint8_t* ref) {  // como D0DC60, sin inicializar nada
    if (!ref) return nullptr;
    uint8_t* q = *(uint8_t**)(ref + 0x14);
    return q ? *(IDirect3DBaseTexture9**)(q + 8) : nullptr;
}
static int SueloNivel(float dist, int tiene) {
    float p = g_sueloFoco / (dist < 1.0f ? 1.0f : dist);
    int q = p > 72 ? 128 : p > 36 ? 64 : 32;
    return tiene > q && p > (tiene == 128 ? 50 : 25) ? tiene : q;  // no ir y venir
}
static void SueloCuadroImp(IDirect3DDevice9* d) {
    uint8_t* ro = *(uint8_t**)0x12F7FE0;
    uint8_t* gd = *(uint8_t**)0x12ED5C8;
    if (!ro || !gd || !EnPartida() || *(uint32_t*)ro != 0x111DC88) { if (g_sueloMapa) SueloVaciar(); return; }
    uint8_t* cu = *(uint8_t**)(ro + 0x30D8);
    int nx = *(int*)(ro + 0x30E0), ny = *(int*)(ro + 0x30E4), n = nx * ny;
    uint8_t* mapa = cu && nx > 0 && ny > 0 && nx < 256 && ny < 256 ? *(uint8_t**)(cu + 0x4C) : nullptr;
    if (!mapa) { if (g_sueloMapa) SueloVaciar(); return; }
    if (mapa != g_sueloMapa || cu != g_sueloCuadros || (int)g_sueloHd.size() != n) {
        SueloVaciar();
        g_sueloMapa = mapa; g_sueloCuadros = cu; g_sueloHd.resize(n);
        Log("suelo: mapa de %d x %d cuadros\n", nx, ny);
    }
    DWORD ahora = GetTickCount();
    // 1) lo que terminaron los hilos: uno por cuadro de imagen (subirla cuesta 1-4 ms)
    for (int k = 0; k < 1; k++) {
        SueloTrabajo* t = nullptr;
        EnterCriticalSection(&g_sueloCs);
        if (!g_sueloListos.empty()) { t = g_sueloListos.front(); g_sueloListos.erase(g_sueloListos.begin()); }
        LeaveCriticalSection(&g_sueloCs);
        if (!t) break;
        ReleaseSemaphore(g_sueloSem, 1, nullptr);  // un hilo pudo parar por tener 8 sin tomar
        if (t->gen == g_sueloGen) g_sueloHd[t->cuadro].pendiente = false;
        if (t->gen == g_sueloGen && !t->mips.empty()) {
            SueloCuadroHd& h = g_sueloHd[t->cuadro];
            IDirect3DTexture9* tx = nullptr;
            UINT lado = t->n * t->px; uint32_t bytes = 0; bool ok = true;
            HRESULT hr = d->CreateTexture(lado, lado, (UINT)t->mips.size(), 0, D3DFMT_DXT1, D3DPOOL_MANAGED, &tx, nullptr);
            for (UINT i = 0; SUCCEEDED(hr) && ok && i < t->mips.size(); i++) {
                D3DLOCKED_RECT r; UINT l = lado >> i; if (!l) l = 1;
                UINT bf = (l + 3) / 4 * 8, filas = (l + 3) / 4;
                ok = SUCCEEDED(tx->LockRect(i, &r, nullptr, 0)) && t->mips[i].size() == bf * filas;
                if (!ok) break;
                for (UINT y = 0; y < filas; y++) memcpy((uint8_t*)r.pBits + y * r.Pitch, &t->mips[i][y * bf], bf);
                tx->UnlockRect(i); bytes += bf * filas;
            }
            if (SUCCEEDED(hr) && ok) {
                if (h.t) { h.t->Release(); g_sueloBytes -= h.bytes; }
                h.t = tx; h.px = t->px; h.bytes = bytes; h.base = t->base; g_sueloBytes += bytes;
                static int avisos; if (avisos < 3) { avisos++; Log("suelo: cuadro %d listo, %d px por casilla (%u KB)\n", t->cuadro, t->px, bytes >> 10); }
            } else {
                if (tx) tx->Release();
                static int f; if (!f++) Log("suelo: no se pudo crear la textura (%lx), queda el suelo original\n", hr);
                g_sueloOn = false; delete t; SueloVaciar(); return;
            }
        }
        delete t;
    }
    // el juego es de 32 bits (2 GB): con poca memoria libre no se arma nada nuevo y se suelta lo que no se ve
    static DWORD tMem; static bool poca;
    if (ahora - tMem > 1000) {
        tMem = ahora;
        MEMORYSTATUSEX ms = {sizeof(ms)};
        bool p = GlobalMemoryStatusEx(&ms) && ms.ullAvailVirtual < (poca ? 420ull : 350ull) << 20;
        if (p != poca) { poca = p; Log("suelo: %s (%u MB libres, %u MB de suelo)\n", p ? "poca memoria, pausa" : "sigue", (unsigned)(ms.ullAvailVirtual >> 20), g_sueloBytes >> 20); }
    }
    // 2) que falta: lo visible segun la distancia, y un anillo alrededor a la minima
    static std::vector<SueloTrabajo*> cola; cola.clear();
    auto pedir = [&](int i, int px, float dist) {
        uint8_t* c = cu + i * 0xC4; SueloCuadroHd& h = g_sueloHd[i];
        void* base = *(void**)(c + 0x2C);
        if (poca || !base || (h.t && h.px == px && h.base == base) || (h.t && h.px > px && h.base == base)) return;
        SueloTrabajo* t = new SueloTrabajo;
        t->cuadro = i; t->px = px; t->dist = h.t ? dist + 10000.0f : dist; t->base = base;  // primero los que no tienen nada
        cola.push_back(t);
    };
    g_sueloCambio.clear();
    for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) {
        int i = y * nx + x; uint8_t* c = cu + i * 0xC4;
        if (*(int*)c == 2) {
            bool cerca = false;
            for (int b = -1; b <= 1 && !cerca; b++) for (int a = -1; a <= 1 && !cerca; a++)
                cerca = x + a >= 0 && x + a < nx && y + b >= 0 && y + b < ny && *(int*)(cu + ((y + b) * nx + x + a) * 0xC4) == 1;
            if (cerca && !g_sueloHd[i].pendiente) pedir(i, 32, 5000.0f);
            continue;
        }
        if (*(int*)c != 1) continue;
        SueloCuadroHd& h = g_sueloHd[i];
        float dist = *(float*)(c + 0x54);
        h.visto = ahora;
        if (!h.pendiente) pedir(i, SueloNivel(dist, h.px), dist);
        if (h.t) {
            IDirect3DBaseTexture9 *t1 = SueloD3d(*(uint8_t**)(c + 0x2C)), *t2 = SueloD3d(*(uint8_t**)(c + 0x30));
            if (t1) g_sueloCambio[t1] = h.t;
            if (t2) g_sueloCambio[t2] = h.t;
        }
    }
    // 3) encolar los mas urgentes (hasta 6 en espera)
    if (!cola.empty()) {
        std::sort(cola.begin(), cola.end(), [](SueloTrabajo* a, SueloTrabajo* b) { return a->dist < b->dist; });
        EnterCriticalSection(&g_sueloCs); size_t en = g_sueloCola.size(); LeaveCriticalSection(&g_sueloCs);
        bool extra = *(int*)(gd + 0x40) != 0;
        for (auto* t : cola) {
            uint8_t* c = cu + t->cuadro * 0xC4;
            t->n = *(int*)(c + 0x48); t->gen = g_sueloGen;
            if (en < 6 && (t->n == 16 || t->n == 8 || t->n == 32) && t->n * t->px <= 4096 && SueloLeer(mapa, *(int*)(c + 0x40), *(int*)(c + 0x44), t->n, extra, t->celdas)) {
                g_sueloHd[t->cuadro].pendiente = true; en++;
                EnterCriticalSection(&g_sueloCs); g_sueloCola.push_back(t); LeaveCriticalSection(&g_sueloCs);
                ReleaseSemaphore(g_sueloSem, 1, nullptr);
            } else delete t;
        }
    }
    // 4) memoria: se suelta lo que hace mas que no se ve
    while (g_sueloBytes > (poca ? 0 : kSueloTope)) {
        int v = -1;
        for (int i = 0; i < n; i++) if (g_sueloHd[i].t && g_sueloHd[i].visto != ahora && (v < 0 || g_sueloHd[i].visto < g_sueloHd[v].visto)) v = i;
        if (v < 0) break;
        g_sueloHd[v].t->Release(); g_sueloBytes -= g_sueloHd[v].bytes;
        bool p = g_sueloHd[v].pendiente; g_sueloHd[v] = SueloCuadroHd(); g_sueloHd[v].pendiente = p;
    }
}
static int SueloFiltroExc(unsigned c) { Log("suelo: excepcion %08x, queda el suelo original\n", c); return 1; }
static void SueloCuadro(IDirect3DDevice9* d) {
    if (!g_sueloOn || g_sueloArch == INVALID_HANDLE_VALUE) return;
    __try { SueloCuadroImp(d); }
    __except (SueloFiltroExc(GetExceptionCode())) { g_sueloOn = false; g_sueloGen++; g_sueloCambio.clear(); }
}
static IDirect3DBaseTexture9* SueloTextura(IDirect3DBaseTexture9* t) {
    if (!t || g_sueloCambio.empty()) return t;
    auto it = g_sueloCambio.find(t);
    return it == g_sueloCambio.end() ? t : it->second;
}
// Etapas que ahora tienen una textura HD (las pone h_SetTexture). Al dibujar se les pone filtro anisotropico y se devuelve lo
// que habia: el juego guarda su propia copia de los estados y no se entera.
static DWORD g_sueloEtapas;
struct SueloFiltro {
    IDirect3DDevice9* d; DWORD et = 0, v[4][4];
    static const D3DSAMPLERSTATETYPE* Tipos() { static const D3DSAMPLERSTATETYPE k[4] = {D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER, D3DSAMP_MAXANISOTROPY}; return k; }
    SueloFiltro(IDirect3DDevice9* dev) : d(dev) {
        static const DWORD q[4] = {D3DTEXF_ANISOTROPIC, D3DTEXF_LINEAR, D3DTEXF_LINEAR, 8};
        for (int s = 0; s < 4 && (g_sueloEtapas >> s); s++) {
            if (!(g_sueloEtapas >> s & 1)) continue;
            bool ok = true;
            for (int i = 0; i < 4; i++) ok = ok && SUCCEEDED(d->GetSamplerState(s, Tipos()[i], &v[s][i]));
            if (!ok) continue;
            for (int i = 0; i < 4; i++) d->SetSamplerState(s, Tipos()[i], q[i]);
            et |= 1u << s;
        }
    }
    ~SueloFiltro() { for (int s = 0; s < 4; s++) if (et >> s & 1) for (int i = 0; i < 4; i++) d->SetSamplerState(s, Tipos()[i], v[s][i]); }
};
static void InstallSuelo(const char* ruta) {
    if (!SueloAbrir(ruta)) { Log("suelo: sin paquete HD, queda el original\n"); g_sueloOn = false; return; }
    SueloHilos();
    Log("suelo: %u baldosas HD\n", (unsigned)g_sueloIdx.size());
}
