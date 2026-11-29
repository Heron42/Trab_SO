#include "clock.h"
#include "input.h"
#include "log.h"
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
        check_runqueue() != 0 || check_log() != 0) {
        return 1;
    }
    return 0;
}