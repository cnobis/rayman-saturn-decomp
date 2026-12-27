/* DMA of the SH-2 (2 channels) and of the SCU (3 channels) */
#ifndef LIB_SEGA_DMA_H
#define LIB_SEGA_DMA_H

#include "types.h"

typedef enum {
    DMA_DONE,
    DMA_FAILED,
    DMA_RUNNING
} DmaState;

/* Settings of an SH-2 channel. Only the fields named in fields_set are written. */
typedef struct {
    s32 source;
    s32 target;
    s32 count;          /* in units of unit_size */
    s32 target_step;    /* CPU_DMA_STAYS etc. */
    s32 source_step;
    s32 unit_size;
    s32 auto_request;
    s32 interrupt;
    s32 request_source; /* DRCR (used without auto_request) */
    s32 fields_set;
} CpuDma;

/* target_step and source_step */
#define CPU_DMA_STAYS 0
#define CPU_DMA_ADVANCES 1
#define CPU_DMA_GOES_BACK 2

#define CPU_DMA_UNIT_LONG 0x800
#define CPU_DMA_AUTO_REQUEST 0x200 /* no request from a device needed */

enum {
    CPU_DMA_SET_SOURCE = 1,
    CPU_DMA_SET_TARGET = 2,
    CPU_DMA_SET_COUNT = 4,
    CPU_DMA_SET_TARGET_STEP = 8,
    CPU_DMA_SET_SOURCE_STEP = 16,
    CPU_DMA_SET_UNIT_SIZE = 32,
    CPU_DMA_SET_AUTO_REQUEST = 64,
    CPU_DMA_SET_INTERRUPT = 128,
    CPU_DMA_SET_REQUEST_SOURCE = 256,
    CPU_DMA_CLEAR_END = 512 /* clears the transfer end flag */
};

/* DMAOR (shared by both channels) */
typedef struct {
    s32 priority;
    s32 enable;
    s32 fields_set;
} CpuDmaShared;

enum {
    CPU_DMA_SET_PRIORITY = 1,
    CPU_DMA_CLEAR_ADDRESS_ERROR = 2,
    CPU_DMA_CLEAR_INTERRUPTION = 4,
    CPU_DMA_SET_ENABLE = 8
};

/* Both are bits of DMAOR (0 for no error). */
typedef struct {
    s32 address_error;
    s32 interrupted; /* stopped by an NMI */
} CpuDmaErrors;

#define CPU_DMA_ADDRESS_ERROR 4

/* Settings of an SCU channel */
typedef struct {
    s32 source;
    s32 target;
    s32 size;        /* bytes */
    s32 read_step;   /* SCU_READ_LONGS (0 for a fixed address) */
    s32 write_step;  /* SCU_WRITE_ (0 for a fixed address) */
    s32 mode;        /* 0 for direct mode */
    s32 update_read; /* 1 writes the final address back to the register */
    s32 update_write;
    s32 start_cause; /* start factor, such as SCU_START_AT_ONCE */
    s32 fields_set;  /* applies to source and target only, the rest is always written */
} ScuDma;

#define SCU_READ_LONGS 0x100
#define SCU_WRITE_HALFWORDS 1 /* for the 16-bit B-bus (sound, VDP1, VDP2) */
#define SCU_WRITE_LONGS 2
#define SCU_START_AT_ONCE 7

enum {
    SCU_DMA_SET_SOURCE = 1,
    SCU_DMA_SET_TARGET = 2
};

/* lib/sega_dma/dma.c */
void scu_dma_set(ScuDma *request, s32 channel);
void scu_dma_start(s32 channel);
void scu_dma_get_state(s32 *busy, s32 channel);
void cpu_dma_set_shared(CpuDmaShared *settings);
void cpu_dma_set_channel(CpuDma *request, s32 channel);
void cpu_dma_start(s32 channel);
void cpu_dma_stop(s32 channel);
void cpu_dma_get_errors(CpuDmaErrors *errors);
s32 cpu_dma_has_ended(s32 channel);

/* lib/sega_dma/dma_copy.c */
DmaState cpu_dma_copy_state(void);
void cpu_dma_copy_start(s32 to, s32 from, s32 longs);
void memory_copy_init(void);
void memory_copy_start(void *to, void *from, s32 bytes);
s32 memory_copy_is_running(void);

#endif
