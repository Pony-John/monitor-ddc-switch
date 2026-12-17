#include <windows.h>
#include <physicalmonitorenumerationapi.h>
#include <lowlevelmonitorconfigurationapi.h>  
#include <cstdio>

// 如果编译仍然报未声明，取消下面这行的注释
// extern "C" BOOL WINAPI SetVCPFeature(HANDLE hMonitor, BYTE bVCPCode, DWORD dwNewValue);

int main() {
    HMONITOR hMon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    DWORD count = 0;
    GetNumberOfPhysicalMonitorsFromHMONITOR(hMon, &count);
    printf("Physical monitors found: %lu\n", count);

    PHYSICAL_MONITOR* monitors = new PHYSICAL_MONITOR[count];
    GetPhysicalMonitorsFromHMONITOR(hMon, count, monitors);

    for (DWORD i = 0; i < count; i++) {
        BOOL ok = SetVCPFeature(monitors[i].hPhysicalMonitor, 0x60, 0x11);
        printf("Monitor %lu: SetVCP(0x60, 0x11) ok=%d lastErr=%lu\n",
               i, ok, ok ? 0 : GetLastError());
    }

    delete[] monitors;
    return 0;
}