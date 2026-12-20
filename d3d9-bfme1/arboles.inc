// Arboles estirados (BFME1, Isengard, 08/12): el juego guarda los arboles a la vista en pocas tandas de 30000 vertices (BFME1 3;
// BFME2/Rey Brujo/AotR 4, y 2 al recuperar la pantalla). Con la camara mas alta y 21:9 entran mas arboles; los que no tienen
// lugar se quedan con una posicion vieja y, al caerse o aclararse, escriben sus vertices encima de otro arbol: franjas que
// cruzan el mapa. Se reservan 10 tandas (los arreglos del BFME1 admiten 20; los otros usan vectores). ~1,2 MB cada una.
static uint32_t g_arbReserva;
static void __fastcall h_ArbReserva(void* self, void*, int n) {
    ((void(__thiscall*)(void*, int))(uintptr_t)g_arbReserva)(self, n < 10 ? 10 : n);
    static int v; if (v < 5) { v++; Log("arboles: %d tandas (el juego pedia %d)\n", n < 10 ? 10 : n, n); }
}
// BFME1: anota cuantas tandas hicieron falta (mas de 3 = antes se habrian estirado)
static void __fastcall h_ArbCargar(uint8_t* self, void*, void* p) {
    ((void(__thiscall*)(void*, void*))0x43FBAC)(self, p);
    static int mayor; int n = 0;
    while (n < 20 && *(int*)(self + 0x160 + n * 4)) n++;
    if (n > mayor) { mayor = n; Log("arboles: %d tandas en uso\n", n); }
}
static void InstallArboles() {
    if (g_esBfme1) {
        static const uint8_t viejo[] = {0x83, 0xE0, 0x11, 0x83, 0xC0, 0x03}, nuevo[] = {0x83, 0xE0, 0x0A, 0x83, 0xC0, 0x0A};
        bool ok = PatchBytes(0xB367EE, viejo, nuevo, 6);
        Log("arboles: %s\n", ok ? "lugar para 10 tandas" : "el exe no coincide");
        if (ok) CallPatch(0xB380CD, 0x43FBAC, (void*)h_ArbCargar);
        return;
    }
    static const uint32_t t[][3] = {{0x4E6FDD, 0x4EA214, 0x4E6D94}, {0x4E699E, 0x4E9BD5, 0x4E6755}};  // BFME2 1.06; Rey Brujo y AotR
    const uint32_t* e = t[g_j == &g_juegos[1] ? 0 : 1];
    g_arbReserva = e[2];
    CallPatch(e[0], e[2], (void*)h_ArbReserva);
    CallPatch(e[1], e[2], (void*)h_ArbReserva);
}