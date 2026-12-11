# Build the FLAIRS-40 paper.  "make" rebuilds experiments, tables, figures,
# and the PDF as needed.
PAPER = FLAIRS40
BIB = Thesis_David_Mathews
EXP = experiments
TABLES = tables/main.tex tables/ablation.tex tables/family.tex

all: $(PAPER).pdf

$(EXP)/results/.stamp:
	$(MAKE) -C $(EXP) run

$(TABLES): $(EXP)/results/.stamp $(EXP)/make_tables.py
	cd $(EXP) && python3 make_tables.py

gnuplot_figs/.gnuplot.stamp: $(EXP)/results/.stamp gnuplot_figs/plot_all.gp
	$(MAKE) -C gnuplot_figs

$(PAPER).pdf: $(PAPER).tex $(BIB).bib $(TABLES) gnuplot_figs/.gnuplot.stamp
	pdflatex -interaction=nonstopmode -halt-on-error $(PAPER)
	bibtex $(PAPER)
	pdflatex -interaction=nonstopmode -halt-on-error $(PAPER)
	pdflatex -interaction=nonstopmode -halt-on-error $(PAPER)

clean:
	rm -f $(PAPER).aux $(PAPER).bbl $(PAPER).blg $(PAPER).log $(PAPER).out

distclean: clean
	rm -f $(PAPER).pdf
	$(MAKE) -C gnuplot_figs clean
	$(MAKE) -C $(EXP) clean
	rm -rf $(EXP)/results tables

.PHONY: all clean distclean
