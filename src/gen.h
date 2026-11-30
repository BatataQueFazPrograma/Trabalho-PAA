#ifndef GEN_H
#define GEN_H

#include <stdint.h>

/* Perfis de entrada (massas de teste). */
typedef enum {
    P_RANDOM  = 0,  /* aleatórios uniformes em [0, 2^31)                      */
    P_SORTED  = 1,  /* já ordenados: 0, 1, ..., n-1                           */
    P_REVERSE = 2,  /* ordem inversa: n-1, ..., 1, 0                          */
    P_DUPS    = 3,  /* muitos repetidos: valores aleatórios em {0, ..., 9}    */
    P_WORST   = 4,  /* pior caso da versão tradicional (pivô central), ver gen.c */
    P_COUNT
} Profile;

const char *profile_name(Profile p);
int  profile_from_name(const char *s);           /* -1 se inválido */
void generate(Profile p, int *a, int n, uint64_t seed);
uint64_t mix_seed(uint64_t base, int profile, int n, int rep);

#endif
