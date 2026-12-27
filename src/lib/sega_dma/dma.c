/* Register access for the SCU's three DMA channels and the SH-2's two */
#include "common.h"
#include "lib/sega_dma.h"

/* SCU, per channel */
#define SCU_DMA(CHANNEL, AT) (*(volatile s32 *)((CHANNEL) * 32 + 0x25FE0000 + (AT)))
#define SCU_SOURCE 0x00
#define SCU_TARGET 0x04
#define SCU_SIZE 0x08
#define SCU_STEPS 0x0C
#define SCU_MODE 0x14

/* SH-2, per channel */
#define CPU_DMA(CHANNEL, AT) (*(volatile s32 *)((CHANNEL) * 16 + 0xFFFFFF80 + (AT)))
#define CPU_SOURCE 0
#define CPU_TARGET 4
#define CPU_COUNT 8
#define CPU_CONTROL 12
#define CPU_REQUEST_SOURCE ((volatile u8 *)0xFFFFFE71) /* DRCR0 and DRCR1 */
#define CPU_SHARED (*(volatile s32 *)0xFFFFFFB0)

/* CHCR */
#define CONTROL_ON 0x0001
#define CONTROL_ENDED 0x0002
#define CONTROL_INTERRUPT 0x0004
#define CONTROL_ONE_ADDRESS 0x0008 /* single address mode */
#define CONTROL_KEEPS_BUS 0x0010
#define CONTROL_AUTO_REQUEST 0x0200
#define CONTROL_UNIT_SIZE 0x0C00
#define CONTROL_SOURCE_STEP 0x3000
#define CONTROL_TARGET_STEP 0xC000

/* DMAOR */
#define SHARED_ON 1
#define SHARED_INTERRUPTED 2
#define SHARED_ADDRESS_ERROR 4
#define SHARED_PRIORITY 8

void scu_dma_set(ScuDma *request, s32 channel) {
    if (request->fields_set & SCU_DMA_SET_SOURCE)
        SCU_DMA(channel, SCU_SOURCE) = request->source;
    if (request->fields_set & SCU_DMA_SET_TARGET)
        SCU_DMA(channel, SCU_TARGET) = request->target;
    SCU_DMA(channel, SCU_SIZE) = request->size;
    SCU_DMA(channel, SCU_STEPS) = request->read_step | request->write_step;
    SCU_DMA(channel, SCU_MODE) = (request->update_read << 16) | request->mode | (request->update_write << 8)
        | request->start_cause;
}

/* Installs the end interrupt handler, marks the channel as busy and starts it. This function and the next four mask
   interrupts inline and are therefore assembly. */
INCLUDE_ASM(cpk, scu_dma_start);

/* *busy is 1 or 0 */
INCLUDE_ASM(cpk, scu_dma_get_state);

/* End interrupt handlers. Each marks its channel as idle and restores the previous handler. */
INCLUDE_ASM(cpk, scu_dma_0_ended);
INCLUDE_ASM(cpk, scu_dma_1_ended);
INCLUDE_ASM(cpk, scu_dma_2_ended);

void cpu_dma_set_shared(CpuDmaShared *settings) {
    s32 shared = CPU_SHARED;

    if (settings->fields_set & CPU_DMA_SET_PRIORITY)
        shared = (shared & ~SHARED_PRIORITY) | settings->priority;
    if (settings->fields_set & CPU_DMA_SET_ENABLE)
        shared = (shared & ~SHARED_ON) | settings->enable;
    if (settings->fields_set & CPU_DMA_CLEAR_ADDRESS_ERROR)
        shared &= ~SHARED_ADDRESS_ERROR;
    if (settings->fields_set & CPU_DMA_CLEAR_INTERRUPTION)
        shared &= ~SHARED_INTERRUPTED;
    CPU_SHARED = shared;
}

void cpu_dma_set_channel(CpuDma *request, s32 channel) {
    s32 control;

    if (request->fields_set & CPU_DMA_SET_SOURCE)
        CPU_DMA(channel, CPU_SOURCE) = request->source;
    if (request->fields_set & CPU_DMA_SET_TARGET)
        CPU_DMA(channel, CPU_TARGET) = request->target;
    if (request->fields_set & CPU_DMA_SET_COUNT)
        CPU_DMA(channel, CPU_COUNT) = request->count;
    control = CPU_DMA(channel, CPU_CONTROL);
    if (request->fields_set & CPU_DMA_SET_TARGET_STEP)
        control = (control & ~CONTROL_TARGET_STEP) | (request->target_step << 14);
    if (request->fields_set & CPU_DMA_SET_SOURCE_STEP)
        control = (control & ~CONTROL_SOURCE_STEP) | (request->source_step << 12);
    if (request->fields_set & CPU_DMA_SET_UNIT_SIZE)
        control = (control & ~CONTROL_UNIT_SIZE) | request->unit_size;
    if (request->fields_set & CPU_DMA_SET_AUTO_REQUEST)
        control = (control & ~CONTROL_AUTO_REQUEST) | request->auto_request;
    control &= ~CONTROL_KEEPS_BUS;
    control &= ~CONTROL_ONE_ADDRESS;
    if (request->fields_set & CPU_DMA_SET_INTERRUPT)
        control = (control & ~CONTROL_INTERRUPT) | request->interrupt;
    if (request->fields_set & CPU_DMA_CLEAR_END)
        control &= ~CONTROL_ENDED;
    CPU_DMA(channel, CPU_CONTROL) = control;
    if (request->fields_set & CPU_DMA_SET_REQUEST_SOURCE)
        CPU_REQUEST_SOURCE[channel] = request->request_source;
}

void cpu_dma_start(s32 channel) {
    CPU_DMA(channel, CPU_CONTROL) |= CONTROL_ON;
}

void cpu_dma_stop(s32 channel) {
    CPU_DMA(channel, CPU_CONTROL) &= ~CONTROL_ON;
}

/* Never called. */
void cpu_dma_disable_all(void) {
    CPU_SHARED &= ~SHARED_ON;
}

void cpu_dma_get_errors(CpuDmaErrors *errors) {
    s32 shared = CPU_SHARED;

    errors->address_error = shared & SHARED_ADDRESS_ERROR;
    errors->interrupted = shared & SHARED_INTERRUPTED;
}

s32 cpu_dma_has_ended(s32 channel) {
    return CPU_DMA(channel, CPU_CONTROL) & CONTROL_ENDED;
}
