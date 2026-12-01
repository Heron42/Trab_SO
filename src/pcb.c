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
    PCBThreadArgs *thread_args = (PCBThreadArgs*) argument;
    PCB *pcb;
    int thread_index;
    int share;
    int minha_fatia;
    int quantum_ms;
    int (*should_yield)(const PCB *pcb, int quantum_ms);
    unsigned long *dispatch_epoch;
    unsigned long observed_epoch;
    long long prazo;

    if (thread_args == NULL) {
        return NULL;
    }
    pcb = thread_args->tcb.pcb;
    thread_index = thread_args->tcb.thread_index;
    quantum_ms = thread_args->quantum_ms;
    should_yield = thread_args->should_yield;
    dispatch_epoch = thread_args->dispatch_epoch;
    free(thread_args);
    if (pcb == NULL || dispatch_epoch == NULL) {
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

    /**
     * Loop externo
     * Entramos aqui cada vez que o processo cede a CPU e sai da execução.
     * Precisamos sempre verificar o estado do processo e esperar ele voltar
     * a executar.
     * Na finalização do processo, encerramos o loop com um return.
     */
    for (;;) {
        // Ver ponto 1 da seção 2.4.
        pthread_mutex_lock(&pcb->mutex);
        while (pcb->state != RUNNING && pcb->state != FINISHED) {
            pthread_cond_wait(&pcb->cv, &pcb->mutex);
        }
        if (pcb->state == FINISHED) {
            pthread_mutex_unlock(&pcb->mutex);
            return NULL;
        }

        /**
         * Guardamos o número do dispacho atual do processo no início da execução
         * da thread. Isso vai ser importante em breve!
         */
        observed_epoch = *dispatch_epoch;

        // Determinamos nosso tempo de execução...
        minha_fatia = (pcb->process_len - pcb->remaining_time) / FATIA_MS;
        prazo = clk_now_ms() + FATIA_MS;
        pthread_mutex_unlock(&pcb->mutex);

        /**
         * Loop interno
         * Esse é o loop de execução de fato. Ficamos aqui até o processo sair da CPU,
         * caso esse onde voltamos para o loop externo.
         */
        for (;;) {
            // Simulando a fatia de execução
            if (clk_sleep_until(prazo) != 0) {
                return NULL;
            }

            /**
             * Abaixo, vamos descontar o tempo de execução sob mutex, detectar 
             * o fim de remaining_time, alterar o estado para finished e 
             * fazer o broadcast.
             */
            pthread_mutex_lock(&pcb->mutex);

            if (pcb->state == FINISHED) {
                pthread_mutex_unlock(&pcb->mutex);
                return NULL;
            }
            /**
             * Aqui, verificamos se o número do dispacho atual é diferente daquele
             * lido no início. Isso significa que o processo saiu da execução
             * e voltou, ou seja, não valem mais a fatia de tempo e prazo antigos!
             * 
             * Talvez exista uma forma mais eficiente de verificar essa situação,
             * mas essa está funcionando por enquanto.
             */
            if (*dispatch_epoch != observed_epoch) {
                observed_epoch = *dispatch_epoch;
                minha_fatia = (pcb->process_len - pcb->remaining_time) /
                              FATIA_MS;
                prazo = clk_now_ms() + FATIA_MS;
                pthread_mutex_unlock(&pcb->mutex);
                continue;
            }
            
            // Processo saiu da CPU
            if (pcb->state != RUNNING) {
                pthread_mutex_unlock(&pcb->mutex);
                break;
            }

            // Descontamos o tempo de execução
            pcb->remaining_time -= share;

            // Processo deve finalizar?
            if (pcb->remaining_time <= 0) {
                pcb->finish_time = (int)clk_now_ms();
                pcb->state = FINISHED;
                pthread_cond_broadcast(&pcb->cv);
                pthread_mutex_unlock(&pcb->mutex);
                return NULL;
            }

            {
                // Detectamos se estamos na fronteira de uma fatia
                int executed = pcb->process_len - pcb->remaining_time;

                // Estamos na fronteira; todas as threads já consumiram seu tempo
                if (executed % FATIA_MS == 0) {
                    minha_fatia = executed / FATIA_MS;

                    // Precisamos ceder a CPU?
                    if (should_yield != NULL &&
                        should_yield(pcb, quantum_ms)) {
                        pcb->state = READY;
                        // Alerta demais threads sobre saída da CPU
                        pthread_cond_broadcast(&pcb->cv);
                        pthread_mutex_unlock(&pcb->mutex);
                        break;
                    }
                    // Alerta demais threads sobre retorno à execução
                    pthread_cond_broadcast(&pcb->cv);
                    prazo += FATIA_MS;
                    pthread_mutex_unlock(&pcb->mutex);
                    continue;
                }

                /**
                 * Uma thread que chegou aqui já executou sua parcela da fatia e
                 * deve esperar a última thread chegar na fronteira.
                 */
                while (pcb->state == RUNNING &&
                       (pcb->process_len - pcb->remaining_time) / FATIA_MS <= minha_fatia) {
                    pthread_cond_wait(&pcb->cv, &pcb->mutex);
                }
                // Agora, precisamos reavaliar o estado...
                if (pcb->state == FINISHED) {
                    pthread_mutex_unlock(&pcb->mutex);
                    return NULL;
                }
                if (pcb->state != RUNNING) {
                    pthread_mutex_unlock(&pcb->mutex);
                    break;
                }
                /**
                 * Se a execução continua, atualizamos a fatia / estado e retornamos
                 * ao início do loop interno.
                 */
                minha_fatia = (pcb->process_len - pcb->remaining_time) / FATIA_MS;
                prazo += FATIA_MS;
                pthread_mutex_unlock(&pcb->mutex);
            }
        }
    }
}
