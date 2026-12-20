// Subtitulos de las voces ("AutomaticSubtitle", los cuatro juegos). El juego los pone en un recuadro corrido a la derecha
// (x = 42 % del ancho, ancho 53 %) con AudioSubtitleFont = SachaWynter 8, sin agrandar la letra con la resolucion: en 1440 casi no
// se leen (Santiago, 08/12). Se cambian las dos llamadas de la funcion que arma la ventana (RotWK/AotR 450BF0, BFME1 A95B80):
//   - la letra: la de los mensajes del juego (MessageFont, 0x24 antes en TheGlobalLanguageData), alto/72 puntos
//   - la ventana: centrada y 5 lineas (el juego muestra lineas - 2); el borde de abajo queda donde estaba (tambien en cinematicas)
// [menus] subtitulos=no deja los originales.
static char g_iniRuta[MAX_PATH];  // la pone Init
static uint32_t g_subFuente, g_subVentana;
static bool SubAncha(int* W, int* H) {
    *W = AnchoPantalla();
    *H = g_j ? (int)(*(float*)(uintptr_t)g_j->sy * 768.0f + 0.5f) : 0;
    return *W >= 640 && *H >= 480 && *W <= 16384 && *H <= 16384;
}
static void* __fastcall h_SubFuente(void* self, void*, uint8_t* nombre, float tam, uint32_t negrita) {
    typedef void*(__thiscall* F)(void*, void*, float, uint32_t);
    int W, H;
    if (SubAncha(&W, &H)) {
        float t = floorf((float)H / 72.0f + 0.5f);
        void* r = t > tam ? ((F)(uintptr_t)g_subFuente)(self, nombre - 0x24, t, 0) : nullptr;
        if (r) return r;
    }
    return ((F)(uintptr_t)g_subFuente)(self, nombre, tam, negrita);
}
static void* __fastcall h_SubVentana(void* self, void*, void* fuente, float x, float y, int ancho, int lineas, int ms, uint32_t color) {
    typedef void*(__thiscall* F)(void*, void*, float, float, int, int, int, uint32_t);
    int W, H;
    if (SubAncha(&W, &H)) {
        lineas = 5;
        if ((float)W / (float)H > 1.7f) { ancho = (int)(0.38f * (float)W); x = (float)((W - ancho) / 2); }  // en 4:3 el HUD llega hasta ahi
    }
    Log("subtitulos: ventana en x %.0f, abajo %.0f, ancho %d, %d lineas (pantalla %dx%d)\n", x, y, ancho, lineas, W, H);
    return ((F)(uintptr_t)g_subVentana)(self, fuente, x, y, ancho, lineas, ms, color);
}
static void InstallSubtitulos() {
    static const struct { uint32_t l1, f1, l2, f2; } t[] = {
        {0xA95BCF, 0x40ABC3, 0xA95CB8, 0x426AFD},  // BFME1 2.22
        {0x451396, 0x6189E1, 0x451480, 0x660865},  // BFME2 1.06
        {0x450C33, 0x6186E0, 0x450D1D, 0x660539},  // Rey Brujo 2.02 y Age of the Ring
    };
    for (auto& e : t) {
        const uint8_t *a = (const uint8_t*)(uintptr_t)e.l1, *b = (const uint8_t*)(uintptr_t)e.l2;
        if (IsBadReadPtr(a, 5) || IsBadReadPtr(b, 5) || a[0] != 0xE8 || b[0] != 0xE8) continue;
        if ((uint32_t)(e.l1 + 5 + *(const int32_t*)(a + 1)) != e.f1 || (uint32_t)(e.l2 + 5 + *(const int32_t*)(b + 1)) != e.f2) continue;
        g_subFuente = e.f1; g_subVentana = e.f2;
        CallPatch(e.l1, e.f1, (void*)h_SubFuente);
        CallPatch(e.l2, e.f2, (void*)h_SubVentana);
        Log("subtitulos: letra grande y centrados\n");
        return;
    }
    Log("subtitulos: el exe no coincide, no se tocan\n");
}
