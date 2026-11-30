#include "kernel.h"

#include <stdlib.h>
#include <string.h>

int kernel_init(Kernel *kernel, Config *config, LogBuffer *log)
{
    if (kernel == NULL || config == NULL || log == NULL) {
        return -1;
    }
    // Campos não inicializados ficam nulos
    memset(kernel, 0, sizeof(*kernel));

    kernel->config = *config;
    kernel->log = log;
    kernel->policy = policy_get_fcfs();
    kernel->admitted = calloc((size_t)config->process_count,
                              sizeof(*kernel->admitted));
    if (kernel->admitted == NULL) {
        return -1;
    }

    // Inicialização das filas
    for (int i = 0; i < MAX_CPUS; i++) {
        rq_init(&kernel->queues[i]);
    }
    
    // Inicialização de mutexes
    if (pthread_mutex_init(&kernel->arrivals_mutex, NULL) != 0) {
        free(kernel->admitted);
        kernel->admitted = NULL;
        return -1;
    }
    if (pthread_mutex_init(&kernel->queue_mutex, NULL) != 0) {
        pthread_mutex_destroy(&kernel->arrivals_mutex);
        free(kernel->admitted);
        kernel->admitted = NULL;
        return -1;
    }
    if (pthread_mutex_init(&kernel->idle_mutex, NULL) != 0) {
        pthread_mutex_destroy(&kernel->queue_mutex);
        pthread_mutex_destroy(&kernel->arrivals_mutex);
        free(kernel->admitted);
        kernel->admitted = NULL;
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
            pthread_mutex_destroy(&kernel->queue_mutex);
            pthread_mutex_destroy(&kernel->arrivals_mutex);
            free(kernel->admitted);
            kernel->admitted = NULL;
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
    pthread_mutex_destroy(&kernel->queue_mutex);
    pthread_mutex_destroy(&kernel->arrivals_mutex);
    free(kernel->admitted);
    kernel->admitted = NULL;
}
