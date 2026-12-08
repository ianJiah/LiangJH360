#ifndef WINAPI_FAMILY_H
#define WINAPI_FAMILY_H

/* Minimal winapifamily.h compatibility shim for legacy Windows SDK / DirectX SDK
   builds. The D3DX9 headers only need the Desktop partition to be enabled. */

#define WINAPI_FAMILY_APP          2
#define WINAPI_FAMILY_DESKTOP_APP  100
#define WINAPI_FAMILY_PC_APP       3
#define WINAPI_FAMILY_PHONE_APP    4
#define WINAPI_FAMILY_SYSTEM       5
#define WINAPI_FAMILY_SERVER       6
#define WINAPI_FAMILY_GAMES        7
#define WINAPI_FAMILY_DATACENTER   8

#ifndef WINAPI_FAMILY
#define WINAPI_FAMILY WINAPI_FAMILY_DESKTOP_APP
#endif

#define WINAPI_PARTITION_DESKTOP 1
#define WINAPI_PARTITION_APP     1

#define WINAPI_FAMILY_PARTITION(Partitions) ((Partitions) != 0)

#endif /* WINAPI_FAMILY_H */