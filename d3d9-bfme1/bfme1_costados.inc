// BFME1: ventanas de la partida que ocupan toda la pelicula (Opciones, Guardar...). En 21:9 quedan centradas y a los
// costados se veia la partida con un corte seco (Santiago, 07/12): se oscurece de a poco, desde un poco adentro del borde
// de la ventana hasta el borde de la pantalla. Lo incluyen d3d9proxy.cpp y prueba_partida.cpp.
// El fondo de esas ventanas (menuframeandbg.apt) no son formas 2D: es un modelo W3D (SFE_MenuBkgrnd, SFE_MenuOverlay,
// SFE_MenuFrame...) que dibuja la funcion de los clips "_type=View3D", 863BA0(esquina*, tamanio*, nombre, propiedades),
// registrada por el salto 431980. Se cambia el destino de ese salto. SFE_MenuSpells (Poderes) no ocupa toda la ventana.
static bool g_costadosOn = true;  // [menus] costados=si|no
static float g_cosX0, g_cosX1, g_cosAlfa;
static DWORD g_cosVisto, g_cosT;
// Al cerrar, el juego retrae el fondo durante 1 o 2 s (menuframeandbg.apt: mostrar = _Frame 30 o 50, esconder = _Frame 0 o 1) y
// lo sigue dibujando. Manda lo ultimo que empezo, mostrar o esconder: [modelo][1 = mostrar]
struct CosClip { DWORD t, n; bool marca; };
static CosClip g_cosClip[4][2];
static DWORD g_cosN;       // cuadros
static bool g_cosAbierta;
static bool g_cosMarca, g_cosHubo;  // el modelo se dibujo desde el ultimo cuadro / desde el ultimo oscurecido
static void CostadosLimites(float* x0, float* x1);  // bordes de la pelicula centrada, en pixeles
static bool CostadosEsFondo(const char* p) {
    const char* m = p ? strstr(p, "SFE_Menu") : nullptr;
    return m && (m[8] == 'B' || m[8] == 'O' || m[8] == 'F');
}
static int CostadosModelo(const char* p) {
    const char* m = strstr(p, "SFE_Menu") + 8;
    return *m == 'O' ? 0 : *m == 'B' ? 1 : !strncmp(m, "FrameB", 6) ? 2 : 3;
}
static bool CostadosMuestra(const char* p) {  // "a=b&_frame=N&", sin distinguir mayusculas (860650)
    for (; p && *p; p = strchr(p, '&'), p = p ? p + 1 : p) if (!_strnicmp(p, "_frame=", 7)) return atoi(p + 7) > 1;
    return true;
}
typedef void(__cdecl* PFN_View3D)(const float*, const float*, const char*, const char*);
static void __cdecl h_View3D(const float* a, const float* b, const char* nombre, const char* props) {
    // Pantalla de victoria/derrota (guifx, campaignreview): el modelo iba en la ventana centrada y a los costados se veia el mapa
    // (Santiago, 08/12). Va a todo el ancho; !!bfme_victoria_ancha.big ensancha el fondo oscuro y la luz del modelo.
    const char* vw = props ? strstr(props, "SFE_EvilVW") : nullptr;
    if (props && !vw) vw = strstr(props, "SFE_GoodVW");
    if (vw && a[0] > 1.0f && b[0] > 1.2f * b[1]) {
        float a2[2] = {0.0f, a[1]}, b2[2] = {b[0] + 2.0f * a[0], b[1]};
        static bool dv; if (!dv) { dv = true; Log("victoria: modelo de %.0f,%.0f %.0f,%.0f a todo el ancho (%.0f)\n", a[0], a[1], b[0], b[1], b2[0]); }
        ((PFN_View3D)0x863BA0)(a2, b2, nombre, props);
        return;
    }
    ((PFN_View3D)0x863BA0)(a, b, nombre, props);
    if (!CostadosEsFondo(props)) return;
    static bool dicho;
    if (!dicho) { dicho = true; Log("costados: fondo 3D de ventana (%.0f,%.0f %.0f,%.0f)\n", a[0], a[1], b[0], b[1]); }
    bool mu = CostadosMuestra(props);
    CosClip& c = g_cosClip[CostadosModelo(props)][mu];
    c.marca = true;
    if (mu) g_cosMarca = g_cosHubo = true;
}
static bool InstallCostados() {
    uint8_t* p = (uint8_t*)0x431980;
    static const uint8_t f[] = {0x53, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x18, 0x57};
    if (IsBadReadPtr(p, 5) || p[0] != 0xE9 || *(int32_t*)(p + 1) != 0x863BA0 - 0x431985 || IsBadReadPtr((void*)0x863BA0, 8) || memcmp((void*)0x863BA0, f, 8)) {
        Log("costados: el exe no coincide, no se toca\n");
        return false;
    }
    DWORD old;
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
    *(int32_t*)(p + 1) = (int32_t)((uintptr_t)h_View3D - 0x431985);
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return true;
}
// una vez por cuadro mostrado; enPartida = en partida y sin pantalla de carga
static void CostadosCuadro(bool enPartida) {
    DWORD t = GetTickCount();
    g_cosN++;
    bool mostrar = false, esconder = false, alguno = false;
    for (int m = 0; m < 4; m++) for (int k = 0; k < 2; k++) {
        CosClip& c = g_cosClip[m][k];
        bool vivo = c.n && (t - c.t < 80 || g_cosN - c.n <= 3);  // un tiron no cuenta como ausencia
        if (c.marca) {
            if (!vivo) (k ? mostrar : esconder) = true;
            c.t = t; c.n = g_cosN; vivo = true; c.marca = false;
        } else if (!vivo) c.n = 0;
        if (k && vivo) alguno = true;
    }
    if (mostrar) g_cosAbierta = true; else if (esconder) g_cosAbierta = false;
    if (!alguno) g_cosAbierta = false;
    if (enPartida && g_cosMarca) CostadosLimites(&g_cosX0, &g_cosX1);
    g_cosMarca = g_cosHubo = false;
    float paso = (t - g_cosT) / 180.0f; g_cosT = t;  // aparece en 0,18 s; se va de golpe, apenas empieza a cerrarse
    if (paso > 0.5f) paso = 0.5f;
    g_cosVisto = enPartida && g_cosAbierta;
    g_cosAlfa = !g_cosVisto ? 0.0f : g_cosAlfa + paso > 1.0f ? 1.0f : g_cosAlfa + paso;
}// con la ventana abierta se espera a la escena que la dibujo (si no, se oscureceria dos veces)
static bool CostadosToca() {
    if (g_cosAlfa <= 0.0f || (g_cosVisto && !g_cosHubo)) return false;
    g_cosHubo = false;
    return true;
}
struct CostadoV { float x, y, z, w; D3DCOLOR c; };
// tira de triangulos: adentro del borde 0 -> en el borde 80 % -> en la orilla de la pantalla 96 %
static void CostadosTira(CostadoV v[12], float W, float H) {
    float ad = 0.036f * (g_cosX1 - g_cosX0);  // hasta la columna naranja del marco, sin taparla
    const float xs[2][3] = {{0.0f, g_cosX0, g_cosX0 + ad}, {W, g_cosX1, g_cosX1 - ad}};
    static const float al[3] = {0.96f, 0.80f, 0.0f};
    for (int l = 0; l < 2; l++) for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) {
        CostadoV& q = v[l * 6 + i * 2 + k];
        q.x = xs[l][i] - 0.5f; q.y = (k ? H : 0.0f) - 0.5f; q.z = 0.0f; q.w = 1.0f;
        q.c = D3DCOLOR_ARGB((int)(al[i] * g_cosAlfa * 255.0f + 0.5f), 10, 2, 1);  // casi negro, con un tinte del rojo de la ventana
    }
}
// Cuadrados verdes sobre el minimapa: options.apt los tiene olvidados afuera de la pelicula (forma 150, x -52,5..-27,
// y 540,6..599,7). En 4:3 no se ven nunca; con la ventana centrada en 21:9, si. No se dibujan.
static bool VerdesOpciones(float x0, float x1, float y0, float y1, float izq, float sx, float sy) {
    float a = (x0 - izq) / sx, b = (x1 - izq) / sx, c = y0 / sy, d = y1 / sy;
    return a > -54.0f && b < -25.5f && c > 539.0f && d < 601.2f;
}