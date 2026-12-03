// dmlinux: substituto do cabeçalho do NDK. No Linux não há AHardwareBuffer: a rota de memória crua por AHB (gfx_vk_gmem.inc,
// só com DM_VK_RAW_GMEM=1) falha na alocação e o replay segue sem ela, como num aparelho sem a extensão.
#pragma once
#include <stdint.h>
typedef struct AHardwareBuffer AHardwareBuffer;
typedef struct AHardwareBuffer_Desc { uint32_t width, height, layers, format; uint64_t usage; uint32_t stride, rfu0; uint64_t rfu1; } AHardwareBuffer_Desc;
enum { AHARDWAREBUFFER_FORMAT_BLOB = 0x21 };
enum { AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN = 3ULL, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN = 3ULL << 4, AHARDWAREBUFFER_USAGE_GPU_DATA_BUFFER = 1ULL << 24 };
static inline int AHardwareBuffer_allocate(const AHardwareBuffer_Desc *d, AHardwareBuffer **out) { (void)d; if (out) *out = 0; return -38; }   // -ENOSYS
static inline void AHardwareBuffer_release(AHardwareBuffer *b) { (void)b; }
static inline int AHardwareBuffer_sendHandleToUnixSocket(const AHardwareBuffer *b, int fd) { (void)b; (void)fd; return -38; }
