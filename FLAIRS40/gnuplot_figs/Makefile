RESULTS = ../experiments/results/.stamp

all: .gnuplot.stamp

.gnuplot.stamp: plot_all.gp $(RESULTS)
	gnuplot plot_all.gp
	touch $@

clean:
	rm -f *.tex *.pdf .gnuplot.stamp

.PHONY: all clean
