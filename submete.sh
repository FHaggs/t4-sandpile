#!/bin/bash
# Submete todas as medicoes do T4 no Slurm.
# Nos exclusivos, o minimo que de' um processo por nucleo fisico (8 por no'):
#   P = 1, 2, 4, 8 -> 1 no';  P = 16 -> 2 nos;  P = 32 -> 4 nos;
#   P = 64 -> 4 nos com hyper-threading (16 processos por no').
#
# Uso: ./submete.sh            (N=2048, PMIL=150, SEED=1, REPS=3)
#      N=4096 REPS=5 ./submete.sh
set -eu
export N=${N:-2048} PMIL=${PMIL:-150} SEED=${SEED:-1} REPS=${REPS:-3}

make all
mkdir -p resultados

# Versao sequencial (referencia do speed-up e da fracao sequencial).
sbatch --export=ALL --nodes=1 --ntasks=1 --job-name=sand-seq \
       --output=resultados/seq-%j.out job.sbatch 0

#         P  nos  processos por no'
for cfg in "1 1 1" "2 1 2" "4 1 4" "8 1 8" "16 2 8" "32 4 8" "64 4 16"; do
    set -- $cfg
    p=$1 nos=$2 ppn=$3
    flags=""
    # Com 64 processos cada nucleo fisico recebe 2 (um por thread de hardware).
    # Flags do Open MPI; com outro MPI, ajuste aqui.
    [ "$p" -eq 64 ] && flags="--use-hwthread-cpus --bind-to hwthread"
    MPIRUN_FLAGS="$flags" sbatch --export=ALL --nodes="$nos" --ntasks="$p" \
        --ntasks-per-node="$ppn" --job-name="sand-$p" \
        --output="resultados/mpi-p$p-%j.out" job.sbatch "$p"
done
