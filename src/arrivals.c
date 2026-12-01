#include "arrivals.h"

#include "clock.h"
#include "pcb.h"
#include "log.h"

#include <stdlib.h>

/**
 * @brief Função auxiliar de comparação da ordem de chegada para o qsort.
 * 
 * @param left Ponteiro para o endereço do primeiro PCB
 * @param right Ponteiro para o endereço do segundo PCB
 * 
 * @return > 0 se left chega primeiro, < 0 se right chega primeiro,
 *         > 0 se ambos chegam juntos mas left tem pid maior,
 *         < 0 se ambos chegam juntos mas right tem pid maior,
 *           0 se ambos chegam juntos com o mesmo pid (não deve acontecer).
 */
static int arrivals_compare(const void *left, const void *right)
{
    PCB *const *left_pcb = left;
    PCB *const *right_pcb = right;

    if ((*left_pcb)->start_time != (*right_pcb)->start_time) {
        return (*left_pcb)->start_time - (*right_pcb)->start_time;
    }
    if ((*left_pcb)->pid != (*right_pcb)->pid) {
        return (*left_pcb)->pid - (*right_pcb)->pid;
    }
    return 0;
}

int arrivals_admit(Kernel *kernel, long long now_ms)
{
    PCB **ordered;
    int count;
    int result = 0;

    if (kernel == NULL) {
        return -1;
    }

    // Iniciamos a admissão
    pthread_mutex_lock(&kernel->arrivals_mutex);

    count = kernel->config.process_count;
    ordered = malloc((size_t)count * sizeof(*ordered));

    if (ordered == NULL) {
        pthread_mutex_unlock(&kernel->arrivals_mutex);
        return -1;
    }

    // Vamos gravar os processos não admitidos e ordená-los
    count = 0;
    for (int i = 0; i < kernel->config.process_count; i++) {
        if (!kernel->admitted[i]) {
            ordered[count++] = &kernel->config.processes[i];
        }
    }
    qsort(ordered, (size_t)count, sizeof(*ordered), arrivals_compare);

    for (int i = 0; i < count; i++) {
        PCB *pcb = ordered[i];

        if (pcb->start_time > now_ms) {
            break; // Os demais processos pendentes estão no futuro; podemos retornar.
        }

        // Adicionamos o processo ao runqueue do processador (mono)
        pthread_mutex_lock(&kernel->queue_mutex);
        if (rq_push_back(&kernel->queues[0], pcb) != 0) {
            pthread_mutex_unlock(&kernel->queue_mutex);
            result = -1;
            break;
        }

        // Processo entra em READY
        pthread_mutex_lock(&pcb->mutex);
        pcb->state = READY;
        pthread_mutex_unlock(&pcb->mutex);

        // Criamos as threads do processo
        for (int thread_index = 0; thread_index < pcb->num_threads; thread_index++) {
            PCBThreadArgs *thread_args = malloc(sizeof(*thread_args));
            if (thread_args == NULL) {
                result = -1;
                break;
            }
            
            thread_args->tcb.pcb = pcb;
            thread_args->tcb.thread_index = thread_index;
            thread_args->quantum_ms = kernel->policy->quantum_ms(
                                        kernel->config.quantum_ms);
            thread_args->should_yield = kernel->policy->should_yield;
            thread_args->dispatch_epoch = NULL;

            for (int process_index = 0;
                 process_index < kernel->config.process_count;
                 process_index++) {
                // Alinhamos a epoch de dispacho de cada thread com a do processo
                if (&kernel->config.processes[process_index] == pcb) {
                    thread_args->dispatch_epoch =
                        &kernel->dispatch_epoch[process_index];
                    break;
                }
            }
            if (thread_args->dispatch_epoch == NULL) {
                free(thread_args);
                result = -1;
                break;
            }
            if (pthread_create(&pcb->thread_ids[thread_index], NULL,
                               pcb_thread_main, thread_args) != 0) {
                free(thread_args);
                result = -1;
                break;
            }
        }
        if (result != 0) {
            pthread_mutex_unlock(&kernel->queue_mutex);
            break;
        }

        // Registramos que esses processos foram admitidos
        for (int process_index = 0; process_index < kernel->config.process_count; process_index++) {
            if (&kernel->config.processes[process_index] == pcb) {
                kernel->admitted[process_index] = 1;
                break;
            }
        }

        // Gravamos o evento
        log_event(kernel->log, kernel->policy->name,
                  "Chegada PID %d", pcb->pid);
        pthread_mutex_unlock(&kernel->queue_mutex);

        pthread_mutex_lock(&kernel->idle_mutex);
        kernel->epoch++; // Terminamos um evento
        pthread_cond_broadcast(&kernel->idle_cv[0]);
        pthread_mutex_unlock(&kernel->idle_mutex);
    }

    free(ordered);
    pthread_mutex_unlock(&kernel->arrivals_mutex);
    return result;
}

void *arrivals_generator_main(void *argument)
{
    Kernel *kernel = (Kernel*) argument;
    int process_i;

    if (kernel == NULL) {
        return NULL;
    }

    for (;;) {
        int next_start = -1;

        // Admitimos todos os processos pendentes até o instante atual
        if (arrivals_admit(kernel, clk_now_ms()) != 0) {
            break; // Houve erro ou não existem mais processos pendentes; encerramos a geração
        }

        // Buscamos processos ainda não admitidos e dormimos até o primeiro deles chegar
        pthread_mutex_lock(&kernel->arrivals_mutex);
        for (process_i = 0;
             process_i < kernel->config.process_count;
             process_i++) {
            if (!kernel->admitted[process_i]) {
                int start = kernel->config.processes[process_i].start_time;
                if (next_start < 0 || start < next_start) {
                    next_start = start;
                }
            }
        }
        pthread_mutex_unlock(&kernel->arrivals_mutex);

        if (next_start < 0) {
            break; // Não encontramos nenhum processo não admitido; encerramos a geração
        }
        clk_sleep_until(next_start);
    }

    pthread_mutex_lock(&kernel->idle_mutex);
    kernel->generator_done = 1;
    pthread_cond_broadcast(&kernel->idle_cv[0]);
    pthread_mutex_unlock(&kernel->idle_mutex);
    return NULL;
}
