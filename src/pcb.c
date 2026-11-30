#include "pcb.h"

#include "clock.h"
#include "log.h"

#include <stdlib.h>

int pcb_init(PCB *pcb)
{
    if (pcb == NULL) {
        return -1;
    }
    if (pthread_mutex_init(&pcb->mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_cond_init(&pcb->cv, NULL) != 0) {
        pthread_mutex_destroy(&pcb->mutex);
        return -1;
    }
    pcb->remaining_time = pcb->process_len;
    pcb->cpu_id = -1;
    pcb->first_dispatch = -1;
    pcb->finish_time = -1;
    pcb->state = READY;
    return 0;
}

void pcb_destroy(PCB *pcb)
{
    if (pcb == NULL) {
        return;
    }
    pthread_cond_destroy(&pcb->cv);
    pthread_mutex_destroy(&pcb->mutex);
}

void *pcb_thread_main(void *argument)
{
    TCB *tcb = (TCB*) argument;
    PCB *pcb;
    int thread_index;
    int share;
    int minha_fatia;
    long long prazo;

    if (tcb == NULL) {
        return NULL;
    }
    pcb = tcb->pcb;
    thread_index = tcb->thread_index;
    free(tcb);
    if (pcb == NULL) {
        return NULL;
    }

    share = FATIA_MS / pcb->num_threads;
    /**
     * Pra garantir que a fatia completa é ocupada pelas threads, precisamos considerar
     * que essa divisão pode ter resto. Nós incrementamos em 1 ms a fatia das primeiras
     * threads pra ocupar o espaço em branco da fatia.
     * Por exemplo, com uma fatia de 100 ms e 3 threads, temos um resto 1 na divisão.
     * A thread de índice 0 recebe 1 ms a mais pra ocupar todos os 100 ms entre as threads.
     */
    if (thread_index < FATIA_MS % pcb->num_threads) {
        share++;
    }

    // Ver ponto 1 da seção 2.4.
    pthread_mutex_lock(&pcb->mutex);
    while (pcb->state != RUNNING && pcb->state != FINISHED) {
        pthread_cond_wait(&pcb->cv, &pcb->mutex);
    }
    if (pcb->state == FINISHED) {
        pthread_mutex_unlock(&pcb->mutex);
        return NULL;
    }

    // Determinamos nosso tempo de execução...
    minha_fatia = (pcb->process_len - pcb->remaining_time) / FATIA_MS;
    prazo = clk_now_ms() + FATIA_MS;
    pthread_mutex_unlock(&pcb->mutex);

    for (;;) {
        // Simulando a fatia de execução
        if (clk_sleep_until(prazo) != 0) {
            return NULL;
        }

        /**
         * Descontamos o tempo de execução sob mutex, detectamos o fim de remaining_time,
         * alteramos o estado para finished e fazemos o broadcast
         */
        pthread_mutex_lock(&pcb->mutex);
        while (pcb->state == RUNNING) {
            if (pcb->remaining_time <= 0) {
                break; // Se chegamos aqui, a mudança de estado do processo
            }          // provavelmente está prestes a ser feita por outra thread
                       // (a que finalizou o tempo)

            pcb->remaining_time -= share;
            if (pcb->remaining_time < 0) {
                pcb->remaining_time = 0; // corrigindo se o tempo ficar negativo
            }

            {
                int executed = pcb->process_len - pcb->remaining_time;

                if (executed % FATIA_MS == 0) {
                    if (pcb->remaining_time <= 0) {
                        pcb->finish_time = (int)clk_now_ms();
                        pcb->state = FINISHED;
                        pthread_cond_broadcast(&pcb->cv);
                        pthread_mutex_unlock(&pcb->mutex);
                        return NULL;
                    }
                    minha_fatia = executed / FATIA_MS;
                    pthread_cond_broadcast(&pcb->cv);
                    prazo += FATIA_MS;
                    pthread_mutex_unlock(&pcb->mutex);
                    break;
                }

                while (pcb->state == RUNNING &&
                       (pcb->process_len - pcb->remaining_time) / FATIA_MS <= minha_fatia) {
                    pthread_cond_wait(&pcb->cv, &pcb->mutex);
                }
                if (pcb->state == FINISHED) {
                    pthread_mutex_unlock(&pcb->mutex);
                    return NULL;
                }
                minha_fatia = (pcb->process_len - pcb->remaining_time) / FATIA_MS;
                prazo += FATIA_MS;
                pthread_mutex_unlock(&pcb->mutex);
                break;
            }
        }

        if (pcb->state == FINISHED) {
            pthread_mutex_unlock(&pcb->mutex);
            return NULL;
        }
    }
}
