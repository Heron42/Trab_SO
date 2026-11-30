# Mini-kernel multithread

Implementação do trabalho de Sistemas Operacionais de 2026/2.

A implementação atual inclui o fluxo monoprocessador com política FCFS.

## Compilação e verificação

```sh
make monoprocessador
make multiprocessador
make check EXTRA_CFLAGS="-Wextra -Werror"
```

Rodar `make check` para validar os casos públicos disponíveis nas versões mono e multiprocessador.
O alvo `clean` remove os artefatos gerados em build/.
