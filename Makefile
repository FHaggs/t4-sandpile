CC     ?= gcc
MPICC  ?= mpicc
# -march=native: compile na maquina que vai executar (no cluster, dentro do job).
CFLAGS ?= -O3 -march=native -std=c11 -Wall -Wextra
CPPFLAGS += -D_POSIX_C_SOURCE=200809L

# Parametros do teste local (make teste)
N    ?= 512
PMIL ?= 150
SEED ?= 1
MPIRUN ?= mpirun --oversubscribe

all: sandpile_seq sandpile_mpi

sandpile_seq: sandpile_seq.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $<

sandpile_mpi: sandpile_mpi.c
	$(MPICC) $(CPPFLAGS) $(CFLAGS) -o $@ $<

# Compara iteracoes/graos/tombos da versao MPI com a sequencial.
teste: all
	./teste.sh $(N) $(PMIL) $(SEED)

clean:
	rm -f sandpile_seq sandpile_mpi

.PHONY: all teste clean

# Tabela e graficos a partir de resultados/, depois o PDF do relatorio.
relatorio:
	python3 analisa.py resultados
	pdflatex -interaction=nonstopmode relatorio.tex
	pdflatex -interaction=nonstopmode relatorio.tex

.PHONY: relatorio
