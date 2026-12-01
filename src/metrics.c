#include "metrics.h"

#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Função auxiliar de comparação do PID para o qsort.
 * 
 * @param left Ponteiro para o endereço do primeiro PCB
 * @param right Ponteiro para o endereço do segundo PCB
 * 
 * @return -1 se o primeiro processo tem PID menor,
 *          1 se o primeiro processo tem PID maior,
 *          0 se os PIDs são iguais.
 */
static int metrics_compare_pid(const void *left, const void *right)
{
    const PCB *const *left_pcb = left;
    const PCB *const *right_pcb = right;

    if ((*left_pcb)->pid < (*right_pcb)->pid) {
        return -1;
    }
    if ((*left_pcb)->pid > (*right_pcb)->pid) {
        return 1;
    }
    return 0;
}

int metrics_append(LogBuffer *log, const Kernel *kernel)
{
    const PCB **ordered;
    long long total_waiting = 0;
    long long total_turnaround = 0;
    long long total_response = 0;
    long long makespan = 0;
    double utilization;
    double throughput;
    char line[256];
    int count;

    if (log == NULL || kernel == NULL || kernel->config.process_count <= 0) {
        return -1;
    }

    // Alocamos o vetor temporário de processos
    count = kernel->config.process_count;
    ordered = malloc((size_t)count * sizeof(*ordered));
    if (ordered == NULL) {
        return -1;
    }
    // Preenchemos com os processos
    for (int i = 0; i < count; i++) {
        ordered[i] = &kernel->config.processes[i];
    }
    // Ordenamos com respeito ao PID
    qsort(ordered, (size_t)count, sizeof(*ordered), metrics_compare_pid);

    // Exibindo cabeçalho e dados de PIDs
    if (log_append_raw(log, "=== METRICAS ===") != 0) {
        free(ordered);
        return -1;
    }
    for (int i = 0; i < count; i++) {
        const PCB *pcb = ordered[i];
        int turnaround = pcb->finish_time - pcb->start_time;
        int waiting = turnaround - pcb->process_len;
        int response = pcb->first_dispatch - pcb->start_time;

        total_waiting += waiting;
        total_turnaround += turnaround;
        total_response += response;
        if (pcb->finish_time > makespan) {
            makespan = pcb->finish_time; // Armazenamos o maior tempo de término
        }
        snprintf(line, sizeof(line),
                 "PID %d | espera=%dms | turnaround=%dms | resposta=%dms",
                 pcb->pid, waiting, turnaround, response);
        if (log_append_raw(log, line) != 0) {
            free(ordered);
            return -1;
        }
    }
    free(ordered);

    // Exibindo dados gerais
    snprintf(line, sizeof(line), "Espera media: %.2f ms",
             (double)total_waiting / count);
    if (log_append_raw(log, line) != 0) {
        return -1;
    }
    snprintf(line, sizeof(line), "Turnaround medio: %.2f ms",
             (double)total_turnaround / count);
    if (log_append_raw(log, line) != 0) {
        return -1;
    }
    snprintf(line, sizeof(line), "Resposta media: %.2f ms",
             (double)total_response / count);
    if (log_append_raw(log, line) != 0) {
        return -1;
    }

    // Somamos as trocas de contexto de cada CPU
    {
        int context_switches = 0;
        for (int cpu_index = 0;
             cpu_index < kernel->config.cpu_count;
             cpu_index++) {
            context_switches +=
                kernel->cpu_metrics[cpu_index].context_switches;
        }
        snprintf(line, sizeof(line), "Trocas de contexto: %d",
                 context_switches);
    }

    if (log_append_raw(log, line) != 0) {
        return -1;
    }

    // Em todos os cálculos, consideramos a possibilidade de entradas vazias / makespan 0.
    throughput = makespan > 0 ? 1000.0 * count / makespan : 0.0;

    // Calcula e exibe a utilização de cada CPU
    for (int cpu_index = 0;
         cpu_index < kernel->config.cpu_count;
         cpu_index++) {
        utilization = makespan > 0 ?
                      100.0 * (double)kernel->cpu_metrics[cpu_index].busy_ms /
                      makespan : 0.0;
        snprintf(line, sizeof(line), "Utilizacao CPU%d: %.2f%%",
                 cpu_index, utilization);
                 
        if (log_append_raw(log, line) != 0) {
            return -1;
        }
    }
    snprintf(line, sizeof(line), "Throughput: %.2f processos/s", throughput);
    if (log_append_raw(log, line) != 0) {
        return -1;
    }
    snprintf(line, sizeof(line), "Makespan: %lld ms", makespan);
    return log_append_raw(log, line);
}