#ifndef POLICY_H
#define POLICY_H

#include "types.h"
#include "runqueue.h"

/**
 * @brief Interface de uma política de escalonamento.
 * 
 * Abstrai a política como um conjunto nome, quantum, condição de saída da execução e 
 * função de escolha do próximo processo para facilitar a adoção de políticas diferentes.
 * 
 * Observe que o quantum e a condição de saída são ponteiros para funções. Isso é
 * desnecessário para as políticas do TP1, dado que o quantum é somente um número e a
 * condição de saída é simplesmente o estouro do quantum. Estamos supondo que na segunda
 * etapa pode ser cobrada uma política com quantum variável e condições mais sofisticadas
 * como aging para saída do processo, logo, preparamos um arcabouço para essa situação.
 */
typedef struct SchedPolicy {
    const char *name;
    int (*quantum_ms)(int configured_quantum_ms);
    int (*should_yield)(const PCB *pcb, int quantum_ms);
    PCB *(*pick)(RunQueue *queue);
} SchedPolicy;

/**
 * @brief Obtém uma política de escalonamento.
 * 
 * @param kind Política de escalonamento desejada.
 * 
 * @return Ponteiro para a política estática implementada em policy.c.
 */
const SchedPolicy *policy_get(PolicyKind kind);

#endif
