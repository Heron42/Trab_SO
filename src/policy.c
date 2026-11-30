#include "policy.h"

/**
 * @brief Quantum da FCFS.
 * 
 * @return QUANTUM_INF (quantum infinito).
 */
static int policy_fcfs_quantum_ms(void)
{
    return QUANTUM_INF;
}

/**
 * @brief Verifica se um processo na política FCFS deve ceder sua execução.
 * 
 * @return 0 (processos na FCFS cedem somente ao finalizar).
 */
static int policy_fcfs_should_yield(const PCB *pcb)
{
    return 0;
}

/**
 * @brief Escolhe um processo segundo a política FCFS (primeiro da fila).
 * 
 * @return Ponteiro para o processo.
 */
static PCB *policy_fcfs_pick(RunQueue *queue)
{
    return rq_pop_front(queue);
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

const SchedPolicy *policy_get_fcfs(void)
{
    return &policy_fcfs;
}
