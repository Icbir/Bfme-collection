// Camara de las cinematicas con el motor (Santiago, 08/12: "por los 60 FPS va acelerado"). El motor avanza la camara de los
// guiones un paso fijo de 33 ms (*12BB1CC) por cada llamada a 40E101 (updateCameraMovements). El 2.22 ya saltea los cuadros
// intermedios (71E940), asi que en teoria va a 30 pasos por segundo. Aca se asegura: nunca mas de 31 por segundo reales, y se
// anota en el log cuantos pidio el juego y cuantos cuadros de logica pasaron (12BAA2C).
static bool hayPrevL;
static bool __fastcall h_CineCamara(void* self, void*) {
    static LARGE_INTEGER fr, antes; static double fichas = 3.0, seg; static bool ultimo;
    static int pedidos, salteados, anotado, logica0;
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    if (!fr.QuadPart) { QueryPerformanceFrequency(&fr); antes = t; }
    double dt = (double)(t.QuadPart - antes.QuadPart) / (double)fr.QuadPart; antes = t;
    if (dt > 0.5) { pedidos = salteados = 0; seg = 0.0; logica0 = *(int*)0x12BAA2C; hayPrevL = false; }  // pausa o carga: medir de nuevo
    else seg += dt;
    fichas += dt * 31.0; if (fichas > 3.0) fichas = 3.0;
    pedidos++;
    if (fichas >= 1.0) { fichas -= 1.0; ultimo = ((bool(__thiscall*)(void*))0x40E101)(self); }
    else salteados++;
    if (seg >= 3.0) {
        int l = *(int*)0x12BAA2C;
        if (ultimo && anotado < 40) { anotado++; Log("cinematica: camara %.1f pasos/s (salteados %d), cuadros del cliente %.1f/s, paso %d ms\n", pedidos / seg, salteados, (l - logica0) / seg, *(int*)0x12BB1CC); }
        // 12BAA2C es el cuadro de [12F1464] (cliente, uno por dibujo), no el de la logica. Para saber a que ritmo va la logica,
        // se buscan en TheGameLogic (*12F0898) los contadores que suben entre 10 y 90 por segundo (anota las 6 primeras veces).
        static uint32_t prev[0x180]; static int vecesL; bool& hayPrev = hayPrevL;
        uint32_t* gl = *(uint32_t**)0x12F0898;
        if (ultimo && vecesL < 6 && gl && !IsBadReadPtr(gl, sizeof(prev))) {
            if (hayPrev) {
                char b[600]; int o = 0;
                for (int i = 0; i < 0x180 && o < 560; i++) {
                    double r = (double)(int)(gl[i] - prev[i]) / seg;
                    if (r >= 10.0 && r <= 90.0) o += sprintf_s(b + o, sizeof(b) - o, " +%X:%.1f", i * 4, r);
                }
                vecesL++; Log("cinematica: contadores de la logica%s\n", o ? b : " (ninguno)");
            }
            memcpy(prev, gl, sizeof(prev)); hayPrev = true;
        }
        pedidos = salteados = 0; seg = 0.0; logica0 = l;
    }
    return ultimo;
}
static void InstallCinematicas() {
    if (g_esBfme1) CallPatch(0xB449FF, 0x40E101, (void*)h_CineCamara);
}
