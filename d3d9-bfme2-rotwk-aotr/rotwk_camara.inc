// Age of the Ring 10.0 (y Rey Brujo 2.02, el mismo game.dat salvo parches del mod): zoom y 60 fps. Ver bfme1_teclado.inc
// para WASD/QE (kDirRotwk). Todo en memoria: no se cambia ningun archivo del mod.
static bool EsMotor2(uintptr_t dir) {
    static const uint8_t f[] = {0xFF, 0x50, 0x04, 0xD9, 0x46, 0x40, 0xDF, 0xF1};  // call getMax; fld [esi+40]; fcomip
    return !IsBadReadPtr((void*)dir, 8) && !memcmp((void*)dir, f, 8);
}
static bool EsRotwk() { return EsMotor2(0x48CCC0); }
static bool EsBfme2() { return EsMotor2(0x48D37A); }  // BFME2 1.06: tabla BCF670, getMax 8F5F92
// Igual que InstallTopeZoom: 48CBFE (setHeightAboveGround) recorta con getMax (tabla BE5648, entrada 1) = cameraMaxHeight del
// mapa (540 en casi todos los del mod). Solo se agranda para quien pone la altura del jugador.
static uintptr_t g_retZoom;
// Los mapas del BFME2 traen 300 (los del 2.02, 560, y los del mod 540): ahi se usa el tope entero, pero solo jugando.
static float TopeZoom2(float m) { return g_dc == &kDirBfme2 && m > 0.0f && m < g_topeZoom ? (EnPartida() ? g_topeZoom : m) : TopeZoom(m); }
static float __fastcall h_CamGetMaxRotwk(void* self, void*) {
    float m = *(float*)((uint8_t*)self + 8);
    uintptr_t ra = (uintptr_t)_ReturnAddress();
    if ((ra == g_retZoom || ra == g_retZoom + 0x10) && TopeZoom2(m) != m) {
        if (!g_topeZoomLog) { g_topeZoomLog = true; Log("zoom: el mapa permite alejar hasta %.0f, se usa %.0f\n", m, TopeZoom2(m)); }
        return TopeZoom2(m);
    }
    return m;
}
// Lo mismo con el piso (entrada 0, getMin): [camara] minimo. Nunca baja el del mapa ni pasa el tope del mapa.
static float g_pisoZoom;
static float __fastcall h_CamGetMinRotwk(void* self, void*) {
    float m = *(float*)((uint8_t*)self + 4), x = *(float*)((uint8_t*)self + 8);
    uintptr_t ra = (uintptr_t)_ReturnAddress();
    if ((ra == g_retZoom - 0x1B || ra == g_retZoom - 0x0A) && m < g_pisoZoom && x > g_pisoZoom) {
        static float antes = -1.0f;
        if (antes != m) { antes = m; Log("zoom: el mapa permite acercar hasta %.0f, se usa %.0f\n", m, g_pisoZoom); }
        return g_pisoZoom;
    }
    return m;
}
static void InstallPisoZoomRotwk(const char* ini) {
    g_pisoZoom = (float)GetPrivateProfileIntA("camara", "minimo", 0, ini);
    if (g_pisoZoom <= 0.0f) return;
    bool b2 = g_dc == &kDirBfme2;
    uint32_t* e = (uint32_t*)(uintptr_t)(b2 ? 0xBCF670 : 0xBE5648);
    g_retZoom = b2 ? 0x48D37D : 0x48CCC3;
    const uint8_t* l = (const uint8_t*)(g_retZoom - 0x1D);  // call [eax] (getMin)
    if (IsBadReadPtr(e, 4) || *e != (b2 ? 0x852D82u : 0x5F2D3Du) || l[0] != 0xFF || l[1] != 0x10 || l[0x11] != 0xFF || l[0x12] != 0x10) { Log("zoom: piso, el exe no coincide\n"); return; }
    DWORD old;
    VirtualProtect(e, 4, PAGE_READWRITE, &old);
    *e = (uint32_t)(uintptr_t)h_CamGetMinRotwk;
    VirtualProtect(e, 4, old, &old);
    Log("zoom: piso de la rueda en %.0f\n", g_pisoZoom);
}
static void InstallTopeZoomRotwk(float tope) {
    bool b2 = g_dc == &kDirBfme2;
    uint32_t* e = (uint32_t*)(uintptr_t)(b2 ? 0xBCF674 : 0xBE564C);
    g_retZoom = b2 ? 0x48D37D : 0x48CCC3;
    if (IsBadReadPtr(e, 4) || *e != (b2 ? 0x8F5F92u : 0x5F2D41u)) { Log("zoom: el exe no coincide, no se toca\n"); return; }
    g_topeZoom = tope;
    DWORD old;
    VirtualProtect(e, 4, PAGE_READWRITE, &old);
    *e = (uint32_t)(uintptr_t)h_CamGetMaxRotwk;
    VirtualProtect(e, 4, old, &old);
    Log("zoom: tope de la rueda en %.0f\n", tope);
}
// [render] sombras_lejos=si: el mapa de sombras llega hasta MaxViewDistance (1500, environment.ini). Con la camara mas alta, arriba de
// la pantalla quedaba una linea sin sombras (Santiago, 07/12). La distancia crece con la altura de la camara (vista+0x40) y el
// mapa pasa de 2048 a 4096 (detalle UltraAlto) para que no se vean mas borrosas.
static float g_sombraLejos = 1500.0f;
static uint32_t g_sombraIni;
static void SombrasCuadro() {
    if (!g_sombraIni) return;
    __try {
        float base = *(float*)(uintptr_t)g_sombraIni, x = base;
        uint8_t* v = *(uint8_t**)(uintptr_t)g_dc->vista;
        if (v && EnPartida()) x = 3.8f * *(float*)(v + 0x40);
        if (!(x > base)) x = base;
        if (x > 4000.0f) x = 4000.0f;
        g_sombraLejos = x;
        static bool dicho;
        if (!dicho && x > base) { dicho = true; Log("sombras: distancia %.0f (el juego usa %.0f), mapa de %d\n", x, base, *(int*)(uintptr_t)(g_sombraIni - 4)); }
    } __except (1) {}
}
static void InstallSombras(const char* ini) {
    char k[8];
    GetPrivateProfileStringA("render", "sombras_lejos", "no", k, sizeof(k), ini);
    if (_stricmp(k, "si")) return;
    bool b2 = g_dc == &kDirBfme2;
    uint32_t val = b2 ? 0xDB4480 : 0xD99530;
    uint8_t* c = (uint8_t*)(uintptr_t)(b2 ? 0x47CC7A : 0x47C642);   // comiss xmm0,[val]; mov eax,val
    uint8_t* m1 = (uint8_t*)(uintptr_t)(b2 ? 0x47BA67 : 0x47B2E7);  // mov ecx,800
    uint8_t* m2 = (uint8_t*)(uintptr_t)(b2 ? 0x47BE4B : 0x47B6CB);  // mov eax,800
    if (IsBadReadPtr(c, 12) || c[0] != 0x0F || c[1] != 0x2F || c[2] != 0x05 || *(uint32_t*)(c + 3) != val || c[7] != 0xB8 || *(uint32_t*)(c + 8) != val ||
        m1[0] != 0xB9 || *(uint32_t*)(m1 + 1) != 0x800 || m2[0] != 0xB8 || *(uint32_t*)(m2 + 1) != 0x800) { Log("sombras: el exe no coincide\n"); return; }
    struct { uint8_t* p; uint32_t v; } w[] = {{c + 3, (uint32_t)(uintptr_t)&g_sombraLejos}, {c + 8, (uint32_t)(uintptr_t)&g_sombraLejos}, {m1 + 1, 0x1000}, {m2 + 1, 0x1000}};
    for (auto& q : w) {
        DWORD old;
        VirtualProtect(q.p, 4, PAGE_EXECUTE_READWRITE, &old);
        *(uint32_t*)q.p = q.v;
        VirtualProtect(q.p, 4, old, &old);
        FlushInstructionCache(GetCurrentProcess(), q.p, 4);
    }
    g_sombraIni = val;
    Log("sombras: distancia segun la altura de la camara\n");
}
// [rendimiento] fps_unlocker=si: carga CnCFpsUnlocker.dll (SAGE-Unlocked, .NET 4) desde aca. Su dinput8.dll no se puede usar
// porque el mod ya trae otro (Tacitus). Corre antes de crear el dispositivo; los fps salen de SAGEUnlocked.ini.
// (sin metahost.h, que no viene con las Build Tools: se llama por numero de funcion en la tabla COM)
template <typename... A> static HRESULT Com(void* o, int n, A... a) { return ((HRESULT(__stdcall*)(void*, A...))(*(void***)o)[n])(o, a...); }
static void InstallFps(const char* ini) {
    char k[8];
    GetPrivateProfileStringA("rendimiento", "fps_unlocker", "no", k, sizeof(k), ini);
    if (_stricmp(k, "si")) return;
    wchar_t dir[MAX_PATH], dll[MAX_PATH + 32];
    GetModuleFileNameW(nullptr, dir, MAX_PATH);
    wchar_t* b = wcsrchr(dir, L'\\');
    if (b) *b = 0;
    swprintf_s(dll, L"%s\\CnCFpsUnlocker.dll", dir);
    typedef HRESULT(WINAPI * F)(REFCLSID, REFIID, LPVOID*);
    HMODULE m = LoadLibraryW(L"mscoree.dll");
    F crear = m ? (F)GetProcAddress(m, "CLRCreateInstance") : nullptr;
    void *mh = nullptr, *ri = nullptr, *rh = nullptr;
    static const GUID cMeta = {0x9280188d, 0x0e8e, 0x4867, {0xb3, 0x0c, 0x7f, 0xa8, 0x38, 0x84, 0xe8, 0xde}};
    static const GUID iMeta = {0xD332DB9E, 0xB9B3, 0x4125, {0x82, 0x07, 0xA1, 0x48, 0x84, 0xF5, 0x32, 0x16}};
    static const GUID iInfo = {0xBD39D1D2, 0xBA2F, 0x486a, {0x89, 0xB0, 0xB4, 0xB0, 0xCB, 0x46, 0x68, 0x91}};
    static const GUID cHost = {0x90F1A06E, 0x7712, 0x4762, {0x86, 0xB5, 0x7A, 0x5E, 0xBA, 0x6B, 0xDB, 0x02}};
    static const GUID iHost = {0x90F1A06C, 0x7712, 0x4762, {0x86, 0xB5, 0x7A, 0x5E, 0xBA, 0x6B, 0xDB, 0x02}};
    HRESULT hr = crear ? crear(cMeta, iMeta, &mh) : E_FAIL;
    if (SUCCEEDED(hr)) hr = Com(mh, 3, L"v4.0.30319", &iInfo, &ri);
    if (SUCCEEDED(hr)) hr = Com(ri, 9, &cHost, &iHost, &rh);
    if (SUCCEEDED(hr)) hr = Com(rh, 3);
    DWORD r = 0;
    if (SUCCEEDED(hr)) hr = Com(rh, 11, (const wchar_t*)dll, L"SAGEUnlocked.DllEntry", L"Run", (const wchar_t*)dir, &r);
    Log("fps: SAGE-Unlocked hr=%lx resultado=%lu (detalle en SAGEUnlocked.log)\n", hr, r);
}
