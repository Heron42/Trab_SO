#ifndef RUNQUEUE_H
#define RUNQUEUE_H

#include <stddef.h>

#include "types.h"

/**
 * @brief Representação do processo na fila.
 */
typedef struct RunQueueNode {
    PCB *pcb;
    struct RunQueueNode *next;
} RunQueueNode;

/**
 * @brief Fila encadeada de processos.
 */
typedef struct RunQueue {
    RunQueueNode *head;
    RunQueueNode *tail;
    size_t size;
} RunQueue;

/**
 * @brief Inicializa uma fila de processos.
 * 
 * @param queue Endereço da fila.
 */
void rq_init(RunQueue *queue);

/**
 * @brief Destrói uma fila de processos.
 * 
 * @param queue Endereço da fila.
 */
void rq_destroy(RunQueue *queue);

/**
 * @brief Adiciona um processo ao fim da fila.
 * 
 * @param queue Endereço da fila.
 * @param pcb Endereço do bloco de controle do processo.
 * 
 * @return 0 se sucesso; -1 se parâmetro inválido ou erro na execução.
 */
int rq_push_back(RunQueue *queue, PCB *pcb);

/**
 * @brief Retira um processo do início da fila.
 * 
 * @param queue Endereço da fila.
 * 
 * @return Ponteiro para o bloco de controle do processo, ou NULL caso parâmetro inválido.
 */
PCB *rq_pop_front(RunQueue *queue);

/**
 * @brief Retira um processo qualquer da fila.
 * 
 * @param queue Endereço da fila.
 * @param pcb Endereço do bloco de controle do processo a ser removido.
 * 
 * @return Ponteiro para o bloco de controle do processo removido, ou NULL caso parâmetro inválido.
 */
PCB *rq_remove(RunQueue *queue, PCB *pcb);

/**
 * @brief Retira um processo do fim da fila.
 * 
 * @param queue Endereço da fila.
 * 
 * @return Ponteiro para o bloco de controle do processo, ou NULL caso parâmetro inválido.
 */
PCB *rq_steal_last(RunQueue *queue);

/**
 * @brief Retorna o comprimento da fila.
 * 
 * @param queue Endereço da fila.
 * 
 * @return Comprimento da fila.
 */
size_t rq_len(const RunQueue *queue);

#endif