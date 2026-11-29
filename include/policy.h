#ifndef POLICY_H
#define POLICY_H

#include "runqueue.h"

/**
 * @brief Estrutura representando uma política de escalonamento.
 * 
 * Abstrai a política como um conjunto nome, quantum e função de escolha para facilitar a adoção
 * de políticas diferentes.
 * Observe que o quantum é um ponteiro para função, mas ele representa somente um número. Estamos
 * supondo que na segunda etapa pode ser cobrada uma política com quantum variável; isso seria decidido
 * pela função associada à política. Para as políticas da primeira etapa, será basicamente um inteiro fixo.
 */
typedef struct SchedPolicy {
	const char *name;
	int (*quantum_ms)(void);
	PCB *(*pick)(RunQueue *queue);
} SchedPolicy;

#endif
