#!/bin/bash
# Submete as medicoes do T4 no Slurm do Atlantica: um unico job de 4 nos
# (job.sbatch) que compila e executa a versao sequencial e P = 1 ... 64.
#
# Uso: ./submete.sh            (N=2048, PMIL=150, SEED=1, REPS=3)
#      N=4096 REPS=5 ./submete.sh
set -eu
export N=${N:-2048} PMIL=${PMIL:-150} SEED=${SEED:-1} REPS=${REPS:-3}
mkdir -p resultados
sbatch --export=ALL job.sbatch
