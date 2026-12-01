#ifndef LOG_H
#define LOG_H

#include <pthread.h>
#include <stddef.h>

/**
 * @brief Buffer de eventos do logger.
 */
typedef struct LogBuffer {
    char **lines;
    size_t length;
    size_t capacity;
    pthread_mutex_t mutex;  // Necessário; vai ser acessado por vários processos de forma assíncrona.
    int initialized;        // Indica inicialização do mutex.
} LogBuffer;

/**
 * @brief Inicializa o logger.
 * 
 * @param log_buffer Endereço do buffer de eventos.
 * 
 * @return 0 no sucesso, -1 se parâmetro inválido ou erro na execução.
 */
int log_init(LogBuffer *log_buffer);

/**
 * @brief Registra um evento no logger.
 * 
 * @param log_buffer Endereço do buffer de eventos.
 * @param policy_name Nome da política de escalonamento.
 * @param format String formatada (estilo 'printf') do evento + argumentos variádicos.
 * 
 * @return 0 no sucesso, -1 se parâmetro inválido ou erro na execução.
 */
int log_event(LogBuffer *log_buffer, const char *policy_name,
              const char *format, ...);

/**
 * @brief Adiciona uma linha sem timestamp ou nome de política ao buffer.
 *
 * @param log_buffer Buffer do logger.
 * @param line Conteúdo da linha.
 *
 * @return 0 no sucesso, -1 em caso de erro.
 */
int log_append_raw(LogBuffer *log_buffer, const char *line);

/**
 * @brief Realiza o dump do log no arquivo de saída.
 * 
 * @param log_buffer Endereço do buffer de eventos.
 * @param path Caminho para o arquivo de saída (".../log_execucao_minikernel.txt")
 * 
 * @return 0 no sucesso, -1 se parâmetro inválido ou erro na execução.
 */
int log_write_file(LogBuffer *log_buffer, const char *path);

/**
 * @brief Destrói o logger e libera sua memória.
 * 
 * @param log_buffer Endereço do buffer de eventos.
 */
void log_destroy(LogBuffer *log_buffer);

#endif