#ifndef TYPES_H
#define TYPES_H

#include <pthread.h>

#define FATIA_MS 100        // Timeslice
#define MAX_CPUS 8          // Número máximo de CPUs
#define MAX_THREADS 4       // Número máximo de threads
#define QUANTUM_INF (-1)    // Quantum infinito (FCFS)

/**
 * @brief Tipo de estado de um processo.
 */
typedef enum {
    READY,
    RUNNING,
    FINISHED
} ProcessState;

/**
 * @brief Tipo de política de escalonamento.
 */
typedef enum PolicyKind {
    POLICY_FCFS,
    POLICY_RR,
    POLICY_PRIORITY
} PolicyKind;

/**
 * @brief Tipo de fila (GLOBAL ou POR_CPU)
 */
typedef enum QueueMode {
    QUEUE_GLOBAL,
    QUEUE_PER_CPU
} QueueMode;

/**
 * @brief Bloco de controle de processo.
 */
typedef struct {
    int pid;
    int process_len;        /* duração total (ms) */ 
    int remaining_time;     /* tempo restante (ms) */ 
    int priority;           /* 1 (mais alta) a 5 */
    int num_threads;
    int start_time;         /* chegada (ms) */ 
    int cpu_id;             /* CPU atual; -1 se nenhuma */ 
    int first_dispatch;     /* instante do 1º despacho; -1 se ainda não */ 
    int finish_time;        /* instante de finalização; -1 se ainda não */ 
    ProcessState state;
    pthread_mutex_t mutex;
    pthread_cond_t cv;
    pthread_t *thread_ids;
} PCB;

/**
 * @brief Bloco de controle de threads.
 */
typedef struct {
    PCB *pcb;
    int thread_index;
} TCB;

/**
 * @brief Estrutura de configurações do programa.
 */
typedef struct Config {
    int cpu_count;
    int quantum_ms;
    PolicyKind policy;
    QueueMode queue_mode;
    int process_count;
    PCB *processes;
} Config;

/**
 * @brief Métricas da execução de uma CPU.
 */
typedef struct CpuMetrics {
    long long busy_ms;
    int context_switches;
    int last_pid;
} CpuMetrics;

#endif