// Prueba sin abrir el juego: redondea personajes reales del BFME1 (w3d.big) con redondear.inc, mide y los dibuja con Direct3D 9.
// redondear_prueba.exe <carpeta de salida> modelo...   (cada modelo: original | redondeado, con textura y en gris)
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdint.h>
#include <string>
#include <map>
#include "redondear.inc"
#pragma comment(lib, "d3d9.lib")
#pragma comment(lib, "user32.lib")
#pragma warning(disable : 4996)
typedef std::vector<uint8_t> Datos;
struct Ent { std::string big; uint32_t off, tam; };
static std::map<std::string, Ent> g_arch;
static uint32_t BE(const uint8_t* p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static std::string Minus(std::string s) { for (auto& c : s) c = (char)tolower(c); return s; }
static void Big(const std::string& r) {
    FILE* f = fopen(r.c_str(), "rb"); if (!f) return;
    uint8_t h[16]; fread(h, 1, 16, f); uint32_t n = BE(h + 8), hs = BE(h + 12);
    Datos t(hs + 1024); fread(t.data() + 16, 1, hs, f); fclose(f);
    size_t p = 16;
    for (uint32_t i = 0; i < n && p + 9 < t.size(); i++) {
        Ent e = {r, BE(&t[p]), BE(&t[p + 4])}; std::string s = Minus((char*)&t[p + 8]); p += 9 + s.size();
        size_t b = s.find_last_of("\\/"); g_arch.emplace(b == s.npos ? s : s.substr(b + 1), e);
    }
}
static Datos Leer(const std::string& n) {
    auto it = g_arch.find(Minus(n)); if (it == g_arch.end()) return {};
    Datos d(it->second.tam); FILE* f = fopen(it->second.big.c_str(), "rb"); _fseeki64(f, it->second.off, SEEK_SET); fread(d.data(), 1, d.size(), f); fclose(f); return d;
}
struct M4 { float m[3][4]; };
static M4 Por(const M4& a, const M4& b) {
    M4 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) { r.m[i][j] = j == 3 ? a.m[i][3] : 0; for (int k = 0; k < 3; k++) r.m[i][j] += a.m[i][k] * b.m[k][j]; } return r;
}
static M4 Giro(float x, float y, float z, float w, const float* t) {
    M4 r = {{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), t[0]}, {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), t[1]}, {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), t[2]}}}; return r;
}
template <class F> static void Trozos(const uint8_t* p, const uint8_t* e, F f) {
    while (p + 8 <= e) { uint32_t t = *(uint32_t*)p, s = *(uint32_t*)(p + 4) & 0x7fffffff; if (p + 8 + s > e) break; f(t, p + 8, p + 8 + s); p += 8 + s; }
}
static std::vector<M4> Esqueleto(const std::string& n, float pose) {
    Datos d = Leer(n + ".w3d"); std::vector<M4> M; srand(7);
    Trozos(d.data(), d.data() + d.size(), [&](uint32_t t, const uint8_t* a, const uint8_t* e) { if (t == 0x100) Trozos(a, e, [&](uint32_t t2, const uint8_t* a2, const uint8_t* e2) {
        if (t2 != 0x102) return;
        for (const uint8_t* p = a2; p + 60 <= e2; p += 60) {
            int par = *(int*)(p + 16); const float* tr = (float*)(p + 20); const float* q = (float*)(p + 44);
            M4 m = Giro(q[0], q[1], q[2], q[3], tr);
            if (pose > 0 && par > 0) { float an = pose * (rand() % 201 - 100) / 100.f, s = sinf(an / 2), z[3] = {0, 0, 0}; int ej = rand() % 3; m = Por(m, Giro(ej == 0 ? s : 0, ej == 1 ? s : 0, ej == 2 ? s : 0, cosf(an / 2), z)); }
            M.push_back(par >= 0 && par < (int)M.size() ? Por(M[par], m) : m);
        }
    }); });
    return M;
}
struct Malla { std::string nom, tex; std::vector<float> v; std::vector<uint16_t> ix; UINT nv; };
static void Rec(const uint8_t* a, const uint8_t* e, std::map<uint32_t, std::pair<const uint8_t*, size_t>>& m) {
    Trozos(a, e, [&](uint32_t t, const uint8_t* p, const uint8_t* q) { if (t == 0x38 || t == 0x48 || t == 0x30 || t == 0x31) Rec(p, q, m); else m.emplace(t, std::make_pair(p, (size_t)(q - p))); });
}
static std::vector<Malla> Modelo(const std::string& n, float pose) {
    Datos d = Leer(n + ".w3d"); std::vector<Malla> R; std::string hier; std::map<std::string, int> sub; std::vector<std::map<uint32_t, std::pair<const uint8_t*, size_t>>> ms;
    Trozos(d.data(), d.data() + d.size(), [&](uint32_t t, const uint8_t* a, const uint8_t* e) {
        if (t == 0x700) Trozos(a, e, [&](uint32_t t2, const uint8_t* a2, const uint8_t* e2) {
            if (t2 == 0x701) hier = std::string((char*)a2 + 24, strnlen((char*)a2 + 24, 16));
            if (t2 == 0x702) Trozos(a2, e2, [&](uint32_t t3, const uint8_t* a3, const uint8_t*) { if (t3 == 0x704) { std::string s((char*)a3 + 4, strnlen((char*)a3 + 4, 32)); size_t b = s.rfind('.'); sub[b == s.npos ? s : s.substr(b + 1)] = *(int*)a3; } });
        });
        if (t == 0) { ms.emplace_back(); Rec(a, e, ms.back()); }
    });
    auto M = Esqueleto(hier, pose); if (M.empty()) { float z[3] = {0, 0, 0}; M.push_back(Giro(0, 0, 0, 1, z)); }
    for (auto& m : ms) {
        if (!m.count(0x1f) || !m.count(0x4a) || !m.count(0x32) || !m.count(0x20)) continue;
        uint32_t attr = *(uint32_t*)(m[0x1f].first + 4); std::string nom((char*)m[0x1f].first + 8, strnlen((char*)m[0x1f].first + 8, 16));
        bool piel = (attr & 0xff0000) == 0x20000; if (!piel || !m.count(0xe)) continue;
        Malla r; r.nom = nom; r.tex = Minus((char*)m[0x32].first); r.nv = (UINT)(m[2].second / 12);
        const float *v = (float*)m[2].first, *nn = (float*)m[3].first, *v2 = m.count(0xc00) ? (float*)m[0xc00].first : v, *n2 = m.count(0xc01) ? (float*)m[0xc01].first : nn, *uv = (float*)m[0x4a].first;
        const uint16_t* inf = (uint16_t*)m[0xe].first;
        for (UINT i = 0; i < r.nv; i++) {
            float o[11] = {}; float w[2] = {inf[4 * i + 2] / 100.f, inf[4 * i + 3] / 100.f}; if (w[0] + w[1] < 0.5f) w[0] = 1;
            for (int h = 0; h < 2; h++) if (w[h] > 0) { const M4& A = M[inf[4 * i + h] % M.size()]; const float *p = (h ? v2 : v) + 3 * i, *q = (h ? n2 : nn) + 3 * i; for (int k = 0; k < 3; k++) { o[k] += w[h] * (A.m[k][0] * p[0] + A.m[k][1] * p[1] + A.m[k][2] * p[2] + A.m[k][3]); o[3 + k] += w[h] * (A.m[k][0] * q[0] + A.m[k][1] * q[1] + A.m[k][2] * q[2]); } }
            *(uint32_t*)&o[6] = 0xFFFFFFFF; o[7] = o[9] = uv[2 * i]; o[8] = o[10] = 1 - uv[2 * i + 1];
            o[0] += 1500; o[1] += 2200;  // como en un mapa: coordenadas grandes
            r.v.insert(r.v.end(), o, o + 11);
        }
        const uint8_t* t = m[0x20].first; for (size_t i = 0; i + 32 <= m[0x20].second; i += 32) for (int k = 0; k < 3; k++) r.ix.push_back((uint16_t) * (uint32_t*)(t + i + 4 * k));
        R.push_back(r);
    }
    return R;
}
static IDirect3DDevice9* D;
static IDirect3DTexture9* Textura(const std::string& n) {
    Datos d = Leer(n.substr(0, n.rfind('.')) + ".dds"); if (d.size() < 128) return nullptr;
    UINT h = *(UINT*)&d[12], w = *(UINT*)&d[16], cc = *(UINT*)&d[84]; D3DFORMAT f = (D3DFORMAT)cc; if (cc != '1TXD' && cc != '3TXD' && cc != '5TXD') return nullptr;
    IDirect3DTexture9* s = nullptr; IDirect3DTexture9* t = nullptr; D3DLOCKED_RECT r;
    if (FAILED(D->CreateTexture(w, h, 1, 0, f, D3DPOOL_MANAGED, &t, nullptr))) return nullptr;
    t->LockRect(0, &r, nullptr, 0); UINT fila = (w + 3) / 4 * (cc == '1TXD' ? 8 : 16); for (UINT y = 0; y < (h + 3) / 4 && 128 + (y + 1) * fila <= d.size(); y++) memcpy((uint8_t*)r.pBits + y * r.Pitch, &d[128 + y * fila], fila); t->UnlockRect(0);
    (void)s; return t;
}
static double Ms() { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return a.QuadPart * 1000.0 / f.QuadPart; }
int main(int c, char** a) {
    std::string R = "C:\\BFME\\BFME1\\"; for (auto b : {"!!bfme_texturas_hd.big", "!!bfme_texturas_hd2.big", "_patch222textures.big", "_patch222.big", "w3d.big", "textures.big"}) Big(R + b);
    const int T = 900;
    HWND w = CreateWindowA("STATIC", "x", 0, 0, 0, 64, 64, 0, 0, 0, 0); IDirect3D9* I = Direct3DCreate9(D3D_SDK_VERSION); D3DPRESENT_PARAMETERS pp = {}; pp.Windowed = TRUE; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferWidth = pp.BackBufferHeight = 64; pp.hDeviceWindow = w;
    if (FAILED(I->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &D))) { puts("sin Direct3D"); return 1; }
    IDirect3DSurface9 *rt, *ds, *sm; D->CreateRenderTarget(T * 4, T, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_4_SAMPLES, 0, FALSE, &rt, 0); D->CreateDepthStencilSurface(T * 4, T, D3DFMT_D24X8, D3DMULTISAMPLE_4_SAMPLES, 0, TRUE, &ds, 0);
    IDirect3DSurface9* plano; D->CreateRenderTarget(T * 4, T, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &plano, 0); D->CreateOffscreenPlainSurface(T * 4, T, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &sm, 0);
    int malas = 0;
    for (int q = 2; q < c; q++) {
        auto P0 = Modelo(a[q], 0), P = Modelo(a[q], 0.35f);  // la malla se prepara con una pose y se dibuja con otra, como en el juego
        if (P.empty()) { printf("%s: sin mallas con piel\n", a[q]); continue; }
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}; for (auto& m : P) for (UINT i = 0; i < m.nv; i++) for (int k = 0; k < 3; k++) { float x = m.v[11 * i + k]; if (x < lo[k]) lo[k] = x; if (x > hi[k]) hi[k] = x; }
        float cz = hi[2] - (hi[2] - lo[2]) * .3f, al = (hi[2] - lo[2]) * .62f, cx = (lo[0] + hi[0]) / 2, cy = (lo[1] + hi[1]) / 2;
        D->SetRenderTarget(0, rt); D->SetDepthStencilSurface(ds); D->Clear(0, 0, 3, 0xFF4060A0, 1, 0); D->BeginScene(); D->SetFVF(0x252);
        for (int i = 0; i < 4; i++) {
            D3DVIEWPORT9 vp = {(DWORD)(i * T), 0, (DWORD)T, (DWORD)T, 0, 1}; D->SetViewport(&vp);
            float an = 2.2f, s = sinf(an), k = cosf(an), st = sinf(.35f), ct = cosf(.35f);
            // vista desde arriba y adelante, en coordenadas del mapa
            D3DMATRIX W = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -cx, -cy, -cz, 1}, V = {k, s * st, s * ct, 0, -s, k * st, k * ct, 0, 0, ct, -st, 0, 0, 0, al * 3, 1}, Pr = {6, 0, 0, 0, 0, 6, 0, 0, 0, 0, 1.25f, 1, 0, 0, -al * 2.2f, 0};
            D->SetTransform(D3DTS_WORLD, &W); D->SetTransform(D3DTS_VIEW, &V); D->SetTransform(D3DTS_PROJECTION, &Pr);
            D3DLIGHT9 L = {}; L.Type = D3DLIGHT_DIRECTIONAL; L.Diffuse = {.75f, .75f, .75f, 1}; D3DVECTOR l = {V._13 * .8f + V._11 * .5f, V._23 * .8f + V._21 * .5f, -.6f}; L.Direction = l; D->SetLight(0, &L); D->LightEnable(0, TRUE);
            D3DMATERIAL9 mt = {}; mt.Diffuse = mt.Ambient = {1, 1, 1, 1}; D->SetMaterial(&mt); D->SetRenderState(D3DRS_AMBIENT, 0xFF606060); D->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE); D->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
            D->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR); D->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR); D->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            for (size_t z = 0; z < P.size(); z++) {
                auto& m = P[z]; IDirect3DTexture9* t = i < 2 ? Textura(m.tex) : nullptr; D->SetTexture(0, t); if (!t) D->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
                RedMalla r; double tp = Ms(); bool ok = RedPreparar(r, (uint8_t*)P0[z].v.data(), m.nv, m.ix.data(), (UINT)m.ix.size() / 3, false); tp = Ms() - tp;
                UINT n = 0; if (i & 1) {
                    n = ok ? RedCalcular(r, (uint8_t*)m.v.data(), 3, 1) : 0;
                    if (i == 1) {
                        double t0 = Ms(); for (int y = 0; y < 400; y++) RedCalcular(r, (uint8_t*)m.v.data(), 3, 1); double us = (Ms() - t0) * 2.5;
                        float peor = 0; int nan = 0; for (UINT y = 0; y < n; y++) { const float* f = RedPos(g_redSalida.data(), y); for (int k = 0; k < 6; k++) if (!(fabsf(f[k]) < 1e6f)) nan++; }
                        if (n) { size_t y = 0; for (auto& e : r.sub[3].bordes) { const float *A = RedPos(g_redSalida.data(), e.a), *B = RedPos(g_redSalida.data(), e.b), *F = RedPos(g_redSalida.data(), m.nv + (UINT)y++); float d = 0, L = 0; for (int k = 0; k < 3; k++) { float x = F[k] - (A[k] * e.wa + B[k] * e.wb); d += x * x; L += (A[k] - B[k]) * (A[k] - B[k]); } if (L > 1e-9f) peor = (std::max)(peor, sqrtf(d / L)); } }
                        // grietas: todo borde con dos caras en el original tiene que seguir con dos caras, con los puntos en el mismo lugar
                        int grietas = 0; if (n) { std::map<std::array<uint32_t, 6>, int> E; auto pun = [&](UINT y) { std::array<uint32_t, 3> h; memcpy(h.data(), RedPos(g_redSalida.data(), y), 12); return h; };
                            auto cuenta = [&](const std::vector<uint16_t>& ix) { E.clear(); int sueltos = 0; for (size_t y = 0; y < ix.size(); y += 3) for (int k = 0; k < 3; k++) { auto A = pun(ix[y + k]), B = pun(ix[y + (k + 1) % 3]); if (A == B) continue; if (B < A) std::swap(A, B); E[{A[0], A[1], A[2], B[0], B[1], B[2]}]++; } for (auto& x : E) if (x.second == 1) sueltos++; return sueltos; };
                            int a0 = cuenta(r.tri), a1 = cuenta(r.sub[3].idx); grietas = a1 - 3 * a0; }
                        printf("%-12s %-16s tri %4zu -> %5zu  util %d  arista %.2f  prep %.1f ms  %5.1f us  desvio max %.2f  nan %d  grietas %d  tex %s\n", a[q], m.nom.c_str(), m.ix.size() / 3, n ? r.sub[3].idx.size() / 3 : m.ix.size() / 3, r.util, r.arista, tp, us, peor, nan, grietas, t ? "si" : "no");
                        if (nan || grietas > 0 || peor > 0.5f) malas++;
                    }
                }
                if (n) D->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, n, (UINT)r.sub[3].idx.size() / 3, r.sub[3].idx.data(), D3DFMT_INDEX16, g_redSalida.data(), 44);
                else D->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, m.nv, (UINT)m.ix.size() / 3, m.ix.data(), D3DFMT_INDEX16, m.v.data(), 44);
                if (t) t->Release();
            }
        }
        D->EndScene(); D->StretchRect(rt, 0, plano, 0, D3DTEXF_NONE); D->GetRenderTargetData(plano, sm); D3DLOCKED_RECT k; sm->LockRect(&k, 0, D3DLOCK_READONLY);
        BITMAPFILEHEADER fh = {0x4D42, 54 + (DWORD)T * T * 16, 0, 0, 54}; BITMAPINFOHEADER ih = {40, T * 4, -T, 1, 32}; FILE* f = fopen((std::string(a[1]) + "\\" + a[q] + ".bmp").c_str(), "wb"); fwrite(&fh, 14, 1, f); fwrite(&ih, 40, 1, f); for (int y = 0; y < T; y++) fwrite((uint8_t*)k.pBits + y * k.Pitch, 4, T * 4, f); fclose(f); sm->UnlockRect();
    }
    printf("mallas con problemas: %d\n", malas);
    return malas ? 2 : 0;
}
