#ifndef SORTS_H
#define SORTS_H

/* Versões implementadas (todas ordenam em ordem crescente). */
typedef enum {
    ALG_TRAD = 0,   /* (a) Quicksort tradicional, pivô = elemento central      */
    ALG_HYB  = 1,   /* (b) Quicksort híbrido (Insertion Sort se tamanho < M)   */
    ALG_MED3 = 2,   /* (c) Quicksort híbrido + pivô por mediana de três        */
    ALG_COUNT
} Alg;

/* Contadores de operações. Convenção:
 *  cmp   : comparações entre ELEMENTOS do vetor (a[x] <op> a[y] ou a[x] <op> pivô/chave).
 *          Comparações de índices (lo < hi, j >= lo) não são contadas.
 *  swaps : número de trocas executadas (inclui as trocas i==j do Lomuto e a troca
 *          que leva o pivô para o fim do subvetor).
 *  moves : movimentações = escritas de elementos (no vetor ou na variável temporária).
 *          Uma troca vale 3 movimentações; no Insertion Sort, salvar a chave = 1,
 *          cada deslocamento = 1 e a inserção final = 1.
 *  depth : profundidade máxima de recursão do Quicksort (chamada inicial = 1). */
typedef struct {
    long long cmp;
    long long swaps;
    long long moves;
    long long depth;
} Stats;

const char *alg_name(Alg a);

/* Ordena a[0..n-1].
 *  M  : limiar do híbrido (subvetores com menos de M elementos -> Insertion Sort);
 *       ignorado em ALG_TRAD.
 *  st : NULL -> versão sem instrumentação (usada para medir tempo);
 *       não-NULL -> versão instrumentada (contadores zerados e preenchidos). */
void sort_run(Alg alg, int *a, int n, int M, Stats *st);

#endif
