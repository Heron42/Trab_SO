#ifndef PCB_H
#define PCB_H

#include "types.h"

/**
 * @brief Inicializa um bloco de controle de processo no estado READY.
 * 
 * @param pcb Ponteiro para o bloco de controle do processo.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
int pcb_init(PCB *pcb);

/**
 * @brief Destrói um bloco de controle de processo e libera sua memória.
 * 
 * @param pcb Ponteiro para o bloco de controle do processo a ser destruído.
 */
void pcb_destroy(PCB *pcb);

/**
 * @brief Loop de execução das threads dos processos.
 * 
 * Comportamento descrito na seção 2.4 da especificação, com a leve diferença que a chamada
 * do logger não é feita pela thread finalizadora e sim pela thread escalonadora da CPU ao
 * detectar o estado FINISHED. Isso foi feito pra simplificar a delegação de responsabilidades
 * (a thread executora do processo não precisa ter acesso ao Kernel, por meio do qual o logger
 * é acessado. Somente a thread da CPU recebe o Kernel como parâmetro).
 * 
 * TODO: Consertar possibilidade de deadlock no estado READY. No FCFS, um processo nunca
 * entrará em READY entre RUNNING e FINISHED, então não precisamos considerar essa situação
 * pra liberação do mutex. Porém, no Round Robin e Prioridade, um processo pode sair antes
 * de terminar e voltar no estado READY. Com a implementação atual, isso pode causar um
 * deadlock, pois o mutex só é liberado no estado FINISHED. No entanto, acho que não é tão
 * simples quanto liberar o mutex incondicionalmente, pois existe a possibilidade de
 * liberação dupla. Vamos deixar pra consertar isso depois, quando forem implementadas
 * as demais políticas.
 * 
 * @param argument Endereço do TCB da thread que vai executar a rotina.
 * 
 * @return NULL
 */
void *pcb_thread_main(void *argument);

#endif
