#include "kernel.h"

#include <stdlib.h>
#include <string.h>

void destroy_queue_mutex(Kernel *kernel);

int kernel_init(Kernel *kernel, Config *config, LogBuffer *log)
{
    if (kernel == NULL || config == NULL || log == NULL) {
        return -1;
    }
    // Campos não inicializados ficam nulos
    memset(kernel, 0, sizeof(*kernel));

    kernel->config = *config;
    kernel->log = log;
    kernel->policy = policy_get(config->policy);
    kernel->cpu_queue_arch = cpu_queue_arch_get(config->queue_mode);
    if (kernel->policy == NULL || kernel->cpu_queue_arch == NULL) {
        return -1;
    }
    kernel->admitted = calloc((size_t)config->process_count,
                              sizeof(*kernel->admitted));
    kernel->dispatch_epoch = calloc((size_t)config->process_count,
                                    sizeof(*kernel->dispatch_epoch));
    if (kernel->admitted == NULL || kernel->dispatch_epoch == NULL) {
        free(kernel->admitted);
        free(kernel->dispatch_epoch);
        kernel->admitted = NULL;
        kernel->dispatch_epoch = NULL;
        return -1;
    }

    // Inicialização das filas
    for (int i = 0; i < MAX_CPUS; i++) {
        rq_init(&kernel->queues[i]);
        kernel->cpu_metrics[i].last_pid = -1; // CPU não executou processos ainda
    }
    
    // Inicialização de mutexes
    if (pthread_mutex_init(&kernel->arrivals_mutex, NULL) != 0) {
        free(kernel->admitted);
        free(kernel->dispatch_epoch);
        kernel->admitted = NULL;
        kernel->dispatch_epoch = NULL;
        return -1;
    }
    for(int i = 0; i < kernel->config.cpu_count; i++){
        if (pthread_mutex_init(&kernel->queue_mutex[i], NULL) != 0) {
            pthread_mutex_destroy(&kernel->arrivals_mutex);
            free(kernel->admitted);
            free(kernel->dispatch_epoch);
            kernel->admitted = NULL;
            kernel->dispatch_epoch = NULL;
            return -1;
        }
    }
    if (pthread_mutex_init(&kernel->idle_mutex, NULL) != 0) {
        destroy_queue_mutex(kernel);
        pthread_mutex_destroy(&kernel->arrivals_mutex);
        free(kernel->admitted);
        free(kernel->dispatch_epoch);
        kernel->admitted = NULL;
        kernel->dispatch_epoch = NULL;
        return -1;
    }

    // Inicialização de CVs
    for (int i = 0; i < MAX_CPUS; i++) {
        if (pthread_cond_init(&kernel->idle_cv[i], NULL) != 0) {
            int previous;
            for (previous = 0; previous < i; previous++) {
                pthread_cond_destroy(&kernel->idle_cv[previous]);
            }
            pthread_mutex_destroy(&kernel->idle_mutex);
            destroy_queue_mutex(kernel);
            pthread_mutex_destroy(&kernel->arrivals_mutex);
            free(kernel->admitted);
            free(kernel->dispatch_epoch);
            kernel->admitted = NULL;
            kernel->dispatch_epoch = NULL;
            return -1;
        }
    }
    return 0;
}

void kernel_destroy(Kernel *kernel)
{
    if (kernel == NULL) {
        return;
    }
    for (int i = 0; i < MAX_CPUS; i++) {
        rq_destroy(&kernel->queues[i]);
        pthread_cond_destroy(&kernel->idle_cv[i]);
    }
    pthread_mutex_destroy(&kernel->idle_mutex);
    destroy_queue_mutex(kernel);
    pthread_mutex_destroy(&kernel->arrivals_mutex);
    free(kernel->admitted);
    kernel->admitted = NULL;
    free(kernel->dispatch_epoch);
    kernel->dispatch_epoch = NULL;
}

/**
 * @brief Função auxiliar que destrói todos os mutex'es de fila de CPU.
 */
void destroy_queue_mutex(Kernel *kernel)
{
    for ( int i = 0; i < kernel->config.cpu_count; i++) {
        pthread_mutex_destroy(&kernel->queue_mutex[i]);
    }
}