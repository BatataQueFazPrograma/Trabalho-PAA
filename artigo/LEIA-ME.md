# Artigo (modelo SBC)

## Como montar no Overleaf

1. No Overleaf, crie o projeto a partir do modelo oficial da SBC
   (galeria: "SBC Conferences Template"). Esse projeto já traz `sbc-template.sty` e `sbc.bst`.
2. Envie para o projeto: `artigo.tex`, `referencias.bib` e as pastas `figuras/` e `tabelas/`.
3. Em *Menu → Main document*, escolha `artigo.tex` e compile com pdfLaTeX.

O arquivo `previa_layout_aproximado.pdf` foi compilado com uma cópia **aproximada** do
estilo SBC, só para conferir o conteúdo. O PDF final deve vir do Overleaf com o modelo oficial.

## Depois de rodar os experimentos na máquina de vocês

```bash
make && ./qsbench validate
./qsbench calibrate
./qsbench bench --M 50 --reps 30
python3 scripts/gerar_artefatos.py      # regenera figuras/, tabelas/ e tabelas/numeros.tex
```

Envie de novo `figuras/` e `tabelas/` ao Overleaf. Tabelas, figuras e os números citados
no texto (macros em `tabelas/numeros.tex`) se atualizam sozinhos. Revisem à mão:

* os trechos marcados com `% TODO` (autores e ambiente de execução);
* afirmações qualitativas que podem mudar em outra máquina: a faixa de M e o valor adotado
  (se a calibração indicar outro M, rodem `bench --M <novo>`), e quais versões ganham ou
  perdem nos perfis inverso e repetidos;
* o parágrafo sobre estouro de pilha (os limites de 2 MiB e 4 MiB foram medidos aqui
  com `ulimit -s`).
