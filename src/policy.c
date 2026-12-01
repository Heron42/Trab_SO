#include "policy.h"


/**
 * @brief Quantum da FCFS.
 * 
 * @return QUANTUM_INF (quantum infinito).
 */
static int policy_fcfs_quantum_ms(int configured_quantum_ms)
{
    (void)configured_quantum_ms;
    return QUANTUM_INF;
}

/**
 * @brief Verifica se um processo na política FCFS deve ceder sua execução.
 * 
 * @param pcb Ponteiro para o PCB do processo.
 * @param quantum_ms Valor do quantum alocado ao processo.
 * 
 * @return 0 (processos na FCFS cedem somente ao finalizar).
 */
static int policy_fcfs_should_yield(const PCB *pcb, int quantum_ms)
{
    (void)pcb;
    (void)quantum_ms;
    return 0;
}

/**
 * @brief Quantum de uma política de quantum fixo.
 * 
 * @param configured_quantum_ms Quantum da política.
 * 
 * @return configured_quantum_ms
 */
static int policy_quantum_ms(int configured_quantum_ms)
{
    return configured_quantum_ms;
}

/**
 * @brief Verifica se um processo em uma política de quantum fixo deve ceder
 *        sua execução.
 * 
 * @param pcb Ponteiro para o PCB do processo.
 * @param quantum_ms Valor do quantum alocado ao processo.
 * 
 * @return 1 se o quantum foi estourado; 0 caso contrário.
 */
static int policy_quantum_should_yield(const PCB *pcb, int quantum_ms)
{
    int executed;

    if (pcb == NULL || quantum_ms <= 0 || pcb->remaining_time <= 0) {
        return 0;
    }
    executed = pcb->process_len - pcb->remaining_time;
    return executed > 0 && executed % quantum_ms == 0;
}

/**
 * @brief Escolhe um processo segundo a política FCFS (primeiro da fila).
 * 
 * @param queue Fila de processos prontos para executar.
 * 
 * @return Ponteiro para o processo.
 */
static PCB *policy_fcfs_pick(RunQueue *queue)
{
    return rq_pop_front(queue);
}

/**
 * @brief Escolhe um processo segundo a política de Prioridade.
 * 
 * @param queue Fila de processos prontos para executar.
 * 
 * @return Ponteiro para o processo.
 */
static PCB *policy_priority_pick(RunQueue *queue)
{
    RunQueueNode *node;
    PCB *best;

    if (queue == NULL || queue->head == NULL) {
        return NULL;
    }
    best = queue->head->pcb;
    for (node = queue->head->next; node != NULL; node = node->next) {
        if (node->pcb->priority < best->priority) {
            best = node->pcb;
        }
    }
    return rq_remove(queue, best);
}

/**
 * @brief Política First Come First Served.
 */
static const SchedPolicy policy_fcfs = {
    "FCFS",
    policy_fcfs_quantum_ms,
    policy_fcfs_should_yield,
    policy_fcfs_pick
};

/**
 * @brief Política Round Robin.
 */
static const SchedPolicy policy_rr = {
    "RR",
    policy_quantum_ms,
    policy_quantum_should_yield,
    policy_fcfs_pick // Mesmo algoritmo de escolha do FCFS.
};

/**
 * @brief Política de prioridade.
 */
static const SchedPolicy policy_priority = {
    "PRIORIDADE",
    policy_quantum_ms,
    policy_quantum_should_yield,
    policy_priority_pick
};

/**
 * @brief Retorna a política de escalonamento selecionada.
 * 
 * @param kind Tipo da política de escalonamento.
 * 
 * @return Ponteiro para a estrutura SchedPolicy correspondente,
 *         ou NULL se inválida.
 */
const SchedPolicy *policy_get(PolicyKind kind)
{
    switch (kind) {
    case POLICY_FCFS:
        return &policy_fcfs;
    case POLICY_RR:
        return &policy_rr;
    case POLICY_PRIORITY:
        return &policy_priority;
    default:
        return NULL;
    }
}
