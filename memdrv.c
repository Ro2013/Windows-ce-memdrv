#include <windows.h>

#define IOCTL_MEM_PING     CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_MAP_PHYS CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)

typedef struct {
    DWORD physAddr;
    DWORD size;
} MEM_MAP_REQ;

typedef struct {
    PVOID virtAddr;
    DWORD mappedSize;
} MEM_MAP_RESP;

BOOL WINAPI DllMain(HANDLE hinstDLL, DWORD dwReason, LPVOID lpvReserved) {
    if (dwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls((HMODULE)hinstDLL);
    }
    return TRUE;
}

DWORD MEM_Init(LPCTSTR pContext, LPCVOID lpvBusContext) {
    return 1; // 回傳非 0 代表初始化成功
}

BOOL MEM_Deinit(DWORD hDeviceContext) {
    return TRUE;
}

DWORD MEM_Open(DWORD hDeviceContext, DWORD AccessCode, DWORD ShareMode) {
    return 1; // 回傳非 0 的開啟控制代碼
}

BOOL MEM_Close(DWORD hOpenContext) {
    return TRUE;
}

BOOL MEM_IOControl(
    DWORD hOpenContext,
    DWORD dwCode,
    PBYTE pBufIn,
    DWORD dwLenIn,
    PBYTE pBufOut,
    DWORD dwLenOut,
    PDWORD pdwActualOut
) {
    if (pdwActualOut) {
        *pdwActualOut = 0;
    }

    switch (dwCode) {
        case IOCTL_MEM_PING: {
            if (pBufOut && dwLenOut >= sizeof(DWORD)) {
                *(DWORD *)pBufOut = 0x57434536; // "WCE6" 測試簽章
                if (pdwActualOut) *pdwActualOut = sizeof(DWORD);
                return TRUE;
            }
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            return FALSE;
        }

        case IOCTL_MEM_MAP_PHYS: {
            MEM_MAP_REQ *req;
            MEM_MAP_RESP *resp;
            DWORD alignedSize;
            PVOID pVirt;
            BOOL ok;

            if (!pBufIn || dwLenIn < sizeof(MEM_MAP_REQ) ||
                !pBufOut || dwLenOut < sizeof(MEM_MAP_RESP)) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            req = (MEM_MAP_REQ *)pBufIn;
            resp = (MEM_MAP_RESP *)pBufOut;

            if (req->size == 0) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            // 對齊 4KB 頁面大小
            alignedSize = (req->size + 0xFFF) & ~0xFFF;

            pVirt = VirtualAlloc(0, alignedSize, MEM_RESERVE, PAGE_NOACCESS);
            if (!pVirt) {
                return FALSE;
            }

            // WinCE VirtualCopy 的實體位址需右移 8 位（physAddr / 256）
            ok = VirtualCopy(
                pVirt,
                (LPVOID)(req->physAddr >> 8),
                alignedSize,
                PAGE_PHYSICAL | PAGE_READWRITE | PAGE_NOCACHE
            );

            if (!ok) {
                VirtualFree(pVirt, 0, MEM_RELEASE);
                return FALSE;
            }

            resp->virtAddr = pVirt;
            resp->mappedSize = alignedSize;
            if (pdwActualOut) {
                *pdwActualOut = sizeof(MEM_MAP_RESP);
            }
            return TRUE;
        }

        default:
            SetLastError(ERROR_NOT_SUPPORTED);
            return FALSE;
    }
}