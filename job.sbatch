#!/bin/bash
# Todas as medicoes do T4 em um unico job de 4 nos exclusivos do Atlantica
# (o cluster aceita no maximo 2 jobs na fila por usuario). Cada execucao e' um
# passo srun que usa o minimo de nos que de' um processo por nucleo fisico:
#   sequencial e P = 1, 2, 4, 8 -> 1 no'  (1 processo por nucleo fisico)
#   P = 16 -> 2 nos x 8;  P = 32 -> 4 nos x 8
#   P = 64 -> 4 nos x 16 (hyper-threading: 1 processo por thread de hardware)
# Os nos que o passo nao usa ficam ociosos (o job e' exclusivo).
#
# Uso: sbatch job.sbatch          (ou ./submete.sh)
#      N=4096 REPS=5 sbatch job.sbatch
#SBATCH --job-name=sandpile
#SBATCH --partition=LAD_geral
#SBATCH --nodes=4
#SBATCH --nodelist=atlantica[07-08,10-11]
#SBATCH --exclusive
#SBATCH --time=02:00:00
#SBATCH --output=resultados/%x-%j.out
#SBATCH --no-requeue

N=${N:-2048}
PMIL=${PMIL:-150}
SEED=${SEED:-1}
REPS=${REPS:-3}
PROCS=${PROCS:-"1 2 4 8 16 32 64"}

cd "$SLURM_SUBMIT_DIR" || exit 1

# O shell do sbatch nao passa pelo /etc/profile do LAD: poe o OpenMPI no PATH.
MPI_HOME=/LADAPPs/OpenMPI/openmpi-4.1.1
export PATH="$MPI_HOME/bin:$PATH"
export LD_LIBRARY_PATH="$MPI_HOME/lib:$MPI_HOME/lib/openmpi:${LD_LIBRARY_PATH:-}"

PRIMEIRO=$(scontrol show hostnames "$SLURM_JOB_NODELIST" | head -1)

# Opcoes do srun para P processos (ver o cabecalho).
opcoes() {
    local p=$1
    if [ "$p" -le 8 ]; then
        echo "-N 1 -w $PRIMEIRO -n $p --ntasks-per-node=$p --cpu-bind=cores"
    elif [ "$p" -eq 16 ]; then
        echo "-N 2 -n 16 --ntasks-per-node=8 --cpu-bind=cores"
    elif [ "$p" -eq 32 ]; then
        echo "-N 4 -n 32 --ntasks-per-node=8 --cpu-bind=cores"
    else
        echo "-N 4 -n 64 --ntasks-per-node=16 --cpu-bind=threads"
    fi
}

# As linhas que nao sao resultado comecam com '#' (analisa.py as ignora).
{
    echo "job=$SLURM_JOB_ID nos=$SLURM_JOB_NODELIST inicio=$(date '+%F %T') git=$(git rev-parse --short HEAD 2>/dev/null)"
    echo "N=$N pmil=$PMIL semente=$SEED repeticoes=$REPS P=\"$PROCS\""
    srun -N "$SLURM_JOB_NUM_NODES" --ntasks-per-node=1 bash -c \
        'echo "[$(hostname)] $(lscpu | grep -E "Model name|^CPU\(s\)|Thread\(s\) per core|Core\(s\) per socket|Socket\(s\)" | sed "s/  */ /g" | paste -sd";")"'
    mpicc --version | head -1
    mpirun --version | head -1
    # Compila no no' de computo: -march=native tem de ser o da CPU que executa.
    make clean all 2>&1
    # Onde o Slurm prende cada processo, nos casos de 1 por nucleo e de HT.
    for p in 8 64; do
        echo "afinidade com P=$p:"
        srun $(opcoes $p) bash -c 'echo "$(hostname) tarefa $SLURM_PROCID cpus $(grep Cpus_allowed_list /proc/self/status | cut -f2)"' | sort -k1,1 -k3,3n
    done
} 2>&1 | sed 's/^/# /'

for r in $(seq "$REPS"); do
    echo "# sequencial, repeticao $r: srun -N 1 -w $PRIMEIRO -n 1 --cpu-bind=cores"
    srun -N 1 -w "$PRIMEIRO" -n 1 --cpu-bind=cores ./sandpile_seq "$N" "$PMIL" "$SEED"
done

for p in $PROCS; do
    for r in $(seq "$REPS"); do
        echo "# P=$p, repeticao $r: srun $(opcoes "$p")"
        # shellcheck disable=SC2046
        srun $(opcoes "$p") ./sandpile_mpi "$N" "$PMIL" "$SEED"
    done
done

echo "# fim=$(date '+%F %T')"
