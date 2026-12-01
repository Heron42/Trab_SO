#include "cpu_queue_arch.h"

#include "kernel.h"

/**
 * @brief Função de admissão de processos para uma fila global de CPU.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo sendo admitido.
 * 
 * @return 0 se sucesso; -1 se parâmetro inválido ou erro na execução.
 */
static int queue_global_admit(Kernel *kernel, PCB *pcb)
{
    int result;

    if (kernel == NULL || pcb == NULL) {
        return -1;
    }
    pthread_mutex_lock(&kernel->queue_mutex);
    result = rq_push_back(&kernel->queues[0], pcb);
    pthread_mutex_unlock(&kernel->queue_mutex);
    return result;
}

/**
 * @brief Função de obtenção do próximo processo em uma fila global de CPU.
 * 
 * @param kernel Endereço do Kernel.
 * @param cpu_id Índice/identificador da CPU (não utilizado).
 * 
 * @return Ponteiro para o processo obtido.
 */
static PCB *queue_global_take(Kernel *kernel, int cpu_id)
{
    PCB *pcb;

    (void)cpu_id;
    if (kernel == NULL) {
        return NULL;
    }
    pthread_mutex_lock(&kernel->queue_mutex);
    pcb = kernel->policy->pick(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex);
    return pcb;
}

/**
 * @brief Função de reinserção e obtenção de um processo em uma fila global de CPU.
 * 
 * @param kernel Endereço do Kernel.
 * @param cpu_id Índice/identificador da CPU (não utilizado).
 * @param pcb Ponteiro para o PCB do processo sendo reinserido na fila.
 * 
 * @return Ponteiro para o PCB do próximo processo escolhido pela política.
 */
static PCB *queue_global_requeue(Kernel *kernel, int cpu_id, PCB *pcb)
{
    PCB *next;

    (void)cpu_id;
    if (kernel == NULL || pcb == NULL) {
        return NULL;
    }
    pthread_mutex_lock(&kernel->queue_mutex);
    if (rq_push_back(&kernel->queues[0], pcb) != 0) {
        pthread_mutex_unlock(&kernel->queue_mutex);
        return NULL;
    }
    next = kernel->policy->pick(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex);
    return next;
}

static const CpuQueueArch cpu_queue_arch_global = {
    "GLOBAL",
    queue_global_admit,
    queue_global_take,
    queue_global_requeue
};

/*
 * Implementação temporária enquanto não implementamos a arquitetura POR_CPU.
 */
static const CpuQueueArch cpu_queue_arch_per_cpu = {
    "POR_CPU",
    queue_global_admit,
    queue_global_take,
    queue_global_requeue
};

const CpuQueueArch *cpu_queue_arch_get(QueueMode mode)
{
    if (mode == QUEUE_PER_CPU) {
        return &cpu_queue_arch_per_cpu;
    }
    return &cpu_queue_arch_global;
}
