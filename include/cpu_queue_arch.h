#ifndef CPU_QUEUE_ARCH_H
#define CPU_QUEUE_ARCH_H

#include "types.h"

typedef struct Kernel Kernel;

/**
 * @brief Interface comum usada pelo kernel para operações com filas de processos prontos.
 */
typedef struct CpuQueueArch {
    const char *name;
    int (*admit)(Kernel *kernel, PCB *pcb);
    PCB *(*take)(Kernel *kernel, int cpu_id);
    PCB *(*requeue)(Kernel *kernel, int cpu_id, PCB *pcb);
} CpuQueueArch;

/**
 * @brief Obtém uma arquitetura de fila de processos prontos.
 * 
 * @param mode Modo de fila desejado (global ou por cpu).
 * 
 * @return Ponteiro para a arquitetura estática implementada em cpu_queue_arch.c.
 */
const CpuQueueArch *cpu_queue_arch_get(QueueMode mode);

#endif
