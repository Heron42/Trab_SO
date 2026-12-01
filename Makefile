CC ?= gcc
CFLAGS ?= -Wall -std=gnu11
EXTRA_CFLAGS ?=
CPPFLAGS ?= -Iinclude
THREAD_FLAGS = -pthread
SOURCES = main.c input.c clock.c log.c runqueue.c policy.c kernel.c pcb.c arrivals.c scheduler.c metrics.c cpu_queue_arch.c
MONO_OBJECTS = $(patsubst %.c,build/mono/%.o,$(SOURCES))
MULTI_OBJECTS = $(patsubst %.c,build/multi/%.o,$(SOURCES))

.PHONY: all monoprocessador multiprocessador check clean

all: monoprocessador

# definição desse macro afeta o input.c. meio deselegante, quero pensar num jeito melhor.
monoprocessador: $(MONO_OBJECTS)
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) $(THREAD_FLAGS) -DMODE_MONO -o trabSO $(MONO_OBJECTS)

multiprocessador: $(MULTI_OBJECTS)
	$(CC) $(CFLAGS) $(EXTRA_CFLAGS) $(THREAD_FLAGS) -o trabSO $(MULTI_OBJECTS)

build/mono/%.o: src/%.c $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(EXTRA_CFLAGS) $(THREAD_FLAGS) -DMODE_MONO -c $< -o $@

build/multi/%.o: src/%.c $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(EXTRA_CFLAGS) $(THREAD_FLAGS) -c $< -o $@

build/test_main: tests/test_main.c src/input.c src/runqueue.c src/clock.c src/log.c src/policy.c src/metrics.c src/cpu_queue_arch.c $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(EXTRA_CFLAGS) $(THREAD_FLAGS) -o $@ tests/test_main.c src/input.c src/runqueue.c src/clock.c src/log.c src/policy.c src/metrics.c src/cpu_queue_arch.c

check: monoprocessador build/test_main
	@./build/test_main tests/casos/entrada_*.txt
	@for input in tests/casos/entrada_01.txt tests/casos/entrada_03.txt tests/casos/entrada_05.txt; do ./trabSO "$$input" || exit $$?; done
	@$(MAKE) --no-print-directory multiprocessador
	@for input in tests/casos/entrada_13.txt tests/casos/entrada_15.txt tests/casos/entrada_17.txt; do ./trabSO "$$input" || exit $$?; done

clean:
	rm -rf build trabSO
