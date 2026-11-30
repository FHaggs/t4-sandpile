#!/bin/bash
# Executa a pilha de areia com P processos (P=0: versao sequencial).
# Nao submeta direto: use ./submete.sh, que define nos e tarefas para cada P.
#SBATCH --exclusive
#SBATCH --time=01:00:00

P=${1:?uso: sbatch [opcoes] job.sbatch P}
N=${N:-2048}
PMIL=${PMIL:-150}
SEED=${SEED:-1}
REPS=${REPS:-3}

cd "$SLURM_SUBMIT_DIR"
# Se o cluster usar modulos, carregue o MPI aqui, por exemplo:
# module load openmpi

echo "# job=$SLURM_JOB_ID nos=$SLURM_JOB_NODELIST tarefas=${SLURM_NTASKS:-1} P=$P"
echo "# N=$N pmil=$PMIL semente=$SEED repeticoes=$REPS"

for r in $(seq "$REPS"); do
    echo "# repeticao $r"
    if [ "$P" -eq 0 ]; then
        ./sandpile_seq "$N" "$PMIL" "$SEED"
    else
        # MPIRUN_FLAGS e' definido pelo submete.sh (ex.: HT com 64 processos).
        mpirun -np "$P" ${MPIRUN_FLAGS:-} ./sandpile_mpi "$N" "$PMIL" "$SEED"
    fi
done
