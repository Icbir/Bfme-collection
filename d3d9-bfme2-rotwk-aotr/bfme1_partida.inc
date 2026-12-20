// BFME1 2.22: tope del zoom y reconocimiento del cartel de ayuda. Lo incluyen d3d9proxy.cpp y prueba_partida.cpp
// (que ejecuta el codigo real del juego sin abrirlo).

// ---- Zoom -------------------------------------------------------------------------------------------------------
// La rueda llama a acercar/alejar (85B4E0 / 85B510), que llaman a setHeightAboveGround (B42E60). Esa funcion recorta la
// altura entre getMin() y getMax() del objeto de ajustes de la camara (vista + 0x24B8, tabla 0x111E188). getMax (entrada
// 1, 0x111E18C) devuelve el campo +8, que 0xADF2E0 llena con "cameraMaxHeight" DEL MAPA; gamedata.ini solo se usa si el
// mapa no lo trae. Por eso cambiar gamedata/TheGlobalData no servia. Se reemplaza la entrada de la tabla y se agranda el
// valor solo para quien pone la altura del jugador: las camaras de los guiones (cinematicas) siguen con la del mapa.
// 07/12 tarde: con 600 no cambiaba nada porque casi todos los mapas del 2.22 YA traen cameraMaxHeight = 600 (240 de 290).
// Por defecto ahora 850: el terreno se dibuja en una ventana de 129 casillas (1280 unidades) y en 21:9 se ven ~1,38 x
// altura de ancho (tope ~927); el plano lejano (1800) recien corta cerca de 1215. Los mapas con tope chico (Moria 230,
// pensados para adentro) se agrandan en la misma proporcion y no hasta el tope.
static float g_topeZoom;
static float TopeZoom(float m) {
    if (m <= 0.0f || m >= g_topeZoom) return m;
    return m < 500.0f ? m * (g_topeZoom > 600.0f ? g_topeZoom / 600.0f : 1.0f) : g_topeZoom;
}
static bool g_topeZoomLog;
static float __fastcall h_CamGetMax(void* self, void*) {
    float m = *(float*)((uint8_t*)self + 8);
    uintptr_t ra = (uintptr_t)_ReturnAddress();
    if ((ra == 0xB42EF5 || ra == 0xB42F06 || ra == 0xB44CE8) && TopeZoom(m) != m) {
        if (!g_topeZoomLog) { g_topeZoomLog = true; Log("zoom: el mapa permite alejar hasta %.0f, se usa %.0f\n", m, TopeZoom(m)); }
        return TopeZoom(m);
    }
    return m;
}
static bool InstallTopeZoom(float tope) {
    static const uint8_t f1[] = {0xFF, 0x52, 0x04, 0xD8, 0x5E, 0x40}, f2[] = {0xFF, 0x50, 0x04, 0xD9, 0x5E, 0x40};
    uint32_t* e = (uint32_t*)0x111E18C;
    if (IsBadReadPtr(e, 4) || *e != 0x43249D || IsBadReadPtr((void*)0xB42EF2, 24) || memcmp((void*)0xB42EF2, f1, 6) || memcmp((void*)0xB42F03, f2, 6)) {
        Log("zoom: el exe no coincide, no se toca\n");
        return false;
    }
    g_topeZoom = tope;
    DWORD old;
    VirtualProtect(e, 4, PAGE_READWRITE, &old);
    *e = (uint32_t)(uintptr_t)h_CamGetMax;
    VirtualProtect(e, 4, old, &old);
    Log("zoom: tope de la rueda en %.0f\n", tope);
    return true;
}

// ---- Cartel de ayuda --------------------------------------------------------------------------------------------
// Orden de las formas de cada cuadro (registro de estudio del 30/11):
//   partida sin cartel: 0,0  (HUD)  512,677  0,90  276,4  276,90 ...            (a veces 512,384 despues de 512,677)
//   partida con cartel: 0,0  (HUD)  512,677  514,646  512,678.5  512,648  0,90 ...
//   carga:              0,0  512,384  512,398 ... 512,630 ...                   (512,384 ANTES y sin HUD)
// El cartel es lo que viene justo despues de la forma fija 512,677: las formas centradas (x 509.5..516.5). Se corta con
// la tercera forma no centrada (0,90 276,4 276,90), antes de que empiece cualquier menu de la partida.
// Devuelve 0 = otra cosa, 1 = cartel, 2 = la forma fija 512,677 (acompania al cartel si ya estaba a la vista).
static int g_cb1Estado;  // 0 = antes de 512,677; 1 = leyendo el cartel; 2 = terminado
static int g_cb1Otras;
static void CartelB1Cuadro() { g_cb1Estado = 0; g_cb1Otras = 0; }
static int CartelB1(float mx, float my) {
    if (g_cb1Estado == 2) return 0;
    bool centro = mx > 509.5f && mx < 516.5f;
    if (centro && fabsf(my - 384.0f) < 1.0f) { g_cb1Estado = 2; return 0; }
    if (fabsf(mx - 512.0f) < 0.6f && fabsf(my - 677.0f) < 0.4f) { g_cb1Estado = 1; return 2; }
    if (g_cb1Estado != 1) return 0;
    if (centro && my > 480.0f && my < 682.0f) return 1;
    if (++g_cb1Otras >= 3) g_cb1Estado = 2;
    return 0;
}

// ---- Ventanas de la partida (Estado de Jugador, Poderes, menu...) -----------------------------------------------
// Sus piezas de abajo a la izquierda caen en la zona del HUD (x<340, y>490) y se iban contra el borde de la pantalla.
// Registro del 07/12: todo lo del HUD se dibuja antes de las fijas 0,90 276,4 276,90; despues solo quedan 512,384 y
// 512,488, o la ventana abierta (26 a 69 formas). Desde la primera forma que no es fija hasta el fin del cuadro, es ventana.
// Pantalla de carga (cuenta como partida): empieza con 0,0 512,384, sin nada del HUD antes. Todo el cuadro es ventana (la
// esquina de abajo a la izquierda del marco se iba al borde, 07/12) y no se estira ninguna franja (la linea bajo el nombre
// del mapa salia 1,34 veces mas ancha que el marco).
static int g_vb1Estado;   // 0 = antes de 276,90; 1 = despues; 2 = leyendo la ventana; 3 = pantalla de carga
static bool g_vb1Vacio = true;   // en este cuadro solo hubo formas en 0,0
static bool g_vb1Carga;          // este cuadro o el anterior es la pantalla de carga
static int g_vb1Formas;   // formas de la ventana en este cuadro
static bool g_vb1Abierta; // habia ventana en el cuadro anterior
static void VentanaB1Cuadro() { g_vb1Abierta = g_vb1Formas >= 15; g_vb1Carga = g_vb1Estado == 3; g_vb1Estado = 0; g_vb1Formas = 0; g_vb1Vacio = true; }
static bool VentanaB1(float mx, float my) {
    if (g_vb1Estado == 3) return true;
    if (g_vb1Estado == 0) {
        if (g_vb1Vacio && fabsf(mx - 512.0f) < 0.6f && fabsf(my - 384.0f) < 0.6f) { g_vb1Estado = 3; g_vb1Carga = true; return true; }
        if (mx > 1.5f || my > 0.6f) { g_vb1Vacio = false; g_vb1Carga = false; }
        if (fabsf(mx - 276.0f) < 0.6f && fabsf(my - 90.0f) < 0.6f) g_vb1Estado = 1;
        return false;
    }
    if (g_vb1Estado == 1) {
        static const float fijas[][2] = {{0, 0}, {1, 0}, {512, 384}, {513, 384}, {0, 90}, {276, 4}, {276, 90}, {512, 488}};
        for (auto& f : fijas) if (fabsf(mx - f[0]) < 0.6f && fabsf(my - f[1]) < 0.6f) return false;
        if (!g_vb1Abierta && mx < 340.0f && my > 490.0f) return false;  // zona del HUD: sin ventana abierta, sigue siendo HUD
        if (!g_vb1Abierta && mx < 900.0f && my > 685.0f) return false;  // fila de retratos de heroes (ver EsHud)
        g_vb1Estado = 2;
    }
    g_vb1Formas++;
    return true;
}
