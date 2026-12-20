// BFME1 2.22: WASD mueve la camara y Q/E la giran. Lo incluyen d3d9proxy.cpp y prueba_partida.cpp.
// Las teclas pasan por una cadena de traductores: ventanas (10: si se esta escribiendo en un cuadro de texto, se las
// queda), atajos de CommandMap (20: 9B6BA0), letras de los botones (25), ... camara (60: 9B5E50). Se intercepta el 20: lo
// que llega ahi ya no es texto. WASD no sigue (no dispara el atajo de la letra) y mueve la vista directamente con
// scrollBy. Al principio (07/12) se le pasaba a la camara como flecha, pero las flechas arrancan y frenan de golpe (el
// borde con el mouse tiene rampa, ScreenEdgeScrollRampTime; el teclado no), cambian el puntero y capturan el mouse en cada
// toque, y miden el cuadro en milisegundos enteros: se sentia a los saltos. Ahora hay rampa y reloj de precision.
// Ctrl + letra hace lo que hacia la letra sola (A atacar moviendose, S detenerse, Q todas las unidades, E las iguales,
// y las letras de los botones). El giro es propio: el del teclado numerico suma 0.1 por cuadro y a 116 fps vuela.
struct MsgArg { void* x; MsgArg* sig; uint32_t dato; uint32_t resto[3]; };
struct MsgJuego { uint32_t a[4]; uint32_t tipo; uint32_t b[2]; MsgArg* args; uint32_t c[8]; };  // tipo +10, args +1C
static const uint8_t kTecla[6] = {0x11, 0x1F, 0x1E, 0x20, 0x12, 0x10};  // W S A D E Q (codigos DIK)
static int g_tecla[6];        // 0 suelta, 1 camara, 2 letra original (con Ctrl), 3 no se toca
static DWORD g_teclaSuelta[6];
static float g_giroVel = 1.5f;  // radianes por segundo
static float g_wasdVel = 1.0f;  // 1 = como las flechas
static float g_suave = 0.07f;   // segundos de la rampa al arrancar y al frenar
typedef int(__fastcall* PFN_Traducir)(void*, void*, MsgJuego*);
static PFN_Traducir o_Meta;
// Direcciones por juego. scrollBy va directo a la funcion: SAGE-Unlocked pisa su lugar en la tabla para escalarla por cuadro.
struct DirCam {
    uint32_t shell, shellOff, vista, ui, uiOff, global, guion, guionOff, vistaTrabada, otro, otroOff;
    uint32_t getAng, setAng, scrollBy, paso, velTecla, velX, velY;    // scrollBy 0 = por la tabla; paso 0 = 33 ms
    uint32_t tabla, traducir, llamada, funcion;                       // entrada de la tabla del traductor 20 y call de la camara
};
static const DirCam kDirB1 = {0x12F4B58, 0x58, 0x12F1600, 0x12F148C, 0xD, 0x12ED5C8, 0x12F1464, 0xBC, 0x2439, 0x12F7048, 8,
                              0xFC, 0xF8, 0, 0x1357FC0, 0xBBC, 0xB64, 0xB68, 0x110F050, 0x40C248, 0x8329F8, 0x40B7A3};
static const DirCam kDirRotwk = {0xDE7890, 0x5C, 0xDE447C, 0xDE4830, 0x15, 0xDE4364, 0xDE4388, 0xC0, 0x2449, 0xDE4958, 0x18,
                                 0x100, 0xFC, 0x48C774, 0, 0xAF8, 0xA9C, 0xAA0, 0xBF1C2C, 0x5DA83D, 0x6484B2, 0x83B471};
static const DirCam kDirBfme2 = {0xE01E48, 0x5C, 0xDFEA3C, 0xDFEDF0, 0x15, 0xDFE758, 0xDFE77C, 0xC0, 0x2449, 0xDFEF18, 0x18,
                                 0x100, 0xFC, 0x48CE2E, 0, 0xAF8, 0xA9C, 0xAA0, 0xBDBAB4, 0x5DB0B5, 0x63BEFC, 0x82F213};
static const DirCam* g_dc = &kDirB1;
static bool ShellActivo() { uint8_t* sh = *(uint8_t**)(uintptr_t)g_dc->shell; return sh && sh[g_dc->shellOff]; }
static int __fastcall h_Meta(void* self, void*, MsgJuego* m) {
    if ((m->tipo == 0x15 || m->tipo == 0x16) && m->args && m->args->sig) {
        uint32_t& est = m->args->sig->dato;
        for (int i = 0; i < 6; i++) {
            if ((uint8_t)m->args->dato != kTecla[i]) continue;
            if (m->tipo == 0x15) {
                if (!(est & 0x100) || !g_tecla[i]) {  // pulsacion nueva (0x100 = repeticion)
                    if (!EnPartida() || ShellActivo() || (est & 0xC0)) g_tecla[i] = 3;  // menus, Alt
                    else if (est & 0x0C) g_tecla[i] = (est & 0x430) ? 3 : 2;             // Ctrl
                    else g_tecla[i] = 1;
                    g_teclaSuelta[i] = 0;
                }
                if (g_tecla[i] == 1) return 1;
                if (g_tecla[i] == 2) est &= ~0x0Cu;
            } else {
                int e = g_tecla[i];
                g_tecla[i] = 0;
                if (e == 1) return 1;
                if (e == 2) est &= ~0x0Cu;
            }
            break;
        }
    }
    return o_Meta(self, nullptr, m);
}
static bool TeclaFisica(int dik) { return (GetAsyncKeyState(MapVirtualKeyA(dik, MAPVK_VSC_TO_VK)) & 0x8000) != 0; }
static bool (*g_teclaFisica)(int) = TeclaFisica;
// Una vez por cuadro, despues de que la camara procesa el desplazamiento
static void TecladoCuadro(float dt) {
    for (int i = 0; i < 6; i++) {
        if (g_tecla[i] != 1) continue;
        // se solto mientras se escribia en el chat o con otra ventana adelante: el juego no avisa
        if (g_teclaFisica(kTecla[i]) && EnPartida()) { g_teclaSuelta[i] = 0; continue; }
        DWORD t = GetTickCount();
        if (!g_teclaSuelta[i]) g_teclaSuelta[i] = t ? t : 1;
        else if (t - g_teclaSuelta[i] > 150) g_tecla[i] = 0;
    }
    static float vel[3];  // x, y, giro: de -1 a 1
    uint8_t* v = *(uint8_t**)(uintptr_t)g_dc->vista;   // TheTacticalView
    uint8_t* ui = *(uint8_t**)(uintptr_t)g_dc->ui;  // TheInGameUI (BFME1 +D y +E: el jugador puede manejar)
    uint8_t* gd = *(uint8_t**)(uintptr_t)g_dc->global;  // TheGlobalData
    uint8_t* gu = *(uint8_t**)(uintptr_t)g_dc->guion;  // TheScriptEngine (+BC: entrada bloqueada por una cinematica)
    uint8_t* otro = *(uint8_t**)(uintptr_t)g_dc->otro;
    // las mismas condiciones con las que el juego deja desplazar (9B51D0 y 9B58B3)
    if (!v || !ui || !gd || !gu || !EnPartida() || ShellActivo() || !ui[g_dc->uiOff] || !ui[g_dc->uiOff + 1] || gu[g_dc->guionOff] || v[g_dc->vistaTrabada] || (otro && otro[g_dc->otroOff])) {
        vel[0] = vel[1] = vel[2] = 0.0f;
        return;
    }
    if (dt > 0.1f) dt = 0.1f;
    float quiere[3] = {(float)((g_tecla[3] == 1) - (g_tecla[2] == 1)), (float)((g_tecla[1] == 1) - (g_tecla[0] == 1)),
                       (float)((g_tecla[4] == 1) - (g_tecla[5] == 1))};  // E suma, Q resta (como 6 y 4 del numerico)
    // Acercamiento exponencial, con el avance integrado exacto: el recorrido no depende de los fps
    float k = 1.0f - expf(-dt / g_suave), av[3];
    for (int i = 0; i < 3; i++) {
        av[i] = quiere[i] * dt + (vel[i] - quiere[i]) * g_suave * k;
        vel[i] += (quiere[i] - vel[i]) * k;
        if (quiere[i] == 0.0f && fabsf(vel[i]) < 0.004f) vel[i] = 0.0f;
    }
    uint32_t* vt = *(uint32_t**)v;
    if (av[2] != 0.0f) {
        float ang = ((float(__thiscall*)(void*))vt[g_dc->getAng / 4])(v);
        ((void(__thiscall*)(void*, float))vt[g_dc->setAng / 4])(v, ang + av[2] * g_giroVel);
    }
    if (av[0] != 0.0f || av[1] != 0.0f) {
        // velocidad de las flechas: KeyboardScrollSpeedFactor * (Horizontal|Vertical)ScrollSpeedFactor * 100 por paso del juego
        uint32_t paso = g_dc->paso ? *(uint32_t*)(uintptr_t)g_dc->paso : 33;
        if (paso < 10 || paso > 100) paso = 33;
        float f = *(float*)(gd + g_dc->velTecla) * 100.0f * 1000.0f / (float)paso * g_wasdVel;
        float d[2] = {av[0] * f * *(float*)(gd + g_dc->velX), av[1] * f * *(float*)(gd + g_dc->velY)};
        *(uint32_t*)(v + 0x58) = *(uint32_t*)(v + 0x5C) = 0;  // deja de seguir a una unidad, como al usar las flechas
        ((int(__thiscall*)(void*, float*))(uintptr_t)(g_dc->scrollBy ? g_dc->scrollBy : vt[0x5C / 4]))(v, d);
    }
}
static void __fastcall h_CamCuadro(void* self, void*) {
    ((void(__fastcall*)(void*, void*))(uintptr_t)g_dc->funcion)(self, nullptr);
    static LARGE_INTEGER f, a;
    LARGE_INTEGER b; QueryPerformanceCounter(&b);
    if (!f.QuadPart) { QueryPerformanceFrequency(&f); a = b; }
    float dt = (float)((double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart);
    a = b;
    // el tiempo entre cuadros varia un poco aunque la imagen salga pareja: se promedia (salvo un corte de verdad)
    static float prom;
    if (prom <= 0.0f || dt > prom * 2.5f || dt < prom * 0.4f) prom = dt; else prom += (dt - prom) * 0.2f;
    TecladoCuadro(prom);
}
static bool InstallTeclado() {
    uint32_t* e = (uint32_t*)(uintptr_t)g_dc->tabla;
    uint8_t* c = (uint8_t*)(uintptr_t)g_dc->llamada;
    static const uint8_t proB1[] = {0x83, 0xEC, 0x20, 0x53, 0x55, 0x56, 0x8B, 0x74, 0x24, 0x30};
    static const uint8_t proRw[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x28, 0x83, 0x65, 0xE8, 0x00};
    uint8_t proScroll[11] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x64, 0xA1};  // push ebp...; mov eax, [TheScriptEngine]
    memcpy(proScroll + 7, &g_dc->guion, 4);
    bool b1 = g_dc == &kDirB1;
    const void* f = (void*)(uintptr_t)(b1 ? 0x9B6BA0 : g_dc->traducir);
    if (IsBadReadPtr(e, 4) || *e != g_dc->traducir || IsBadReadPtr(f, 10) || memcmp(f, b1 ? proB1 : proRw, 10) ||
        (!b1 && (IsBadReadPtr((void*)(uintptr_t)g_dc->scrollBy, 11) || memcmp((void*)(uintptr_t)g_dc->scrollBy, proScroll, 11))) ||
        IsBadReadPtr(c, 5) || c[0] != 0xE8 || (uint32_t)(uintptr_t)c + 5 + *(int32_t*)(c + 1) != g_dc->funcion) {
        Log("teclado: el exe no coincide, no se toca\n");
        return false;
    }
    o_Meta = (PFN_Traducir)(uintptr_t)*e;
    DWORD old;
    VirtualProtect(e, 4, PAGE_READWRITE, &old);
    *e = (uint32_t)(uintptr_t)h_Meta;
    VirtualProtect(e, 4, old, &old);
    VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old);
    *(int32_t*)(c + 1) = (int32_t)((uintptr_t)h_CamCuadro - ((uintptr_t)c + 5));
    VirtualProtect(c, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), c, 5);
    Log("teclado: WASD mueve la camara, Q/E la giran\n");
    return true;
}
