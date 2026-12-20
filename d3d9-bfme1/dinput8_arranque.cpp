// dinput8.dll para el BFME1 2.22: arregla un cierre del juego al abrir (EXCEPTION_ACCESS_VIOLATION en 00000000, llamado
// desde DINPUT8; volcados del 26/11 y 07/12/2026). El juego engancha LoadLibraryW/ExA/ExW en todos los modulos (C821D0) y
// recien DESPUES guarda la direccion original (130E984/980/97C). Si en ese instante otro hilo (el de DirectInput) llama a
// LoadLibraryEx, salta a 0. Pasa antes de que se cargue nuestro d3d9.dll, por eso va aca: dinput8 se carga con el exe.
// Solo se dejan esas tres direcciones puestas de antemano; el juego despues escribe las mismas. Lo demas pasa al dinput8
// de Windows.
#include <windows.h>
#include <string.h>
#include <stdint.h>
static FARPROC Real(const char* n) {
    static HMODULE h;
    if (!h) {
        char p[MAX_PATH + 16];
        UINT k = GetSystemDirectoryA(p, MAX_PATH);
        if (!k || k >= MAX_PATH) return nullptr;
        strcat_s(p, "\\dinput8.dll");
        h = LoadLibraryA(p);
    }
    return h ? GetProcAddress(h, n) : nullptr;
}
extern "C" {
HRESULT WINAPI P_DirectInput8Create(HINSTANCE i, DWORD v, const IID& r, void** o, IUnknown* u) {
    auto f = (HRESULT(WINAPI*)(HINSTANCE, DWORD, const IID&, void**, IUnknown*))Real("DirectInput8Create");
    return f ? f(i, v, r, o, u) : E_FAIL;
}
HRESULT WINAPI P_DllCanUnloadNow() { return S_FALSE; }
HRESULT WINAPI P_DllGetClassObject(const IID& c, const IID& r, void** o) {
    auto f = (HRESULT(WINAPI*)(const IID&, const IID&, void**))Real("DllGetClassObject");
    return f ? f(c, r, o) : E_FAIL;
}
HRESULT WINAPI P_DllRegisterServer() { return E_NOTIMPL; }
HRESULT WINAPI P_DllUnregisterServer() { return E_NOTIMPL; }
const void* WINAPI P_GetdfDIJoystick() { auto f = (const void*(WINAPI*)())Real("GetdfDIJoystick"); return f ? f() : nullptr; }
}
static bool Arreglar() {
    // C82000: call [130E980]; C8228D: mov [130E980],eax
    static const uint8_t a[] = {0xFF, 0x15, 0x80, 0xE9, 0x30, 0x01}, b[] = {0xA3, 0x80, 0xE9, 0x30, 0x01};
    if (IsBadReadPtr((void*)0xC82000, 6) || memcmp((void*)0xC82000, a, 6) || memcmp((void*)0xC8228D, b, 5) || IsBadWritePtr((void*)0x130E97C, 12)) return false;
    static const char* n[3] = {"LoadLibraryExW", "LoadLibraryExA", "LoadLibraryW"};
    HMODULE k = GetModuleHandleA("kernel32.dll");
    for (int i = 0; i < 3; i++) {
        uint32_t* p = (uint32_t*)0x130E97C + i;
        if (!*p) *p = (uint32_t)(uintptr_t)GetProcAddress(k, n[i]);
    }
    return true;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) {
    if (r == DLL_PROCESS_ATTACH) { DisableThreadLibraryCalls(h); Arreglar(); }
    return TRUE;
}