/* S4TerrainRefresh.asi - work around the black terrain at the first mission start with the
 * Settlers United HD patch under Wine.
 *
 * S4 renders the whole landscape once when a map starts and afterwards only what changes.
 * The HD patch only captures terrain after it has switched to its DX11 render state. Under
 * Wine (Wine Mono) that switch comes about 0.8 s late on the first mission of a session, so
 * the full render is missed and the screen stays black except for later deltas.
 *
 * S4's RenderTerrains() (0x66b8e0) does a full landscape redraw when the byte at 0x116927e is
 * set (it also sets it itself after a large camera jump); the zoom setter (0x658bc0) sets the
 * word 0x116927e to 0x0101. For the first three seconds after each map start, this plugin
 * sets that same word every 100 ms, so S4 redraws the whole landscape soon after the HD patch
 * starts listening. The zoom is not touched. Uses the S4 Mod API (S4ModApi.dll) for the map start and per-frame callbacks.
 *
 * Addresses are for S4_Main.exe of The Settlers IV History Edition 2.50.1516 (image base
 * 0x400000); the plugin checks the build before writing anything.
 *
 * Build: i686-w64-mingw32-gcc -O2 -shared -s -o S4TerrainRefresh.asi S4TerrainRefresh.c
 * Install: copy to the S4 game folder (next to S4_Main.exe; the SU launcher deletes unknown
 *          .asi files from Plugins/). Remove the file to uninstall.
 */
#include <windows.h>

#define WINDOW_MS 3000   /* keep requesting redraws this long after a map start */
#define INTERVAL_MS 100  /* ... this often */

/* S4_Main.exe 2.50.1516, offsets from the image base. */
#define REDRAW_FLAGS_RVA 0xd6927e      /* 0x116927e: WORD, 0x0101 = full landscape redraw */
#define CHECK_RVA 0x26ba2f            /* 0x66ba2f: cmpb $0x0,0x116927e in RenderTerrains() */
static const BYTE check_bytes[] = {0x80, 0x3d, 0x7e, 0x92, 0x16, 0x01, 0x00};

/* ISettlers4Api2 (S4ModApi.h, MIT licensed): vtable slots. */
#define SLOT_ADD_FRAME_LISTENER 6
#define SLOT_ADD_MAP_INIT_LISTENER 8

typedef struct s4api { void **vtbl; } s4api;
typedef HRESULT (__stdcall *frame_cb)(void *surface, INT32 pillarbox_width, void *reserved);
typedef HRESULT (__stdcall *map_init_cb)(void *reserved0, void *reserved1);
typedef UINT32 (__stdcall *add_frame_listener_fn)(s4api *api, frame_cb cb);
typedef UINT32 (__stdcall *add_map_init_listener_fn)(s4api *api, map_init_cb cb);
typedef HRESULT (__stdcall *create_interface_fn)(const GUID *iid, s4api **api);

static const GUID IID_ISettlers4Api2 =
        {0x05104b9f, 0x52d3, 0x4904, {0x8d, 0x6f, 0xa7, 0xc3, 0x01, 0x2e, 0xab, 0xdd}};

static s4api *api;
static BYTE *base;
static volatile LONG pending;
static DWORD map_start_time, last_request;
static unsigned int requests;

static HRESULT __stdcall on_map_init(void *reserved0, void *reserved1)
{
    map_start_time = last_request = GetTickCount();
    requests = 0;
    InterlockedExchange(&pending, 1);
    return S_OK;
}

static HRESULT __stdcall on_frame(void *surface, INT32 pillarbox_width, void *reserved)
{
    DWORD now;
    char buf[96];

    if (!pending)
        return S_OK;
    now = GetTickCount();
    if (now - map_start_time >= WINDOW_MS)
    {
        InterlockedExchange(&pending, 0);
        wsprintfA(buf, "S4TerrainRefresh: requested %u full landscape redraws\n", requests);
        OutputDebugStringA(buf);
        return S_OK;
    }
    if (now - last_request < INTERVAL_MS)
        return S_OK;
    last_request = now;
    ++requests;
    *(volatile WORD *)(base + REDRAW_FLAGS_RVA) = 0x0101;
    return S_OK;
}

static void init(void)
{
    create_interface_fn create;
    HMODULE modapi;

    base = (BYTE *)GetModuleHandleA(NULL);
    if (IsBadReadPtr(base + CHECK_RVA, sizeof(check_bytes))
            || memcmp(base + CHECK_RVA, check_bytes, sizeof(check_bytes)))
    {
        OutputDebugStringA("S4TerrainRefresh: unsupported S4_Main.exe build, doing nothing\n");
        return;
    }
    if (!(modapi = GetModuleHandleA("S4ModApi.dll")) && !(modapi = LoadLibraryA("S4ModApi.dll")))
    {
        OutputDebugStringA("S4TerrainRefresh: S4ModApi.dll not found\n");
        return;
    }
    if (!(create = (create_interface_fn)GetProcAddress(modapi, "S4CreateInterface"))
            || FAILED(create(&IID_ISettlers4Api2, &api)) || !api)
    {
        OutputDebugStringA("S4TerrainRefresh: S4CreateInterface failed\n");
        api = NULL;
        return;
    }
    ((add_map_init_listener_fn)api->vtbl[SLOT_ADD_MAP_INIT_LISTENER])(api, on_map_init);
    ((add_frame_listener_fn)api->vtbl[SLOT_ADD_FRAME_LISTENER])(api, on_frame);
    OutputDebugStringA("S4TerrainRefresh: loaded\n");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    HMODULE self;

    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(instance);
        /* The game folder also holds Miles sound codecs (*.asi); Miles loads and unloads every
         * .asi there. Pin this module so its registered callbacks can never dangle. */
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                (LPCSTR)DllMain, &self);
        init();
    }
    return TRUE;
}
