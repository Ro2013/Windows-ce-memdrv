#include <windows.h>

#define IOCTL_MEM_PING       CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_MAP_PHYS   CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_WRITE_PHYS CTL_CODE(FILE_DEVICE_UNKNOWN, 0x803, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_MEM_JUMP_PHYS  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x804, METHOD_BUFFERED, FILE_ANY_ACCESS)

#ifndef PAGE_PHYSICAL
#define PAGE_PHYSICAL        0x400
#endif

#ifndef PAGE_NOCACHE
#define PAGE_NOCACHE         0x200
#endif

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

typedef void (*PFN_LINUX_ENTRY)(DWORD r0, DWORD r1, DWORD r2);

extern DWORD SetKMode(DWORD fMode);

static void CopyBytes(BYTE *dst, const BYTE *src, DWORD count) {
    DWORD i;
    if (!dst || !src) return;
    for (i = 0; i < count; i++) {
        dst[i] = src[i];
    }
}

BOOL WINAPI DllMain(HANDLE hinstDLL, DWORD dwReason, LPVOID lpvReserved) {
    if (dwReason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls((HMODULE)hinstDLL);
    }
    return TRUE;
}

DWORD MEM_Init(LPCTSTR pContext, LPCVOID lpvBusContext) {
    (void)pContext;
    (void)lpvBusContext;
    return 1;
}

BOOL MEM_Deinit(DWORD hDeviceContext) {
    (void)hDeviceContext;
    return TRUE;
}

DWORD MEM_Open(DWORD hDeviceContext, DWORD AccessCode, DWORD ShareMode) {
    (void)hDeviceContext;
    (void)AccessCode;
    (void)ShareMode;
    return 1;
}

BOOL MEM_Close(DWORD hOpenContext) {
    (void)hOpenContext;
    return TRUE;
}

static BOOL MapPhysicalRange(DWORD physAddr, DWORD size, PVOID *ppVirt, PDWORD pAlignedSize) {
    DWORD alignedSize;
    DWORD pageOffset;
    DWORD alignedPhys;
    PVOID pVirt;
    BOOL ok;

    if (size == 0 || !ppVirt || !pAlignedSize) {
        return FALSE;
    }

    pageOffset = physAddr & 0xFFF;
    alignedPhys = physAddr & ~0xFFF;
    alignedSize = ((size + pageOffset + 0xFFF) & ~0xFFF);

    pVirt = VirtualAlloc(NULL, alignedSize, MEM_RESERVE, PAGE_NOACCESS);
    if (!pVirt) {
        return FALSE;
    }

    ok = VirtualCopy(
        pVirt,
        (LPVOID)(alignedPhys >> 8),
        alignedSize,
        PAGE_PHYSICAL | PAGE_READWRITE | PAGE_NOCACHE
    );

    if (!ok) {
        VirtualFree(pVirt, 0, MEM_RELEASE);
        return FALSE;
    }

    *ppVirt = (PBYTE)pVirt + pageOffset;
    *pAlignedSize = alignedSize;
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
    (void)hOpenContext;

    if (pdwActualOut) {
        *pdwActualOut = 0;
    }

    switch (dwCode) {
        case IOCTL_MEM_PING: {
            if (!pBufOut || dwLenOut < sizeof(DWORD)) {
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return FALSE;
            }
            *(DWORD *)pBufOut = 0x57434536;
            if (pdwActualOut) {
                *pdwActualOut = sizeof(DWORD);
            }
            return TRUE;
        }

        case IOCTL_MEM_MAP_PHYS: {
            MEM_MAP_REQ *req;
            MEM_MAP_RESP *resp;
            PVOID pVirt = NULL;
            DWORD alignedSize = 0;

            if (!pBufIn || dwLenIn < sizeof(MEM_MAP_REQ) ||
                !pBufOut || dwLenOut < sizeof(MEM_MAP_RESP)) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            req = (MEM_MAP_REQ *)pBufIn;
            resp = (MEM_MAP_RESP *)pBufOut;

            if (!MapPhysicalRange(req->physAddr, req->size, &pVirt, &alignedSize)) {
                return FALSE;
            }

            resp->virtAddr = pVirt;
            resp->mappedSize = alignedSize;
            if (pdwActualOut) {
                *pdwActualOut = sizeof(MEM_MAP_RESP);
            }
            return TRUE;
        }

        case IOCTL_MEM_WRITE_PHYS: {
            MEM_WRITE_REQ *req;
            PVOID pVirt = NULL;
            DWORD alignedSize = 0;

            if (!pBufIn || dwLenIn < sizeof(MEM_WRITE_REQ)) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            req = (MEM_WRITE_REQ *)pBufIn;
            if (req->size == 0 || req->size > sizeof(req->data)) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            if (!MapPhysicalRange(req->physAddr, req->size, &pVirt, &alignedSize)) {
                return FALSE;
            }

            CopyBytes((BYTE *)pVirt, req->data, req->size);
            VirtualFree((PVOID)((DWORD)pVirt & ~0xFFF), 0, MEM_RELEASE);

            if (pdwActualOut) {
                *pdwActualOut = 0;
            }
            return TRUE;
        }

        case IOCTL_MEM_JUMP_PHYS: {
            MEM_JUMP_REQ *req;
            PVOID pVirt = NULL;
            DWORD alignedSize = 0;
            PFN_LINUX_ENTRY pEntry;

            if (!pBufIn || dwLenIn < sizeof(MEM_JUMP_REQ)) {
                SetLastError(ERROR_INVALID_PARAMETER);
                return FALSE;
            }

            req = (MEM_JUMP_REQ *)pBufIn;
            if (!MapPhysicalRange(req->targetPhysAddr, 0x1000, &pVirt, &alignedSize)) {
                return FALSE;
            }

            SetKMode(1);
            pEntry = (PFN_LINUX_ENTRY)pVirt;
            pEntry(req->r0Arg, req->r1ArchId, req->r2AtargsOrDtb);
            return TRUE;
        }

        default:
            SetLastError(ERROR_NOT_SUPPORTED);
            return FALSE;
    }
}
