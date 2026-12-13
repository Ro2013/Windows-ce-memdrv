#include <windows.h>

#define IOCTL_MEM_PING       CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_MAP_PHYS   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_WRITE_PHYS CTL_CODE(FILE_DEVICE_UNKNOWN, 0x803, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_JUMP_PHYS  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x804, METHOD_BUFFERED, FILE_ANY_ACCESS)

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
#define MB_YESNO_FLAG        0x00000004U
#define IDYES_VAL            6

typedef struct {
    DWORD physAddr;
    DWORD size;
} MEM_MAP_REQ;

typedef struct {
    PVOID virtAddr;
    DWORD mappedSize;
} MEM_MAP_RESP;

typedef struct {
    DWORD physAddr;
    DWORD size;
    BYTE  data[256];
} MEM_WRITE_REQ;

typedef struct {
    DWORD targetPhysAddr;
    DWORD r0Arg;
    DWORD r1ArchId;
    DWORD r2AtargsOrDtb;
} MEM_JUMP_REQ;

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
    MessageBoxW(NULL, msg, L"MEM1 Driver", typeFlags);
}

int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPCTSTR lpCmdLine,
    int nShowCmd
) {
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
    int askJump;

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
        ShowResult(L"Step 2 Fail: ActivateDeviceEx\r\nCheck \\SDMMC\\haret\\memdrv.dll", FALSE);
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
        ShowResult(L"Step 4 Fail: IOCTL_MEM_PING", FALSE);
        CloseHandle(hFile);
        DeactivateDevice(hDev);
        return 4;
    }

    {
        MEM_MAP_REQ mapReq;
        MEM_MAP_RESP mapResp;
        mapReq.physAddr = 0x00000000;
        mapReq.size = 0x1000;
        mapResp.virtAddr = NULL;
        mapResp.mappedSize = 0;

        ok = DeviceIoControl(
            hFile,
            IOCTL_MEM_MAP_PHYS,
            &mapReq,
            sizeof(mapReq),
            &mapResp,
            sizeof(mapResp),
            &bytesOut,
            NULL
        );

        if (!ok || !mapResp.virtAddr) {
            ShowResult(L"PING OK, but MAP_PHYS failed", FALSE);
            CloseHandle(hFile);
            DeactivateDevice(hDev);
            return 5;
        }
    }

    askJump = MessageBoxW(
        NULL,
        L"PING & MAP_PHYS OK.\r\nAttempt JUMP_PHYS test? (May freeze -> press Reset)",
        L"MEM1 Jump Test",
        MB_YESNO_FLAG | MB_ICONINFO_FLAG
    );

    if (askJump == IDYES_VAL) {
        MEM_JUMP_REQ jumpReq;
        jumpReq.targetPhysAddr = 0x00000000;
        jumpReq.r0Arg = 0;
        jumpReq.r1ArchId = 0;
        jumpReq.r2AtargsOrDtb = 0;

        DeviceIoControl(
            hFile,
            IOCTL_MEM_JUMP_PHYS,
            &jumpReq,
            sizeof(jumpReq),
            NULL,
            0,
            &bytesOut,
            NULL
        );
        ShowResult(L"JUMP_PHYS returned without jumping", FALSE);
    } else {
        ShowResult(L"PING & MAP_PHYS OK (Jump skipped)", TRUE);
    }

    CloseHandle(hFile);
    DeactivateDevice(hDev);
    return 0;
}
