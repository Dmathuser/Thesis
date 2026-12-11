# Build and run the FLAIRS-40 experiments.  The grid-world simulator sources
# are taken unmodified from the thesis code base two levels up.
SRC = ../..
CXX = g++
CXXFLAGS = -O2 -Wall -I$(SRC) -pthread
SIMSRC = $(SRC)/simulation.cpp $(SRC)/structs.cpp $(SRC)/printSimPDF.cpp
THREADS ?= $(shell nproc)

all: tpig_exp

tpig_exp: tpig_exp.cpp $(SIMSRC)
	$(CXX) $(CXXFLAGS) -o $@ tpig_exp.cpp $(SIMSRC)

specs.txt: gen_specs.py
	python3 gen_specs.py

results/.stamp: tpig_exp specs.txt
	mkdir -p results
	./tpig_exp specs.txt results $(THREADS)
	touch $@

run: results/.stamp

clean:
	rm -f tpig_exp

.PHONY: all run clean
