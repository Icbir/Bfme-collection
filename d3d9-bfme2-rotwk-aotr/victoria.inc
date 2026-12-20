// Pantalla de victoria/derrota (guifx: SFE_EvilVW y SFE_GoodVW, clips "_type=View3D"), BFME2 1.06, Rey Brujo 2.02 y Age of the Ring.
// Igual que en el BFME1 (bfme1_costados.inc): el modelo va a todo el ancho y !!!!!!!!!bfme_victoria_ancha.big ensancha su fondo.
typedef void(__cdecl* PFN_View3D2)(const float*, const float*, const char*, const char*);
static PFN_View3D2 o_View3D2;
static void __cdecl h_View3D2(const float* a, const float* b, const char* nombre, const char* props) {
    if (props && a[0] > 1.0f && b[0] > 1.2f * b[1] && (strstr(props, "SFE_EvilVW") || strstr(props, "SFE_GoodVW"))) {
        float a2[2] = {0.0f, a[1]}, b2[2] = {b[0] + 2.0f * a[0], b[1]};
        static bool dv; if (!dv) { dv = true; Log("victoria: modelo de %.0f,%.0f %.0f,%.0f a todo el ancho (%.0f)\n", a[0], a[1], b[0], b[1], b2[0]); }
        o_View3D2(a2, b2, nombre, props);
        return;
    }
    o_View3D2(a, b, nombre, props);
}
static void InstallVictoria() {
    if (g_esBfme1) return;
    bool b2 = g_j == &g_juegos[1];
    uint32_t at = b2 ? 0x812486 : 0x8151AF, fn = b2 ? 0x8120B3 : 0x814DDC;  // "mov [ebp-18h], funcion" al registrar "View3D"
    uint8_t* p = (uint8_t*)(uintptr_t)at;
    if (IsBadReadPtr(p - 3, 7) || p[-3] != 0xC7 || *(uint32_t*)p != fn) { Log("victoria: el exe no coincide, no se toca\n"); return; }
    o_View3D2 = (PFN_View3D2)(uintptr_t)fn;
    DWORD old;
    VirtualProtect(p, 4, PAGE_EXECUTE_READWRITE, &old);
    *(uint32_t*)p = (uint32_t)(uintptr_t)h_View3D2;
    VirtualProtect(p, 4, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 4);
    Log("victoria: ventana 3D enganchada\n");
}
