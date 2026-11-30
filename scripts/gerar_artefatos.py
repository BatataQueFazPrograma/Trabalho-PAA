#!/usr/bin/env python3
"""Gera figuras (PDF), tabelas (LaTeX) e macros numéricas para o artigo
a partir de results/experimento.csv e results/calibracao.csv.

uso:  python3 scripts/gerar_artefatos.py [pasta_results] [pasta_artigo]
      (padrão: results  artigo)
Requer: matplotlib.
"""
import csv
import math
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

RES = sys.argv[1] if len(sys.argv) > 1 else "results"
ART = sys.argv[2] if len(sys.argv) > 2 else "artigo"
FIG = os.path.join(ART, "figuras")
TAB = os.path.join(ART, "tabelas")
os.makedirs(FIG, exist_ok=True)
os.makedirs(TAB, exist_ok=True)

ALGS = ["tradicional", "hibrido", "hibrido_med3"]
ROTULO = {"tradicional": "(a) Tradicional", "hibrido": "(b) Híbrido",
          "hibrido_med3": "(c) Híbrido + mediana de 3"}
ROT_CURTO = {"tradicional": "(a)", "hibrido": "(b)", "hibrido_med3": "(c)"}
# paleta categórica validada (ordem fixa) + codificação secundária
COR = {"tradicional": "#2a78d6", "hibrido": "#eb6834", "hibrido_med3": "#1baf7a"}
MARC = {"tradicional": "o", "hibrido": "s", "hibrido_med3": "^"}
LINHA = {"tradicional": "-", "hibrido": "--", "hibrido_med3": ":"}
PERFIS = ["aleatorio", "ordenado", "inverso", "repetidos", "pior_caso"]
NOME_PERFIL = {"aleatorio": "Aleatório", "ordenado": "Ordenado", "inverso": "Inverso",
               "repetidos": "Repetidos", "pior_caso": "Pior caso de (a)"}
TXT2 = "#52514e"

plt.rcParams.update({
    "font.family": "serif", "font.size": 9, "axes.titlesize": 9,
    "axes.edgecolor": TXT2, "axes.labelcolor": "#0b0b0b",
    "xtick.color": TXT2, "ytick.color": TXT2,
    "axes.grid": True, "grid.color": "#e4e3df", "grid.linewidth": 0.6,
    "axes.spines.top": False, "axes.spines.right": False,
    "lines.linewidth": 1.6, "lines.markersize": 5, "legend.frameon": False,
    "pdf.fonttype": 42,
})


def ler(caminho):
    with open(caminho, newline="") as f:
        return list(csv.DictReader(f))


exp = ler(os.path.join(RES, "experimento.csv"))
cal = ler(os.path.join(RES, "calibracao.csv"))
for r in exp + cal:
    for k in ("n", "M", "reps", "profundidade_max"):
        r[k] = int(r[k])
    for k in ("tempo_medio_ms", "tempo_dp_ms", "tempo_min_ms", "comparacoes",
              "trocas", "movimentacoes"):
        r[k] = float(r[k])

E = {(r["alg"], r["perfil"], r["n"]): r for r in exp}
TAMS = sorted({r["n"] for r in exp})
M_ADOT = max(r["M"] for r in exp)
REPS = exp[0]["reps"]
NMAX = max(TAMS)


def fmt(x, casas=3):
    s = f"{x:,.{casas}f}"
    return s.replace(",", "X").replace(".", ",").replace("X", ".")


def fint(x):
    return fmt(x, 0)


# ---------------------------------------------------------------- figuras
# 1) calibração: tempo relativo médio x M
cal_alg = defaultdict(lambda: defaultdict(list))
for alg in ("hibrido", "hibrido_med3"):
    for n in sorted({r["n"] for r in cal}):
        rr = [r for r in cal if r["alg"] == alg and r["n"] == n and r["status"] == "OK"]
        b = min(r["tempo_medio_ms"] for r in rr)
        for r in rr:
            cal_alg[alg][r["M"]].append(r["tempo_medio_ms"] / b)
fig, ax = plt.subplots(figsize=(5.0, 2.5))
for alg in ("hibrido", "hibrido_med3"):
    Ms = sorted(cal_alg[alg])
    ys = [sum(cal_alg[alg][m]) / len(cal_alg[alg][m]) for m in Ms]
    ax.plot(Ms, ys, LINHA[alg], marker=MARC[alg], color=COR[alg], label=ROTULO[alg])
ax.axvline(M_ADOT, color=TXT2, lw=0.8, ls="-.")
ax.text(M_ADOT + 1.5, 1.0 + (ax.get_ylim()[1] - 1.0) * 0.45, f"M adotado = {M_ADOT}", color=TXT2, fontsize=8)
ax.set_xlabel("Limiar M")
ax.set_ylabel("Tempo relativo\n(1,00 = melhor M)")
ax.legend(loc="upper right", bbox_to_anchor=(1.0, 1.0))
fig.tight_layout()
fig.savefig(os.path.join(FIG, "calibracao.pdf"))
plt.close(fig)

# 2) tempo x n por perfil (pequenos múltiplos, escala log-log)
fig, axs = plt.subplots(2, 3, figsize=(6.4, 4.0))
for ax, p in zip(axs.flat, PERFIS):
    for alg in ALGS:
        ys = [E[(alg, p, n)]["tempo_medio_ms"] for n in TAMS]
        ax.plot(TAMS, ys, LINHA[alg], marker=MARC[alg], color=COR[alg], label=ROTULO[alg])
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_title(NOME_PERFIL[p])
    ax.set_xticks(TAMS)
    ax.set_xticklabels([f"{n // 1000}k" if n != 5000 else "" for n in TAMS])
    ax.minorticks_off()
for ax in axs[:, 0]:
    ax.set_ylabel("Tempo médio (ms)")
for ax in axs[1, :]:
    ax.set_xlabel("n")
leg = axs.flat[5]
leg.axis("off")
h, l = axs.flat[0].get_legend_handles_labels()
leg.legend(h, l, loc="center", fontsize=9)
fig.tight_layout()
fig.savefig(os.path.join(FIG, "tempos.pdf"))
plt.close(fig)

# 3) comparações por perfil para n = NMAX (barras, escala log)
fig, ax = plt.subplots(figsize=(6.0, 2.5))
w = 0.26
for i, alg in enumerate(ALGS):
    xs = [j + (i - 1) * w for j in range(len(PERFIS))]
    ys = [E[(alg, p, NMAX)]["comparacoes"] for p in PERFIS]
    ax.bar(xs, ys, width=w - 0.03, color=COR[alg], label=ROTULO[alg],
           hatch=["", "///", ".."][i], edgecolor="white", linewidth=0.5)
ref = NMAX * math.log2(NMAX)
ax.axhline(ref, color=TXT2, lw=0.8, ls="-.", label=r"referência $n\log_2 n$")
ax.set_yscale("log")
ax.set_xticks(range(len(PERFIS)))
ax.set_xticklabels([NOME_PERFIL[p] for p in PERFIS])
ax.set_ylabel(f"Comparações (n = {fint(NMAX)})")
ax.grid(axis="x", visible=False)
ax.legend(loc="upper left", ncol=2, fontsize=8)
ax.set_ylim(top=ax.get_ylim()[1] * 8)
fig.tight_layout()
fig.savefig(os.path.join(FIG, "comparacoes.pdf"))
plt.close(fig)

# ---------------------------------------------------------------- tabelas
# tempos (média ± dp) para todos os perfis e tamanhos
L = [r"\begin{tabular}{llrrr}", r"\hline",
     r"\textbf{Perfil} & \textbf{n} & \textbf{(a) Tradicional} & \textbf{(b) Híbrido} & \textbf{(c) Híb.+med3} \\",
     r"\hline"]
for p in PERFIS:
    for k, n in enumerate(TAMS):
        cel = []
        vals = [E[(a, p, n)]["tempo_medio_ms"] for a in ALGS]
        melhor = min(vals)
        for a in ALGS:
            r = E[(a, p, n)]
            if r["status"] != "OK":
                cel.append(r["status"].replace("_", r"\_"))
                continue
            t = r["tempo_medio_ms"]
            casas = 4 if t < 1 else (3 if t < 100 else 1)
            s = f"{fmt(t, casas)} $\\pm$ {fmt(r['tempo_dp_ms'], casas)}"
            cel.append(r"\textbf{" + s + "}" if t == melhor else s)
        nome = NOME_PERFIL[p] if k == 0 else ""
        L.append(f"{nome} & {fint(n)} & " + " & ".join(cel) + r" \\")
    L.append(r"\hline")
L.append(r"\end{tabular}")
open(os.path.join(TAB, "tempos.tex"), "w").write("\n".join(L) + "\n")

# operações para n = NMAX
L = [r"\begin{tabular}{lrrrrrr}", r"\hline",
     r" & \multicolumn{3}{c}{\textbf{Comparações}} & \multicolumn{3}{c}{\textbf{Movimentações}} \\",
     r"\textbf{Perfil} & \textbf{(a)} & \textbf{(b)} & \textbf{(c)} & \textbf{(a)} & \textbf{(b)} & \textbf{(c)} \\",
     r"\hline"]
for p in PERFIS:
    c = [fint(E[(a, p, NMAX)]["comparacoes"] / 1000) for a in ALGS]
    m = [fint(E[(a, p, NMAX)]["movimentacoes"] / 1000) for a in ALGS]
    L.append(f"{NOME_PERFIL[p]} & " + " & ".join(c + m) + r" \\")
L += [r"\hline", r"\end{tabular}"]
open(os.path.join(TAB, "operacoes.tex"), "w").write("\n".join(L) + "\n")

# profundidade máxima de recursão para n = NMAX
L = [r"\begin{tabular}{lrrr}", r"\hline",
     r"\textbf{Perfil} & \textbf{(a)} & \textbf{(b)} & \textbf{(c)} \\", r"\hline"]
for p in PERFIS:
    L.append(f"{NOME_PERFIL[p].replace(' de (a)', '')} & " + " & ".join(fint(E[(a, p, NMAX)]["profundidade_max"]) for a in ALGS) + r" \\")
L += [r"\hline", r"\end{tabular}"]
open(os.path.join(TAB, "profundidade.tex"), "w").write("\n".join(L) + "\n")

# comparações esperadas (Lomuto, pivô aleatório) x medidas na versão (a)
L = [r"\begin{tabular}{rrrr}", r"\hline",
     r"\textbf{n} & \textbf{Esperado} & \textbf{Medido} & \textbf{Dif.} \\",
     r"\hline"]
desvios = []
for n in TAMS:
    Hn = sum(1.0 / k for k in range(1, n + 1))
    esp = 2 * (n + 1) * Hn - 4 * n
    med = E[("tradicional", "aleatorio", n)]["comparacoes"]
    d = (med - esp) / esp * 100
    desvios.append(abs(d))
    sinal = "$-$" if d < 0 else ""
    L.append(f"{fint(n)} & {fint(esp)} & {fint(med)} & {sinal}{fmt(abs(d), 1)}\\% \\\\")
L += [r"\hline", r"\end{tabular}"]
open(os.path.join(TAB, "teoria.tex"), "w").write("\n".join(L) + "\n")

# ---------------------------------------------------------------- macros
def g(a, p, n=NMAX, k="tempo_medio_ms"):
    return E[(a, p, n)][k]


def red(a, b):  # redução percentual de a para b
    return (1 - b / a) * 100


Ms_cal = sorted(cal_alg["hibrido"])
rel = {m: sum(cal_alg["hibrido"][m]) / len(cal_alg["hibrido"][m]) for m in Ms_cal}
faixa = [m for m in Ms_cal if rel[m] <= min(rel.values()) * 1.03]
mac = {
    "Madot": str(M_ADOT),
    "Reps": str(REPS),
    "Nmax": fint(NMAX),
    "RepsCal": str(cal[0]["reps"]),
    "TamsCal": ", ".join(fint(n) for n in sorted({r["n"] for r in cal})),
    "CalSemIns": fmt((rel[min(Ms_cal)] - 1) * 100, 1),
    "CalFaixa": ", ".join(str(m) for m in faixa),
    "GanhoHibAleat": fmt(red(g("tradicional", "aleatorio"), g("hibrido", "aleatorio")), 1),
    "GanhoMedAleat": fmt(red(g("tradicional", "aleatorio"), g("hibrido_med3", "aleatorio")), 1),
    "GanhoHibOrd": fmt(red(g("tradicional", "ordenado"), g("hibrido", "ordenado")), 1),
    "CmpHibAleatPct": fmt((g("hibrido", "aleatorio", k="comparacoes") / g("tradicional", "aleatorio", k="comparacoes") - 1) * 100, 1),
    "TempoPiorTrad": fmt(g("tradicional", "pior_caso"), 1),
    "TempoPiorHib": fmt(g("hibrido", "pior_caso"), 1),
    "TempoPiorMed": fmt(g("hibrido_med3", "pior_caso"), 3),
    "RazaoPior": fint(g("tradicional", "pior_caso") / g("hibrido_med3", "pior_caso")),
    "CmpPiorTrad": fint(g("tradicional", "pior_caso", k="comparacoes")),
    "ProfPiorMed": fint(g("hibrido_med3", "pior_caso", k="profundidade_max")),
    "TempoInvTrad": fmt(g("tradicional", "inverso"), 3),
    "TempoInvHib": fmt(g("hibrido", "inverso"), 3),
    "TempoInvMed": fmt(g("hibrido_med3", "inverso"), 3),
    "ProfInvTrad": fint(g("tradicional", "inverso", k="profundidade_max")),
    "ProfInvMed": fint(g("hibrido_med3", "inverso", k="profundidade_max")),
    "CmpInvTrad": fint(g("tradicional", "inverso", k="comparacoes")),
    "CmpInvMed": fint(g("hibrido_med3", "inverso", k="comparacoes")),
    "TempoRepTrad": fmt(g("tradicional", "repetidos"), 1),
    "TempoRepMed": fmt(g("hibrido_med3", "repetidos"), 1),
    "CmpRep": fint(g("tradicional", "repetidos", k="comparacoes")),
    "CmpRepEsp": fint(NMAX * NMAX / 20),
    "TempoAleatTrad": fmt(g("tradicional", "aleatorio"), 2),
    "DesvioTeoria": fmt(max(desvios), 1),
    # crescimento do tempo de 10.000 para NMAX elementos
    "RazaoPiorCresc": fmt(g("tradicional", "pior_caso") / g("tradicional", "pior_caso", 10000), 1),
    "RazaoPiorQuad": fmt((NMAX / 10000) ** 2, 1),
    "RazaoAleatCresc": fmt(g("tradicional", "aleatorio") / g("tradicional", "aleatorio", 10000), 2),
    "RazaoAleatNlogn": fmt(NMAX * math.log(NMAX) / (10000 * math.log(10000)), 2),
    "CmpPiorMed": fint(g("hibrido_med3", "pior_caso", k="comparacoes")),
    "CmpOrdTrad": fint(g("tradicional", "ordenado", k="comparacoes")),
    "CmpOrdHib": fint(g("hibrido", "ordenado", k="comparacoes")),
    "CmpInvHib": fint(g("hibrido", "inverso", k="comparacoes")),
}
with open(os.path.join(TAB, "numeros.tex"), "w") as f:
    f.write("% Gerado por scripts/gerar_artefatos.py — não editar à mão\n")
    for k, v in mac.items():
        f.write(f"\\newcommand{{\\{k}}}{{{v}}}\n")
print("figuras em", FIG, "| tabelas e macros em", TAB)
for k, v in mac.items():
    print(f"  {k} = {v}")
