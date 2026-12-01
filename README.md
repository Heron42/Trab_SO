# Mini-kernel multithread

Implementação do trabalho de Sistemas Operacionais de 2026/2.

A implementação atual inclui o fluxo monoprocessador com FCFS, RR, PRIORIDADE e a geração da saída completa.

## Compilação e verificação

```sh
make monoprocessador
make multiprocessador
make check EXTRA_CFLAGS="-Wextra -Werror"
```

`make check` executa os testes unitários e casos de teste disponíveis (e relevantes para a implementação atual)

Para rodar um caso manualmente, use `./trabSO tests/casos/entrada_kk.txt`

O alvo `clean` remove os artefatos de compilação em `build/` e o executável `trabSO`
