# T4 – Fases paralelas com MPI: pilha de areia (sandpile)

Autômato da pilha de areia abeliana em grade N×N: célula com 4 ou mais grãos
tomba e entrega 1 grão a cada vizinho; termina quando nenhuma célula está
instável. Versão MPI no modelo de fases paralelas (computação local,
verificação com `MPI_Allreduce`, troca de bordas com os vizinhos).

## Arquivos

| Arquivo | Conteúdo |
|---|---|
| `sandpile_seq.c` | versão sequencial de referência (mede a fração sequencial) |
| `sandpile_mpi.c` | versão MPI |
| `teste.sh` | compara o resultado da versão MPI com o da sequencial |
| `job.sbatch`, `submete.sh` | execução no Slurm (Atlântica/LAD) para P = 1 … 64 |
| `analisa.py` | lê `resultados/*.out`, gera `tabelas.tex` e `figs/*.pdf` |
| `relatorio.tex` | relatório |
| `resultados/` | saídas do Slurm |

## Uso

```sh
make                  # compila as duas versões
make teste            # equivalência MPI x sequencial (N=512, P = 1..16)
./sandpile_seq 2048 150 1                # N, instáveis por mil, semente
mpirun -np 4 ./sandpile_mpi 2048 150 1
```

No cluster:

```sh
./submete.sh          # um job de 4 nós: compila e roda o sequencial e P = 1, 2, 4, 8, 16, 32, 64
make relatorio        # depois que o job terminar: tabela, gráficos e PDF
```

`submete.sh` aceita `N`, `PMIL`, `SEED` e `REPS` pelo ambiente
(padrão: 2048, 150, 1 e 3 repetições; a análise usa a mais rápida).

Toda execução imprime `iteracoes=… graos=… tombos=…`; os três valores têm de
ser iguais em todas as versões e valores de P, e `analisa.py` aborta se não
forem.
