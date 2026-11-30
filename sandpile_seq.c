/*
 * Pilha de areia (sandpile abeliano) -- versao sequencial de referencia.
 *
 * Grade N x N; cada celula guarda de 0 a 7 graos. Uma celula com 4 ou mais
 * graos e' instavel: ela tomba, perde 4 graos e entrega 1 a cada um dos 4
 * vizinhos. Graos que saem pela borda da grade sao perdidos. Todas as celulas
 * instaveis tombam ao mesmo tempo (atualizacao sincrona), e o processo se
 * repete ate' nao existir nenhuma celula instavel.
 *
 * Estado inicial: cada celula recebe 0..3 graos (estavel) e, com
 * probabilidade pmil/1000, mais 4 graos (instavel).
 *
 * Uso: ./sandpile_seq [N] [pmil] [semente]
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define IDX(i, j) ((size_t)(i) * (size_t)(n + 2) + (size_t)(j))

static double agora(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}

/* Gerador congruente linear: a sequencia depende so' da semente. */
static uint32_t lcg(uint32_t *estado)
{
    *estado = *estado * 1664525u + 1013904223u;
    return *estado >> 16;
}

/* Preenche o interior da grade: 0..3 graos, mais 4 em pmil/1000 das celulas. */
static void inicializa(uint8_t *g, int n, unsigned pmil, uint32_t semente)
{
    for (int i = 1; i <= n; i++)
        for (int j = 1; j <= n; j++) {
            uint32_t r = lcg(&semente);
            g[IDX(i, j)] = (uint8_t)((r & 3u) + ((r >> 2) % 1000u < pmil ? 4u : 0u));
        }
}

/*
 * Uma iteracao sobre as linhas 1..linhas: le 'a', escreve 'b' e devolve
 * quantas celulas ficaram instaveis em 'b'. As linhas 0 e linhas+1 e as
 * colunas 0 e n+1 sao bordas que so' sao lidas.
 */
static long itera(const uint8_t *restrict a, uint8_t *restrict b, int linhas, int n)
{
    long instaveis = 0;
    for (int i = 1; i <= linhas; i++) {
        const uint8_t *cima = a + IDX(i - 1, 0);
        const uint8_t *meio = a + IDX(i, 0);
        const uint8_t *baixo = a + IDX(i + 1, 0);
        uint8_t *novo = b + IDX(i, 0);
        unsigned inst = 0;
        for (int j = 1; j <= n; j++) {
            uint8_t v = (uint8_t)((meio[j] & 3) + (cima[j] >> 2) + (baixo[j] >> 2) +
                                  (meio[j - 1] >> 2) + (meio[j + 1] >> 2));
            novo[j] = v;
            inst += v >> 2;
        }
        instaveis += inst;
    }
    return instaveis;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 2048;
    unsigned pmil = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 10) : 150u;
    uint32_t semente = argc > 3 ? (uint32_t)strtoul(argv[3], NULL, 10) : 1u;
    if (n < 1 || pmil > 1000u) {
        fprintf(stderr, "uso: %s [N] [pmil 0..1000] [semente]\n", argv[0]);
        return 1;
    }

    double t0 = agora();

    /* Parte sequencial: alocacao e geracao da grade inicial. */
    size_t total = (size_t)(n + 2) * (size_t)(n + 2);
    uint8_t *a = calloc(total, 1);
    uint8_t *b = calloc(total, 1);
    if (!a || !b) {
        fprintf(stderr, "sem memoria\n");
        return 1;
    }
    inicializa(a, n, pmil, semente);

    double t1 = agora();

    /* Parte paralelizavel: as iteracoes ate' a estabilidade. */
    long iteracoes = 0;
    long long tombos = 0;
    long instaveis;
    do {
        instaveis = itera(a, b, n, n);
        uint8_t *t = a;
        a = b;
        b = t;
        iteracoes++;
        tombos += instaveis;
    } while (instaveis > 0);

    long long graos = 0;
    for (int i = 1; i <= n; i++)
        for (int j = 1; j <= n; j++)
            graos += a[IDX(i, j)];

    double t2 = agora();

    double t_seq = t1 - t0, t_par = t2 - t1, t_total = t2 - t0;
    printf("versao=seq N=%d pmil=%u semente=%u P=1\n", n, pmil, semente);
    printf("iteracoes=%ld graos=%lld tombos=%lld\n", iteracoes, graos, tombos);
    printf("tempo_total=%.6f tempo_seq=%.6f tempo_par=%.6f\n", t_total, t_seq, t_par);
    printf("fracao_seq=%.6e\n", t_seq / t_total);

    free(a);
    free(b);
    return 0;
}
