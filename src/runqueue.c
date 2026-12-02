#include "runqueue.h"

#include <stdlib.h>

void rq_init(RunQueue *queue)
{
    if (queue == NULL) {
        return;
    }
    queue->head = NULL;
    queue->tail = NULL;
    queue->size = 0;
}

void rq_destroy(RunQueue *queue)
{
    RunQueueNode *node;

    if (queue == NULL) {
        return;
    }
    node = queue->head;
    while (node != NULL) {
        RunQueueNode *next = node->next;
        free(node);
        node = next;
    }
    rq_init(queue);
}

int rq_push_back(RunQueue *queue, PCB *pcb)
{
    RunQueueNode *node;

    if (queue == NULL || pcb == NULL) {
        return -1;
    }
    node = malloc(sizeof(*node));
    if (node == NULL) {
        return -1;
    }
    node->pcb = pcb;
    node->next = NULL;
    if (queue->tail == NULL) {
        queue->head = node;
    } else {
        queue->tail->next = node;
    }
    queue->tail = node;
    queue->size++;
    return 0;
}


/**
 * @brief Função auxiliar para retirar um processo.
 * 
 * @param queue Endereço da fila.
 * @param previous Nó do processo anterior.
 * @param node Nó do processo a ser removido.
 * 
 * @return Ponteiro para o bloco de controle do processo removido.
 */
static PCB *rq_unlink_node(RunQueue *queue, RunQueueNode *previous,
                           RunQueueNode *node)
{
    PCB *pcb = node->pcb;

    if (previous == NULL) {
        queue->head = node->next;
    } else {
        previous->next = node->next;
    }
    if (queue->tail == node) {
        queue->tail = previous;
    }
    queue->size--;
    free(node);
    return pcb;
}

PCB *rq_pop_front(RunQueue *queue)
{
    if (queue == NULL || queue->head == NULL) {
        return NULL;
    }
    return rq_unlink_node(queue, NULL, queue->head);
}

PCB *rq_remove(RunQueue *queue, PCB *pcb)
{
    RunQueueNode *previous = NULL;
    RunQueueNode *node;

    if (queue == NULL || pcb == NULL) {
        return NULL;
    }
    node = queue->head;
    while (node != NULL) {
        if (node->pcb == pcb) {
            return rq_unlink_node(queue, previous, node);
        }
        previous = node;
        node = node->next;
    }
    return NULL;
}

/**
 * @brief Retira o último processo da lista de uma cpu.
 * 
 * @param queue Lista da cpu que contém o processo.
 * 
 * @return Ponteiro para o bloco de controle do processo removido.
 */
PCB *rq_steal_last(RunQueue *queue)
{
    RunQueueNode *previous = NULL;
    RunQueueNode *node;

    if (queue == NULL || queue->tail == NULL) {
        return NULL;
    }
    node = queue->head;
    while (node != queue->tail) {
        previous = node;
        node = node->next;
    }
    return rq_unlink_node(queue, previous, node);
}

/**
 * @brief Função que diz o tamanho de uma fila de cpu.
 * 
 * @param queue Fila da cpu.
 * 
 * @return Tamanho da fila.
 */
size_t rq_len(const RunQueue *queue)
{
    return queue == NULL ? 0 : queue->size;
}