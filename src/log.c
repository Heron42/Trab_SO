#include "log.h"

#include "clock.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int log_init(LogBuffer *log_buffer)
{
    if (log_buffer == NULL) {
        return -1;
    }

    log_buffer->lines = NULL;
    log_buffer->length = 0;
    log_buffer->capacity = 0;
    log_buffer->initialized = 0;
    
    if (pthread_mutex_init(&log_buffer->mutex, NULL) != 0) {
        return -1;
    }
    log_buffer->initialized = 1;

    return 0;
}

int log_event(LogBuffer *log_buffer, const char *policy_name,
              const char *format, ...)
{
    va_list arguments;
    va_list copied_arguments;
    char *line = NULL;
    int body_length = -1;
    int prefix_length = -1;
    long long timestamp;
    int status = -1;

    if (log_buffer == NULL || !log_buffer->initialized ||
        policy_name == NULL || format == NULL ||
        pthread_mutex_lock(&log_buffer->mutex) != 0) { // Uma thread/proc por vez!
        return -1;
    }

    // Início do log
    timestamp = clk_now_ms();

    // Início da interpretação dos argumentos
    va_start(arguments, format);
    va_copy(copied_arguments, arguments);
    body_length = vsnprintf(NULL, 0, format, copied_arguments);
    va_end(copied_arguments);

    if (timestamp >= 0 && body_length >= 0) {
        prefix_length = snprintf(NULL, 0, "[t=%lldms] [%s] ", timestamp,
                                 policy_name);
    }

    if (prefix_length >= 0) {
        // Armazena o prefixo, o evento, o newline e o terminador NULL
        line = malloc((size_t)prefix_length + (size_t)body_length + 2U);
    }

    if (line != NULL) {
        // Printa o prefixo (argumentos normais)
        snprintf(line, (size_t)prefix_length + 1U,
                       "[t=%lldms] [%s] ", timestamp, policy_name);
        // Printa o evento (argumentos variádicos)
        vsnprintf(line + prefix_length, (size_t)body_length + 1U,
                        format, arguments);

        line[prefix_length + body_length] = '\n';
        line[prefix_length + body_length + 1] = '\0';

        /**
         * Aumentamos a capacidade do buffer de eventos em dobro caso seja estourada, semelhante
         * a hash. Não precisamos considerar o caso length > capacity pois este só é incrementado
         * em unidades.
         */
        if (log_buffer->length == log_buffer->capacity) {
            size_t new_capacity = log_buffer->capacity == 0 ? 16 :
                                  log_buffer->capacity * 2;

            char **new_lines = realloc(log_buffer->lines,
                                       new_capacity * sizeof(*new_lines));
            if (new_lines != NULL) {
                log_buffer->lines = new_lines;
                log_buffer->capacity = new_capacity;
            }
        }
        if (log_buffer->length < log_buffer->capacity) {
            log_buffer->lines[log_buffer->length++] = line;
            line = NULL;
            status = 0;
        }
    }

    free(line);
    va_end(arguments);
    pthread_mutex_unlock(&log_buffer->mutex);

    return status;
}

int log_append_raw(LogBuffer *log_buffer, const char *line)
{
    size_t line_len;
    char *stored_line;
    int status = -1;

    if (log_buffer == NULL || !log_buffer->initialized || line == NULL ||
        pthread_mutex_lock(&log_buffer->mutex) != 0) {
        return -1;
    }

    line_len = strlen(line);
    stored_line = malloc(line_len + 2U);

    if (stored_line != NULL) {
        memcpy(stored_line, line, line_len);
        stored_line[line_len] = '\n';
        stored_line[line_len + 1U] = '\0';

        // Dobramos a capacidade se houver overflow
        if (log_buffer->length == log_buffer->capacity) {
            size_t new_capacity = log_buffer->capacity == 0 ? 16 :
                                  log_buffer->capacity * 2;
            char **new_lines = realloc(log_buffer->lines,
                                       new_capacity * sizeof(*new_lines));
            if (new_lines != NULL) {
                log_buffer->lines = new_lines;
                log_buffer->capacity = new_capacity;
            }
        }
        // Condicional para caso o realloc tenha falhado
        if (log_buffer->length < log_buffer->capacity) {
            // Armazenamos a linha
            log_buffer->lines[log_buffer->length++] = stored_line;
            stored_line = NULL; // free(NULL) não faz nada
            status = 0;
        }
    }

    // Memória só é liberada se o realloc tiver falhado
    free(stored_line);
    pthread_mutex_unlock(&log_buffer->mutex);
    return status;
}

int log_write_file(LogBuffer *log_buffer, const char *path)
{
    FILE *file;
    int status = 0;

    if (log_buffer == NULL || !log_buffer->initialized || path == NULL ||
        pthread_mutex_lock(&log_buffer->mutex) != 0) {
        return -1;
    }

    file = fopen(path, "w");
    if (file == NULL) {
        status = -1;
    } 
    else {
        for (size_t i = 0; i < log_buffer->length; i++) {
            if (fputs(log_buffer->lines[i], file) == EOF) {
                status = -1;
                break;
            }
        }
        if (fclose(file) != 0) {
            status = -1;
        }
    }
    pthread_mutex_unlock(&log_buffer->mutex);
    return status;
}

void log_destroy(LogBuffer *log_buffer)
{

    if (log_buffer == NULL) {
        return;
    }

    for (size_t i = 0; i < log_buffer->length; i++) {
        free(log_buffer->lines[i]);
    }
    free(log_buffer->lines);

    log_buffer->lines = NULL;
    log_buffer->length = 0;
    log_buffer->capacity = 0;

    if (log_buffer->initialized) {
        pthread_mutex_destroy(&log_buffer->mutex);
        log_buffer->initialized = 0;
    }
}