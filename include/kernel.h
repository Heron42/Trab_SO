#ifndef KERNEL_H
#define KERNEL_H

#include "policy.h"
#include "runqueue.h"
#include "types.h"

/**
 * @brief Estrutura representando o Kernel.
 * 
 * Armazena o estado global do sistema, incluindo a configuração e as filas de processos prontos para
 * cada CPU.
 * No futuro, armazenará mais dados, que serão adicionados conforme exigidos pelo restante da
 * implementação.
 */
typedef struct Kernel {
	Config config;
	RunQueue queues[MAX_CPUS];
} Kernel;

#endif
