/* qsbench — experimentos com três versões do Quicksort.
 *
 * Modos:
 *   qsbench validate                         testes automáticos de corretude
 *   qsbench calibrate [opções]               busca do limiar M (entradas de calibração)
 *   qsbench bench     [opções]               experimento principal (gera CSV)
 *   qsbench file <arquivo> [opções]          ordena uma massa fornecida (ex.: pelo professor)
 *   qsbench gen <perfil> <n> <arquivo> [--seed S]   exporta uma massa de teste
 *
 * Opções: --M m  --reps r  --sizes a,b,c  --profiles p1,p2  --Ms a,b,c
 *         --seed s  --out arquivo.csv  --timeout segundos
 */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#ifdef _WIN32
#include <windows.h>
#define strtok_r strtok_s
#else
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#endif

#include "sorts.h"
#include "gen.h"

#define MAXLIST 32
#define BENCH_SEED_DEFAULT 20261122ULL
#define CALIB_SEED_DEFAULT 777000111ULL   /* semente DIFERENTE da usada no bench */

/* ------------------------------------------------------------------ */
/* Utilidades                                                          */
/* ------------------------------------------------------------------ */

static double now_sec(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
#endif
}

static int cmp_int(const void *x, const void *y)
{
    int a = *(const int *)x, b = *(const int *)y;
    return (a > b) - (a < b);
}

static int is_sorted(const int *a, int n)
{
    for (int i = 1; i < n; i++) if (a[i - 1] > a[i]) return 0;
    return 1;
}

/* Validação forte: ordenado E mesma multiconjunto que a entrada
 * (compara com a referência produzida pelo qsort da biblioteca). */
static int matches_ref(const int *a, const int *ref, int n)
{
    return is_sorted(a, n) && memcmp(a, ref, (size_t)n * sizeof(int)) == 0;
}

static void *xmalloc(size_t sz)
{
    void *p = malloc(sz ? sz : 1);
    if (!p) { fprintf(stderr, "erro: memoria insuficiente\n"); exit(2); }
    return p;
}

static int parse_list(const char *s, int *out, int max)
{
    int k = 0;
    char *buf = xmalloc(strlen(s) + 1), *tok, *save = NULL;
    strcpy(buf, s);
    for (tok = strtok_r(buf, ",", &save); tok && k < max; tok = strtok_r(NULL, ",", &save))
        out[k++] = atoi(tok);
    free(buf);
    return k;
}

static int parse_profiles(const char *s, int *out, int max)
{
    int k = 0;
    char *buf = xmalloc(strlen(s) + 1), *tok, *save = NULL;
    strcpy(buf, s);
    for (tok = strtok_r(buf, ",", &save); tok && k < max; tok = strtok_r(NULL, ",", &save)) {
        int p = profile_from_name(tok);
        if (p < 0) { fprintf(stderr, "perfil invalido: %s\n", tok); exit(1); }
        out[k++] = p;
    }
    free(buf);
    return k;
}

/* ------------------------------------------------------------------ */
/* Execução de uma combinação (algoritmo, entrada)                     */
/* ------------------------------------------------------------------ */

typedef struct {
    double t_mean, t_sd, t_min, t_max;   /* em milissegundos */
    double cmp, swaps, moves;            /* médias entre as repetições */
    long long depth;                     /* máximo entre as repetições */
    int valid;                           /* 1 se todas as saídas conferem */
} Result;

/* Para cada repetição r:
 *   1) copia inputs[r] para o vetor de trabalho  (fora da medição)
 *   2) mede apenas sort_run (versão sem contadores)
 *   3) valida a saída                              (fora da medição)
 *   4) repete em outra cópia com a versão instrumentada para contar operações. */
static Result run_combo(Alg alg, int **inputs, int **refs, int reps, int n, int M)
{
    Result R; memset(&R, 0, sizeof R);
    int *w = xmalloc((size_t)n * sizeof(int));
    double *t = xmalloc((size_t)reps * sizeof(double));
    R.valid = 1;

    for (int r = 0; r < reps; r++) {
        memcpy(w, inputs[r], (size_t)n * sizeof(int));
        double t0 = now_sec();
        sort_run(alg, w, n, M, NULL);
        double t1 = now_sec();
        t[r] = (t1 - t0) * 1e3;
        if (!matches_ref(w, refs[r], n)) R.valid = 0;

        Stats st;
        memcpy(w, inputs[r], (size_t)n * sizeof(int));
        sort_run(alg, w, n, M, &st);
        if (!matches_ref(w, refs[r], n)) R.valid = 0;
        R.cmp += (double)st.cmp; R.swaps += (double)st.swaps; R.moves += (double)st.moves;
        if (st.depth > R.depth) R.depth = st.depth;
    }
    double s = 0, mn = 1e300, mx = 0;
    for (int r = 0; r < reps; r++) { s += t[r]; if (t[r] < mn) mn = t[r]; if (t[r] > mx) mx = t[r]; }
    R.t_mean = s / reps;
    double v = 0;
    for (int r = 0; r < reps; r++) v += (t[r] - R.t_mean) * (t[r] - R.t_mean);
    R.t_sd = reps > 1 ? sqrt(v / (reps - 1)) : 0.0;
    R.t_min = mn; R.t_max = mx;
    R.cmp /= reps; R.swaps /= reps; R.moves /= reps;
    free(w); free(t);
    return R;
}

/* Em sistemas POSIX, cada combinação roda num processo filho. Se o filho
 * morrer (estouro de pilha -> SIGSEGV) ou passar do tempo limite (SIGALRM),
 * o pai registra a falha e o experimento continua. No Windows roda direto. */
static Result run_combo_safe(Alg alg, int **inputs, int **refs, int reps, int n, int M,
                             int timeout_s, char *status, size_t status_sz)
{
#ifdef _WIN32
    (void)timeout_s;
    Result R = run_combo(alg, inputs, refs, reps, n, M);
    snprintf(status, status_sz, "%s", R.valid ? "OK" : "SAIDA_INCORRETA");
    return R;
#else
    Result R; memset(&R, 0, sizeof R);
    int fd[2];
    fflush(stdout); fflush(stderr);
    if (pipe(fd) != 0) { snprintf(status, status_sz, "ERRO_PIPE"); return R; }
    pid_t pid = fork();
    if (pid < 0) { snprintf(status, status_sz, "ERRO_FORK"); return R; }
    if (pid == 0) {
        close(fd[0]);
        if (timeout_s > 0) alarm((unsigned)timeout_s);
        Result c = run_combo(alg, inputs, refs, reps, n, M);
        ssize_t wr = write(fd[1], &c, sizeof c);
        (void)wr;
        close(fd[1]);
        _exit(0);
    }
    close(fd[1]);
    ssize_t got = 0, k;
    char *dst = (char *)&R;
    while (got < (ssize_t)sizeof R && (k = read(fd[0], dst + got, sizeof R - got)) > 0) got += k;
    close(fd[0]);
    int wst = 0;
    waitpid(pid, &wst, 0);
    if (WIFSIGNALED(wst)) {
        int sig = WTERMSIG(wst);
        memset(&R, 0, sizeof R);
        if (sig == SIGALRM)      snprintf(status, status_sz, "TEMPO_EXCEDIDO(>%ds)", timeout_s);
        else if (sig == SIGSEGV) snprintf(status, status_sz, "SIGSEGV(estouro_de_pilha)");
        else                     snprintf(status, status_sz, "SINAL_%d", sig);
    } else if (got != (ssize_t)sizeof R) {
        snprintf(status, status_sz, "FALHA_COMUNICACAO");
    } else {
        snprintf(status, status_sz, "%s", R.valid ? "OK" : "SAIDA_INCORRETA");
    }
    return R;
#endif
}

/* Gera 'reps' entradas do perfil p com tamanho n (+ referências ordenadas). */
static void make_inputs(Profile p, int n, int reps, uint64_t seed, int ***in, int ***ref)
{
    *in  = xmalloc((size_t)reps * sizeof(int *));
    *ref = xmalloc((size_t)reps * sizeof(int *));
    for (int r = 0; r < reps; r++) {
        (*in)[r]  = xmalloc((size_t)n * sizeof(int));
        (*ref)[r] = xmalloc((size_t)n * sizeof(int));
        generate(p, (*in)[r], n, mix_seed(seed, p, n, r));
        memcpy((*ref)[r], (*in)[r], (size_t)n * sizeof(int));
        qsort((*ref)[r], (size_t)n, sizeof(int), cmp_int);
    }
}

static void free_inputs(int **in, int **ref, int reps)
{
    for (int r = 0; r < reps; r++) { free(in[r]); free(ref[r]); }
    free(in); free(ref);
}

/* ------------------------------------------------------------------ */
/* Opções de linha de comando                                          */
/* ------------------------------------------------------------------ */

typedef struct {
    int M, reps, timeout;
    int sizes[MAXLIST], nsizes;
    int profiles[MAXLIST], nprofiles;
    int Ms[MAXLIST], nMs;
    uint64_t seed; int seed_set;
    const char *out;
} Opts;

static void parse_opts(int argc, char **argv, int start, Opts *o)
{
    for (int i = start; i < argc; i++) {
        const char *a = argv[i];
        const char *v = (i + 1 < argc) ? argv[i + 1] : NULL;
        if      (!strcmp(a, "--M")        && v) { o->M = atoi(v); i++; }
        else if (!strcmp(a, "--reps")     && v) { o->reps = atoi(v); i++; }
        else if (!strcmp(a, "--timeout")  && v) { o->timeout = atoi(v); i++; }
        else if (!strcmp(a, "--sizes")    && v) { o->nsizes = parse_list(v, o->sizes, MAXLIST); i++; }
        else if (!strcmp(a, "--Ms")       && v) { o->nMs = parse_list(v, o->Ms, MAXLIST); i++; }
        else if (!strcmp(a, "--profiles") && v) { o->nprofiles = parse_profiles(v, o->profiles, MAXLIST); i++; }
        else if (!strcmp(a, "--seed")     && v) { o->seed = strtoull(v, NULL, 10); o->seed_set = 1; i++; }
        else if (!strcmp(a, "--out")      && v) { o->out = v; i++; }
        else { fprintf(stderr, "opcao desconhecida ou sem valor: %s\n", a); exit(1); }
    }
}

/* ------------------------------------------------------------------ */
/* Modo validate                                                       */
/* ------------------------------------------------------------------ */

static int cmd_validate(void)
{
    const int Ms[] = {1, 2, 3, 5, 10, 20, 30, 50, 100};
    const int nM = (int)(sizeof Ms / sizeof Ms[0]);
    long tests = 0, fails = 0;
    int maxn = 600;
    int *a = xmalloc((size_t)maxn * sizeof(int));
    int *w = xmalloc((size_t)maxn * sizeof(int));
    int *ref = xmalloc((size_t)maxn * sizeof(int));

    for (int n = 0; n <= maxn; n += (n < 40 ? 1 : 37)) {
        for (int p = 0; p < P_COUNT; p++) {
            for (int s = 0; s < 3; s++) {
                generate((Profile)p, a, n, mix_seed(12345, p, n, s));
                memcpy(ref, a, (size_t)n * sizeof(int));
                qsort(ref, (size_t)n, sizeof(int), cmp_int);
                for (int alg = 0; alg < ALG_COUNT; alg++) {
                    for (int mi = 0; mi < nM; mi++) {
                        if (alg == ALG_TRAD && mi > 0) break;  /* M não se aplica */
                        for (int inst = 0; inst < 2; inst++) {   /* sem e com contadores */
                            Stats st;
                            memcpy(w, a, (size_t)n * sizeof(int));
                            sort_run((Alg)alg, w, n, Ms[mi], inst ? &st : NULL);
                            tests++;
                            if (!matches_ref(w, ref, n)) {
                                fails++;
                                if (fails <= 10)
                                    fprintf(stderr, "FALHA: %s M=%d perfil=%s n=%d\n",
                                            alg_name((Alg)alg), Ms[mi], profile_name((Profile)p), n);
                            }
                        }
                    }
                }
            }
        }
    }
    /* Verifica que a massa de pior caso realmente gera recursão de profundidade n. */
    int nw = 2000; int *pw = xmalloc((size_t)nw * sizeof(int)); Stats st;
    generate(P_WORST, pw, nw, 0);
    sort_run(ALG_TRAD, pw, nw, 0, &st);
    printf("pior_caso n=%d (tradicional): profundidade=%lld comparacoes=%lld (n(n-1)/2=%lld)\n",
           nw, st.depth, st.cmp, (long long)nw * (nw - 1) / 2);
    free(pw);

    printf("validacao: %ld testes, %ld falhas -> %s\n", tests, fails, fails ? "REPROVADO" : "OK");
    free(a); free(w); free(ref);
    return fails ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* Modo calibrate: busca de M em entradas próprias de calibração       */
/* ------------------------------------------------------------------ */

/* Na calibração os valores de M são medidos de forma INTERCALADA: em cada
 * repetição r todos os M são executados (em ordem rotacionada), de modo que
 * oscilações lentas da máquina afetem todos os M igualmente. As entradas de
 * calibração são aleatórias (sem risco de estouro de pilha), então rodam
 * no próprio processo. */
static void calib_interleaved(Alg alg, int **in, int **ref, int reps, int n,
                              const int *Ms, int nMs, Result *out)
{
    int *w = xmalloc((size_t)n * sizeof(int));
    double *t = xmalloc((size_t)reps * (size_t)nMs * sizeof(double));
    for (int mi = 0; mi < nMs; mi++) { memset(&out[mi], 0, sizeof out[mi]); out[mi].valid = 1; }

    for (int r = 0; r < reps; r++) {
        for (int k = 0; k < nMs; k++) {
            int mi = (k + r) % nMs;
            memcpy(w, in[r], (size_t)n * sizeof(int));
            double t0 = now_sec();
            sort_run(alg, w, n, Ms[mi], NULL);
            double t1 = now_sec();
            t[mi * reps + r] = (t1 - t0) * 1e3;
            if (!matches_ref(w, ref[r], n)) out[mi].valid = 0;
        }
    }
    for (int mi = 0; mi < nMs; mi++) {
        Result *R = &out[mi];
        double s = 0, mn = 1e300, v = 0;
        for (int r = 0; r < reps; r++) { double x = t[mi * reps + r]; s += x; if (x < mn) mn = x; }
        R->t_mean = s / reps;
        for (int r = 0; r < reps; r++) { double d = t[mi * reps + r] - R->t_mean; v += d * d; }
        R->t_sd = reps > 1 ? sqrt(v / (reps - 1)) : 0.0;
        R->t_min = mn;
        for (int r = 0; r < reps; r++) {
            Stats st;
            memcpy(w, in[r], (size_t)n * sizeof(int));
            sort_run(alg, w, n, Ms[mi], &st);
            if (!matches_ref(w, ref[r], n)) R->valid = 0;
            R->cmp += (double)st.cmp; R->swaps += (double)st.swaps; R->moves += (double)st.moves;
            if (st.depth > R->depth) R->depth = st.depth;
        }
        R->cmp /= reps; R->swaps /= reps; R->moves /= reps;
    }
    free(w); free(t);
}

static int cmd_calibrate(Opts *o)
{
    if (!o->nsizes)    { int d[] = {10000, 100000, 500000};       memcpy(o->sizes, d, sizeof d); o->nsizes = 3; }
    if (!o->nMs)       { int d[] = {1, 5, 10, 15, 20, 30, 50, 75, 100}; memcpy(o->Ms, d, sizeof d); o->nMs = 9; }
    if (!o->nprofiles) { o->profiles[0] = P_RANDOM; o->nprofiles = 1; }
    if (!o->reps) o->reps = 30;
    if (!o->seed_set) o->seed = CALIB_SEED_DEFAULT;
    if (!o->out) o->out = "results/calibracao.csv";

    FILE *f = fopen(o->out, "w");
    if (!f) { perror(o->out); return 1; }
    fprintf(f, "alg,M,perfil,n,reps,tempo_medio_ms,tempo_dp_ms,tempo_min_ms,comparacoes,trocas,movimentacoes,profundidade_max,status\n");

    printf("Calibracao de M (semente %llu, %d repeticoes)\n", (unsigned long long)o->seed, o->reps);
    printf("%-13s %5s %-10s %8s %12s %10s %14s %14s\n", "alg", "M", "perfil", "n", "tempo(ms)", "dp", "comparacoes", "movimentacoes");

    double score[ALG_COUNT][MAXLIST] = {{0}};
    for (int pi = 0; pi < o->nprofiles; pi++) {
        Profile p = (Profile)o->profiles[pi];
        for (int si = 0; si < o->nsizes; si++) {
            int n = o->sizes[si];
            int **in, **ref;
            make_inputs(p, n, o->reps, o->seed, &in, &ref);
            for (int alg = ALG_HYB; alg <= ALG_MED3; alg++) {
                double tm[MAXLIST], best = 1e300;
                Result RR[MAXLIST];
                calib_interleaved((Alg)alg, in, ref, o->reps, n, o->Ms, o->nMs, RR);
                for (int mi = 0; mi < o->nMs; mi++) {
                    const char *status = RR[mi].valid ? "OK" : "SAIDA_INCORRETA";
                    Result R = RR[mi];
                    tm[mi] = R.t_mean;
                    if (R.t_mean < best && R.t_mean > 0) best = R.t_mean;
                    fprintf(f, "%s,%d,%s,%d,%d,%.6f,%.6f,%.6f,%.1f,%.1f,%.1f,%lld,%s\n",
                            alg_name((Alg)alg), o->Ms[mi], profile_name(p), n, o->reps,
                            R.t_mean, R.t_sd, R.t_min, R.cmp, R.swaps, R.moves, R.depth, status);
                    fflush(f);
                    printf("%-13s %5d %-10s %8d %12.4f %10.4f %14.0f %14.0f %s\n",
                           alg_name((Alg)alg), o->Ms[mi], profile_name(p), n,
                           R.t_mean, R.t_sd, R.cmp, R.moves, status);
                }
                /* tempo relativo ao melhor M desta entrada (1.00 = melhor) */
                for (int mi = 0; mi < o->nMs; mi++) score[alg][mi] += tm[mi] / best;
            }
            free_inputs(in, ref, o->reps);
        }
    }
    fclose(f);

    int cases = o->nprofiles * o->nsizes;
    printf("\nTempo relativo medio (1.00 = melhor M em cada entrada de calibracao):\n");
    printf("%5s %12s %14s\n", "M", "hibrido", "hibrido_med3");
    int bestM[ALG_COUNT] = {0};
    double bestS[ALG_COUNT] = {1e300, 1e300, 1e300};
    for (int mi = 0; mi < o->nMs; mi++) {
        printf("%5d %12.3f %14.3f\n", o->Ms[mi], score[ALG_HYB][mi] / cases, score[ALG_MED3][mi] / cases);
        for (int alg = ALG_HYB; alg <= ALG_MED3; alg++)
            if (score[alg][mi] < bestS[alg]) { bestS[alg] = score[alg][mi]; bestM[alg] = o->Ms[mi]; }
    }
    printf("\nMelhor M -> hibrido: %d | hibrido_med3: %d\n", bestM[ALG_HYB], bestM[ALG_MED3]);
    /* Faixa de M "equivalentes": tempo relativo a até 3% do melhor. Diferenças
     * menores que isso ficaram dentro da variação entre execuções repetidas. */
    for (int alg = ALG_HYB; alg <= ALG_MED3; alg++) {
        printf("M a ate 3%% do melhor (%s):", alg_name((Alg)alg));
        for (int mi = 0; mi < o->nMs; mi++)
            if (score[alg][mi] <= bestS[alg] * 1.03) printf(" %d", o->Ms[mi]);
        printf("\n");
    }
    printf("Resultados salvos em %s\n", o->out);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Modo bench: experimento principal                                    */
/* ------------------------------------------------------------------ */

static int cmd_bench(Opts *o)
{
    if (!o->nsizes)    { int d[] = {1000, 5000, 10000, 50000}; memcpy(o->sizes, d, sizeof d); o->nsizes = 4; }
    if (!o->nprofiles) { for (int p = 0; p < P_COUNT; p++) o->profiles[p] = p; o->nprofiles = P_COUNT; }
    if (!o->reps) o->reps = 5;
    if (!o->M) o->M = 50;
    if (!o->seed_set) o->seed = BENCH_SEED_DEFAULT;
    if (!o->out) o->out = "results/experimento.csv";
    if (!o->timeout) o->timeout = 600;

    FILE *f = fopen(o->out, "w");
    if (!f) { perror(o->out); return 1; }
    fprintf(f, "alg,M,perfil,n,reps,tempo_medio_ms,tempo_dp_ms,tempo_min_ms,tempo_max_ms,comparacoes,trocas,movimentacoes,profundidade_max,status\n");

    printf("Experimento principal: M=%d, %d repeticoes, semente %llu, limite %ds por combinacao\n",
           o->M, o->reps, (unsigned long long)o->seed, o->timeout);
    printf("%-13s %-10s %8s %12s %10s %15s %15s %10s %s\n",
           "alg", "perfil", "n", "tempo(ms)", "dp", "comparacoes", "movimentacoes", "prof.", "status");

    int failures = 0;
    for (int pi = 0; pi < o->nprofiles; pi++) {
        Profile p = (Profile)o->profiles[pi];
        for (int si = 0; si < o->nsizes; si++) {
            int n = o->sizes[si];
            int **in, **ref;
            /* as três versões recebem cópias das MESMAS entradas */
            make_inputs(p, n, o->reps, o->seed, &in, &ref);
            for (int alg = 0; alg < ALG_COUNT; alg++) {
                char status[64];
                int M = (alg == ALG_TRAD) ? 0 : o->M;
                Result R = run_combo_safe((Alg)alg, in, ref, o->reps, n, M, o->timeout, status, sizeof status);
                if (strcmp(status, "OK") != 0) failures++;
                fprintf(f, "%s,%d,%s,%d,%d,%.6f,%.6f,%.6f,%.6f,%.1f,%.1f,%.1f,%lld,%s\n",
                        alg_name((Alg)alg), M, profile_name(p), n, o->reps,
                        R.t_mean, R.t_sd, R.t_min, R.t_max, R.cmp, R.swaps, R.moves, R.depth, status);
                fflush(f);
                printf("%-13s %-10s %8d %12.4f %10.4f %15.0f %15.0f %10lld %s\n",
                       alg_name((Alg)alg), profile_name(p), n, R.t_mean, R.t_sd,
                       R.cmp, R.moves, R.depth, status);
            }
            free_inputs(in, ref, o->reps);
        }
    }
    fclose(f);
    printf("\n%d combinacao(oes) com falha. Resultados salvos em %s\n", failures, o->out);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Modo file: massa de teste externa                                   */
/* ------------------------------------------------------------------ */

static int cmd_file(const char *path, Opts *o)
{
    if (!o->M) o->M = 50;
    if (!o->reps) o->reps = 5;
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return 1; }
    int cap = 1024, n = 0, x;
    int *a = xmalloc((size_t)cap * sizeof(int));
    while (fscanf(f, "%d", &x) == 1) {
        if (n == cap) { cap *= 2; a = realloc(a, (size_t)cap * sizeof(int)); if (!a) exit(2); }
        a[n++] = x;
    }
    fclose(f);
    printf("Arquivo %s: %d elementos lidos | M=%d | %d repeticoes\n", path, n, o->M, o->reps);

    int **in = xmalloc((size_t)o->reps * sizeof(int *));
    int **ref = xmalloc((size_t)o->reps * sizeof(int *));
    int *sorted = xmalloc((size_t)n * sizeof(int));
    memcpy(sorted, a, (size_t)n * sizeof(int));
    qsort(sorted, (size_t)n, sizeof(int), cmp_int);
    for (int r = 0; r < o->reps; r++) { in[r] = a; ref[r] = sorted; }  /* só leitura */

    printf("%-13s %12s %10s %15s %15s %15s %10s %s\n",
           "alg", "tempo(ms)", "dp", "comparacoes", "trocas", "movimentacoes", "prof.", "status");
    for (int alg = 0; alg < ALG_COUNT; alg++) {
        char status[64];
        int M = (alg == ALG_TRAD) ? 0 : o->M;
        Result R = run_combo_safe((Alg)alg, in, ref, o->reps, n, M, o->timeout, status, sizeof status);
        printf("%-13s %12.4f %10.4f %15.0f %15.0f %15.0f %10lld %s\n", alg_name((Alg)alg),
               R.t_mean, R.t_sd, R.cmp, R.swaps, R.moves, R.depth, status);
    }
    free(in); free(ref); free(a); free(sorted);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Modo gen: exporta massa de teste                                    */
/* ------------------------------------------------------------------ */

static int cmd_gen(const char *prof, int n, const char *path, Opts *o)
{
    int p = profile_from_name(prof);
    if (p < 0 || n < 0) { fprintf(stderr, "perfil ou tamanho invalido\n"); return 1; }
    if (!o->seed_set) o->seed = BENCH_SEED_DEFAULT;
    int *a = xmalloc((size_t)n * sizeof(int));
    generate((Profile)p, a, n, mix_seed(o->seed, p, n, 0));
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); free(a); return 1; }
    for (int i = 0; i < n; i++) fprintf(f, "%d\n", a[i]);
    fclose(f);
    free(a);
    printf("%d elementos (%s) gravados em %s\n", n, prof, path);
    return 0;
}

static void usage(void)
{
    puts("uso:\n"
         "  qsbench validate\n"
         "  qsbench calibrate [--Ms 1,5,10,20,30,50] [--sizes 10000,100000,500000] [--reps 30] [--seed S] [--out arq.csv]\n"
         "  qsbench bench     [--M 50] [--sizes 1000,5000,10000,50000] [--profiles aleatorio,...]\n"
         "                    [--reps 5] [--seed S] [--timeout 600] [--out arq.csv]\n"
         "  qsbench file <arquivo> [--M 50] [--reps 5]\n"
         "  qsbench gen <perfil> <n> <arquivo> [--seed S]\n"
         "perfis: aleatorio, ordenado, inverso, repetidos, pior_caso");
}

int main(int argc, char **argv)
{
    if (argc < 2) { usage(); return 1; }
    Opts o; memset(&o, 0, sizeof o);
    const char *cmd = argv[1];

    if (!strcmp(cmd, "validate")) return cmd_validate();
    if (!strcmp(cmd, "calibrate")) { parse_opts(argc, argv, 2, &o); return cmd_calibrate(&o); }
    if (!strcmp(cmd, "bench"))     { parse_opts(argc, argv, 2, &o); return cmd_bench(&o); }
    if (!strcmp(cmd, "file") && argc >= 3) { parse_opts(argc, argv, 3, &o); return cmd_file(argv[2], &o); }
    if (!strcmp(cmd, "gen") && argc >= 5)  { parse_opts(argc, argv, 5, &o); return cmd_gen(argv[2], atoi(argv[3]), argv[4], &o); }
    usage();
    return 1;
}
