#include "clock.h"

#include <errno.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef TIME_SCALE
#define TIME_SCALE 1
#endif

static struct timeval clock_start;
static int clock_started;

int clk_start(void)
{
    if (gettimeofday(&clock_start, NULL) != 0) {
        return -1;
    }
    clock_started = 1;
    return 0;
}

long long clk_now_ms(void)
{
    struct timeval now;
    long long elapsed_us;

    if (!clock_started || gettimeofday(&now, NULL) != 0) {
        return -1;
    }
    elapsed_us = (long long)(now.tv_sec - clock_start.tv_sec) * 1000000LL +
                 (long long)(now.tv_usec - clock_start.tv_usec);
    return elapsed_us * TIME_SCALE / 1000LL;
}

int clk_sleep_until(long long deadline_ms)
{
    long long remaining_ms;

    if (TIME_SCALE <= 0) {
        return -1;
    }
    // Loop precisa ser feito pois usleep só funciona para intervalos de até 1 seg.
    while ((remaining_ms = deadline_ms - clk_now_ms()) > 0) {
        long long wait_us = remaining_ms * 1000LL / TIME_SCALE;
        useconds_t chunk = wait_us > 100000LL ? 100000U : (useconds_t)wait_us;

        if (chunk == 0) {
            chunk = 1;
        }
        if (usleep(chunk) != 0 && errno != EINTR) { // usleep pode ser interrompido por um sinal
            return -1;
        }
    }
    return 0;
}