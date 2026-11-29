#ifndef CLOCK_H
#define CLOCK_H

/**
 * @brief Inicia o relógio global.
 * 
 * @return 0 no sucesso, -1 caso ocorra um erro.
 */
int clk_start(void);

/**
 * @brief Instante atual.
 * 
 * @return Tempo atual desde o início do relógio, em ms.
 */
long long clk_now_ms(void);

/**
 * @brief Pausa a execução até um certo tempo.
 * 
 * Importante: o parâmetro não é um offset, e sim um horário específico!
 * 
 * @param deadline_ms Horário de retorno da execução.
 * 
 * @return 0 no sucesso, -1 caso ocorra um erro.
 */
int clk_sleep_until(long long deadline_ms);

#endif