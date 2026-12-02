#ifndef KERNEL_H
#define KERNEL_H

#include <pthread.h>

#include "types.h"
#include "runqueue.h"
#include "log.h"
#include "policy.h"
#include "cpu_queue_arch.h"

/**
 * @brief Estrutura representando o estado compartilhado do Kernel.
 */
typedef struct Kernel {
    Config config;                      // Configuração do Kernel
    RunQueue queues[MAX_CPUS];          // Filas de processos pras CPUS
    pthread_mutex_t arrivals_mutex;     // Semáforo de admissão de novos processos
    pthread_mutex_t queue_mutex[MAX_CPUS];        // Semáforo de operações nas filas
    pthread_mutex_t idle_mutex;         // Semáforo de operações do Kernel
    pthread_cond_t idle_cv[MAX_CPUS];   // Variáveis de condição pra sinalizar cada CPU
    unsigned char *admitted;            // Registro de quais processos já foram admitidos
    unsigned long *dispatch_epoch;      // Contador de dispachos para cada processo
    int generator_done;                 // Indicador que todos os processos já foram iniciados
    int finished;                       // Número de processos finalizados pelo escalonador
    long long epoch;                    // Contador de eventos
    CpuMetrics cpu_metrics[MAX_CPUS];   // Métricas das CPUs
    unsigned char cpu_running[MAX_CPUS];// Indica ocupação de cada CPU
    const CpuQueueArch *cpu_queue_arch; // Implementação GLOBAL ou POR_CPU
    LogBuffer *log;                     // Logger global
    const SchedPolicy *policy;          // Política de escalonamento
    pthread_t generator_thread;         // Thread geradora de novos processos
    pthread_t cpu_threads[MAX_CPUS];    // Threads escalonadoras das CPUs
} Kernel;

/**
 * @brief Inicializa o Kernel.
 * 
 * @param kernel Endereço do Kernel.
 * @param config Endereço da configuração.
 * @param log Endereço do Logger.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
int kernel_init(Kernel *kernel, Config *config, LogBuffer *log);

/**
 * @brief Destrói o Kernel e libera sua memória.
 * 
 * @param kernel Endereço do Kernel.
 */
void kernel_destroy(Kernel *kernel);

#endif
