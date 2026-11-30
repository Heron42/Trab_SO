#ifndef ARRIVALS_H
#define ARRIVALS_H

#include "kernel.h"

/**
 * @brief Admite a entrada de processos pendentes no instante atual.
 * 
 * Lê os processos pendentes fornecidos na entrada, ordena eles com respeito à chegada
 * e os adiciona ao Kernel. Essa função é chamada periodicamente pela thread de chegadas
 * conforme o processamento de novos processos se torna necessário.
 * 
 * @param kernel Endereço do Kernel.
 * @param now_ms Instante atual em ms.
 */
int arrivals_admit(Kernel *kernel, long long now_ms);

/**
 * @brief Monitora a chegada de novos processos e chama a função de admissão.
 * 
 * Essa rotina acorda periodicamente quando é conhecido que novos processos estarão
 * disponíveis para admissão.
 * 
 * @param argument Endereço do Kernel.
 * 
 * @return NULL
 */
void *arrivals_generator_main(void *argument);

#endif
