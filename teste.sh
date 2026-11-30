#!/bin/bash
# Teste de equivalencia: a versao MPI precisa imprimir a mesma linha
# "iteracoes=... graos=... tombos=..." da versao sequencial, para todo P.
# Uso: ./teste.sh [N] [pmil] [semente]
set -u
N=${1:-512}
PMIL=${2:-150}
SEED=${3:-1}
MPIRUN=${MPIRUN:-mpirun --oversubscribe}

ref=$(./sandpile_seq "$N" "$PMIL" "$SEED" | grep '^iteracoes=')
echo "seq   : $ref"
falhas=0
for p in 1 2 3 4 5 8 16; do
    out=$($MPIRUN -np "$p" ./sandpile_mpi "$N" "$PMIL" "$SEED" | grep '^iteracoes=')
    if [ "$out" == "$ref" ]; then
        echo "P=$p  : ok"
    else
        echo "P=$p  : DIFERENTE -> $out"
        falhas=$((falhas + 1))
    fi
done
[ "$falhas" -eq 0 ] && echo "todas as execucoes equivalentes" || echo "$falhas falha(s)"
exit "$falhas"
