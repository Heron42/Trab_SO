#include "input.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Função auxiliar de validação do input que verifica se um número é múltiplo do timeslice.
 * 
 * @return 1 se for múltiplo, 0 caso contrário.
 */
static int input_is_multiple_of_slice(int value)
{
    return value >= 0 && value % FATIA_MS == 0;
}

/**
 * @brief Função auxiliar de parsing da política de escalonamento fornecida.
 * 
 * @return 0 se a política foi reconhecida, -1 caso contrário.
 */
static int input_parse_policy(const char *value, PolicyKind *policy)
{
    if (strcmp(value, "FCFS") == 0) {
        *policy = POLICY_FCFS;
        return 0;
    }
    if (strcmp(value, "RR") == 0) {
        *policy = POLICY_RR;
        return 0;
    }
    if (strcmp(value, "PRIORIDADE") == 0) {
        *policy = POLICY_PRIORITY;
        return 0;
    }
    return -1;
}

/**
 * @brief Função auxiliar de parsing do modo de fila fornecido.
 * 
 * @return 0 se o modo foi reconhecido, -1 caso contrário.
 */
static int input_parse_queue_mode(const char *value, QueueMode *queue_mode)
{
    if (strcmp(value, "GLOBAL") == 0) {
        *queue_mode = QUEUE_GLOBAL;
        return 0;
    }
    if (strcmp(value, "POR_CPU") == 0) {
        *queue_mode = QUEUE_PER_CPU;
        return 0;
    }
    return -1;
}

/**
 * @brief Função auxiliar para limpar os recursos de pthread dos PCBs.
 * 
 * @param processes Ponteiro para vetor de PCBs.
 * @param count Tamanho do vetor.
 */
static void input_destroy_sync(PCB *processes, int count)
{
    for (int i = 0; i < count; i++) {
        pthread_cond_destroy(&processes[i].cv);
        pthread_mutex_destroy(&processes[i].mutex);
    }
}

/**
 * @brief Função auxiliar para inicializar os recursos de pthread dos PCBS.
 * 
 * @param config Ponteiro para a configuração do sistema.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
static int input_init_process_sync(Config *config)
{
    for (int i = 0; i < config->process_count; i++) {
        PCB *pcb = &config->processes[i];

        if (pthread_mutex_init(&pcb->mutex, NULL) != 0) {
            input_destroy_sync(config->processes, i);
            free(config->processes);
            config->processes = NULL;
            return -1;
        }
        if (pthread_cond_init(&pcb->cv, NULL) != 0) {
            pthread_mutex_destroy(&pcb->mutex);
            input_destroy_sync(config->processes, i);
            free(config->processes);
            config->processes = NULL;
            return -1;
        }
    }
    return 0;
}

/**
 * @brief Função auxiliar para ler o cabeçalho do arquivo de input.
 * 
 * Caso definido o macro MODE_MONO (feita no makefile ao rodar no modo monoprocessador),
 * essa função já inicializa essa configuração em config. Talvez seja uma decisão questionável de
 * arquitetura e delegação de responsabilidades, mas não tem um lugar muito bom pra fazer isso
 * atualmente, então podemos consertar mais tarde.
 * 
 * @param file Ponteiro para o arquivo.
 * @param config Ponteiro para a configuração do sistema.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
static int input_read_header(FILE *file, Config *config)
{
    char label[32];
    char value[32];

    if (fscanf(file, "%31s %d", label, &config->cpu_count) != 2 ||
        strcmp(label, "CPUS") != 0 ||
        fscanf(file, "%31s %d", label, &config->quantum_ms) != 2 ||
        strcmp(label, "QUANTUM") != 0 ||
        fscanf(file, "%31s %31s", label, value) != 2 ||
        strcmp(label, "POLITICA") != 0 ||
        input_parse_policy(value, &config->policy) != 0 ||
        fscanf(file, "%31s %31s", label, value) != 2 ||
        strcmp(label, "FILA") != 0 ||
        input_parse_queue_mode(value, &config->queue_mode) != 0 ||
        fscanf(file, "%31s %d", label, &config->process_count) != 2 ||
        strcmp(label, "PROCESSOS") != 0) {
        return -1;
    }

    if (config->cpu_count < 1 || config->cpu_count > MAX_CPUS ||
        config->quantum_ms <= 0 ||
        !input_is_multiple_of_slice(config->quantum_ms) ||
        config->process_count < 1) {
        return -1;
    }

#ifdef MODE_MONO
    config->cpu_count = 1;
    config->queue_mode = QUEUE_GLOBAL;
#endif
    return 0;
}

/**
 * @brief Função auxiliar para ler os processos fornecidos no arquivo.
 * 
 * @param file Ponteiro para o arquivo.
 * @param config Ponteiro para a configuração do sistema.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
static int input_read_processes(FILE *file, Config *config)
{
    config->processes = calloc((size_t)config->process_count,
                               sizeof(*config->processes));
    if (config->processes == NULL) {
        return -1;
    }
    if (input_init_process_sync(config) != 0) {
        return -1;
    }

    for (int i = 0; i < config->process_count; i++) {
        PCB *pcb = &config->processes[i];
        int previous;

        pcb->cpu_id = -1;
        pcb->first_dispatch = -1;
        pcb->finish_time = -1;

        if (fscanf(file, "%d %d %d %d %d", &pcb->pid, &pcb->start_time,
                   &pcb->process_len, &pcb->priority, &pcb->num_threads) != 5 ||
            pcb->pid < 0 || !input_is_multiple_of_slice(pcb->start_time) ||
            pcb->process_len <= 0 ||
            !input_is_multiple_of_slice(pcb->process_len) ||
            pcb->priority < 1 || pcb->priority > 5 ||
            pcb->num_threads < 1 || pcb->num_threads > MAX_THREADS) {
            return -1;
        }

        for (previous = 0; previous < i; previous++) {
            if (config->processes[previous].pid == pcb->pid) {
                return -1;
            }
        }
        pcb->remaining_time = pcb->process_len;
        pcb->state = READY;
        pcb->thread_ids = calloc((size_t)pcb->num_threads,
                                 sizeof(*pcb->thread_ids));
        if (pcb->thread_ids == NULL) {
            return -1;
        }
    }

    return 0;
}

int input_load(const char *path, Config *config)
{
    FILE *file;
    char extra[2]; // dummy pra ler o fim do arquivo
    int result = -1;

    if (path == NULL || config == NULL) {
        return -1;
    }

    file = fopen(path, "r");
    if (file == NULL) {
        return -1;
    }

    // Garantimos inicialização nula da config
    memset(config, 0, sizeof(*config));

    if (input_read_header(file, config) == 0 &&
        input_read_processes(file, config) == 0 &&
        fscanf(file, "%1s", extra) == EOF) {
        result = 0;
    }

    if (fclose(file) != 0) {
        result = -1;
    }
    if (result != 0) {
        input_destroy(config);
    }
    return result;
}

int input_destroy(Config *config)
{
    int result = 0;

    if (config == NULL) {
        return -1;
    }
    if (config->processes != NULL) {
        for (int i = 0; i < config->process_count; i++) {
            free(config->processes[i].thread_ids);
            config->processes[i].thread_ids = NULL;
            if (pthread_cond_destroy(&config->processes[i].cv) != 0) {
                result = -1;
            }
            if (pthread_mutex_destroy(&config->processes[i].mutex) != 0) {
                result = -1;
            }
        }
    }
    free(config->processes);
    // Não "vazamos" a configuração após ela ser finalizada
    memset(config, 0, sizeof(*config));
    return result;
}