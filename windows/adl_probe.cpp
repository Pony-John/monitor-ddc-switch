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

void* __stdcall adlMalloc(int size) { return malloc(size); }

int main() {
    HMODULE hDll = LoadLibraryA("atiadlxx.dll");
    if (!hDll) { printf("LoadLibrary atiadlxx.dll failed: %lu\n", GetLastError()); return 1; }

    auto create = (ADL2_MAIN_CONTROL_CREATE)GetProcAddress(hDll, "ADL2_Main_Control_Create");
    if (!create) create = (ADL2_MAIN_CONTROL_CREATE)GetProcAddress(hDll, "ADL2_Main_ControlX2_Create");
    if (!create) { printf("GetProcAddress Main_Control_Create failed\n"); return 1; }

    ADL_CONTEXT_HANDLE ctx = nullptr;
    int ret = create(adlMalloc, 1, &ctx);
    if (ret != ADL_OK) { printf("ADL init failed: %d\n", ret); return 1; }

    auto getNumAdapters = (ADL2_ADAPTER_NUMBEROFADAPTERS_GET)GetProcAddress(hDll, "ADL2_Adapter_NumberOfAdapters_Get");
    auto getAdapters = (ADL2_ADAPTER_ADAPTERINFO_GET)GetProcAddress(hDll, "ADL2_Adapter_AdapterInfo_Get");
    auto getDisplays = (ADL2_DISPLAY_DISPLAYINFO_GET)GetProcAddress(hDll, "ADL2_Display_DisplayInfo_Get");
    if (!getNumAdapters || !getAdapters || !getDisplays) {
        printf("GetProcAddress failed\n"); return 1;
    }

    int nAdapters = 0;
    ret = getNumAdapters(ctx, &nAdapters);
    if (ret != ADL_OK) { printf("NumberOfAdapters failed: %d\n", ret); return 1; }
    printf("Total adapters: %d\n", nAdapters);
    if (nAdapters <= 0) return 0;

    AdapterInfo* adapters = (AdapterInfo*)calloc(nAdapters, sizeof(AdapterInfo));
    ret = getAdapters(ctx, adapters, nAdapters * sizeof(AdapterInfo));
    if (ret < 0) { printf("AdapterInfo_Get failed: %d\n", ret); return 1; }

    for (int i = 0; i < nAdapters; i++) {
        if (adapters[i].iVendorID != 1002) continue;
        printf("Adapter %d (index %d): %s\n", i, adapters[i].iAdapterIndex, adapters[i].strAdapterName);

        int nDisplays = 0;
        ADLDisplayInfo* displays = nullptr;
        ret = getDisplays(ctx, adapters[i].iAdapterIndex, &nDisplays, &displays, 0);
        if (ret != ADL_OK) {
            printf("  DisplayInfo_Get failed: %d\n", ret);
            continue;
        }
        printf("  Displays count: %d\n", nDisplays);
        for (int j = 0; j < nDisplays; j++) {
            printf("    Display %d: %s  connected=%d mapped=%d\n",
                   j,
                   displays[j].strDisplayName,
                   (displays[j].iDisplayInfoValue & ADL_DISPLAY_DISPLAYINFO_DISPLAYCONNECTED) ? 1 : 0,
                   (displays[j].iDisplayInfoValue & ADL_DISPLAY_DISPLAYINFO_DISPLAYMAPPED) ? 1 : 0);
        }
        if (displays) free(displays);
    }

    free(adapters);
    auto destroy = (ADL2_MAIN_CONTROL_DESTROY)GetProcAddress(hDll, "ADL2_Main_Control_Destroy");
    if (destroy) destroy(ctx);
    FreeLibrary(hDll);
    return 0;
}