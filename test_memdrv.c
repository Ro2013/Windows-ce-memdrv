#include <windows.h>

#define IOCTL_MEM_PING     CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_MAP_PHYS CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)

typedef void *HWND;
typedef void *HINSTANCE;
typedef void *HKEY;
typedef unsigned int UINT;
typedef long LONG;
typedef long LONG_PTR;

#define HKEY_LOCAL_MACHINE ((HKEY)0x80000002)
#define REG_SZ             1
#define REG_DWORD          4
#define ERROR_SUCCESS      0

#define GENERIC_READ         0x80000000
#define GENERIC_WRITE        0x40000000
#define OPEN_EXISTING        3
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)

#define MB_OK_FLAG           0x00000000U
#define MB_ICONINFO_FLAG     0x00000040U
#define MB_ICONERR_FLAG      0x00000010U

typedef struct {
    DWORD physAddr;
    DWORD size;
    DWORD flags;
} MEM_MAP_REQ;

typedef struct {
    PVOID virtAddr;
    DWORD mappedSize;
} MEM_MAP_RES;

LONG WINAPI RegCreateKeyExW(
    HKEY hKey,
    LPCTSTR lpSubKey,
    DWORD Reserved,
    LPCTSTR lpClass,
    DWORD dwOptions,
    DWORD samDesired,
    LPVOID lpSecurityAttributes,
    HKEY *phkResult,
    PDWORD lpdwDisposition
);

LONG WINAPI RegSetValueExW(
    HKEY hKey,
    LPCTSTR lpValueName,
    DWORD Reserved,
    DWORD dwType,
    const BYTE *lpData,
    DWORD cbData
);

LONG WINAPI RegCloseKey(HKEY hKey);

HANDLE WINAPI ActivateDeviceEx(
    LPCTSTR lpszDevKey,
    LPCTSTR lpRegPath,
    DWORD cPostInit,
    LPVOID lpvParam
);

BOOL WINAPI DeactivateDevice(HANDLE hDevice);

HANDLE WINAPI CreateFileW(
    LPCTSTR lpFileName,
    DWORD dwDesiredAccess,
    DWORD dwShareMode,
    LPVOID lpSecurityAttributes,
    DWORD dwCreationDisposition,
    DWORD dwFlagsAndAttributes,
    HANDLE hTemplateFile
);

BOOL WINAPI DeviceIoControl(
    HANDLE hDevice,
    DWORD dwIoControlCode,
    LPVOID lpInBuffer,
    DWORD nInBufferSize,
    LPVOID lpOutBuffer,
    DWORD nOutBufferSize,
    PDWORD lpBytesReturned,
    LPVOID lpOverlapped
);

BOOL WINAPI CloseHandle(HANDLE hObject);

int WINAPI MessageBoxW(
    HWND hWnd,
    LPCTSTR lpText,
    LPCTSTR lpCaption,
    UINT uType
);

static DWORD WcharLen(const wchar_t *s) {
    DWORD len = 0;
    if (!s) return 0;
    while (s[len] != L'\0') {
        len++;
    }
    return len;
}

static void ShowResult(const wchar_t *msg, BOOL ok) {
    UINT typeFlags = ok ? (MB_OK_FLAG | MB_ICONINFO_FLAG) : (MB_OK_FLAG | MB_ICONERR_FLAG);
    MessageBoxW(NULL, msg, L"MEM1 Test", typeFlags);
}

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPCTSTR lpCmdLine,
    int nShowCmd
) {
    /* 若 R5800 上 SD 卡掛載名稱不同，可改為 \Storage Card\haret\memdrv.dll */
    const wchar_t *regPath = L"Drivers\\Active\\95";
    const wchar_t *dllPath = L"\\SDMMC\\haret\\memdrv.dll";
    const wchar_t *prefix  = L"MEM";
    DWORD indexVal         = 1;
    DWORD flagsVal         = 0;

    HKEY hKey = NULL;
    HANDLE hDev = NULL;
    HANDLE hFile = INVALID_HANDLE_VALUE;
    DWORD pingReply = 0;
    DWORD bytesOut = 0;
    BOOL ok = FALSE;
    int exitCode = 1;

    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;
    (void)nShowCmd;

    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, regPath, 0, NULL, 0, 0, NULL, &hKey, NULL) != ERROR_SUCCESS) {
        ShowResult(L"Step 1 Fail: RegCreateKeyExW", FALSE);
        return 1;
    }

    RegSetValueExW(hKey, L"Prefix", 0, REG_SZ, (const BYTE *)prefix, (WcharLen(prefix) + 1) * sizeof(wchar_t));
    RegSetValueExW(hKey, L"Dll", 0, REG_SZ, (const BYTE *)dllPath, (WcharLen(dllPath) + 1) * sizeof(wchar_t));
    RegSetValueExW(hKey, L"Index", 0, REG_DWORD, (const BYTE *)&indexVal, sizeof(DWORD));
    RegSetValueExW(hKey, L"Flags", 0, REG_DWORD, (const BYTE *)&flagsVal, sizeof(DWORD));
    RegCloseKey(hKey);

    hDev = ActivateDeviceEx(regPath, NULL, 0, NULL);
    if (!hDev) {
        ShowResult(L"Step 2 Fail: ActivateDeviceEx\r\nCheck DLL path in SD card.", FALSE);
        return 2;
    }

    hFile = CreateFileW(L"MEM1:", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        ShowResult(L"Step 3 Fail: CreateFileW MEM1:", FALSE);
        DeactivateDevice(hDev);
        return 3;
    }

    ok = DeviceIoControl(
        hFile,
        IOCTL_MEM_PING,
        NULL,
        0,
        &pingReply,
        sizeof(pingReply),
        &bytesOut,
        NULL
    );

    if (!ok || bytesOut != sizeof(DWORD) || pingReply != 0x57434536) {
        ShowResult(L"Step 4 Fail: IOCTL_MEM_PING mismatch", FALSE);
        exitCode = 4;
    } else {
        MEM_MAP_REQ req;
        MEM_MAP_RES res;
        req.physAddr = 0x00000000;
        req.size = 0x1000;
        req.flags = 0;
        res.virtAddr = NULL;
        res.mappedSize = 0;

        ok = DeviceIoControl(
            hFile,
            IOCTL_MEM_MAP_PHYS,
            &req,
            sizeof(req),
            &res,
            sizeof(res),
            &bytesOut,
            NULL
        );

        if (ok && res.virtAddr != NULL) {
            ShowResult(L"PING OK (0x57434536) & MAP_PHYS OK!", TRUE);
            exitCode = 0;
        } else {
            ShowResult(L"PING OK (0x57434536), but MAP_PHYS failed", FALSE);
            exitCode = 5;
        }
    }

    CloseHandle(hFile);
    DeactivateDevice(hDev);
    return exitCode;
}
