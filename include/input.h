#ifndef INPUT_H
#define INPUT_H

#include "types.h"

/**
 * @brief Processa o arquivo de input e carrega a configuração correspondente.
 * 
 * @param path Caminho para o arquivo de input.
 * @param config Ponteiro para a configuração do sistema.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
int input_load(const char *path, Config *config);

/**
 * @brief Destrói a configuração e libera sua memória.
 * 
 * @param config Ponteiro para a configuração do sistema.
 * 
 * @return 0 no sucesso, -1 caso ocorra erro na execução.
 */
int input_destroy(Config *config);

#endif