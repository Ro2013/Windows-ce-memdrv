#ifndef _WINCE_MINIMAL_WINDOWS_H_
#define _WINCE_MINIMAL_WINDOWS_H_

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(__cplusplus) && !defined(_WCHAR_T_DEFINED) && !defined(_WCHAR_T)
typedef uint16_t wchar_t;
#define _WCHAR_T_DEFINED 1
#endif

#ifndef WINAPI
#define WINAPI
#endif

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef uint32_t UINT32;
typedef void *PVOID;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef BYTE *PBYTE;
typedef DWORD *PDWORD;
typedef void *HANDLE;
typedef HANDLE HMODULE;
typedef const wchar_t *LPCTSTR;

#ifndef TRUE
#define TRUE 1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

#define DLL_PROCESS_ATTACH 1
#define DLL_THREAD_ATTACH  2
#define DLL_THREAD_DETACH  3
#define DLL_PROCESS_DETACH 0

#define MEM_COMMIT  0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000

#define PAGE_NOACCESS  0x01
#define PAGE_READWRITE 0x04
#define PAGE_NOCACHE   0x200
#define PAGE_PHYSICAL  0x400

#define FILE_DEVICE_UNKNOWN 0x00000022
#define METHOD_BUFFERED     0
#define FILE_ANY_ACCESS     0

#define CTL_CODE(DeviceType, Function, Method, Access) \
    (((DeviceType) << 16) | ((Access) << 14) | ((Function) << 2) | (Method))

#define ERROR_INVALID_PARAMETER    87
#define ERROR_INSUFFICIENT_BUFFER  122
#define ERROR_NOT_SUPPORTED        50

BOOL WINAPI DisableThreadLibraryCalls(HMODULE hLibModule);
void WINAPI SetLastError(DWORD dwErrCode);

LPVOID WINAPI VirtualAlloc(
    LPVOID lpAddress,
    DWORD dwSize,
    DWORD flAllocationType,
    DWORD flProtect
);

BOOL WINAPI VirtualCopy(
    LPVOID lpvDest,
    LPVOID lpvSrc,
    DWORD cbSize,
    DWORD fdwProtect
);

BOOL WINAPI VirtualFree(
    LPVOID lpAddress,
    DWORD dwSize,
    DWORD dwFreeType
);

#ifdef __cplusplus
}
#endif

#endif
