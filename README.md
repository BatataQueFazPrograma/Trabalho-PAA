# Quicksort: tradicional × híbrido × híbrido com mediana de três

Implementação em C e experimentos que comparam três versões do Quicksort
(ordem crescente, vetores de `int`).

| Versão | Arquivo/função | Pivô | Subvetores pequenos |
|---|---|---|---|
| (a) `tradicional` | `qs_trad` | elemento **central** do subvetor | — |
| (b) `hibrido` | `qs_hyb` | elemento **central** (mesma política de (a)) | Insertion Sort se tamanho `< M` |
| (c) `hibrido_med3` | `qs_med3` | **mediana de três** (primeiro, central, último) | Insertion Sort se tamanho `< M` |

As três usam o **particionamento de Lomuto**: o pivô é levado para a última
posição do subvetor e, ao final, elementos `<= pivô` ficam à esquerda.

## Estrutura

```
src/sorts_impl.h  corpo dos algoritmos (incluído 2x: com e sem contadores)
src/sorts.c       instancia as duas versões e expõe sort_run()
src/gen.c         gerador das massas de teste (inclui a entrada de pior caso)
src/main.c        modos validate / calibrate / bench / file / gen
scripts/          gerar_artefatos.py: figuras, tabelas e macros do artigo
results/          CSVs e saídas dos experimentos
artigo/           artigo no modelo SBC (artigo.tex, referencias.bib, figuras/, tabelas/)
```

O mesmo código-fonte dos algoritmos é compilado duas vezes por meio de macros:
uma versão **sem instrumentação**, usada para medir o tempo, e uma versão
**com contadores**, usada para contar operações. Assim a contagem não altera o
tempo medido.

## Compilação

Requer GCC (ou Clang) e `make`.

```bash
make            # gera ./qsbench   (gcc -O2 -std=c11 -Wall -Wextra)
```

No Windows (MinGW): `gcc -O2 -std=c11 -o qsbench.exe src/main.c src/sorts.c src/gen.c -lm`.
No Windows não há isolamento por processo; veja a observação sobre pilha abaixo.

## Execução

```bash
./qsbench validate                     # testes automáticos de corretude
./qsbench calibrate                    # busca de M  -> results/calibracao.csv
./qsbench bench --M 50                 # experimento -> results/experimento.csv
./qsbench file entrada.txt --M 50      # massa fornecida (inteiros separados por espaço/linha)
./qsbench gen pior_caso 10000 pc.txt   # exporta uma massa de teste para arquivo
```

Opções (`calibrate`, `bench`, `file`):

| opção | padrão | descrição |
|---|---|---|
| `--M m` | 50 | limiar do híbrido |
| `--reps r` | 5 (bench) / 30 (calibrate) | repetições por combinação |
| `--sizes a,b,…` | 1000,5000,10000,50000 (bench) / 10000,100000,500000 (calibrate) | tamanhos |
| `--profiles p,…` | todos | `aleatorio, ordenado, inverso, repetidos, pior_caso` |
| `--Ms a,b,…` | 1,5,10,15,20,30,50,75,100 | valores de M testados na calibração |
| `--seed s` | 20261122 (bench) / 777000111 (calibrate) | semente do gerador |
| `--timeout s` | 600 | tempo-limite por combinação (Linux/macOS) |
| `--out arq` | `results/…csv` | arquivo de saída |

Para reproduzir tudo:

```bash
make && ./qsbench validate && ./qsbench calibrate && ./qsbench bench --M 50 --reps 30
python3 scripts/gerar_artefatos.py   # figuras, tabelas e números do artigo (requer matplotlib)
```

O artigo em LaTeX fica em `artigo/` (veja `artigo/LEIA-ME.md`).

## Massas de teste

* `aleatorio`: inteiros uniformes em [0, 2³¹), gerador splitmix64 com semente fixa
  (idêntico em qualquer sistema). Cada repetição usa uma instância diferente.
* `ordenado`: 0, 1, …, n−1.
* `inverso`: n−1, …, 1, 0.
* `repetidos`: valores aleatórios em {0, …, 9}.
* `pior_caso`: permutação construída para que, em **toda** chamada da versão
  tradicional, o elemento central seja o **máximo** do subvetor. O particionamento
  deixa então n−1 elementos de um lado e 0 do outro, o que dá profundidade de recursão n
  e exatamente n(n−1)/2 comparações. A construção (`gen_worst` em `src/gen.c`) simula o
  algoritmo sobre as posições em O(n). O modo `validate` confere essa propriedade.

Com o pivô central, as entradas **ordenada** e **inversa** são casos fáceis, porque o
pivô cai na mediana. Por isso o pior caso precisa de uma entrada própria.

## Procedimento de medição

* Para cada (perfil, n) são geradas `reps` entradas. As **três versões recebem
  cópias idênticas** das mesmas entradas.
* Para cada repetição: cópia do vetor (fora da medição) → **mede só a ordenação**
  (`clock_gettime(CLOCK_MONOTONIC)`; `QueryPerformanceCounter` no Windows) →
  validação (fora da medição) → nova cópia e execução da versão instrumentada
  para contar operações.
* A validação compara a saída com o resultado do `qsort` da biblioteca:
  verifica que o vetor está ordenado **e** que é uma permutação da entrada.
* São reportados a média, o desvio-padrão, o mínimo e o máximo do tempo (ms), e a
  média de comparações, trocas e movimentações, além da profundidade máxima de recursão.
* **Falhas**: no Linux/macOS cada combinação roda num processo filho. Um estouro
  de pilha (SIGSEGV) ou um tempo-limite estourado é registrado na coluna `status`
  e o experimento continua. Para reproduzir a falha: `ulimit -s 256` antes do `bench`.

### Convenção de contagem

* **comparações**: comparações entre elementos do vetor (incluindo elemento × pivô/chave
  e as 3 comparações da mediana de três). Comparações de índices não contam.
* **trocas**: trocas executadas, incluindo as trocas com `i == j` do Lomuto e a
  troca que leva o pivô ao fim do subvetor.
* **movimentações**: escritas de elementos. Uma troca vale 3. No Insertion Sort,
  salvar a chave vale 1, cada deslocamento vale 1 e a inserção final vale 1.

## Escolha de M

A calibração usa **entradas aleatórias próprias** (outra semente e outros
tamanhos: 10⁴, 10⁵, 5·10⁵), diferentes das usadas no experimento final. Os valores de
M são medidos de forma **intercalada** (em cada repetição todos os M rodam em
ordem rotacionada), o que reduz o efeito de oscilações da máquina. O programa
informa o tempo relativo ao melhor M e a faixa de M a até 3% do melhor.

## Ambiente da execução incluída em `results/`

Intel Xeon @ 2,30 GHz (2 vCPUs, máquina virtual), 7,8 GiB de RAM, Ubuntu 24.04.5 LTS
(kernel 6.18), GCC 13.3.0, `-O2 -std=c11`. **Os resultados do artigo devem ser
gerados na máquina da dupla**: rode novamente e descreva o seu ambiente.
