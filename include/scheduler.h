#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "kernel.h"

/**
 * @brief Argumento recebido pela thread escalonadora de uma CPU.
 */
typedef struct CpuThreadArgs {
    Kernel *kernel;
    int cpu_id;
} CpuThreadArgs;

/**
 * @brief Rotina da thread escalonadora da CPU.
 * 
 * @param argument Endereço do CpuThreadArgs contendo referência pro Kernel e ID da CPU.
 * 
 * @return NULL
 */
void *sched_cpu_main(void *argument);

#endif
