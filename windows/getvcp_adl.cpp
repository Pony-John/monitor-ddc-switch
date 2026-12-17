#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include "adl_sdk.h"

typedef void*(__stdcall* ADL_MAIN_MALLOC_CALLBACK)(int);

typedef int (*ADL2_MAIN_CONTROL_CREATE)(ADL_MAIN_MALLOC_CALLBACK, int, ADL_CONTEXT_HANDLE*);
typedef int (*ADL2_MAIN_CONTROL_DESTROY)(ADL_CONTEXT_HANDLE);
typedef int (*ADL2_ADAPTER_NUMBEROFADAPTERS_GET)(ADL_CONTEXT_HANDLE, int*);
typedef int (*ADL2_ADAPTER_ADAPTERINFO_GET)(ADL_CONTEXT_HANDLE, LPAdapterInfo, int);
typedef int (*ADL2_DISPLAY_DISPLAYINFO_GET)(ADL_CONTEXT_HANDLE, int, int*, ADLDisplayInfo**, int);
typedef int (*ADL2_DISPLAY_DDCBLOCKACCESSGET)(ADL_CONTEXT_HANDLE, int, int, int, int, int, LPBYTE, int*, LPBYTE);

void* __stdcall adlMalloc(int size) { return malloc(size); }

static void hexdump(const char *tag, const unsigned char *buf, int len) {
    printf("%s (%d bytes): ", tag, len);
    for (int i = 0; i < len; i++) printf("%02X ", buf[i]);
    printf("\n");
}

int main() {
    HMODULE hDll = LoadLibraryA("atiadlxx.dll");
    if (!hDll) { printf("LoadLibrary failed: %lu\n", GetLastError()); return 1; }

    auto create = (ADL2_MAIN_CONTROL_CREATE)GetProcAddress(hDll, "ADL2_Main_Control_Create");
    if (!create) create = (ADL2_MAIN_CONTROL_CREATE)GetProcAddress(hDll, "ADL2_Main_ControlX2_Create");
    if (!create) { printf("Create failed\n"); return 1; }

    ADL_CONTEXT_HANDLE ctx = nullptr;
    int ret = create(adlMalloc, 1, &ctx);
    if (ret != ADL_OK) { printf("ADL init failed: %d\n", ret); return 1; }

    auto getNumAdapters = (ADL2_ADAPTER_NUMBEROFADAPTERS_GET)GetProcAddress(hDll, "ADL2_Adapter_NumberOfAdapters_Get");
    auto getAdapters = (ADL2_ADAPTER_ADAPTERINFO_GET)GetProcAddress(hDll, "ADL2_Adapter_AdapterInfo_Get");
    auto getDisplays = (ADL2_DISPLAY_DISPLAYINFO_GET)GetProcAddress(hDll, "ADL2_Display_DisplayInfo_Get");
    auto ddcGet = (ADL2_DISPLAY_DDCBLOCKACCESSGET)GetProcAddress(hDll, "ADL2_Display_DDCBlockAccess_Get");

    if (!getNumAdapters || !getAdapters || !getDisplays || !ddcGet) {
        printf("GetProcAddress failed\n"); return 1;
    }

    int nAdapters = 0;
    ret = getNumAdapters(ctx, &nAdapters);
    if (ret != ADL_OK) { printf("numAdapters failed: %d\n", ret); return 1; }

    AdapterInfo* adapters = (AdapterInfo*)calloc(nAdapters, sizeof(AdapterInfo));
    ret = getAdapters(ctx, adapters, nAdapters * sizeof(AdapterInfo));
    if (ret < 0) { printf("adapterInfo failed: %d\n", ret); return 1; }

    for (int i = 0; i < nAdapters; i++) {
        if (adapters[i].iVendorID != 1002) continue;

        int nDisplays = 0;
        ADLDisplayInfo* displays = nullptr;
        ret = getDisplays(ctx, adapters[i].iAdapterIndex, &nDisplays, &displays, 0);
        if (ret != ADL_OK) continue;

        for (int j = 0; j < nDisplays; j++) {
            if (!(displays[j].iDisplayInfoValue & ADL_DISPLAY_DISPLAYINFO_DISPLAYCONNECTED)) continue;

            int logicalIdx = displays[j].displayID.iDisplayLogicalIndex;
            printf("\nTrying adapterIdx=%d, displayIdx=%d (logical=%d)\n",
                   adapters[i].iAdapterIndex, j, logicalIdx);

            unsigned char req[5] = { 0x51, 0x82, 0x01, 0x60, 0xDC };
            unsigned char resp[16] = {0};
            int recvLen = 16;

            ret = ddcGet(ctx, adapters[i].iAdapterIndex, logicalIdx,
                        0x11,        // SWITCHDDC2 | COMBOWRITEREAD
                         0, 5, req, &recvLen, resp);

            if (ret == ADL_OK && recvLen > 0) {
                hexdump("  resp", resp, recvLen);
                if (recvLen >= 10 && resp[2] == 0x02 && resp[3] == 0x00) {
                    unsigned int curval = (resp[8] << 8) | resp[9];
                    printf("  VCP 0x60 current = 0x%04X (%u)", curval, curval);
                    if (curval == 0x0F) printf(" -> DP\n");
                    else if (curval == 0x11) printf(" -> HDMI\n");
                    else printf(" -> unknown\n");
                }
            }
        }
        if (displays) free(displays);
    }

    free(adapters);
    auto destroy = (ADL2_MAIN_CONTROL_DESTROY)GetProcAddress(hDll, "ADL2_Main_Control_Destroy");
    if (destroy) destroy(ctx);
    FreeLibrary(hDll);
    return 0;
}