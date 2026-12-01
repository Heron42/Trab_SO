#include "arrivals.h"
#include "clock.h"
#include "input.h"
#include "kernel.h"
#include "log.h"
#include "metrics.h"
#include "scheduler.h"

int main(int argc, char **argv)
{
    Config config = {0};
    LogBuffer log;
    Kernel kernel;
    int result = 0;
    int index;

    if (argc != 2) {
        return 1;
    }

    // Carregamos o arquivo de entrada
    if (input_load(argv[1], &config) != 0) {
        input_destroy(&config);
        return 1;
    }

    // Iniciamos o clock, logger e kernel
    if (clk_start() != 0 || log_init(&log) != 0 ||
        kernel_init(&kernel, &config, &log) != 0) {
        if (log.initialized) {
            log_destroy(&log);
        }
        input_destroy(&config);
        return 1;
    }

    // Criamos a thread de geração de processos
    if (pthread_create(&kernel.generator_thread, NULL,
                       arrivals_generator_main, &kernel) != 0) {
        result = -1;
    }

    // Criamos a thread de escalonamento (monoprocessador!)
    if (result == 0 &&
        pthread_create(&kernel.cpu_thread, NULL,
                       sched_cpu_main, &kernel) != 0) {
        result = -1;
        pthread_mutex_lock(&kernel.idle_mutex);
        kernel.generator_done = 1;
        pthread_cond_broadcast(&kernel.idle_cv[0]);
        pthread_mutex_unlock(&kernel.idle_mutex);
    }

    // Aguardamos o fim do gerador
    if (kernel.generator_thread &&
        pthread_join(kernel.generator_thread, NULL) != 0) {
        result = -1;
    }

    // Aguardamos o fim do escalonador
    if (kernel.cpu_thread && pthread_join(kernel.cpu_thread, NULL) != 0) {
        result = -1;
    }

    // Aguardamos o fim de cada thread dos processos
    for (index = 0; index < config.process_count; index++) {
        int thread_index;
        for (thread_index = 0;
             thread_index < config.processes[index].num_threads;
             thread_index++) {
            if (config.processes[index].thread_ids[thread_index] &&
                pthread_join(config.processes[index].thread_ids[thread_index], NULL) != 0) {
                result = -1;
            }
        }
    }

    // Faz o log final e dump da saída
    log_event(&log, kernel.policy->name,
              "Escalonador terminou execução de todos processos");
    // Adicionamos métricas
    if (metrics_append(&log, &kernel) != 0) {
        result = -1;
    }
    if (log_write_file(&log, "log_execucao_minikernel.txt") != 0) {
        result = -1;
    }

    // Encerra
    kernel_destroy(&kernel);
    log_destroy(&log);
    input_destroy(&config);
    return result == 0 ? 0 : 1;
}
