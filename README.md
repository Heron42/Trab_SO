# Mini-Kernel Multithread

Implementação da primeira etapa do trabalho prático de Sistemas Operacionais
(INF15980) da Universidade Federal do Espírito Santo.

O projeto implementa em C um escalonador de processos multithread com as políticas
FCFS, Round Robin e Prioridade Preemptiva. Disponibiliza duas versões:

- **monoprocessador**: uma única CPU;
- **multiprocessador**: de 1 a 8 CPUs, com fila global ou fila por CPU.

O programa usa threads POSIX (`pthread`) para representar os fluxos de execução dos
processos e utiliza mutexes e variáveis de condição para coordenar processos,
escalonadores e a fila de prontos.

## Requisitos

- Linux;
- GCC com suporte ao padrão `gnu11`;
- POSIX Threads (`pthread`);
- GNU Make;

## Compilação

Na raiz do projeto:

```sh
make monoprocessador
```

gera o executável para uma CPU:

```text
trabSO
```

Para compilar a versão multiprocessador:

```sh
make multiprocessador
```

Para recompilar todo o projeto com avisos extras tratados como erros:

```sh
make clean
make check EXTRA_CFLAGS="-Wextra -Werror"
```

Para remover os artefatos de compilação:

```sh
make clean
```

## Execução

O programa recebe somente um arquivo de entrada:

```sh
./trabSO tests/casos/entrada_kk.txt
```

Os resultados são gravados em:

```text
log_execucao_minikernel.txt
```

A execução é feita com:

```sh
make monoprocessador
./trabSO entrada.txt
```

ou:

```sh
make multiprocessador
./trabSO entrada.txt
```

## Formato da entrada

Os cabeçalhos devem aparecer nesta ordem:

```text
CPUS <número de CPUs>
QUANTUM <milissegundos>
POLITICA <FCFS | RR | PRIORIDADE>
FILA <GLOBAL | POR_CPU>
PROCESSOS <quantidade>
<PID> <CHEGADA_ms> <DURACAO_ms> <PRIORIDADE> <NUM_THREADS>
```

Exemplo:

```text
CPUS 2
QUANTUM 300
POLITICA PRIORIDADE
FILA GLOBAL
PROCESSOS 3
1 0 1000 3 2
2 100 1500 1 1
3 200 800 2 4
```

Regras da entrada:

- `CPUS` varia de 1 a 8;
- o quantum é múltiplo de 100 ms e é ignorado em FCFS;
- `NUM_THREADS` varia de 1 a 4;
- duração e chegada são múltiplos de 100 ms;
- os processos podem estar em qualquer ordem no arquivo;
- prioridade 1 é a mais alta e prioridade 5 é a mais baixa;
- PID não precisa ser sequencial nem coincidir com o `pid_t` do Linux;
- na versão monoprocessadora, `CPUS` é 1 e `FILA` é ignorado.

## Organização do código

```text
include/       definições públicas, tipos e interfaces
src/           implementação do mini-kernel
build/mono/    objetos da versão monoprocessador
build/multi/   objetos da versão multiprocessador
tests/casos/   entradas e resultados esperados públicos
```

Principais componentes:

- `input.c`: leitura e validação do arquivo de entrada;
- `clock.c`: relógio da simulação em milissegundos e espera até prazos;
- `arrivals.c`: thread geradora e admissão dos processos;
- `pcb.c`: execução das threads de processo e consumo das fatias;
- `policy.c`: políticas FCFS, RR e Prioridade;
- `runqueue.c`: operações sobre filas de processos;
- `cpu_queue_arch.c`: filas globais e por CPU;
- `scheduler.c`: despachos, preempção, finalização e encerramento;
- `metrics.c`: cálculo e geração das métricas;
- `log.c`: armazenamento e gravação do log;
- `kernel.c`: inicialização e liberação dos recursos compartilhados.

## Modelo de execução

### FATIA e relógio

A menor unidade de execução simulada é uma fatia de 100 ms. O tempo é iniciado
logo após a leitura da entrada e medido a partir de `T0` em milissegundos.

Cada thread de um processo representa uma parcela da fatia. Se um processo possui
`N` threads, sua fatia é distribuída da seguinte forma:

```text
share = 100 / N
```

As primeiras `100 % N` threads recebem um milissegundo adicional, garantindo que
as fatias de todas as threads somem exatamente 100 ms.

Todas as threads de um processo permanecem bloqueadas até o escalonador colocar o
processo em execução. Ao atingirem a fronteira da fatia, elas sincronizam o consumo
do tempo restante e podem continuar, ceder a CPU ou finalizar.

### Políticas

#### FCFS

- não possui preempção;
- o processo executa até finalizar;
- o próximo processo é retirado pela ordem de entrada na fila;
- o quantum configurado é ignorado.

#### Round Robin

- o processo recebe o quantum configurado;
- termina antes do quantum: é registrado como finalizado no instante em que o tempo
  restante zera, mas a CPU só é liberada na fronteira do quantum;
- chega ao fim do quantum com tempo restante: muda para `READY`, gera o evento
  `Quantum esgotado` e é reinserido no fim da fila.

#### Prioridade Preemptiva

- a preempção ocorre somente no fim do quantum;
- o menor número representa a maior prioridade;
- prioridades iguais são desempatadas pela ordem de entrada na fila;
- se o processo atual continuar sendo o melhor disponível, ele é escolhido
  novamente e gera `Quantum esgotado` seguido de `Executando` para o mesmo PID.

### Fila global

Existe uma única fila protegida por mutex. Qualquer CPU livre pode retirar o próximo
processo segundo a política. Ao fim do quantum, reinserir e selecionar o próximo
processo são feitos no fluxo da mesma operação da CPU.

Quando várias CPUs estão livres, o programa segue o índice menor como desempate.

### Fila por CPU

Cada CPU possui uma fila local protegida por seu próprio mutex.

Na chegada, o processo é colocado na CPU com menor carga, considerando:

```text
processos aguardando na fila local + processo em execução
```

Em caso de empate, a CPU de menor índice é escolhida.

Quando uma CPU sem trabalho precisa selecionar um processo, ela pode migrar o último
processo da fila local mais longa. Em empate, usa-se o menor índice. Toda migração é
registrada no log com o formato definido pela especificação.

## Sincronização

O projeto utiliza os seguintes recursos:

- mutex do BCP: protege `remaining_time`, `state`, `cpu_id` e informações de despacho;
- mutexes das filas: protegem inserções, remoções e migrações;
- mutex do log: protege o buffer usado por todas as threads;
- mutex idle: protege o estado de ocupação das CPUs e a finalização dos escalonadores;
- `pcb->cv`: libera ou bloqueia as threads de cada processo;
- `idle_cv[cpu_id]`: acorda o escalonador da CPU correspondente;
- `pthread_join`: aguarda gerador, escalonadores e threads dos processos.

Durante a execução das fatias, o escalonador não mantém o mutex da fila. Operações
de fila são limitadas às decisões de admissão, seleção e reinserção.

## Saída

O arquivo `log_execucao_minikernel.txt` contém eventos no seguinte formato:

```text
[t=<t>ms] [<POL>] Chegada PID <p>
[t=<t>ms] [<POL>] [CPU<k>] Executando PID <p>
[t=<t>ms] [<POL>] [CPU<k>] Quantum esgotado PID <p>
[t=<t>ms] [<POL>] [CPU<k>] PID <p> finalizado
[t=<t>ms] [<POL>] [CPU<k>] Migracao PID <p> CPU<j> -> CPU<k>
[t=<t>ms] [<POL>] Escalonador terminou execução de todos processos
```

Após os eventos, o programa grava o bloco:

```text
=== METRICAS ===
```

As métricas seguem as definições da especificação:

- **Espera** = turnaround − duração;
- **Turnaround** = instante de finalização − chegada;
- **Resposta** = instante do primeiro despacho − chegada;
- **Makespan** = instante da última finalização;
- **Troca de contexto** = despacho de PID diferente do último executado na CPU;
  o primeiro despacho de cada CPU conta;
- **Utilização** = tempo efetivamente executando / makespan;
- **Throughput** = número de processos / makespan em segundos;
- os PIDs são exibidos em ordem crescente;
- médias são exibidas com duas casas decimais.

Os processos em PID menor não são necessariamente atendidos antes no escalonador;
esta ordenação é aplicada ao bloco final das métricas.

## Testes

Os casos públicos estão em `tests/casos/`. Os casos `01` a `06` são destinados à
versão monoprocessador e os casos `07` a `18`, à versão multiprocessador.

Cobertura definida pelo `Makefile`:

| Arquivo | CPUs | Quantum | Política | Fila | Processos |
|---|---:|---:|---|---|---:|
| `entrada_01.txt` | 1 | 500 | FCFS | GLOBAL | 3 |
| `entrada_03.txt` | 1 | 500 | PRIORIDADE | GLOBAL | 3 |
| `entrada_05.txt` | 1 | 300 | RR | GLOBAL | 4 |
| `entrada_08.txt` | 2 | 500 | FCFS | POR_CPU | 5 |
| `entrada_10.txt` | 2 | 300 | RR | POR_CPU | 5 |
| `entrada_13.txt` | 2 | 500 | FCFS | GLOBAL | 8 |
| `entrada_15.txt` | 2 | 400 | RR | GLOBAL | 8 |
| `entrada_17.txt` | 2 | 300 | PRIORIDADE | GLOBAL | 8 |

O projeto inclui também alguns casos que criamos durante os testes, `entrada_t1.txt` e `entrada_t2.txt`. Eles não fazem parte da lista selecionada pelo alvo `check`.

Executar a suíte completa configurada pelo projeto:

```sh
make check EXTRA_CFLAGS="-Wextra -Werror"
```

O alvo executa:

1. compilação monoprocessador;
2. testes unitários com `build/test_main`;
3. casos `01`, `03` e `05` na versão monoprocessador;
4. compilação multiprocessador;
5. casos `08`, `10`, `13`, `15` e `17` na versão multiprocessador.

Resultado coletado nesta versão:

```text
make check EXTRA_CFLAGS="-Wextra -Werror" — passou
```


O binário final é chamado `trabSO` e o único arquivo de saída produzido pelo
programa é `log_execucao_minikernel.txt`.

## Módulos do projeto

A implementação separa estruturas compartilhadas, interfaces, políticas, filas,
tempo, entrada, registro de eventos e cálculo de métricas em módulos independentes.

### `types.h`

Define os tipos fundamentais usados por quase todo o projeto:

- `ProcessState`: estados `READY`, `RUNNING` e `FINISHED`;
- `PolicyKind`: `FCFS`, `RR` ou `PRIORIDADE`;
- `QueueMode`: `GLOBAL` ou `POR_CPU`;
- `PCB`: bloco de controle do processo, com PID, duração, tempo restante, prioridade,
  chegada, número de threads e informações de execução;
- `TCB`: associação entre uma thread e seu processo;
- `Config`: configuração lida do arquivo de entrada;
- `CpuMetrics`: tempo ocupado e trocas de contexto por CPU.

As constantes globais de projeto, como `FATIA_MS`, `MAX_CPUS` e `MAX_THREADS`,
também ficam nesse cabeçalho.

### `input.h` / `input.c`

Responsáveis pela leitura e validação do único arquivo fornecido ao programa.

- `input_load`: abre o arquivo, lê cabeçalhos e processos e inicializa os recursos;
- `input_destroy`: libera os PCBs, seus vetores de threads e os recursos associados;
- valida políticas, arquitetura de fila, quantidade de CPUs, quantum e cabeçalhos;
- cria o vetor de processos em `Config.processes`;
- inicializa os mutexes e variáveis de condição dos PCBs.

### `clock.h` / `clock.c`

Implementam o relógio da simulação e as esperas temporizadas.

- `clk_start`: registra o instante inicial usando `gettimeofday`;
- `clk_now_ms`: calcula o tempo decorrido desde o início em milissegundos;
- `clk_sleep_until`: espera até um prazo absoluto definido pelo escalonador ou pela
  geração de chegadas.

Todas as chamadas usam o mesmo relógio global iniciado em `main.c`, portanto chegadas,
despachos, fatias e finalizações compartilham uma origem temporal.

### `log.h` / `log.c`

Implementam o registro dos eventos e a gravação final.

- `LogBuffer`: vetor dinâmico protegido por mutex;
- `log_init` e `log_destroy`: inicialização e liberação do buffer;
- `log_event`: registra uma linha com timestamp e nome da política;
- `log_append_raw`: adiciona linhas sem timestamp, usadas pelo bloco de métricas;
- `log_write_file`: grava `log_execucao_minikernel.txt` ao final da execução.

O mutex do logger permite que chegadas, escalonadores e finalizações escrevam sem
sobrescrever uns aos outros.

### `kernel.h` / `kernel.c`

Representam o estado compartilhado do mini-kernel.

- configuração carregada;
- filas de processos;
- vetor de processos admitidos;
- epochs de despacho;
- flags de ocupação das CPUs;
- métricas por CPU;
- política ativa;
- arquitetura de fila ativa;
- threads geradora e escalonadoras;
- mutexes e variáveis de condição compartilhadas.

`kernel_init` inicializa memória, filas, mutexes e variáveis de condição.
`kernel_destroy` encerra os recursos alocados pelo kernel.

### `runqueue.h` / `runqueue.c`

Implementam uma fila encadeada de processos prontos.

- `rq_push_back`: adiciona um processo ao final;
- `rq_pop_front`: remove e retorna o processo da frente;
- `rq_remove`: remove um PCB específico;
- `rq_steal_last`: remove o último processo, usado pela migração entre CPUs;
- `rq_len`: informa o tamanho atual;
- `rq_init` e `rq_destroy`: inicializam e liberam a lista.

A proteção concorrente é feita pelos mutexes definidos no Kernel; o módulo da fila
em si contém apenas operações sobre a estrutura encadeada.

### `policy.h` / `policy.c`

Isolam as regras de escolha e quantum das demais estruturas.

`SchedPolicy` fornece:

- nome da política;
- função que determina o quantum;
- função que verifica se o processo deve ceder;
- função que escolhe o próximo PCB da fila.

`policy.c` implementa:

- FCFS: quantum infinito e seleção pela frente da fila;
- RR: quantum configurado e seleção pela frente da fila;
- Prioridade: quantum configurado e seleção pelo menor número de prioridade,
  mantendo FIFO quando as prioridades são iguais.

`policy_get` retorna a implementação correspondente a `PolicyKind`.

### `arrivals.h` / `arrivals.c`

Implementam a chegada dos processos.

- `arrivals_admit`: ordena processos pendentes por chegada e, em empate, por PID;
- registra os processos que chegaram no mesmo instante em ordem crescente de PID;
- coloca o processo na arquitetura de fila selecionada;
- inicia suas threads;
- registra o evento de chegada;
- sinaliza os escalonadores de CPU ociosos.

`arrivals_generator_main` monitora o próximo processo ainda não admitido e aguarda
até o horário de chegada usando o módulo de relógio.

### `pcb.h` / `pcb.c`

Implementam as threads de execução associadas a cada processo.

Cada thread:

1. aguarda o processo ficar em `RUNNING`;
2. calcula sua parcela da fatia de 100 ms;
3. espera até o prazo da sua fatia;
4. decrementa `remaining_time` sob o mutex do processo;
5. marca `FINISHED` ao alcançar ou ultrapassar zero;
6. muda o estado para `READY` ao fim do quantum quando aplicável.

`PCBThreadArgs` entrega à rotina da thread o PCB, o índice da thread, o quantum e
a função que determina se o processo deve ceder.

### `cpu_queue_arch.h` / `cpu_queue_arch.c`

Implementam a abstração das arquiteturas de fila multiprocessadora.

`CpuQueueArch` fornece três operações:

- admitir processo;
- retirar próximo processo;
- reinserir processo após quantum.

Na **fila global**, existe uma única fila comum às CPUs. Na arquitetura
**POR_CPU**, os processos são colocados e retirados das filas locais, podendo
ocorrer migração da fila mais longa para uma CPU sem trabalho.

Funções auxiliares locais calculam cargas e identificam a CPU de menor ou maior
fila conforme necessário.

### `scheduler.h` / `scheduler.c`

Implementam o escalonador executado por uma thread para cada CPU.

Cada escalonador:

- monitora as filas;
- seleciona o próximo processo;
- muda o estado do PCB para `RUNNING`;
- registra o despacho no log;
- aguarda finalização ou fim de quantum;
- aguarda a fronteira da fatia para liberar a CPU após finalização;
- registra o evento de quantum;
- reinserir ou finaliza o processo;
- retira o próximo processo da fila;
- encerra quando não restam processos ou trabalho futuro.

`CpuThreadArgs` fornece o Kernel e o índice da CPU executada pela rotina
`sched_cpu_main`.

### `metrics.h` / `metrics.c`

Calculam todas as métricas exigidas ao final da execução.

- ordenam os PCBs por PID antes de gerar o relatório;
- calculam espera, turnaround e resposta;
- determinam o makespan;
- somam trocas de contexto das CPUs;
- calculam utilização individual;
- calculam throughput;
- adicionam o bloco ao mesmo buffer usado pelo log.

### `main.c`

É o ponto de entrada da aplicação.

Fluxo principal:

1. valida a quantidade de argumentos;
2. carrega o arquivo de entrada;
3. inicia o relógio e o logger;
4. inicializa o Kernel;
5. cria a thread geradora;
6. cria uma thread escalonadora por CPU;
7. aguarda todas as threads;
8. registra o evento final do escalonador;
9. gera as métricas;
10. grava o arquivo de saída;
11. libera memória e recursos.

## Análise comparativa

Os dados desta seção foram coletados executando o próprio binário e lendo o
bloco `=== METRICAS ===` de `log_execucao_minikernel.txt`. Os casos adicionais
mantêm a carga dos casos públicos e alteram apenas a quantidade de CPUs, a
arquitetura de fila ou o quantum. Os valores podem apresentar pequenas variações
entre execuções porque a especificação usa relógio real e threads POSIX, mas os
dados abaixo correspondem às execuções realizadas para este relatório.

### Casos públicos: versão monoprocessador

| Caso | Política | Quantum | Espera média | Resposta média | Turnaround médio | Trocas | Utilização CPU0 | Makespan |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| `entrada_01.txt` | FCFS | 500 ms | 1066.67 ms | 1066.67 ms | 2566.67 ms | 3 | 100.00% | 4500 ms |
| `entrada_03.txt` | PRIORIDADE | 500 ms | 2068.33 ms | 900.33 ms | 3568.33 ms | 4 | 99.96% | 4502 ms |
| `entrada_05.txt` | RR | 300 ms | 651.50 ms | 125.25 ms | 1226.50 ms | 8 | 85.15% | 2701 ms |

Neste conjunto, RR apresentou a menor espera média (651.50 ms), seguida por
FCFS (1066.67 ms) e Prioridade (2068.33 ms). A diferença da Prioridade ocorreu
porque processos com prioridade baixa podem aguardar enquanto processos de maior
prioridade não finalizam (starvation), o que mantém a fila desequilibrada em termos
de espera.

No caso `entrada_03.txt`, por exemplo, o PID 1, que tem prioridade 3, aguardou
3501 ms, enquanto o PID 2, com prioridade 1, aguardou apenas 300 ms. Isso mostra
que Prioridade favorece processos urgentes, mas pode penalizar processos de baixa
prioridade. Em uma carga com chegadas prolongadas ou pouca chegada de trabalhos
prioritários, o resultado pode aproximar-se de starvetion para as prioridades 4 e 5.

FCFS apresentou resposta igual à espera média mais o tempo da própria carga em
alguns PIDs, pois não há preempção: um processo só sai da CPU ao finalizar. RR
reduziu esse atraso redistribuindo a CPU em fatias de 300 ms.

### RR: efeito do quantum em uma CPU

O caso `entrada_05.txt` foi repetido com quanta de 100, 500 e 1000 ms.

| Quantum | Espera média | Resposta média | Turnaround médio | Trocas | Utilização | Makespan |
|---:|---:|---:|---:|---:|---:|---:|
| 100 ms | 704.00 ms | 50.50 ms | 1279.00 ms | 16 | 85.19% | 2700 ms |
| 300 ms | 651.50 ms | 125.25 ms | 1226.50 ms | 8 | 85.15% | 2701 ms |
| 500 ms | 576.25 ms | 200.75 ms | 1151.25 ms | 6 | 85.15% | 2701 ms |
| 1000 ms | 700.00 ms | 700.00 ms | 1275.00 ms | 4 | 71.88% | 3200 ms |

Como esperado, quantum menor melhora a resposta média e gera mais trocas de
contexto. Com 100 ms houve 16 trocas e resposta de 50.50 ms. Com 500 ms a espera
média ficou menor nesta carga, mas a resposta subiu para 200.75 ms e as trocas
caíram para 6.

O quantum de 1000 ms deixou o comportamento próximo de FCFS em algumas fases:
embora haja menos trocas, a resposta média cresceu para 700 ms e o makespan ficou
maior. Isso mostra que quantum muito pequeno aumenta o custo de alternância,
enquanto quantum muito grande aumenta o tempo de espera de processos que chegam
ou são reinseridos durante a fatia.

### Multiprocessador: 2 CPUs nos casos públicos

| Caso | Política | Fila | Espera média | Resposta média | Makespan | Trocas | Utilização |
|---|---|---|---:|---:|---:|---:|---|
| `entrada_08.txt` | FCFS | POR_CPU | 680.60 ms | 680.40 ms | 3001 ms | 5 | CPU0 99.97%, CPU1 99.97% |
| `entrada_10.txt` | RR | POR_CPU | 1160.60 ms | 160.40 ms | 4100 ms | 16 | CPU0 75.61%, CPU1 51.22% |
| `entrada_13.txt` | FCFS | GLOBAL | 1550.25 ms | 1550.25 ms | 6501 ms | 8 | CPU0 84.60%, CPU1 98.45% |
| `entrada_15.txt` | RR | GLOBAL | 3416.50 ms | 438.38 ms | 7405 ms | 35 | CPU0 79.68%, CPU1 90.48% |
| `entrada_17.txt` | PRIORIDADE | GLOBAL | 1516.88 ms | 1015.12 ms | 6406 ms | 15 | CPU0 96.78%, CPU1 74.93% |

Com duas CPUs, a carga é dividida e os tempos médios dependem tanto da política
quanto da forma de distribuição. FCFS em fila global tende a concentrar processos
seguros para uma CPU de acordo com a velocidade de retirada da fila, enquanto a
fila por CPU usa carga de fila e processo em execução para a colocação inicial.

Nos casos RR e Prioridade, cada CPU possui seu próprio quantum a partir do
despacho local, pois os quanta não são sincronizados entre CPUs. Por isso, finalizações
próximas e preempções podem acontecer em instantes distintos.

### Variantes com 4 CPUs

As variantes adicionais preservam a carga dos casos 08, 10, 13, 15 e 17 e
trocam `CPUS 2` por `CPUS 4`, criando versões com `GLOBAL` e `POR_CPU`.

| Caso | Política | Fila | Espera média | Resposta média | Makespan | Trocas |
|---|---|---|---:|---:|---:|---:|
| `entrada_08` | FCFS | 2 CPU POR_CPU | 680.60 ms | 680.40 ms | 3001 ms | 5 |
| `entrada_08_4_global.txt` | FCFS | 4 CPU GLOBAL | 40.20 ms | 40.20 ms | 3000 ms | 5 |
| `entrada_08_4_por_cpu.txt` | FCFS | 4 CPU POR_CPU | 40.60 ms | 40.40 ms | 3000 ms | 5 |
| `entrada_10` | RR | 2 CPU POR_CPU | 1160.60 ms | 160.40 ms | 4100 ms | 16 |
| `entrada_10_4_global.txt` | RR | 4 CPU GLOBAL | 180.60 ms | 20.60 ms | 2601 ms | 16 |
| `entrada_10_4_por_cpu.txt` | RR | 4 CPU POR_CPU | 161.20 ms | 20.40 ms | 2800 ms | 8 |
| `entrada_13` | FCFS | 2 CPU GLOBAL | 1550.25 ms | 1550.25 ms | 6501 ms | 8 |
| `entrada_13_4_global.txt` | FCFS | 4 CPU GLOBAL | 250.88 ms | 250.62 ms | 3701 ms | 8 |
| `entrada_13_4_por_cpu.txt` | FCFS | 4 CPU POR_CPU | 250.62 ms | 250.38 ms | 3702 ms | 8 |
| `entrada_15` | RR | 2 CPU GLOBAL | 3416.50 ms | 438.38 ms | 7405 ms | 35 |
| `entrada_15_4_global.txt` | RR | 4 CPU GLOBAL | 1001.88 ms | 88.62 ms | 4701 ms | 29 |
| `entrada_15_4_por_cpu.txt` | RR | 4 CPU POR_CPU | 851.12 ms | 25.62 ms | 4503 ms | 26 |
| `entrada_17` | PRIORIDADE | 2 CPU GLOBAL | 1516.88 ms | 1015.12 ms | 6406 ms | 15 |
| `entrada_17_4_global.txt` | PRIORIDADE | 4 CPU GLOBAL | 389.62 ms | 113.62 ms | 4002 ms | 13 |
| `entrada_17_4_por_cpu.txt` | PRIORIDADE | 4 CPU POR_CPU | 425.88 ms | 150.38 ms | 4102 ms | 11 |

A passagem de 2 para 4 CPUs reduziu bem significativamente a espera média em todos os
casos comparáveis. O caso 13 passou de espera média 1550.25 ms para 250.88 ms na
fila global e 250.62 ms na fila por CPU. No caso 17, a espera passou de 1516.88 ms
para 389.62 ms em global e 425.88 ms em POR_CPU. Os makespans também diminuíram,
já que mais processos puderam executar simultaneamente.

Os ganhos não são sempre proporcionais ao número de CPUs: há casos em que 
parte da carga já estava próxima da saturação com 2 CPUs.

### Global versus POR_CPU

Na fila global, existe uma única fila pronta e qualquer CPU livre pode retirar o
próximo processo segundo a política. Isso tende a simplificar o balanceamento, mas
permite que o instante real de liberação das CPUs influencie qual CPU executará
cada processo.

Na fila POR_CPU:

- cada processo é colocado na menor carga calculada por fila local mais processo
  em execução;
- desempates usam o menor índice;
- a migração pode retirar o último processo da fila mais longa;
- a migração é registrada no log;
- uma CPU sem trabalho pode voltar a tentar roubar trabalho quando há alterações
  nas filas.

Nos casos executados, `POR_CPU` apresentou vantagem em algumas cargas, como o RR
do caso 15 (espera 851.12 ms e makespan 4503 ms contra 1001.88 ms e 4701 ms em
GLOBAL). Em outras cargas, GLOBAL foi melhor ou equivalente, como no caso 17
(389.62 ms em GLOBAL contra 425.88 ms em POR_CPU) e no FCFS do caso 13 (250.88 ms
contra 250.62 ms).

Portanto, POR_CPU melhora o balanceamento em cargas onde migração evita filas
locais vazias, mas não oferece automaticamente menor espera. A fila global pode
apresentar melhor utilização quando a carga é distribuída continuamente por CPUs
livres, mas exige sincronização cuidadosa da fila única.

### Conclusões

1. **Política:** RR obteve a menor espera média entre os três casos monoprocessador
   comparáveis neste conjunto, enquanto Prioridade penalizou explicitamente os
   processos de prioridade baixa.
2. **Baixa prioridade:** em Prioridade, PIDs 9 e 39 do caso 17 tiveram esperas
   próximas de 4 segundos em uma execução de 2 CPUs, evidenciando que prioridades
   baixas ficam atrás de processos melhores por longos períodos.
3. **Quantum:** valores menores aumentaram resposta rápida e trocas de contexto;
   valores maiores reduziram trocas, mas passaram a aproximar RR de FCFS. O valor
   intermediário de 500 ms apresentou a menor espera média nesta carga específica.
4. **2 versus 4 CPUs:** quatro CPUs reduziram espera, resposta e makespan em todos
   os casos adicionais comparados.
5. **Global versus POR_CPU:** os resultados variaram conforme a carga. POR_CPU
   reduziu espera em RR de carga irregular e GLOBAL teve certa vantagem em
   Prioridade e em parte dos casos FCFS.
