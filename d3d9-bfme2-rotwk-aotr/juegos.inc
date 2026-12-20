// ---------------------------------------------------------------------------------------------
// Correccion de los menus (APT), para los tres juegos (BFME1 2.22, BFME2 1.03, RotWK 2.02).
// Cada juego tiene una funcion que recibe la matriz 2x3 de cada forma en coordenadas de la pelicula
// (1024x768) y la pasa a pixeles multiplicando la fila X por ancho/1024 y la fila Y por alto/768.
// En 21:9 eso estira 1.79 veces. Aca se rehace la fila X con escala alto/768 * k y se centra.
//   k = 1      -> menus en 4:3 (su forma original)
//   k = 4/3    -> como en un monitor 16:9
// Las direcciones salen del desensamblado de cada .exe (ver herramientas\bfme y la memoria del proyecto).
struct Juego {
    const char* nombre;
    uint32_t setMatrix;       // funcion que escala la matriz
    uint8_t prologo[12];      // primeros bytes (se copian al trampolin; sin direcciones relativas)
    int nPrologo;
    uint32_t matriz;          // a b c d tx ty (floats)
    uint32_t copiaTx;         // copia de tx que tambien usa el juego
    uint32_t sx, sy, invSx;   // escalas globales
    uint32_t bandera, eps;    // bandera 3=solo traslacion / 1=general, y su tolerancia
    uint32_t anchoPantalla;   // int
    uint32_t mouseLlamada, mouseFuncion;    // call que pasa el mouse (en coordenadas de pelicula) a APT
    uint32_t vista3dLlamada, vista3dFuncion; // call (thiscall ancho, alto) que dimensiona el fondo 3D del menu
};
static const Juego g_juegos[] = {
    {"BFME1 2.22", 0xB833E0, {0x8b, 0x44, 0x24, 0x04, 0x8b, 0x08, 0x89, 0x0d, 0x2c, 0x69, 0x30, 0x01}, 12,
     0x130692C, 0x1306924, 0x12BB86C, 0x12BB870, 0x12BB874, 0x12BB860, 0x1126A68, 0x12D6DB4,
     0x865DC9, 0xC92080, 0x87045E, 0x4482AC},
    {"BFME2 1.03", 0x4A92B0, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x18}, 6,
     0xDE6148, 0xDE6140, 0xDB4CF0, 0xDB4CF4, 0xDB4CF8, 0xDB4CE4, 0xBC93B4, 0xDB5FD4,
     0x622603, 0xACC950, 0x80FC0F, 0x713B87},
    {"RotWK 2.02", 0x4A8CD5, {0x55, 0x8b, 0xec, 0x83, 0xec, 0x18}, 6,
     0xDCBB88, 0xDCBB80, 0xD99DA4, 0xD99DA8, 0xD99DAC, 0xD99D98, 0xBDF308, 0xD9B08C,
     0x622305, 0xAE0AC0, 0x812986, 0x71544E},
};
static const Juego* g_j;

static uint8_t g_tramp[32];
typedef void(__cdecl* PFN_AptSetMatrix)(void*);

static int AnchoPantalla() { return g_j ? *(int*)g_j->anchoPantalla : 0; }

static void __cdecl h_AptSetMatrix(void* m) {
    if (HudCompleto()) {
        // partida: la interfaz como en el juego original (escala global = ancho/1024, sin centrar)
        int W0 = AnchoPantalla();
        if (W0 > 0) { *(float*)g_j->sx = (float)W0 / 1024.0f; *(float*)g_j->invSx = 1024.0f / (float)W0; }
        ((PFN_AptSetMatrix)(void*)g_tramp)(m);
        return;
    }
    ((PFN_AptSetMatrix)(void*)g_tramp)(m);
    float* a = (float*)g_j->matriz;  // a b c d tx ty (ya en pixeles)
    float* b = a + 1; float* c = a + 2; float* dd = a + 3; float* tx = a + 4;
    float sx = *(float*)g_j->sx, sy = *(float*)g_j->sy;
    int W = AnchoPantalla();
    if (sx <= 0.0f || sy <= 0.0f || W <= 0) return;
    // Cada forma se clasifica por su lugar en la pelicula (1024x768): el HUD de la partida (cuarto de abajo a la
    // izquierda, sin menu de pantalla completa abierto) usa la proporcion del HUD (en el 2.22 el minimapa redondo
    // queda ovalado con k=1) y el ancla del HUD; todo lo demas (menus, Poderes, pantalla de carga) va centrado en 4:3.
    float mx = *tx / sx, my = *(a + 5) / sy;
    bool ventana = g_esBfme1 && VentanaB1(mx, my);  // tiene que ver TODAS las formas, en orden
    if (g_modoUi && fabsf(mx - 276.0f) < 1.5f && fabsf(my - 113.0f) < 1.5f) g_pasoHud = true;
    if (g_modoUi && g_pasoHud) ventana = true;
    bool nombre = false;  // cartel con el nombre de una unidad
    if (g_modoUi && g_pasoHud) {
        if (g_pasoNombre && fabsf(mx) < 0.5f && fabsf(my) < 0.5f) g_paso50 = g_pasoAviso = g_pasoNombre = g_nombreVisto = false;  // otra pasada
        bool negro = fabsf(mx - 512.0f) < 1.5f && fabsf(my - 384.0f) < 1.5f && fabsf(*a / sx - 10.24f) < 0.05f;  // fundido de pantalla entera
        bool aviso = g_pasoAviso && my < 90.0f && ((mx > 295.0f && mx < 371.0f) || (mx > 654.0f && mx < 721.0f));
        bool fijo = fabsf(mx - 515.0f) < 1.5f && fabsf(my - 72.0f) < 1.5f;
        nombre = g_pasoNombre && !negro && !aviso && !fijo && EnPartida();
        if (fabsf(mx - 512.0f) < 1.5f && fabsf(my - 50.0f) < 1.5f) g_paso50 = true;
        else if (g_paso50 && fabsf(mx - 517.0f) < 1.5f && fabsf(my - 42.0f) < 1.5f) g_pasoAviso = true;
        else if (g_paso50 && fijo) g_pasoNombre = true;
    }
    bool hud = !ventana && EsHud(mx, my), der = !ventana && !hud && EsHudDerecha(mx, my);
    // Ventana de ayuda de los botones del HUD: con el puntero sobre el HUD, lo que va en la mitad de abajo de la
    // pelicula acompania al HUD (si no, la ayuda queda en el medio de la pantalla, lejos del boton).
    // Lo mismo con la columna de la derecha: la ayuda va contra el borde derecho. La ayuda conserva su proporcion (aspecto).
    // El puntero se lee de Windows (el juego no siempre pasa por h_AptMouse al solo mover el mouse).
    // Registro del 26/11 (RotWK): el juego pone esa ventana en un lugar FIJO de la pelicula (x 379..658, y 469..616),
    // no junto al puntero. Se mueve entera: sus formas de este cuadro se juntan en g_tipAcc* y, con el rectangulo del
    // cuadro anterior (g_tipRef*), se traslada para que quede al lado del puntero y dentro de la pantalla.
    int b1 = g_esBfme1 ? CartelB1(mx, my) : 0;  // tiene que ver TODAS las formas, en orden
    if (!g_modoUi && !g_esBfme1 && mx > 200.0f && mx < 850.0f && my > 60.0f && my < 440.0f) g_centroN++;  // ver TipNuevoCuadro
    if (g_modoUi && !hud && !der && mx > 200.0f && mx < 850.0f && my > 60.0f && my < 440.0f && !g_pasoAviso && !g_pasoNombre && EnPartida()) { g_centroN++; g_cosHubo = true; }
    bool ayuda = false;
    float cursorPx = 0.0f, cursorPy = 0.0f;
    if (!hud && !der && EnPartida() && !MenuEnPartida() && my > 300.0f && mx < 800.0f) {
        POINT pt;
        if (GetCursorPos(&pt)) {
            cursorPx = (float)pt.x; cursorPy = (float)pt.y;
            float py = cursorPy / sy;
            float sh = sy * g_hudK;
            float mh = (cursorPx - ((float)W - 1024.0f * sh) * AnclaHud()) / sh;
            float md = (cursorPx - ((float)W - 1024.0f * sh)) / sh;
            (void)mh; (void)md; (void)py;
            // La ventana de ayuda (BFME2/RotWK) tiene todas sus formas con origen en el centro (x 512) y entre y 450 y
            // 660. Solo esas se mueven: con un criterio mas amplio, en el BFME1 (que no la dibuja asi) se movian otras
            // ventanas y quedaban cortadas.
            ayuda = !g_esBfme1 && !nombre && !VentanaMod() && mx > 500.0f && mx < 525.0f && my > 440.0f && my < 670.0f;
            // BFME2: las formas de la ayuda tienen el origen en x 585..587, y 544..609 (estudio del 15/12)
            if (!g_esBfme1 && !g_modoUi && mx > 580.0f && mx < 592.0f && my > 480.0f && my < 670.0f) ayuda = true;
            if (g_esBfme1) ayuda = b1 == 1 || (b1 == 2 && g_tipRefMaxX >= g_tipRefMinX);  // ver bfme1_partida.inc
        }
    }
    // [diag] estudio=si: junta las formas distintas de cada cuadro (x, y en la pelicula) para ver cuales aparecen solo
    // con un cartel a la vista y que hay en la pantalla de carga (ver EstudioCuadro en d3d9proxy.cpp)
    if (g_diagEstudio && !hud && !der) EstudioForma(mx, my, *a, *dd);
    if (ayuda && b1 != 2) {
        if (mx < g_tipAccMinX) g_tipAccMinX = mx;
        if (mx > g_tipAccMaxX) g_tipAccMaxX = mx;
        if (my < g_tipAccMinY) g_tipAccMinY = my;
        if (my > g_tipAccMaxY) g_tipAccMaxY = my;
    }
    float sx2 = sy * ((hud || der) ? g_hudK : g_uiK);  // solo el HUD usa hud_aspecto; el resto, aspecto
    if (sx2 > (float)W / 1024.0f) return;  // pantalla no mas ancha que el diseno: nada que hacer
    // El texto usa la escala global para ubicarse dentro de su campo (y la letra usa min(sx, sy)): se deja
    // la global en sx2 (el juego la recalcula solo si cambia la resolucion; entonces se vuelve a corregir).
    float r = sx2 / sx;
    if (fabsf(r - 1.0f) > 1e-6f) {
        *(float*)g_j->sx = sx2;
        *(float*)g_j->invSx = 1.0f / sx2;
    }
    float off = ((float)W - 1024.0f * sx2) * (hud ? AnclaHud() : der ? 1.0f : 0.5f);
    if (nombre) {
        // El juego lo ubica con la posicion del mouse en la pantalla entera (centro = mouse + ~60): no se centra con los menus.
        if (!g_nombreVisto) {  // la primera forma es el centro del cartel
            g_nombreVisto = true; g_nombreOff = 0.0f;
            POINT pt;
            if (GetCursorPos(&pt)) {
                float cx = mx * sx2;
                if (mx > 850.0f && (float)pt.x - cx > 350.0f) g_nombreOff = (float)pt.x - 170.0f - cx;  // topado en el ancho de la pelicula
                static DWORD tn; DWORD t = GetTickCount();
                if (t - tn > 3000) { tn = t; Log("nombre: cartel en %.0f (pelicula %.0f), mouse %ld, corrido %.0f\n", cx, mx, pt.x, g_nombreOff); }
            }
        }
        off = g_nombreOff;
    }
    float dy = 0.0f;
    if (ayuda && g_tipRefMaxX >= g_tipRefMinX) {
        // Registro del 26/11: todas las formas de la ayuda tienen el origen en el CENTRO horizontal de la ventana
        // (x 512) y en y desde ~40 por debajo del borde de arriba hasta ~10 por encima del de abajo. La ventana mide
        // ~280 de ancho (523 px en 3440x1440): se toma media ventana = 150 para tener margen.
        int H = (int)(768.0f * sy + 0.5f);
        float cx = (g_tipRefMinX + g_tipRefMaxX) * 0.5f;
        float izq = cx - 150.0f, arriba = g_tipRefMinY - 45.0f, abajo = g_tipRefMaxY + 15.0f;
        float anchoM = 300.0f;
        // BFME1: captura del 26/11 ("Construir Cuartel"): ventana x 512 +-140, y 604..679 con origenes 635..679, o sea
        // las mismas reglas que el BFME2/RotWK (arriba = primer origen - 45, abajo = ultimo + 15, ancho 300).
        if (false && g_tipBX1 > g_tipBX0 && g_tipBY1 > g_tipBY0) {  // 26/11: la medida junta otros dibujos y hace saltar el cartel
            // medida real del cuadro anterior (vertices dibujados): manda sobre las estimaciones
            izq = g_tipBX0 - 4.0f; anchoM = g_tipBX1 - g_tipBX0 + 8.0f;
            arriba = g_tipBY0 - 4.0f; abajo = g_tipBY1 + 4.0f;
        }
        float tipW = anchoM * sx2, tipH = (abajo - arriba) * sy;
        float x0 = cursorPx + 32.0f;                                    // a la derecha del puntero...
        if (x0 + tipW > (float)W - 8.0f) x0 = cursorPx - 32.0f - tipW;  // ...o a la izquierda si no entra
        if (x0 < 8.0f) x0 = 8.0f;
        if (x0 + tipW > (float)W - 8.0f) x0 = (float)W - 8.0f - tipW;
        float y0 = cursorPy - tipH - 16.0f;                             // arriba del puntero...
        if (y0 < 8.0f) y0 = cursorPy + 32.0f;                           // ...o abajo si no entra
        if (y0 + tipH > (float)H - 8.0f) y0 = (float)H - 8.0f - tipH;
        if (y0 < 8.0f) y0 = 8.0f;
        off = x0 - izq * sx2;
        dy = y0 - arriba * sy;
        static DWORD tLogCartel;
        if (GetTickCount() - tLogCartel > 5000) { tLogCartel = GetTickCount(); Log("cartel: movido junto al puntero (%.0f,%.0f) -> x %.0f y %.0f\n", cursorPx, cursorPy, x0, y0); }
    } else if (ayuda) {
        // primer cuadro de la ayuda (todavia no se midio): se dibuja fuera de la pantalla para que no parpadee en el medio
        off = -100000.0f;
    }
    if (g_diagAyuda && g_esBfme1 && EnPartida() && !hud && my > 250.0f) {
        static DWORD t1; static int n1;
        DWORD t = GetTickCount();
        if (t - t1 > 1000) { t1 = t; n1 = 0; }
        POINT pt; GetCursorPos(&pt);
        if (n1++ < 25) Log("ayuda1: forma mx=%.1f my=%.1f a=%.3f d=%.3f cursor=%ld,%ld\n", mx, my, *a, *dd, pt.x, pt.y);
    }
    if (g_diagAyuda && ayuda) {
        static DWORD t0; static int n;
        DWORD t = GetTickCount();
        if (t - t0 > 2000) { t0 = t; n = 0; }
        if (n++ < 20) Log("ayuda: forma mx=%.0f my=%.0f ref x %.0f..%.0f y %.0f..%.0f medida x %.0f..%.0f y %.0f..%.0f cursor=%.0f,%.0f -> tx=%.0f ty+%.0f\n",
                          mx, my, g_tipRefMinX, g_tipRefMaxX, g_tipRefMinY, g_tipRefMaxY, g_tipBX0, g_tipBX1, g_tipBY0, g_tipBY1, cursorPx, cursorPy, *tx * r + off, dy);
    }
    g_tipDraw = ayuda;
    if (ayuda) { g_tipOff = off; g_tipDy = dy; g_tipSx2 = sx2; g_tipSy = sy; }
    *a *= r; *c *= r;
    *tx = *tx * r + off;
    *(float*)g_j->copiaTx = *tx;
    if (dy != 0.0f) {
        *(a + 5) += dy;
        *((float*)g_j->copiaTx + 1) = *(a + 5);  // la copia de ty va justo despues de la de tx
    }
    float eps = *(float*)g_j->eps;
    bool ident = fabsf(*a - 1.0f) <= eps && fabsf(*b) <= eps && fabsf(*c) <= eps && fabsf(*dd - 1.0f) <= eps;
    *(int*)g_j->bandera = ident ? 3 : 1;
}

// Mouse -> menus: el juego convierte el mouse a la pelicula con x*inversa y llama a la funcion de APT con
// (x, y). Como los menus quedaron corridos "off" pixeles, se resta off/escala a x.
static float UiOffsetMovie() {
    if (!g_uiFix) return 0.0f;
    float sx = *(float*)g_j->sx;
    int W = AnchoPantalla();
    if (sx <= 0.0f || W <= 0) return 0.0f;
    float off = ((float)W - 1024.0f * sx) * Ancla();
    return off > 0.5f ? off / sx : 0.0f;
}
typedef int(__cdecl* PFN_AptMouse)(int, int);
static int __cdecl h_AptMouse(int x, int y) {
    if (g_diagAyuda) { static DWORD t0; DWORD t = GetTickCount(); if (t - t0 > 500) { t0 = t; POINT pt; GetCursorPos(&pt); Log("ayuda: mouse al juego x=%d y=%d (sx global %.3f) cursor=%ld,%ld\n", x, y, *(float*)g_j->sx, pt.x, pt.y); } }
    // x llega en coordenadas de pelicula con la escala global del momento: se vuelve a pixeles y se convierte
    // con la escala y el ancla de la zona donde esta el puntero (HUD o resto).
    if (g_uiFix && g_hud != 2) {
        float sxg = *(float*)g_j->sx, sy = *(float*)g_j->sy;
        int W = AnchoPantalla();
        if (sxg > 0.0f && sy > 0.0f && W > 0) {
            float px = (float)x * sxg;
            float sh = sy * g_hudK, offH = ((float)W - 1024.0f * sh) * AnclaHud();
            float mh = (px - offH) / sh;
            g_mousePx = px;
            float scV = sy * g_uiK, offV = ((float)W - 1024.0f * scV) * 0.5f;
            // BFME1 con una ventana abierta: lo que cae sobre la ventana (centrada) es de la ventana, no del HUD
            bool enVentana = g_esBfme1 && g_vb1Abierta && EnPartida() && px >= offV;
            if (g_modoUi && VentanaMod() && px >= offV && px <= (float)W - offV) enVentana = true;
            if (!enVentana && sh <= (float)W / 1024.0f && EsHud(mh, (float)y)) { g_mouseEnHud = true; g_mouseMx = mh; return ((PFN_AptMouse)(uintptr_t)g_j->mouseFuncion)((int)lroundf(mh), y); }
            g_mouseEnHud = false;
            float md = (px - ((float)W - 1024.0f * sh)) / sh;  // columna derecha contra el borde
            g_mouseEnDer = !(g_modoUi && enVentana) && sh <= (float)W / 1024.0f && EsHudDerecha(md, (float)y);
            if (g_mouseEnDer) g_mouseMx = md;
            if (g_mouseEnDer) return ((PFN_AptMouse)(uintptr_t)g_j->mouseFuncion)((int)lroundf(md), y);
            float sc = sy * g_uiK, offC = ((float)W - 1024.0f * sc) * 0.5f;
            if (sc <= (float)W / 1024.0f) return ((PFN_AptMouse)(uintptr_t)g_j->mouseFuncion)((int)lroundf((px - offC) / sc), y);
        }
    }
    return ((PFN_AptMouse)(uintptr_t)g_j->mouseFuncion)(x - (int)lroundf(UiOffsetMovie()), y);
}
// Tamanio de la ventana 3D del fondo del menu = tamanio de la pelicula * escala (thiscall ancho, alto).
// Se deja a todo el ancho de la pantalla; la camara se corrige en SetTransform.
typedef int(__thiscall* PFN_ToScreen)(void*, int, int);
static int __fastcall h_ToScreen(void* self, void*, int w, int h) {
    int W = AnchoPantalla();
    if (g_uiFix && W > w) w = W;
    // El menu de pausa de BFME2/RotWK tambien pasa por aca: si contara como menu, la interfaz quedaba corrida al centro hasta la proxima carga (15/12)
    int m = g_logica2 ? ModoJuego() : -1;
    if (g_modoUi || g_esBfme1 || m < 0 || m == 4 || m > 5 || CuadroLogica() < 2) g_tMenu3D = GetTickCount();  // hay fondo 3D de menu: no es la partida (BFME2/RotWK no tienen el modo de juego)
    InterlockedIncrement(&g_menu3DLlamadas);
    return ((PFN_ToScreen)(uintptr_t)g_j->vista3dFuncion)(self, w, h);
}
static void CallPatch(uint32_t at32, uint32_t expectTarget, void* to) {
    uint8_t* at = (uint8_t*)(uintptr_t)at32;
    if (IsBadReadPtr(at, 5) || at[0] != 0xE8 || (uint32_t)((uintptr_t)at + 5 + *(int32_t*)(at + 1)) != expectTarget) {
        Log("ui: llamada en %p no coincide\n", at);
        return;
    }
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    *(int32_t*)(at + 1) = (int32_t)((uintptr_t)to - ((uintptr_t)at + 5));
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
}

// BFME1 2.22: las listas (ventanas WND de 800x600) escalan la letra con ancho/800 (b90f1a y b917a5). En 21:9 eso
// la agranda 1.79 veces respecto del cuadro, que si quedo en 4:3. Se cambia por alto/600: getWidth (+0x2c) ->
// getHeight (+0x30) y la constante 1/800 (0x10F7604) -> 1/600 (0x10FC410).
static bool PatchBytes(uint32_t at32, const uint8_t* esperado, const uint8_t* nuevo, int n) {
    uint8_t* at = (uint8_t*)(uintptr_t)at32;
    if (IsBadReadPtr(at, n) || memcmp(at, esperado, n)) return false;
    DWORD old;
    VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, nuevo, n);
    VirtualProtect(at, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, n);
    return true;
}
static void InstallLetraListas() {
    static const uint8_t c50[] = {0xFF, 0x50, 0x2C}, c50n[] = {0xFF, 0x50, 0x30};
    static const uint8_t c52[] = {0xFF, 0x52, 0x2C}, c52n[] = {0xFF, 0x52, 0x30};
    static const uint8_t k800[] = {0xD8, 0x0D, 0x04, 0x76, 0x0F, 0x01}, k600[] = {0xD8, 0x0D, 0x10, 0xC4, 0x0F, 0x01};
    int ok = 0;
    ok += PatchBytes(0xB90F1A, c50, c50n, 3);
    ok += PatchBytes(0xB90F37, k800, k600, 6);
    ok += PatchBytes(0xB917A5, c52, c52n, 3);
    ok += PatchBytes(0xB917C2, k800, k600, 6);
    // otros cuatro lugares con el mismo calculo ancho/800 (tamanio de letra de textos de ventanas)
    ok += PatchBytes(0x87192B, c50, c50n, 3);
    ok += PatchBytes(0x871940, k800, k600, 6);
    ok += PatchBytes(0x87202A, c50, c50n, 3);
    ok += PatchBytes(0x872043, k800, k600, 6);
    ok += PatchBytes(0x8AB1B4, c52, c52n, 3);
    ok += PatchBytes(0x8AB1C9, k800, k600, 6);
    ok += PatchBytes(0x8D9828, c50, c50n, 3);
    ok += PatchBytes(0x8D983D, k800, k600, 6);
    Log("ui: letra de las ventanas con alto/600 (%d de 12 parches)\n", ok);
}

// BFME1 2.22: APT recalcula la escala X global (ancho/1024) en b8348a cada vez que cambian las medidas de la pelicula
// (al cargar un menu). La letra de las listas se arma en ese momento, antes de que h_AptSetMatrix la vuelva a
// corregir, y salia 1.34-1.79 veces mas grande. Se reemplaza "fstp [sx]" por una llamada que la multiplica por
// g_sxFactor antes de guardarla.
static __declspec(naked) void h_GuardarSx() {
    __asm {
        fmul dword ptr [g_sxFactor]
        fstp dword ptr ds:[0x12BB86C]
        ret
    }
}
static void InstallSxRecalc() {
    uint8_t* at = (uint8_t*)0xB8348A;
    static const uint8_t esperado[] = {0xD9, 0x1D, 0x6C, 0xB8, 0x2B, 0x01};
    if (IsBadReadPtr(at, 6) || memcmp(at, esperado, 6)) { Log("ui: recalculo de escala no coincide\n"); return; }
    uint8_t n[6] = {0xE8, 0, 0, 0, 0, 0x90};
    *(int32_t*)(n + 1) = (int32_t)((uintptr_t)h_GuardarSx - ((uintptr_t)at + 5));
    DWORD old;
    VirtualProtect(at, 6, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, n, 6);
    VirtualProtect(at, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 6);
    Log("ui: recalculo de escala X enganchado\n");
}

// BFME1: la letra de las ventanas (listas, descripciones) se escala con 839000(tamanio) = ceil(tamanio * xRes / 1024)
// (TheGlobalData en 0x12ED5C8, xRes en +0x2C). En 21:9 sale enorme: se multiplica por g_sxFactor (= alto/768 * k).
// La misma funcion en BFME2 1.03 (0x5EA40D, TheGlobalData 0xDFE758, xRes +0x30) y RotWK 2.02 (0x5E9BEF, 0xDE4364, +0x30).
static uint32_t g_letraGlobal, g_letraOff;
static int __stdcall h_EscalaLetra(int tam) {
    int xres = 1024;
    __try { xres = *(int*)(*(uint8_t**)(uintptr_t)g_letraGlobal + g_letraOff); } __except (1) {}
    return (int)ceilf((float)tam * (float)xres / 1024.0f * g_sxFactor * g_fontFactor);  // [menus] letra=
}
static void InstallEscalaLetra() {
    struct { uint32_t fn, global, off; uint8_t pro[9]; int n; } t[] = {
        {0x839000, 0x12ED5C8, 0x2C, {0x51, 0xA1, 0xC8, 0xD5, 0x2E, 0x01, 0xDB, 0x40, 0x2C}, 9},
        {0x5EA40D, 0xDFE758, 0x30, {0x55, 0x8B, 0xEC, 0x51, 0xA1, 0x58, 0xE7, 0xDF, 0x00}, 9},
        {0x5E9BEF, 0xDE4364, 0x30, {0x55, 0x8B, 0xEC, 0x51, 0xA1, 0x64, 0x43, 0xDE, 0x00}, 9},
    };
    uint8_t* at = nullptr;
    for (auto& e : t) {
        uint8_t* p = (uint8_t*)(uintptr_t)e.fn;
        if (!IsBadReadPtr(p, e.n) && !memcmp(p, e.pro, e.n)) { at = p; g_letraGlobal = e.global; g_letraOff = e.off; break; }
    }
    if (!at) { Log("ui: escala de letra no coincide\n"); return; }
    uint8_t n[5] = {0xE9, 0, 0, 0, 0};
    *(int32_t*)(n + 1) = (int32_t)((uintptr_t)h_EscalaLetra - ((uintptr_t)at + 5));
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    memcpy(at, n, 5);
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    Log("ui: escala de letra de las ventanas enganchada\n");
}

// Anillo de iconos de construccion alrededor del edificio: ancho del icono = ancho_pantalla * 0.046875 y alto =
// alto_pantalla * 0.0625 (cuadrado solo en 4:3). En 21:9 salen 1.7 veces anchos. Se cambia el ancho por
// alto_pantalla * 0.0625: getWidth -> getHeight en la llamada y la constante -> g_k0625.
static float g_k0625 = 0.0625f;
static void InstallAnilloIconos() {
    struct { uint32_t llamada, fmul; uint8_t vt; } t[] = {
        {0x8B1DF7, 0x8B1E0C, 0x2C},  // BFME1 2.22
        {0x9C6DDA, 0x9C6DED, 0x40},  // BFME2 1.03
        {0x9D635E, 0x9D6371, 0x40},  // RotWK 2.02
    };
    for (auto& e : t) {
        uint8_t* c = (uint8_t*)(uintptr_t)e.llamada;
        uint8_t* f = (uint8_t*)(uintptr_t)e.fmul;
        if (IsBadReadPtr(c, 3) || IsBadReadPtr(f, 6)) continue;
        if (c[0] != 0xFF || (c[1] & 0xF8) != 0x50 || c[2] != e.vt || f[0] != 0xD8 || f[1] != 0x0D) continue;
        const float* k = *(const float**)(f + 2);
        if (IsBadReadPtr(k, 4) || fabsf(*k - 0.046875f) > 1e-7f) continue;
        DWORD old;
        VirtualProtect(c, 3, PAGE_EXECUTE_READWRITE, &old); c[2] = (uint8_t)(e.vt + 4); VirtualProtect(c, 3, old, &old);
        VirtualProtect(f, 6, PAGE_EXECUTE_READWRITE, &old); *(float**)(f + 2) = &g_k0625; VirtualProtect(f, 6, old, &old);
        FlushInstructionCache(GetCurrentProcess(), c, 32);
        Log("ui: anillo de iconos con alto de pantalla (%p)\n", c);
        return;
    }
    Log("ui: anillo de iconos no encontrado\n");
}

#include "subtitulos.inc"
#include "arboles.inc"
#include "victoria.inc"
static void InstallUiFix() {
    for (const Juego& j : g_juegos) {
        uint8_t* f = (uint8_t*)(uintptr_t)j.setMatrix;
        if (IsBadReadPtr(f, j.nPrologo) || memcmp(f, j.prologo, j.nPrologo)) continue;
        // confirmar con la llamada del mouse (las tres versiones tienen funciones en las mismas zonas)
        uint8_t* mc = (uint8_t*)(uintptr_t)j.mouseLlamada;
        if (IsBadReadPtr(mc, 5) || mc[0] != 0xE8 || (uint32_t)((uintptr_t)mc + 5 + *(int32_t*)(mc + 1)) != j.mouseFuncion) continue;
        g_j = &j;
        break;
    }
    if (!g_j) { Log("ui: el exe no es una version conocida, no se corrige\n"); return; }
    Log("ui: juego %s\n", g_j->nombre);
    g_esBfme1 = (g_j == &g_juegos[0]);
    g_hudMaxX = g_j == &g_juegos[0] ? 340.0f : g_j == &g_juegos[1] ? 560.0f : 350.0f;
    if (g_j == &g_juegos[0]) { g_displayAddr = 0x12F1270; g_displayIdx = 11; }
    else if (g_j == &g_juegos[2]) { g_displayAddr = 0xDE4418; g_displayIdx = 16; }
    // InstallLetraListas(): probado el 26/11 y no cambia la letra de las listas; queda sin usar.
    if (g_esBfme1) InstallSxRecalc();
    InstallEscalaLetra();
    InstallAnilloIconos();
    InstallArboles();
    InstallVictoria();
    { char k[8]; GetPrivateProfileStringA("menus", "subtitulos", "si", k, sizeof(k), g_iniRuta); if (_stricmp(k, "no")) InstallSubtitulos(); }
    CallPatch(g_j->mouseLlamada, g_j->mouseFuncion, (void*)h_AptMouse);
    CallPatch(g_j->vista3dLlamada, g_j->vista3dFuncion, (void*)h_ToScreen);
    uint8_t* f = (uint8_t*)(uintptr_t)g_j->setMatrix;
    int n = g_j->nPrologo;
    DWORD old;
    VirtualProtect(g_tramp, sizeof(g_tramp), PAGE_EXECUTE_READWRITE, &old);
    memcpy(g_tramp, f, n);
    g_tramp[n] = 0xE9;
    *(int32_t*)(g_tramp + n + 1) = (int32_t)((uintptr_t)(f + n) - ((uintptr_t)g_tramp + n + 5));
    VirtualProtect(f, n, PAGE_EXECUTE_READWRITE, &old);
    f[0] = 0xE9;
    *(int32_t*)(f + 1) = (int32_t)((uintptr_t)h_AptSetMatrix - ((uintptr_t)f + 5));
    for (int i = 5; i < n; i++) f[i] = 0xCC;
    VirtualProtect(f, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), f, n);
    g_uiFix = true;
    Log("ui: correccion de menus instalada (k=%.3f)\n", g_uiK);
}

static float EscalaX() { return g_j ? *(float*)g_j->sx : 0.0f; }

