/* Corpo dos algoritmos, incluído DUAS vezes por sorts.c:
 *   - sufixo _t : sem contadores (medição de tempo);
 *   - sufixo _c : com contadores (comparações, trocas, movimentações, profundidade).
 * Assim o código dos algoritmos é exatamente o mesmo nas duas versões e a
 * instrumentação não interfere no tempo medido.
 * Antes de incluir, definir: SUFFIX, CMP_INC, SWP_INC, MOV_ADD(k), ENTER, LEAVE.
 * (sem include guard de propósito) */

#define FN(name) CAT(name, SUFFIX)

static inline void FN(swap)(int *a, int i, int j)
{
    int t = a[i]; a[i] = a[j]; a[j] = t;
    SWP_INC; MOV_ADD(3);
}

/* Insertion Sort em a[lo..hi]. */
static void FN(insertion)(int *a, int lo, int hi)
{
    for (int i = lo + 1; i <= hi; i++) {
        int key = a[i]; MOV_ADD(1);
        int j = i - 1;
        while (j >= lo) {
            CMP_INC;
            if (a[j] > key) { a[j + 1] = a[j]; MOV_ADD(1); j--; }
            else break;
        }
        a[j + 1] = key; MOV_ADD(1);
    }
}

/* Particionamento de Lomuto: o pivô já está em a[hi].
 * Ao final: a[lo..p-1] <= pivô, a[p] = pivô, a[p+1..hi] > pivô. */
static int FN(partition)(int *a, int lo, int hi)
{
    int pivot = a[hi];
    int i = lo - 1;
    for (int j = lo; j < hi; j++) {
        CMP_INC;
        if (a[j] <= pivot) { i++; FN(swap)(a, i, j); }
    }
    FN(swap)(a, i + 1, hi);
    return i + 1;
}

/* Mediana de três: ordena a[lo], a[mid], a[hi] e leva a mediana para a[hi]. */
static void FN(median3)(int *a, int lo, int hi)
{
    int mid = lo + (hi - lo) / 2;
    CMP_INC; if (a[mid] < a[lo]) FN(swap)(a, mid, lo);
    CMP_INC; if (a[hi]  < a[lo]) FN(swap)(a, hi, lo);
    CMP_INC; if (a[hi]  < a[mid]) FN(swap)(a, hi, mid);
    /* agora a[lo] <= a[mid] <= a[hi]; a mediana vai para a posição do pivô */
    FN(swap)(a, mid, hi);
}

/* (a) Tradicional: pivô = elemento central do subvetor. */
static void FN(qs_trad)(int *a, int lo, int hi)
{
    ENTER;
    if (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        FN(swap)(a, mid, hi);
        int p = FN(partition)(a, lo, hi);
        FN(qs_trad)(a, lo, p - 1);
        FN(qs_trad)(a, p + 1, hi);
    }
    LEAVE;
}

/* (b) Híbrido: mesma política de pivô de (a); subvetores com < M elementos
 *     são ordenados por Insertion Sort. */
static void FN(qs_hyb)(int *a, int lo, int hi, int M)
{
    ENTER;
    if (hi - lo + 1 < M) {
        FN(insertion)(a, lo, hi);
    } else if (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        FN(swap)(a, mid, hi);
        int p = FN(partition)(a, lo, hi);
        FN(qs_hyb)(a, lo, p - 1, M);
        FN(qs_hyb)(a, p + 1, hi, M);
    }
    LEAVE;
}

/* (c) Híbrido + mediana de três (primeiro, central e último). */
static void FN(qs_med3)(int *a, int lo, int hi, int M)
{
    ENTER;
    if (hi - lo + 1 < M) {
        FN(insertion)(a, lo, hi);
    } else if (lo < hi) {
        FN(median3)(a, lo, hi);
        int p = FN(partition)(a, lo, hi);
        FN(qs_med3)(a, lo, p - 1, M);
        FN(qs_med3)(a, p + 1, hi, M);
    }
    LEAVE;
}

#undef FN
