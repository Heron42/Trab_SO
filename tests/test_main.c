#include "clock.h"
#include "input.h"
#include "log.h"
#include "metrics.h"
#include "policy.h"
#include "cpu_queue_arch.h"
#include "runqueue.h"

#include <stdio.h>
#include <string.h>

static int check_inputs(int count, char **paths)
{
    int index;

    for (index = 1; index < count; index++) {
        Config config = {0};
        if (input_load(paths[index], &config) != 0 ||
            config.process_count < 1 || config.processes == NULL) {
            input_destroy(&config);
            return -1;
        }
        if (config.processes[0].cpu_id != -1 ||
            config.processes[0].first_dispatch != -1 ||
            config.processes[0].finish_time != -1 ||
            pthread_mutex_lock(&config.processes[0].mutex) != 0 ||
            pthread_mutex_unlock(&config.processes[0].mutex) != 0 ||
            input_destroy(&config) != 0) {
            return -1;
        }
    }
    return 0;
}

static int check_runqueue(void)
{
    PCB first = {.pid = 1};
    PCB middle = {.pid = 2};
    PCB last = {.pid = 3};
    RunQueue queue;
    int result = -1;

    rq_init(&queue);
    if (rq_push_back(&queue, &first) == 0 &&
        rq_push_back(&queue, &middle) == 0 &&
        rq_push_back(&queue, &last) == 0 &&
        rq_len(&queue) == 3 && rq_remove(&queue, &middle) == &middle &&
        rq_steal_last(&queue) == &last &&
        rq_pop_front(&queue) == &first && rq_pop_front(&queue) == NULL &&
        rq_len(&queue) == 0) {
        result = 0;
    }
    rq_destroy(&queue);
    return result;
}

static int check_policy(void)
{
    PCB first = {.pid = 1, .priority = 3};
    PCB second = {.pid = 2, .priority = 1};
    PCB third = {.pid = 3, .priority = 1};
    PCB quantum_process = {
        .process_len = 1000,
        .remaining_time = 700
    };
    RunQueue queue;
    const SchedPolicy *policy;
    int result = -1;

    rq_init(&queue);
    policy = policy_get(POLICY_PRIORITY);
    if (policy != NULL && rq_push_back(&queue, &first) == 0 &&
        rq_push_back(&queue, &second) == 0 &&
        rq_push_back(&queue, &third) == 0 &&
        policy->pick(&queue) == &second &&
        policy->pick(&queue) == &third &&
        policy->pick(&queue) == &first && rq_len(&queue) == 0) {
        policy = policy_get(POLICY_RR);
        if (policy != NULL && policy->quantum_ms(300) == 300 &&
            policy->should_yield(&quantum_process, 300)) {
            quantum_process.remaining_time = 0;
            if (!policy->should_yield(&quantum_process, 300)) {
                result = 0;
            }
        }
    }
    rq_destroy(&queue);
    return result;
}

static int check_metrics(void)
{
    PCB processes[2] = {
        {
            .pid = 2,
            .process_len = 200,
            .start_time = 100,
            .first_dispatch = 300,
            .finish_time = 700
        },
        {
            .pid = 1,
            .process_len = 100,
            .start_time = 0,
            .first_dispatch = 0,
            .finish_time = 100
        }
    };
    Kernel kernel = {0};
    LogBuffer log = {0};
    int result = -1;

    kernel.config.processes = processes;
    kernel.config.process_count = 2;
    kernel.config.cpu_count = 1;
    kernel.cpu_metrics[0].busy_ms = 300;
    kernel.cpu_metrics[0].context_switches = 2;
    if (log_init(&log) == 0 && metrics_append(&log, &kernel) == 0 &&
        log.length == 10 &&
        strcmp(log.lines[1],
               "PID 1 | espera=0ms | turnaround=100ms | resposta=0ms\n") == 0 &&
        strcmp(log.lines[2],
               "PID 2 | espera=400ms | turnaround=600ms | resposta=200ms\n") == 0 &&
        strcmp(log.lines[9], "Makespan: 700 ms\n") == 0) {
        result = 0;
    }
    log_destroy(&log);
    return result;
}

static int check_cpu_queue_arch(void)
{
    Kernel kernel = {0};
    PCB pcb = {.pid = 7};
    const CpuQueueArch *arch;
    int result = -1;

    kernel.config.cpu_count = 1;
    if (pthread_mutex_init(&kernel.idle_mutex, NULL) != 0) {
        return -1;
    }
    if (pthread_mutex_init(&kernel.queue_mutex[0], NULL) != 0) {
        pthread_mutex_destroy(&kernel.idle_mutex);
        return -1;
    }

    rq_init(&kernel.queues[0]);
    kernel.policy = policy_get(POLICY_FCFS);
    arch = cpu_queue_arch_get(QUEUE_GLOBAL);
    if (arch != NULL &&
        arch->admit(&kernel, &pcb) == 0 &&
        arch->take(&kernel, 0) == &pcb) {
        if (arch->requeue(&kernel, 0, &pcb) == &pcb) {
            result = 0;
        }
    }
    rq_destroy(&kernel.queues[0]);
    if (pthread_mutex_destroy(&kernel.queue_mutex[0]) != 0 ||
        pthread_mutex_destroy(&kernel.idle_mutex) != 0) {
        result = -1;
    }
    return result;
}

static int check_log(void)
{
    const char *path = "build/foundation-log.tmp";
    LogBuffer log_buffer = {0};
    FILE *file;
    char line[256];
    int result = -1;

    if (clk_start() == 0 && log_init(&log_buffer) == 0 &&
        log_event(&log_buffer, "FCFS", "Teste PID %d", 7) == 0 &&
        log_write_file(&log_buffer, path) == 0) {
        file = fopen(path, "r");
        if (file != NULL) {
            if (fgets(line, sizeof(line), file) != NULL &&
                strstr(line, "[FCFS] Teste PID 7") != NULL) {
                result = 0;
            }
            fclose(file);
        }
    }
    log_destroy(&log_buffer);
    remove(path);
    return result;
}

int main(int argc, char **argv)
{
    if (argc < 2 || check_inputs(argc, argv) != 0 ||
        check_runqueue() != 0 || check_policy() != 0 ||
        check_cpu_queue_arch() != 0 ||
        check_metrics() != 0 || check_log() != 0) {
        return 1;
    }
    return 0;
}