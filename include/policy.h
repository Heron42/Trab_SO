#ifndef POLICY_H
#define POLICY_H

#include "types.h"
#include "runqueue.h"

/**
 * @brief Interface de uma política de escalonamento.
 * 
 * Abstrai a política de escalonamento com um nome, uma função indicadora do quantum, uma
 * função indicadora da expiração do quantum e uma função de escolha do próximo processo
 * a ser executado para facilitar a adoção de políticas diferentes. Essas funções relacionadas
 * ao quantum são totalmente desnecessárias para o FCFS, onde o quantum é infinito e nunca 
 * expira, mas podem ser interessantes para políticas futuras (apesar de serem triviais para
 * as políticas exigidas para a parte 1).
 */
typedef struct SchedPolicy {
    const char *name;
    int (*quantum_ms)(void);
    int (*quantum_expired)(const PCB *pcb);
    PCB *(*pick)(RunQueue *queue);
} SchedPolicy;

/**
 * @brief Obtém a política First Come First Serve.
 * 
 * @return Ponteiro para a política estática definida em policy.c.
 */
const SchedPolicy *policy_get_fcfs(void);

#endif
