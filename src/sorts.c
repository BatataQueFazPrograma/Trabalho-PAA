#include <string.h>
#include "sorts.h"

#define CAT2(a, b) a##b
#define CAT(a, b)  CAT2(a, b)

static Stats    *g_st;     /* contadores da execução instrumentada atual */
static long long g_depth;  /* profundidade corrente de recursão          */

/* ---------- Instância 1: sem instrumentação (tempo) ---------- */
#define SUFFIX     _t
#define CMP_INC    ((void)0)
#define SWP_INC    ((void)0)
#define MOV_ADD(k) ((void)0)
#define ENTER      ((void)0)
#define LEAVE      ((void)0)
#include "sorts_impl.h"
#undef SUFFIX
#undef CMP_INC
#undef SWP_INC
#undef MOV_ADD
#undef ENTER
#undef LEAVE

/* ---------- Instância 2: com contadores ---------- */
#define SUFFIX     _c
#define CMP_INC    (g_st->cmp++)
#define SWP_INC    (g_st->swaps++)
#define MOV_ADD(k) (g_st->moves += (k))
#define ENTER      do { if (++g_depth > g_st->depth) g_st->depth = g_depth; } while (0)
#define LEAVE      (g_depth--)
#include "sorts_impl.h"
#undef SUFFIX
#undef CMP_INC
#undef SWP_INC
#undef MOV_ADD
#undef ENTER
#undef LEAVE

const char *alg_name(Alg a)
{
    switch (a) {
    case ALG_TRAD: return "tradicional";
    case ALG_HYB:  return "hibrido";
    case ALG_MED3: return "hibrido_med3";
    default:       return "?";
    }
}

void sort_run(Alg alg, int *a, int n, int M, Stats *st)
{
    if (st) {
        memset(st, 0, sizeof *st);
        g_st = st;
        g_depth = 0;
        if (n <= 0) return;
        switch (alg) {
        case ALG_TRAD: qs_trad_c(a, 0, n - 1);    break;
        case ALG_HYB:  qs_hyb_c(a, 0, n - 1, M);  break;
        case ALG_MED3: qs_med3_c(a, 0, n - 1, M); break;
        default: break;
        }
    } else {
        if (n <= 0) return;
        switch (alg) {
        case ALG_TRAD: qs_trad_t(a, 0, n - 1);    break;
        case ALG_HYB:  qs_hyb_t(a, 0, n - 1, M);  break;
        case ALG_MED3: qs_med3_t(a, 0, n - 1, M); break;
        default: break;
        }
    }
}
