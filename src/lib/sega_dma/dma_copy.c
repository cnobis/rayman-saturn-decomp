/* Background copies in the movie player. The film library uses the SH-2's DMA for sound data, the sound driver the
   SCU's. In both cases polling the state is what purges the target from the cache once the copy is done. */
#include "common.h"
#include "lib/sega_cache.h"
#include "lib/sega_dma.h"

extern s32 cpu_dma_copy_target;
extern s32 cpu_dma_copy_bytes;

DmaState cpu_dma_copy_state(void) {
    CpuDmaErrors errors;
    DmaState state;

    cpu_dma_get_errors(&errors);
    if (errors.address_error == CPU_DMA_ADDRESS_ERROR)
        return DMA_FAILED;
    if (cpu_dma_has_ended(0)) {
        UNDECLARED(cache_purge_range)(cpu_dma_copy_target, cpu_dma_copy_bytes);
        state = DMA_DONE;
    } else
        state = DMA_RUNNING;
    return state;
}

void cpu_dma_copy_start(s32 to, s32 from, s32 longs) {
    CpuDmaShared shared;
    CpuDma request;

    cpu_dma_stop(0);
    shared.priority = 0;
    shared.enable = 1;
    shared.fields_set = CPU_DMA_SET_PRIORITY | CPU_DMA_SET_ENABLE | CPU_DMA_CLEAR_ADDRESS_ERROR
        | CPU_DMA_CLEAR_INTERRUPTION;
    cpu_dma_set_shared(&shared);
    request.source = from;
    request.target = to;
    request.count = longs;
    request.target_step = CPU_DMA_ADVANCES;
    request.source_step = CPU_DMA_ADVANCES;
    request.unit_size = CPU_DMA_UNIT_LONG;
    request.auto_request = CPU_DMA_AUTO_REQUEST;
    request.interrupt = 0;
    request.fields_set = CPU_DMA_SET_SOURCE | CPU_DMA_SET_TARGET | CPU_DMA_SET_COUNT | CPU_DMA_SET_TARGET_STEP
        | CPU_DMA_SET_SOURCE_STEP | CPU_DMA_SET_UNIT_SIZE | CPU_DMA_SET_AUTO_REQUEST | CPU_DMA_SET_INTERRUPT
        | CPU_DMA_CLEAR_END;
    cpu_dma_set_channel(&request, 0);
    cpu_dma_start(0);
    cpu_dma_copy_target = to;
    cpu_dma_copy_bytes = longs * 4;
}

/* Copies by the SCU. Assembly, because the interrupt mask is set inline. */

/* Enables the end interrupt and forgets any copy in progress. */
INCLUDE_ASM(cpk, memory_copy_init);

/* The SCU cannot access low work RAM. If either address is there, memcpy does the copy before the function returns. */
INCLUDE_ASM(cpk, memory_copy_start);

/* Returns DMA_RUNNING or DMA_DONE. */
INCLUDE_ASM(cpk, memory_copy_is_running);
