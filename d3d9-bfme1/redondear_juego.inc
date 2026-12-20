// Conecta redondear.inc con el juego: reconoce los personajes al dibujarlos y los reemplaza por la version redondeada.
// [render] personajes=si|no, personajes_px = largo minimo de las aristas en la pantalla para tocarlos (9)
#include "redondear.inc"
static float g_redPx = 9.0f, g_redMin = 9.0f;  // pedido y actual (sube solo si un cuadro se pasa de tiempo)
static IDirect3DIndexBuffer9* g_ib;
struct RedClave { IDirect3DIndexBuffer9* ib; UINT si, pc, mi; bool operator==(const RedClave& o) const { return ib == o.ib && si == o.si && pc == o.pc && mi == o.mi; } };
struct RedHash { size_t operator()(const RedClave& k) const { return ((size_t)k.ib >> 4) * 31 + k.si * 7919 + k.pc * 131 + k.mi; } };
static std::unordered_map<RedClave, RedMalla, RedHash> g_redMallas;
static std::unordered_map<IDirect3DIndexBuffer9*, uint32_t> g_redGen;  // sube cada vez que el juego reescribe un buffer de indices
static CRITICAL_SECTION g_csRed;
static double g_redMs, g_redPrepMs, g_redPeor, g_redSuma; static int g_redN, g_redTri, g_redCuadros, g_redMaxN, g_redPreparadas;
static double RedReloj() { static double f; LARGE_INTEGER a; if (f == 0) { QueryPerformanceFrequency(&a); f = 1000.0 / (double)a.QuadPart; } QueryPerformanceCounter(&a); return a.QuadPart * f; }

typedef HRESULT(__stdcall* PFN_SetIndices)(IDirect3DDevice9*, IDirect3DIndexBuffer9*);
typedef HRESULT(__stdcall* PFN_IBLock)(IDirect3DIndexBuffer9*, UINT, UINT, void**, DWORD);
static PFN_SetIndices o_SetIndices;
static PFN_IBLock o_IBLock;
static HRESULT __stdcall h_SetIndices(IDirect3DDevice9* d, IDirect3DIndexBuffer9* ib) { g_ib = ib; return o_SetIndices(d, ib); }
static HRESULT __stdcall h_IBLock(IDirect3DIndexBuffer9* ib, UINT off, UINT n, void** pp, DWORD fl) {
    if (g_redOn && !(fl & D3DLOCK_READONLY)) { EnterCriticalSection(&g_csRed); g_redGen[ib]++; LeaveCriticalSection(&g_csRed); }
    return o_IBLock(ib, off, n, pp, fl);
}
static bool g_redAlternar, g_redPausa;  // [diag] personajes_alternar=1: cada 4 s los prende y los apaga, para comparar
static void RedCuadro() {
    if (g_redAlternar) { bool q = (GetTickCount() / 4000) & 1; if (q != g_redPausa) { g_redPausa = q; Log("personajes: %s\n", q ? "apagados" : "prendidos"); } }
    if (!g_redOn) return;
    if (g_redN) {
        g_redCuadros++; g_redSuma += g_redMs; g_redPeor = (std::max)(g_redPeor, g_redMs); g_redMaxN = (std::max)(g_redMaxN, g_redN);
        // como mucho ~1,5 ms por cuadro: si se pasa, se redondea solo lo mas cercano
        if (g_redMs > 1.5) g_redMin = (std::min)(g_redMin * 1.06f, 200.0f);
    }
    if (g_redMs < 1.0 && g_redMin > g_redPx) g_redMin = (std::max)(g_redMin * 0.99f, g_redPx);
    static DWORD t; DWORD a = GetTickCount();
    if (a - t > 20000) {
        t = a; static int lineas;
        if (g_redCuadros && lineas < 200) { lineas++; Log("personajes: %.2f ms por cuadro (peor %.2f), hasta %d a la vez, %d triangulos, minimo %.0f px, %d mallas (%d preparadas)\n", g_redSuma / g_redCuadros, g_redPeor, g_redMaxN, g_redTri, g_redMin, (int)g_redMallas.size(), g_redPreparadas); }
        g_redCuadros = g_redMaxN = 0; g_redSuma = g_redPeor = 0;
        if (g_redMallas.size() > 3000) g_redMallas.clear();
    }
    g_redMs = g_redPrepMs = 0; g_redN = g_redTri = 0;
}
static bool RedIndices(UINT si, UINT n, std::vector<uint16_t>& ix) {
    D3DINDEXBUFFER_DESC q;
    if (FAILED(g_ib->GetDesc(&q)) || q.Format != D3DFMT_INDEX16 || (q.Usage & D3DUSAGE_DYNAMIC) || q.Pool != D3DPOOL_MANAGED || (si + n) * 2 > q.Size) return false;
    void* p = nullptr; ix.resize(n);
    if (FAILED(o_IBLock(g_ib, si * 2, n * 2, &p, D3DLOCK_READONLY)) || !p) return false;
    memcpy(ix.data(), p, n * 2); g_ib->Unlock();
    return true;
}
static bool RedDibujarImp(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc, HRESULT* hr) {
    if (t != D3DPT_TRIANGLELIST && t != D3DPT_TRIANGLESTRIP) return false;
    if (g_fvf != 0x252 || g_vdecl || g_vs || g_stride0 != kRedPaso || !g_vb0 || !g_ib || !o_IBLock || bv < 0 || pc < 12 || pc > 4000 || nv < 8 || pc * 2 == nv) return false;
    if (g_redPausa || g_worldPixel || g_vpW != (DWORD)AnchoPantalla() || !g_redCamara) return false;
    double t0 = RedReloj();
    EnterCriticalSection(&g_csSombras);
    const uint8_t* v = LeerVertices((UINT)bv + mi, nv);
    LeaveCriticalSection(&g_csSombras);  // los vertices los escribe este mismo hilo: no cambian mientras se dibuja
    if (!v) return false;
    // pixeles por unidad, segun la distancia del primer vertice
    const float* p = RedPos(v, 0); float w[3];
    for (int k = 0; k < 3; k++) w[k] = p[0] * g_world.m[0][k] + p[1] * g_world.m[1][k] + p[2] * g_world.m[2][k] + g_world.m[3][k];
    float z = fabsf(w[0] * g_redVista._13 + w[1] * g_redVista._23 + w[2] * g_redVista._33 + g_redVista._43);
    float ppu = z > 1.0f ? g_redProy._22 * (float)g_vpH * 0.5f / z : 0;
    if (!(ppu > 0.5f)) return false;
    RedClave c = {g_ib, si, pc, mi};
    EnterCriticalSection(&g_csRed); uint32_t gen = g_redGen[g_ib] + 1; LeaveCriticalSection(&g_csRed);
    auto it = g_redMallas.find(c);
    if (it == g_redMallas.end() || it->second.gen != gen) {
        if (ppu < 1.5f || g_redPrepMs > 1.0) return false;  // lejos, o ya se preparo otra en este cuadro: queda para el siguiente
        static std::vector<uint16_t> ix;
        UINT n = t == D3DPT_TRIANGLELIST ? pc * 3 : pc + 2;
        RedMalla& m = g_redMallas[c]; m.util = false; m.gen = gen;
        if (!RedIndices(si, n, ix)) return false;
        bool ok = true;
        for (auto& x : ix) { if (x < mi || x - mi >= nv) { ok = false; break; } x = (uint16_t)(x - mi); }
        if (!ok) return false;
        if (!RedPreparar(m, v, nv, ix.data(), pc, t == D3DPT_TRIANGLESTRIP)) m.gen = 0;
        g_redPreparadas++; g_redPrepMs += RedReloj() - t0;
        it = g_redMallas.find(c); t0 = RedReloj();
    }
    RedMalla& m = it->second; float fuerza = 1;
    if (!m.util || m.nv != nv) return false;
    int N = RedNivel(m.arista * ppu, g_redMin, &fuerza);
    UINT n = N ? RedCalcular(m, v, N, fuerza) : 0;
    if (!n) return false;
    const auto& ix = m.sub[N].idx;
    *hr = o_DrawIndexedPrimitiveUP(d, D3DPT_TRIANGLELIST, 0, n, (UINT)ix.size() / 3, ix.data(), D3DFMT_INDEX16, g_redSalida.data(), kRedPaso);
    // dibujar desde memoria suelta el buffer de vertices y el de indices: se vuelven a poner los del juego
    o_SetStreamSource(d, 0, g_vb0, g_vbOffset0, g_stride0); o_SetIndices(d, g_ib);
    g_redN++; g_redTri += (int)ix.size() / 3; g_redMs += RedReloj() - t0;
    return SUCCEEDED(*hr);
}
static int RedFiltroExc(unsigned c) { Log("personajes: excepcion %08x, quedan los originales\n", c); return 1; }
static bool RedDibujar(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT bv, UINT mi, UINT nv, UINT si, UINT pc, HRESULT* hr) {
    if (!g_redOn || g_fvf != 0x252) return false;
    __try { return RedDibujarImp(d, t, bv, mi, nv, si, pc, hr); }
    __except (RedFiltroExc(GetExceptionCode())) { g_redOn = false; return false; }
}
