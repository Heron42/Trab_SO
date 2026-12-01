#include "scheduler.h"

#include "arrivals.h"
#include "clock.h"

#include <stddef.h>

/**
 * @brief Função auxiliar para resgatar o próximo processo do Kernel conforme a política.
 * 
 * @param kernel Endereço do Kernel.
 * 
 * @return Endereço do PCB a entrar em execução.
 */
static PCB *sched_take_process(Kernel *kernel)
{
    PCB *pcb;

    pthread_mutex_lock(&kernel->queue_mutex);
    pcb = kernel->policy->pick(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex);
    return pcb;
}

/**
 * @brief Função auxiliar para reinserir um processo no final da fila
 *        e resgatar o próximo.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo a ser reinserido.
 * 
 * @return Ponteiro para o PCB do próximo processo a entrar em execução.
 */
static PCB *sched_requeue_and_pick(Kernel *kernel, PCB *pcb)
{
    PCB *next;

    pthread_mutex_lock(&kernel->queue_mutex);
    if (rq_push_back(&kernel->queues[0], pcb) != 0) {
        pthread_mutex_unlock(&kernel->queue_mutex);
        return NULL;
    }
    next = kernel->policy->pick(&kernel->queues[0]);
    pthread_mutex_unlock(&kernel->queue_mutex);
    return next;
}

/**
 * @brief Função auxiliar para resgatar o índice de um processo no Kernel.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo.
 * 
 * @return Índice do processo no Kernel, ou -1 se não encontrado.
 */
static int sched_process_index(const Kernel *kernel, const PCB *pcb)
{
    for (int index = 0; index < kernel->config.process_count; index++) {
        if (&kernel->config.processes[index] == pcb) {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Função auxiliar para determinar se o escalonador já pode encerrar.
 * 
 * Verifica se todos os processos já foram admitidos e todos eles já finalizaram.
 * 
 * @param kernel Endereço do Kernel.
 * 
 * @return 1 para encerrar, 0 caso contrário.
 */
static int sched_is_finished(Kernel *kernel)
{
    int finished;

    pthread_mutex_lock(&kernel->idle_mutex);
    finished = kernel->generator_done &&
               kernel->finished == kernel->config.process_count;
    pthread_mutex_unlock(&kernel->idle_mutex);
    return finished;
}

/**
 * @brief Função auxiliar para resgatar a epoch do Kernel.
 * 
 * @param kernel Endereço do Kernel.
 * 
 * @return Valor de epoch.
 */
static long long sched_capture_epoch(Kernel *kernel)
{
    long long epoch;

    pthread_mutex_lock(&kernel->idle_mutex);
    epoch = kernel->epoch;
    pthread_mutex_unlock(&kernel->idle_mutex);
    return epoch;
}

/**
 * @brief Função auxiliar para realizar espera quando a CPU está desocupada 
 */
static void sched_wait_idle(Kernel *kernel, long long epoch)
{
    pthread_mutex_lock(&kernel->idle_mutex);
    /**
     * Esperamos um alerta do Kernel por meio da cv para verificar se é necessário
     * que o escalonador volte a operar. Esse será o caso quando um processo for
     * admitido ou finalizado, o que aumentará a epoch. Verificamos então que ainda
     * existe trabalho disponível, isto é, ou não terminamos de admitir processos
     * ou não terminamos de executá-los.
     */
    while (epoch == kernel->epoch &&
           (!kernel->generator_done ||
            kernel->finished != kernel->config.process_count)) {
        pthread_cond_wait(&kernel->idle_cv[0], &kernel->idle_mutex);
    }
    pthread_mutex_unlock(&kernel->idle_mutex);
}

/**
 * @brief Função auxiliar para colocar um processo em execução.
 * 
 * Como ainda não implementamos o modo multiprocessador ainda, todos os
 * processos são dispachados na CPU 0.
 * 
 * @param kernel Endereço do Kernel
 * @param pcb Ponteiro para o PCB do processo a ser dispachado
 * @param process_index Índice do processo no Kernel
 * 
 * @return Instante do dispacho (necessário para cálculo do prazo).
 */
static long long sched_dispatch(Kernel *kernel, PCB *pcb,
                                int process_index)
{
    long long dispatch_start;

    pthread_mutex_lock(&pcb->mutex);
    pcb->cpu_id = 0; // Monoprocessador

    // first_dispatch é inicializado como -1
    if (pcb->first_dispatch < 0) {
        pcb->first_dispatch = (int)clk_now_ms();
    }

    // Colocamos em execução e atualizamos o Kernel
    dispatch_start = clk_now_ms();
    kernel->dispatch_epoch[process_index]++;
    pcb->state = RUNNING;
    log_event(kernel->log, kernel->policy->name,
              "[CPU0] Executando PID %d", pcb->pid);
    pthread_cond_broadcast(&pcb->cv);
    pthread_mutex_unlock(&pcb->mutex);

    // Atualizamos métricas
    if (kernel->cpu_metrics[0].last_pid != pcb->pid) {
        kernel->cpu_metrics[0].context_switches++;
        kernel->cpu_metrics[0].last_pid = pcb->pid;
    }
    return dispatch_start;
}

/**
 * @brief Função auxiliar para esperar até um processo sair de RUNNING.
 * 
 * A função também atualiza as métricas do Kernel com o tempo de execução.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo.
 * @param remaining_at_dispatch Tempo restante do processo quando foi dispachado.
 * 
 * @return 1 se o processo finalizou, 0 se foi para READY.
 */
static int sched_wait_process(Kernel *kernel, PCB *pcb,
                              int remaining_at_dispatch)
{
    int finished;
    int remaining_at_end;

    pthread_mutex_lock(&pcb->mutex);
    while (pcb->state == RUNNING) {
        pthread_cond_wait(&pcb->cv, &pcb->mutex);
    }
    finished = pcb->state == FINISHED;
    remaining_at_end = pcb->remaining_time;
    if (!finished) {
        pcb->cpu_id = -1;
    }
    pthread_mutex_unlock(&pcb->mutex);

    kernel->cpu_metrics[0].busy_ms +=
        remaining_at_dispatch - remaining_at_end;
    return finished;
}

/**
 * @brief Função auxiliar para registrar o encerramento de um processo
 * 
 * Realiza o log e atualização do Kernel.
 * 
 * @param kernel Endereço do Kernel.
 * @param pcb Ponteiro para o PCB do processo.
 */
static void sched_register_finish(Kernel *kernel, PCB *pcb)
{
    log_event(kernel->log, kernel->policy->name,
              "[CPU0] PID %d finalizado", pcb->pid);
    pthread_mutex_lock(&kernel->idle_mutex);
    kernel->finished++;
    kernel->epoch++;
    pthread_cond_broadcast(&kernel->idle_cv[0]);
    pthread_mutex_unlock(&kernel->idle_mutex);
}

void *sched_cpu_main(void *argument)
{
    Kernel *kernel = argument;

    if (kernel == NULL) {
        return NULL;
    }

    for (;;) {
        PCB *pcb;
        long long epoch;

        if (sched_is_finished(kernel)) {
            return NULL;
        }

        epoch = sched_capture_epoch(kernel);
        pcb = sched_take_process(kernel);
        if (pcb == NULL) {
            sched_wait_idle(kernel, epoch);
            continue;
        }

        while (pcb != NULL) {
            int process_index = sched_process_index(kernel, pcb);
            int remaining_at_dispatch;
            int finished;
            int quantum_ms;
            long long dispatch_start;

            if (process_index < 0) {
                return NULL;
            }

            pthread_mutex_lock(&pcb->mutex);
            remaining_at_dispatch = pcb->remaining_time;
            pthread_mutex_unlock(&pcb->mutex);

            quantum_ms = kernel->policy->quantum_ms(
                kernel->config.quantum_ms);
            dispatch_start = sched_dispatch(kernel, pcb, process_index);
            finished = sched_wait_process(kernel, pcb,
                                           remaining_at_dispatch);
            
            /**
             * Em seguida, vamos registrar a saída do processo da CPU e
             * fazer o escalonamento do próximo. Para isso, precisamos garantir
             * que a fila está atualizada, então chamamos arrivals_admit.
             * 
             * Nós poderíamos fazer isso somente após registrar a finalização
             * (e, de fato, precisamos fazer isso), mas adotamos a convenção de
             * que chegadas de processos são registradas antes de finalizações
             * quando ambas acontecem no mesmo instante. Precisamos chamar
             * arrivals_admit antes de finalizar para garantir que isso seja
             * atendido.
            */
            arrivals_admit(kernel, clk_now_ms());

            if (finished) {
                // Registramos o encerramento
                sched_register_finish(kernel, pcb);

                // Aguardamos a fronteira da fatia
                if (quantum_ms > 0) {
                    clk_sleep_until(dispatch_start + quantum_ms);
                }
                /**
                 * Durante esse sleep, mais processos podem ter chegado.
                 * Logo, vamos atualizar novamente a fila antes de escalonar.
                 */

                // PCB não está mais em uma CPU
                pthread_mutex_lock(&pcb->mutex);
                pcb->cpu_id = -1;
                pthread_mutex_unlock(&pcb->mutex);

                // Atualizamos novamente
                arrivals_admit(kernel, clk_now_ms());
            } else if (quantum_ms > 0) { // Não estando em FCFS
                log_event(kernel->log, kernel->policy->name,
                          "[CPU0] Quantum esgotado PID %d", pcb->pid);
                pcb = sched_requeue_and_pick(kernel, pcb);
                continue;
            }

            pcb = sched_take_process(kernel);
        }
    }
}
