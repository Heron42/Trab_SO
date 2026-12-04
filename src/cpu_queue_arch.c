#include "cpu_queue_arch.h"

#include "kernel.h"

int shortestQueueIndex(Kernel *kernel);
int longestQueueIndex(Kernel *kernel);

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
    pthread_mutex_lock(&kernel->queue_mutex[0]);
    result = rq_push_back(&kernel->queues[0], pcb);
    pthread_mutex_unlock(&kernel->queue_mutex[0]);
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

    if (kernel == NULL || cpu_id < 0 || cpu_id > kernel->config.cpu_count) {
        return NULL;
    }

    pthread_mutex_lock(&kernel->idle_mutex);
    int first_free = -1;
    for(int lower = 0; lower < kernel->config.cpu_count; lower++) {
        if(!kernel->cpu_running[lower]) {
            first_free = lower;
            break;
        }
    }
    if (first_free != cpu_id) {
        pthread_mutex_unlock(&kernel->idle_mutex);
        return NULL;
    }

    pthread_mutex_lock(&kernel->queue_mutex[0]);
    pcb = kernel->policy->pick(&kernel->queues[0]);
    if (pcb != NULL){
        kernel->cpu_running[cpu_id] = 1;
    }

    pthread_mutex_unlock(&kernel->queue_mutex[0]);
    pthread_mutex_unlock(&kernel->idle_mutex);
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
    pthread_mutex_lock(&kernel->queue_mutex[0]);
    if (rq_push_back(&kernel->queues[0], pcb) != 0) {
        pthread_mutex_unlock(&kernel->queue_mutex[0]);
        return NULL;
    }
    next = kernel->policy->pick(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex[0]);
    return next;
}

/**
 * @brief Função de admissão de processos para uma fila por CPU.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo sendo admitido.
 * 
 * @return 0 se sucesso; -1 se parâmetro inválido ou erro na execução.
 */
static int queue_per_cpu_admit(Kernel *kernel, PCB *pcb)
{
    if(kernel == NULL || pcb == NULL){
        return -1;
    }
    int result;
    int shortest = shortestQueueIndex(kernel);

    pthread_mutex_lock(&kernel->queue_mutex[shortest]);
    result = rq_push_back(&kernel->queues[shortest], pcb);
    pthread_mutex_unlock(&kernel->queue_mutex[shortest]);

    return result;
}

/**
 * @brief Função de obtenção do próximo processo em uma fila por CPU.
 * 
 * @param kernel Endereço do Kernel.
 * @param cpu_id Índice/identificador da CPU
 * 
 * @return Ponteiro para o processo obtido.
 */
static PCB *queue_per_cpu_take(Kernel *kernel, int cpu_id)
{
    PCB *pcb;

    if (kernel == NULL || cpu_id > MAX_CPUS) {
        return NULL;
    }
    pthread_mutex_lock(&kernel->queue_mutex[cpu_id]);
    pcb = kernel->policy->pick(&kernel->queues[cpu_id]);
    pthread_mutex_unlock(&kernel->queue_mutex[cpu_id]);

    if (pcb == NULL){
        int longest = longestQueueIndex(kernel);
        pthread_mutex_lock(&kernel->queue_mutex[longest]);
        pcb = rq_steal_last(&kernel->queues[longest]);
        pthread_mutex_unlock(&kernel->queue_mutex[longest]);
        if(pcb != NULL){
            log_event(kernel->log, kernel->policy->name,
                "[CPU%d] Migracao PID %d CPU%d -> CPU%d", cpu_id, pcb->pid, longest, cpu_id);
            }
    }

    return pcb;
}

/**
 * @brief Função de reinserção e obtenção de um processo em filas de CPUs.
 * 
 * @param kernel Ponteiro para o kernel.
 * @param cpu_id Índice/identificador da CPU.
 * @param pcb Ponteiro para a PCB do processo a ser reinserido.
 */
static PCB *queue_per_cpu_requeue(Kernel *kernel, int cpu_id, PCB *pcb)
{
    PCB *next;

    if (kernel == NULL || pcb == NULL || cpu_id > MAX_CPUS) {
        return NULL;
    }

    int shortest = shortestQueueIndex(kernel);
    pthread_mutex_lock(&kernel->queue_mutex[shortest]);
    if (rq_push_back(&kernel->queues[shortest], pcb) != 0) {
        pthread_mutex_unlock(&kernel->queue_mutex[shortest]);
        return NULL;
    }
    pthread_mutex_unlock(&kernel->queue_mutex[shortest]);

    pthread_mutex_lock(&kernel->queue_mutex[cpu_id]);
    next = kernel->policy->pick(&kernel->queues[cpu_id]);
    pthread_mutex_unlock(&kernel->queue_mutex[cpu_id]);

    if (next == NULL){
        int longest = longestQueueIndex(kernel);
        pthread_mutex_lock(&kernel->queue_mutex[longest]);
        next = rq_steal_last(&kernel->queues[longest]);
        pthread_mutex_unlock(&kernel->queue_mutex[longest]);
        if(next != NULL){
            log_event(kernel->log, kernel->policy->name,
                "[CPU%d] Migracao PID %d CPU%d -> CPU%d", cpu_id, next->pid, longest, cpu_id);
            }
    }
    return next;
}


/**
 * @brief Função auxiliar que retorna índice da cpu com menor fila.
 */
int shortestQueueIndex(Kernel *kernel)
{
    int load;
    int active = 0;
    pthread_mutex_lock(&kernel->idle_mutex);
    if(kernel->cpu_running[0]) active = 1;
    pthread_mutex_unlock(&kernel->idle_mutex);
    pthread_mutex_lock(&kernel->queue_mutex[0]);
    int shortest = rq_len(&kernel->queues[0]) + active;
    pthread_mutex_unlock(&kernel->queue_mutex[0]);
    int cpu_index = 0;

    for(int i = 1; i < kernel->config.cpu_count; i++){
        pthread_mutex_lock(&kernel->idle_mutex);
        if(kernel->cpu_running[i]) active = 1;
        else active = 0;
        pthread_mutex_unlock(&kernel->idle_mutex);

        pthread_mutex_lock(&kernel->queue_mutex[i]);
        load = rq_len(&kernel->queues[i]) + active;
        pthread_mutex_unlock(&kernel->queue_mutex[i]);
        if(load < shortest) cpu_index = i;
    }

    return cpu_index;
}

/**
 * @brief Função auxiliar que retorna índice da cpu com maior fila.
 */
int longestQueueIndex(Kernel *kernel)
{
    int load;
    pthread_mutex_lock(&kernel->queue_mutex[0]);
    int longest = rq_len(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex[0]);
    int cpu_index = 0;

    for(int i = 1; i < kernel->config.cpu_count; i++){
        pthread_mutex_lock(&kernel->queue_mutex[i]);
        load = rq_len(&kernel->queues[i]);
        pthread_mutex_unlock(&kernel->queue_mutex[i]);
        if(load > longest) cpu_index = i;
    }

    return cpu_index;
}

static const CpuQueueArch cpu_queue_arch_global = {
    "GLOBAL",
    queue_global_admit,
    queue_global_take,
    queue_global_requeue
};

static const CpuQueueArch cpu_queue_arch_per_cpu = {
    "POR_CPU",
    queue_per_cpu_admit,
    queue_per_cpu_take,
    queue_per_cpu_requeue
};

const CpuQueueArch *cpu_queue_arch_get(QueueMode mode)
{
    if (mode == QUEUE_PER_CPU) {
        return &cpu_queue_arch_per_cpu;
    }
    return &cpu_queue_arch_global;
}