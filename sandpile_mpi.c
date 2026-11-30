/*
 * Pilha de areia (sandpile abeliano) -- versao MPI no modelo de fases paralelas.
 *
 * Grade N x N; cada celula guarda de 0 a 7 graos. Uma celula com 4 ou mais
 * graos e' instavel: ela tomba, perde 4 graos e entrega 1 a cada um dos 4
 * vizinhos. Graos que saem pela borda da grade sao perdidos. Todas as celulas
 * instaveis tombam ao mesmo tempo (atualizacao sincrona), e o processo se
 * repete ate' nao existir nenhuma celula instavel.
 *
 * A grade e' dividida em P faixas horizontais, uma por processo. Cada
 * iteracao tem tres fases:
 *   1. computacao local: o processo atualiza a sua faixa e conta as celulas
 *      que ficaram instaveis;
 *   2. verificacao da parada: um MPI_Allreduce soma as contagens; se a soma
 *      for zero, todos param juntos;
 *   3. troca de dados: cada processo envia a primeira e a ultima linha da sua
 *      faixa aos vizinhos de cima e de baixo (linhas fantasma).
 *
 * Uso: mpirun -np P ./sandpile_mpi [N] [pmil] [semente]
 */
#include <mpi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define IDX(i, j) ((size_t)(i) * (size_t)(n + 2) + (size_t)(j))

enum { COMP, VERIF, TROCA, NFASES };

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
 * Fase 1. Uma iteracao sobre as linhas 1..linhas: le 'a', escreve 'b' e
 * devolve quantas celulas ficaram instaveis em 'b'. As linhas 0 e linhas+1
 * (fantasmas) e as colunas 0 e n+1 (sempre zero) so' sao lidas.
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

/*
 * Fase 3. Envia as linhas de borda da faixa e recebe as linhas fantasma.
 * Nas pontas da grade o vizinho e' MPI_PROC_NULL: nada e' enviado e a linha
 * fantasma continua zerada.
 */
static void troca_bordas(uint8_t *g, int linhas, int n, int cima, int baixo)
{
    int larg = n + 2;
    MPI_Sendrecv(g + IDX(1, 0), larg, MPI_UINT8_T, cima, 0,
                 g + IDX(linhas + 1, 0), larg, MPI_UINT8_T, baixo, 0,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    MPI_Sendrecv(g + IDX(linhas, 0), larg, MPI_UINT8_T, baixo, 1,
                 g + IDX(0, 0), larg, MPI_UINT8_T, cima, 1,
                 MPI_COMM_WORLD, MPI_STATUS_IGNORE);
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    int rank, nproc;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &nproc);

    int n = argc > 1 ? atoi(argv[1]) : 2048;
    unsigned pmil = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 10) : 150u;
    uint32_t semente = argc > 3 ? (uint32_t)strtoul(argv[3], NULL, 10) : 1u;
    if (n < nproc || pmil > 1000u) {
        if (rank == 0)
            fprintf(stderr, "uso: %s [N >= P] [pmil 0..1000] [semente]\n", argv[0]);
        MPI_Finalize();
        return 1;
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double t0 = MPI_Wtime();

    /* Divisao em faixas: as primeiras (n % P) faixas ficam com uma linha a mais. */
    int larg = n + 2;
    int *conta = malloc((size_t)nproc * sizeof *conta);
    int *desloc = malloc((size_t)nproc * sizeof *desloc);
    for (int p = 0, linha = 1; p < nproc; p++) {
        int l = n / nproc + (p < n % nproc);
        conta[p] = l * larg;
        desloc[p] = linha * larg;
        linha += l;
    }
    int linhas = conta[rank] / larg;
    int cima = rank > 0 ? rank - 1 : MPI_PROC_NULL;
    int baixo = rank < nproc - 1 ? rank + 1 : MPI_PROC_NULL;

    /* Parte sequencial: o processo 0 gera a grade inteira e a distribui. */
    uint8_t *grade = NULL;
    if (rank == 0) {
        grade = calloc((size_t)larg * (size_t)larg, 1);
        if (!grade)
            MPI_Abort(MPI_COMM_WORLD, 1);
        inicializa(grade, n, pmil, semente);
    }
    uint8_t *a = calloc((size_t)(linhas + 2) * (size_t)larg, 1);
    uint8_t *b = calloc((size_t)(linhas + 2) * (size_t)larg, 1);
    if (!a || !b)
        MPI_Abort(MPI_COMM_WORLD, 1);
    MPI_Scatterv(grade, conta, desloc, MPI_UINT8_T, a + IDX(1, 0), conta[rank],
                 MPI_UINT8_T, 0, MPI_COMM_WORLD);
    free(grade);

    MPI_Barrier(MPI_COMM_WORLD);
    double t1 = MPI_Wtime();

    /* Parte paralela: fases repetidas ate' a estabilidade. */
    double fase[NFASES] = {0.0, 0.0, 0.0};
    long iteracoes = 0;
    long long tombos = 0;
    double t = MPI_Wtime(), tn;

    troca_bordas(a, linhas, n, cima, baixo); /* linhas fantasma iniciais */
    tn = MPI_Wtime();
    fase[TROCA] += tn - t;
    t = tn;

    for (;;) {
        /* Fase 1: computacao local. */
        long instaveis = itera(a, b, linhas, n);
        uint8_t *tmp = a;
        a = b;
        b = tmp;
        iteracoes++;
        tn = MPI_Wtime();
        fase[COMP] += tn - t;
        t = tn;

        /* Fase 2: verificacao da parada, decidida por todos juntos. */
        long instaveis_global;
        MPI_Allreduce(&instaveis, &instaveis_global, 1, MPI_LONG, MPI_SUM, MPI_COMM_WORLD);
        tombos += instaveis_global;
        tn = MPI_Wtime();
        fase[VERIF] += tn - t;
        t = tn;
        if (instaveis_global == 0)
            break;

        /* Fase 3: troca das linhas de borda com os vizinhos. */
        troca_bordas(a, linhas, n, cima, baixo);
        tn = MPI_Wtime();
        fase[TROCA] += tn - t;
        t = tn;
    }

    /* Resumo do resultado: total de graos que restaram na grade. */
    long long graos_local = 0, graos = 0;
    for (int i = 1; i <= linhas; i++)
        for (int j = 1; j <= n; j++)
            graos_local += a[IDX(i, j)];
    MPI_Reduce(&graos_local, &graos, 1, MPI_LONG_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    double t2 = MPI_Wtime();

    /* Tempo de cada fase: soma, minimo e maximo entre os processos. */
    double soma[NFASES], minimo[NFASES], maximo[NFASES];
    MPI_Reduce(fase, soma, NFASES, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Reduce(fase, minimo, NFASES, MPI_DOUBLE, MPI_MIN, 0, MPI_COMM_WORLD);
    MPI_Reduce(fase, maximo, NFASES, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        static const char *nome[NFASES] = {"comp", "verif", "troca"};
        double t_seq = t1 - t0, t_par = t2 - t1, t_total = t2 - t0;
        printf("versao=mpi N=%d pmil=%u semente=%u P=%d\n", n, pmil, semente, nproc);
        printf("iteracoes=%ld graos=%lld tombos=%lld\n", iteracoes, graos, tombos);
        printf("tempo_total=%.6f tempo_seq=%.6f tempo_par=%.6f\n", t_total, t_seq, t_par);
        for (int f = 0; f < NFASES; f++)
            printf("fase_%s_media=%.6f fase_%s_min=%.6f fase_%s_max=%.6f\n", nome[f],
                   soma[f] / nproc, nome[f], minimo[f], nome[f], maximo[f]);
    }

    free(a);
    free(b);
    free(conta);
    free(desloc);
    MPI_Finalize();
    return 0;
}
