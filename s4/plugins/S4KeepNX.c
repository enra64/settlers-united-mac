/* S4KeepNX: keeps data memory non-executable in The Settlers IV, as Windows does.
 *
 * S4_Main.exe is marked NX-compatible, so Windows never makes its data memory
 * executable. Wine gives that up for the whole process as soon as one DLL without
 * the mark is loaded (mss32.dll, Mp3dec.asi, binkw32hooked.dll). On Apple Silicon,
 * Rosetta then treats writes to this memory as changed program code, and the first
 * write to a page shared with the graphics card takes more than a second.
 *
 * SPDX-License-Identifier: MIT
 */
#include <windows.h>

#define ProcessExecuteFlags 34
#define EXECUTE_DISABLE   0x1
#define EXECUTE_PERMANENT 0x8

typedef LONG (WINAPI *set_info_t)(HANDLE, int, void *, ULONG);

static BOOL program_is_nx_compatible(void)
{
    BYTE *base = (BYTE *)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    return (nt->OptionalHeader.DllCharacteristics & IMAGE_DLLCHARACTERISTICS_NX_COMPAT) != 0;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        set_info_t set_info = (set_info_t)(void *)GetProcAddress(ntdll, "NtSetInformationProcess");
        ULONG flags = EXECUTE_DISABLE | EXECUTE_PERMANENT;

        DisableThreadLibraryCalls(inst);
        /* Fails harmlessly on Windows, where the setting is already permanent. */
        if (set_info && GetProcAddress(ntdll, "wine_get_version") && program_is_nx_compatible())
            set_info(GetCurrentProcess(), ProcessExecuteFlags, &flags, sizeof(flags));
    }
    return TRUE;
}
