#include "scheduler.h"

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

void *sched_cpu_main(void *argument)
{
    Kernel *kernel = argument;

    if (kernel == NULL) {
        return NULL;
    }

    for (;;) {
        PCB *pcb;
        long long epoch;

        pthread_mutex_lock(&kernel->idle_mutex);
        // Se todos os processos já finalizaram, podemos retornar
        if (kernel->generator_done &&
            kernel->finished == kernel->config.process_count) {
            pthread_mutex_unlock(&kernel->idle_mutex);
            return NULL;
        }
        epoch = kernel->epoch; // Capturamos a geração atual de processos
        pthread_mutex_unlock(&kernel->idle_mutex);

        pcb = sched_take_process(kernel);
        if (pcb == NULL) {
            /**
             * Se não existem processos tentando entrar em execução, aguardamos um sinal
             * do Kernel para a chegada de um novo processo (estamos em modo mono!!).
             */
            pthread_mutex_lock(&kernel->idle_mutex);
            while (epoch == kernel->epoch &&
                   (!kernel->generator_done ||
                    kernel->finished != kernel->config.process_count)) {
                pthread_cond_wait(&kernel->idle_cv[0], &kernel->idle_mutex);
            }
            pthread_mutex_unlock(&kernel->idle_mutex);
            continue;
        }

        // Colocamos o processo em execução
        pthread_mutex_lock(&pcb->mutex);
        pcb->cpu_id = 0;
        if (pcb->first_dispatch < 0) {
            pcb->first_dispatch = (int)clk_now_ms();
        }
        pcb->state = RUNNING;
        log_event(kernel->log, kernel->policy->name,
                  "[CPU0] Executando PID %d", pcb->pid);
        pthread_cond_broadcast(&pcb->cv); // Acordamos as threads do processo
        pthread_mutex_unlock(&pcb->mutex);

        // Esperamos o processo finalizar
        pthread_mutex_lock(&pcb->mutex);
        while (pcb->state == RUNNING) {
            pthread_cond_wait(&pcb->cv, &pcb->mutex);
        }

        {
            int finished_process = pcb->state == FINISHED;
            if (finished_process) {
                log_event(kernel->log, kernel->policy->name,
                          "[CPU0] PID %d finalizado", pcb->pid);
            }
            pthread_mutex_unlock(&pcb->mutex);

            pthread_mutex_lock(&kernel->idle_mutex);
            if (finished_process) {
                kernel->finished++; // Incrementa contador de processos finalizados
                kernel->epoch++;    // Terminamos um evento
                pthread_cond_broadcast(&kernel->idle_cv[0]);
            }
            pthread_mutex_unlock(&kernel->idle_mutex);
        }
    }
}
