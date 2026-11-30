#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "kernel.h"

/**
 * @brief Rotina da thread escalonadora da CPU.
 * 
 * @param argument
 * 
 * @return NULL
 */
void *sched_cpu_main(void *argument);

#endif
