#include <stdlib.h>
#include <string.h>
#include "gen.h"

#define DUP_DISTINCT 10   /* quantidade de valores distintos no perfil "repetidos" */

static const char *NAMES[P_COUNT] = {
    "aleatorio", "ordenado", "inverso", "repetidos", "pior_caso"
};

const char *profile_name(Profile p)
{
    return (p >= 0 && p < P_COUNT) ? NAMES[p] : "?";
}

int profile_from_name(const char *s)
{
    for (int i = 0; i < P_COUNT; i++)
        if (strcmp(s, NAMES[i]) == 0) return i;
    return -1;
}

/* splitmix64: gerador pseudoaleatório simples, rápido e reprodutível
 * (independe do rand() da biblioteca C, logo igual em qualquer sistema). */
static uint64_t splitmix64(uint64_t *s)
{
    uint64_t z = (*s += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

uint64_t mix_seed(uint64_t base, int profile, int n, int rep)
{
    uint64_t s = base ^ ((uint64_t)profile << 48) ^ ((uint64_t)n << 16) ^ (uint64_t)rep;
    return splitmix64(&s);
}

/* Pior caso do Quicksort tradicional (Lomuto + pivô = elemento central).
 *
 * Ideia: queremos que, em toda chamada, o pivô escolhido seja o MAIOR elemento
 * do subvetor. Então o particionamento deixa n-1 elementos de um lado e 0 do
 * outro, gerando recursão de profundidade n e ~n^2/2 comparações.
 *
 * Construção (O(n)): simulamos o algoritmo sobre as POSIÇÕES. pos[k] diz qual
 * posição da entrada original está hoje no índice k. Para um subvetor a[0..hi]
 * (o subvetor esquerdo sempre começa em 0 neste cenário), o pivô é a[hi/2],
 * que é trocado com a[hi]. Atribuímos a ele o maior valor ainda livre (s = hi+1).
 * Como o pivô é o máximo, o laço de Lomuto só faz trocas i==j (não altera a
 * ordem) e a troca final também é i+1==hi. Logo, basta repetir a troca
 * pos[mid] <-> pos[hi] e seguir para o subvetor a[0..hi-1]. */
static void gen_worst(int *a, int n)
{
    int *pos = malloc((size_t)n * sizeof *pos);
    if (!pos) { for (int i = 0; i < n; i++) a[i] = i; return; }
    for (int k = 0; k < n; k++) pos[k] = k;
    for (int s = n; s >= 1; s--) {
        int hi  = s - 1;
        int mid = hi / 2;            /* = lo + (hi-lo)/2 com lo = 0 */
        a[pos[mid]] = s;             /* pivô recebe o maior valor restante */
        int t = pos[mid]; pos[mid] = pos[hi]; pos[hi] = t;
    }
    free(pos);
}

void generate(Profile p, int *a, int n, uint64_t seed)
{
    uint64_t s = seed;
    switch (p) {
    case P_RANDOM:
        for (int i = 0; i < n; i++) a[i] = (int)(splitmix64(&s) >> 33);
        break;
    case P_SORTED:
        for (int i = 0; i < n; i++) a[i] = i;
        break;
    case P_REVERSE:
        for (int i = 0; i < n; i++) a[i] = n - 1 - i;
        break;
    case P_DUPS:
        for (int i = 0; i < n; i++) a[i] = (int)(splitmix64(&s) % DUP_DISTINCT);
        break;
    case P_WORST:
        gen_worst(a, n);
        break;
    default:
        break;
    }
}
