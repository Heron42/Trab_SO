#include "cpu_queue_arch.h"

#include "kernel.h"


/**
 * @brief Função auxiliar que bloqueia o estado de escalonamento nas cpus 
 * 
 *
 * idle_mutex protege cpu_running; em seguida, todas as filas são bloqueadas
 * por ordem crescente para tornar operações de balanceamento atômicas.
 */
static void lock_per_cpu_state(Kernel *kernel)
{
    pthread_mutex_lock(&kernel->idle_mutex);
    for (int cpu_id = 0; cpu_id < kernel->config.cpu_count; cpu_id++) {
        pthread_mutex_lock(&kernel->queue_mutex[cpu_id]);
    }
}

static void unlock_per_cpu_state(Kernel *kernel)
{
    for (int cpu_id = kernel->config.cpu_count - 1; cpu_id >= 0; cpu_id--) {
        pthread_mutex_unlock(&kernel->queue_mutex[cpu_id]);
    }
    pthread_mutex_unlock(&kernel->idle_mutex);
}

/**
 * @brief Função auxiliar que retorna o índice da menor fila de CPUs
 */
static int shortest_queue_index(Kernel *kernel)
{
    int shortest = 0;
    int shortest_load = rq_len(&kernel->queues[0]) + kernel->cpu_running[0];

    for (int cpu_id = 1; cpu_id < kernel->config.cpu_count; cpu_id++) {
        int load = rq_len(&kernel->queues[cpu_id]) +
                   kernel->cpu_running[cpu_id];
        if (load < shortest_load) {
            shortest = cpu_id;
            shortest_load = load;
        }
    }
    return shortest;
}

/**
 * @brief Função auxiliar que retorna o índice da maior fila de CPUs
 */
static int longest_queue_index(Kernel *kernel)
{
    int longest = 0;
    int longest_load = rq_len(&kernel->queues[0]);

    for (int cpu_id = 1; cpu_id < kernel->config.cpu_count; cpu_id++) {
        int load = rq_len(&kernel->queues[cpu_id]);
        if (load > longest_load) {
            longest = cpu_id;
            longest_load = load;
        }
    }
    return longest;
}

/**
 * @brief Função auxiliar que faz broadcasts de todos os CVs
 */
static void notify_cpu_threads_locked(Kernel *kernel)
{
    kernel->epoch++;
    for (int cpu_id = 0; cpu_id < kernel->config.cpu_count; cpu_id++) {
        pthread_cond_broadcast(&kernel->idle_cv[cpu_id]);
    }
}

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
    if (kernel == NULL || pcb == NULL || kernel->config.cpu_count < 1) {
        return -1;
    }

    lock_per_cpu_state(kernel);
    int shortest = shortest_queue_index(kernel);
    int result = rq_push_back(&kernel->queues[shortest], pcb);
    unlock_per_cpu_state(kernel);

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

    if (kernel == NULL || cpu_id < 0 || cpu_id >= kernel->config.cpu_count) {
        return NULL;
    }

    lock_per_cpu_state(kernel);     // Travamos todos os mutexes para garantir atomicidade
    pcb = kernel->policy->pick(&kernel->queues[cpu_id]);

    int source_cpu = -1;
    if (pcb == NULL) {
        int lower_cpu_free = 0;
        /*  Verificamos se há uma cpu livre com índice menor que a
            cpu solicitante para evitar sobreposição de uma cpu sobre
            a outra por causa do escalonamento real do computador
            rodando o programa. */
        for (int lower_cpu = 0; lower_cpu < cpu_id; lower_cpu++) {
            if (!kernel->cpu_running[lower_cpu] &&
                rq_len(&kernel->queues[lower_cpu]) > 0) {
                lower_cpu_free = 1;
                break;
            }
        }

        // Rouba processo da fila mais longa caso não haja cpu livre 
        // com índice menor que a cpu solicitante (e se a maior fila não estiver vazia).
        if (!lower_cpu_free) {
            int longest = longest_queue_index(kernel);
            if (longest != cpu_id && rq_len(&kernel->queues[longest]) > 0) {
                pcb = rq_steal_last(&kernel->queues[longest]);
                if (pcb != NULL) {
                    source_cpu = longest;
                }
            }
        }
    }

    int was_running = kernel->cpu_running[cpu_id];
    kernel->cpu_running[cpu_id] = (pcb != NULL);
    if (pcb != NULL || was_running) {
        notify_cpu_threads_locked(kernel);
    }
    unlock_per_cpu_state(kernel);

    // Registramos migração
    if (source_cpu >= 0) {
        log_event(kernel->log, kernel->policy->name,
                  "[CPU%d] Migracao PID %d CPU%d -> CPU%d",
                  cpu_id, pcb->pid, source_cpu, cpu_id);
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

    if (kernel == NULL || pcb == NULL || cpu_id < 0 ||
        cpu_id >= kernel->config.cpu_count) {
        return NULL;
    }

    lock_per_cpu_state(kernel);     // Travamos todos os mutexes para garantir atomicidade
    if (rq_push_back(&kernel->queues[cpu_id], pcb) != 0) {
        unlock_per_cpu_state(kernel);
        return NULL;
    }
    next = kernel->policy->pick(&kernel->queues[cpu_id]);

    /* Se fila estiver vazia, acha a cpu com fila
       mais longa e roubao útlimo processo*/
    int source_cpu = -1;
    if (next == NULL) {
        int longest = longest_queue_index(kernel);
        if (longest != cpu_id) {
            next = rq_steal_last(&kernel->queues[longest]);
            if (next != NULL) {
                source_cpu = longest;
            }
        }
    }

    kernel->cpu_running[cpu_id] = (next != NULL);
    notify_cpu_threads_locked(kernel);
    unlock_per_cpu_state(kernel);

    // Registramos migração
    if (source_cpu >= 0) {
        log_event(kernel->log, kernel->policy->name,
                  "[CPU%d] Migracao PID %d CPU%d -> CPU%d",
                  cpu_id, next->pid, source_cpu, cpu_id);
    }
    return next;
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