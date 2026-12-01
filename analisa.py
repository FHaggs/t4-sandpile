#!/usr/bin/env python3
"""Le as saidas do Slurm em resultados/ e gera a tabela e os graficos do relatorio.

Uso: python3 analisa.py [diretorio_de_resultados]

Saidas: tabelas.tex, figs/speedup.pdf e figs/fases.pdf (os graficos precisam
do matplotlib; sem ele, apenas a tabela e' gerada).

De cada configuracao (versao, P) e' usada a repeticao de menor tempo total.
"""
import glob
import os
import re
import sys

NOS = {1: 1, 2: 1, 4: 1, 8: 1, 16: 2, 32: 4, 64: 4}
CAMPO = re.compile(r"(\w+)=(\S+)")
# So' as linhas impressas pelos programas sao lidas (o resto e' log do job).
PREFIXOS = ("versao=", "iteracoes=", "tempo_total=", "fase_", "fracao_seq=")


def le_execucoes(diretorio):
    """Devolve uma lista de dicionarios, um por execucao encontrada."""
    execucoes = []
    for arq in sorted(glob.glob(os.path.join(diretorio, "*.out"))):
        atual = None
        for linha in open(arq, encoding="utf-8", errors="replace"):
            if linha.startswith("#"):
                continue
            if linha.startswith("versao="):
                atual = {"arquivo": arq}
                execucoes.append(atual)
            if atual is not None and linha.startswith(PREFIXOS):
                for chave, valor in CAMPO.findall(linha):
                    atual[chave] = valor
    for e in execucoes:
        for chave, valor in e.items():
            if chave not in ("arquivo", "versao"):
                e[chave] = float(valor) if "." in valor or "e" in valor else int(valor)
    # Descarta execucoes interrompidas (sem a linha de tempos).
    return [e for e in execucoes if "tempo_total" in e and "iteracoes" in e]


def confere_equivalencia(execucoes):
    """Todas as execucoes do mesmo problema devem dar o mesmo resultado."""
    resultados = {(e["N"], e["pmil"], e["semente"], e["iteracoes"], e["graos"], e["tombos"])
                  for e in execucoes}
    problemas = {r[:3] for r in resultados}
    if len(problemas) != 1:
        sys.exit(f"erro: ha' execucoes de problemas diferentes (N, pmil, semente): {problemas}")
    if len(resultados) != 1:
        for e in execucoes:
            print(e["arquivo"], e["versao"], e["P"], e["iteracoes"], e["graos"], e["tombos"])
        sys.exit("erro: as execucoes NAO sao equivalentes (iteracoes/graos/tombos diferem)")
    return resultados.pop()


def melhor_por_p(execucoes, versao):
    melhor = {}
    for e in execucoes:
        if e["versao"] == versao:
            p = e["P"]
            if p not in melhor or e["tempo_total"] < melhor[p]["tempo_total"]:
                melhor[p] = e
    return melhor


def monta_linhas(seq, mpi):
    s = seq["tempo_seq"] / seq["tempo_total"]
    linhas = []
    for p in sorted(mpi):
        e = mpi[p]
        fases = e["fase_comp_media"] + e["fase_verif_media"] + e["fase_troca_media"]
        linhas.append({
            "P": p,
            "nos": NOS.get(p, "?"),
            "tempo": e["tempo_total"],
            "speedup": seq["tempo_total"] / e["tempo_total"],
            "efic": seq["tempo_total"] / e["tempo_total"] / p,
            "amdahl": 1.0 / (s + (1.0 - s) / p),
            "comp": e["fase_comp_media"],
            "verif": e["fase_verif_media"],
            "verif_min": e["fase_verif_min"],
            "espera": e["fase_verif_media"] - e["fase_verif_min"],
            "troca": e["fase_troca_media"],
            "fases": fases,
        })
    return s, linhas


def br(valor, formato):
    """Numero com virgula decimal, para o LaTeX."""
    return format(valor, formato).replace(".", "{,}")


def escreve_tabelas(caminho, problema, seq, s, linhas):
    n, pmil, semente, iteracoes, graos, tombos = problema
    with open(caminho, "w", encoding="utf-8") as f:
        f.write("% Gerado por analisa.py -- nao edite.\n")
        f.write(f"\\newcommand{{\\ResN}}{{{n}}}\n")
        f.write(f"\\newcommand{{\\ResPmil}}{{{pmil}}}\n")
        f.write(f"\\newcommand{{\\ResIter}}{{{iteracoes}}}\n")
        f.write(f"\\newcommand{{\\ResGraos}}{{{graos}}}\n")
        f.write(f"\\newcommand{{\\ResTombos}}{{{tombos}}}\n")
        f.write(f"\\newcommand{{\\ResTseq}}{{{br(seq['tempo_total'], '.2f')}}}\n")
        f.write(f"\\newcommand{{\\ResFracSeq}}{{{br(s * 100, '.4f')}\\%}}\n")
        f.write("\\newcommand{\\TabelaDesempenho}{%\n")
        f.write("\\begin{tabular}{rrrrrr}\n\\hline\n")
        f.write("$P$ & n\\'os & tempo (s) & speed-up & efici\\^encia & Amdahl \\\\\n\\hline\n")
        for l in linhas:
            f.write(f"{l['P']} & {l['nos']} & {br(l['tempo'], '.2f')} & {br(l['speedup'], '.2f')} & "
                    f"{br(l['efic'] * 100, '.1f')}\\% & {br(l['amdahl'], '.2f')} \\\\\n")
        f.write("\\hline\n\\end{tabular}}\n")
        f.write("\\newcommand{\\TabelaFases}{%\n")
        f.write("\\begin{tabular}{rrrrrrrr}\n\\hline\n")
        f.write(" & comp. & \\multicolumn{3}{c}{verifica\\c{c}\\~ao (s)} & troca & "
                "verif. & troca \\\\\n")
        f.write("$P$ & (s) & m\\'edia & m\\'{\\i}nimo & espera & (s) & (\\%) & (\\%) \\\\\n\\hline\n")
        for l in linhas:
            f.write(f"{l['P']} & {br(l['comp'], '.2f')} & {br(l['verif'], '.3f')} & {br(l['verif_min'], '.3f')} & "
                    f"{br(l['espera'], '.3f')} & {br(l['troca'], '.3f')} & "
                    f"{br(100 * l['verif'] / l['fases'], '.1f')} & {br(100 * l['troca'] / l['fases'], '.1f')} \\\\\n")
        f.write("\\hline\n\\end{tabular}}\n")


def imprime(problema, seq, s, linhas):
    n, pmil, semente, iteracoes, graos, tombos = problema
    print(f"problema: N={n} pmil={pmil} semente={semente}")
    print(f"resultado (igual em todas as execucoes): iteracoes={iteracoes} graos={graos} tombos={tombos}")
    print(f"sequencial: {seq['tempo_total']:.3f} s, fracao sequencial s = {s:.3e}\n")
    print(f"{'P':>3} {'tempo':>9} {'speedup':>8} {'efic':>7} {'amdahl':>7} | "
          f"{'comp':>9} {'verif':>8} {'v.min':>8} {'espera':>8} {'troca':>8}")
    for l in linhas:
        print(f"{l['P']:>3} {l['tempo']:>9.3f} {l['speedup']:>8.2f} {l['efic'] * 100:>6.1f}% "
              f"{l['amdahl']:>7.2f} | {l['comp']:>9.3f} {l['verif']:>8.3f} {l['verif_min']:>8.3f} "
              f"{l['espera']:>8.3f} {l['troca']:>8.3f}")


def graficos(linhas, pasta):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("\naviso: matplotlib nao encontrado; graficos nao gerados")
        return
    os.makedirs(pasta, exist_ok=True)
    tinta, tinta2, grade = "#191919", "#666666", "#dddddd"
    azul, laranja, agua, amarelo = "#257de0", "#f47230", "#00b894", "#f2a600"
    plt.rcParams.update({"font.size": 9, "axes.edgecolor": tinta2, "axes.labelcolor": tinta2,
                         "xtick.color": tinta2, "ytick.color": tinta2, "text.color": tinta,
                         "axes.spines.top": False, "axes.spines.right": False})
    ps = [l["P"] for l in linhas]

    # Speed-up: ideal, teto de Amdahl e medido (eixos log2 para toda a serie de P).
    fig, ax = plt.subplots(figsize=(3.4, 3.0))
    ax.plot(ps, ps, color=tinta2, lw=1, ls="--", label="ideal ($S=P$)")
    ax.plot(ps, [l["amdahl"] for l in linhas], color=laranja, lw=2, ls=":", marker="s", ms=4,
            label="teto de Amdahl")
    ax.plot(ps, [l["speedup"] for l in linhas], color=azul, lw=2, marker="o", ms=5, label="medido")
    for l in linhas:
        ax.annotate(f"{l['speedup']:.1f}".replace(".", ","), (l["P"], l["speedup"]), textcoords="offset points",
                    xytext=(5, -10), fontsize=7, color=tinta)
    ax.set_xscale("log", base=2)
    ax.set_yscale("log", base=2)
    ax.set_xticks(ps, [str(p) for p in ps])
    menor = min(l["speedup"] for l in linhas)
    marcas = [0.125, 0.25, 0.5] + ps
    marcas = [m for m in marcas if m >= min(1, menor) / 2]
    ax.set_yticks(marcas, [f"{m:g}" for m in marcas])
    ax.set_xlabel("processos ($P$)")
    ax.set_ylabel("speed-up")
    ax.grid(True, color=grade, lw=0.5)
    ax.legend(frameon=False, fontsize=8)
    fig.tight_layout()
    fig.savefig(os.path.join(pasta, "speedup.pdf"))

    # Divisao do tempo por fase (media entre os processos), em % do tempo das fases.
    fig, ax = plt.subplots(figsize=(3.4, 3.6))
    partes = [("computação local", "comp", azul, None),
              ("verificação: comunicação (mín.)", "verif_min", laranja, None),
              ("verificação: espera (média − mín.)", "espera", agua, "////"),
              ("troca com os vizinhos", "troca", amarelo, None)]
    x = range(len(linhas))
    base = [0.0] * len(linhas)
    for nome, chave, cor, hachura in partes:
        alt = [100 * l[chave] / l["fases"] for l in linhas]
        ax.bar(x, alt, bottom=base, width=0.7, color=cor, edgecolor="white", linewidth=1,
               hatch=hachura, label=nome)
        base = [b + a for b, a in zip(base, alt)]
    ax.set_xticks(list(x), [str(p) for p in ps])
    ax.set_ylim(0, 100)
    ax.set_xlabel("processos ($P$)")
    ax.set_ylabel("% do tempo das fases")
    ax.grid(True, axis="y", color=grade, lw=0.5)
    ax.set_axisbelow(True)
    ax.legend(frameon=False, fontsize=7, loc="upper center", bbox_to_anchor=(0.5, -0.22), ncol=1)
    fig.tight_layout()
    fig.savefig(os.path.join(pasta, "fases.pdf"))
    print(f"\ngraficos em {pasta}/speedup.pdf e {pasta}/fases.pdf")


def main():
    diretorio = sys.argv[1] if len(sys.argv) > 1 else "resultados"
    execucoes = le_execucoes(diretorio)
    if not execucoes:
        sys.exit(f"erro: nenhuma execucao encontrada em {diretorio}/*.out")
    problema = confere_equivalencia(execucoes)
    seq = melhor_por_p(execucoes, "seq").get(1)
    mpi = melhor_por_p(execucoes, "mpi")
    if seq is None or not mpi:
        sys.exit("erro: faltam execucoes da versao sequencial ou da versao MPI")
    s, linhas = monta_linhas(seq, mpi)
    imprime(problema, seq, s, linhas)
    escreve_tabelas("tabelas.tex", problema, seq, s, linhas)
    print("\ntabela em tabelas.tex")
    graficos(linhas, "figs")


if __name__ == "__main__":
    main()
