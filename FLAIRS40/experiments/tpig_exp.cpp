/*
 * tpig_exp.cpp: experiment driver for the FLAIRS-40 version of the TPIG paper.
 *
 * Reuses the grid-world Simulation class from the thesis code base (../../)
 * without modification.  All policies are implemented here so that every
 * Q-based variant shares one backend and differs only in its reward.
 *
 * Usage: tpig_exp <spec file> <output dir> [threads]
 *
 * Each non-comment line of the spec file describes one experiment:
 *   label simfile K policy alpha gamma epsilon clip ties backend trials steps
 * where
 *   K        0 = unbounded channel counter, k > 0 = channel drawn uniformly
 *            from {1..k} on every TV activation
 *   policy   RANDOM | PIG | TPIG | TPIGE | PIGQ | ZEROQ | LP
 *   clip     1 = clamp negative rewards to 0
 *   ties     1 = break ties uniformly at random, 0 = lowest action index
 *   backend  0 = Q(s,a) += alpha (r + gamma max_a' Q(s',a') - Q(s,a))
 *            1 = legacy AAAI update Q(s,a) += alpha (r + gamma Q(s,a) - Q(s,a))
 *
 * Output: <dir>/<label>.dat (per-step mean and std of the three metrics)
 *         <dir>/<label>_final.dat (per-trial final values)
 */
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <unordered_map>
#include <thread>
#include <mutex>
#include <fstream>
#include <sstream>
#include <limits>
#include "simulation.h"

enum PolicyKind { P_RANDOM, P_PIG, P_TPIG, P_TPIGE, P_PIGQ, P_ZEROQ, P_LP };

struct Experiment {
	std::string label;
	std::string simFile;
	int K;
	PolicyKind kind;
	double alpha;
	double gamma;
	double epsilon;
	int clip;
	int ties;
	int backend;
	int trials;
	int steps;
	/* results[trial][step*3 + metric] */
	std::vector<std::vector<double> > results;
};

struct Succ {
	unsigned long key;
	int count;
};

struct SAModel {
	std::vector<Succ> succ;
	int n = 0;                 /* number of observations of (s,a) */
	std::vector<double> err;   /* prediction-error history for LP */
};

static const double INF = std::numeric_limits<double>::infinity();
static const int LP_WINDOW = 3;

static unsigned long stateKey(int id, int noise)
{
	return ((unsigned long)noise << 16) | (unsigned long)id;
}

static unsigned long saKey(int id, int noise, int a)
{
	return (stateKey(id, noise) << 3) | (unsigned long)a;
}

/*
 * KL divergence (bits) between the predictive distribution after one
 * hypothetical additional observation of a successor with count c and the
 * current predictive distribution, given n observations.  The predictive
 * distribution assigns c_x/(n+1) to each observed successor x and reserves
 * 1/(n+1) for unobserved successors; the sum runs over observed successors.
 */
static double dHyp(int n, int c)
{
	double nn, cc;

	if (c == 0)
		return INF;
	nn = n;
	cc = c;
	return (cc + 1.0) / (nn + 2.0) * log2((cc + 1.0) * (nn + 1.0) / ((nn + 2.0) * cc))
		+ (nn - cc) / (nn + 2.0) * log2((nn + 1.0) / (nn + 2.0));
}

class Agent {
public:
	Agent(const Experiment *e, int seed);
	int act(State s);
	void update(State s, int a, State sp);
private:
	const Experiment *cfg;
	unsigned int rs;
	std::unordered_map<unsigned long, SAModel> model;
	std::unordered_map<unsigned long, double> Q;
	double q(State s, int a);
	double pig(State s, int a);
	double maxQ(State s);
};

Agent::Agent(const Experiment *e, int seed)
{
	cfg = e;
	rs = (unsigned int)seed * 2654435761u + 17u;
}

double Agent::q(State s, int a)
{
	std::unordered_map<unsigned long, double>::iterator it;

	it = Q.find(saKey(s.StateId, s.Noise, a));
	if (it == Q.end())
		return 1.0;  /* optimistic initialization */
	return it->second;
}

double Agent::maxQ(State s)
{
	double m, v;
	int a;

	m = q(s, 0);
	for (a = 1; a < ACTION_SIZE; a++) {
		v = q(s, a);
		if (v > m)
			m = v;
	}
	return m;
}

double Agent::pig(State s, int a)
{
	std::unordered_map<unsigned long, SAModel>::iterator it;
	double sum;
	size_t i;
	int n;

	it = model.find(saKey(s.StateId, s.Noise, a));
	if (it == model.end() || it->second.succ.empty())
		return INF;
	n = it->second.n;
	sum = 0.0;
	for (i = 0; i < it->second.succ.size(); i++)
		sum += (double)it->second.succ[i].count / (n + 1.0)
			* dHyp(n, it->second.succ[i].count);
	return sum;
}

int Agent::act(State s)
{
	double v[ACTION_SIZE];
	double best;
	int a, chosen, nTies, equal;

	if (cfg->kind == P_RANDOM)
		return rand_r(&rs) % ACTION_SIZE;
	if (cfg->epsilon > 0.0 && (rand_r(&rs) / (RAND_MAX + 1.0)) < cfg->epsilon)
		return rand_r(&rs) % ACTION_SIZE;

	for (a = 0; a < ACTION_SIZE; a++)
		v[a] = (cfg->kind == P_PIG) ? pig(s, a) : q(s, a);

	best = v[0];
	chosen = 0;
	nTies = 1;
	for (a = 1; a < ACTION_SIZE; a++) {
		equal = (v[a] == best) || (fabs(v[a] - best) <= 1e-12);
		if (!equal && v[a] > best) {
			best = v[a];
			chosen = a;
			nTies = 1;
		} else if (equal && cfg->ties) {
			nTies++;
			if (rand_r(&rs) % nTies == 0)
				chosen = a;
		}
	}
	return chosen;
}

void Agent::update(State s, int a, State sp)
{
	SAModel *m;
	unsigned long k, spk;
	double r, oldD, newD, pb, pa, e, older, recent, target, qsa;
	size_t i, found, sz, w;
	int c;

	k = saKey(s.StateId, s.Noise, a);
	spk = stateKey(sp.StateId, sp.Noise);
	m = &model[k];

	c = 0;
	found = m->succ.size();
	for (i = 0; i < m->succ.size(); i++)
		if (m->succ[i].key == spk) {
			c = m->succ[i].count;
			found = i;
		}

	r = 0.0;
	pb = 0.0;
	switch (cfg->kind) {
	case P_TPIG:
		oldD = dHyp(m->n, c);
		newD = dHyp(m->n + 1, c + 1);
		if (std::isinf(oldD))
			oldD = 0.0;
		r = oldD - newD;
		break;
	case P_TPIGE:
		pb = pig(s, a);
		if (std::isinf(pb))
			pb = 0.0;
		break;
	case P_PIGQ:
		r = pig(s, a);
		if (std::isinf(r))
			r = 0.0;
		break;
	case P_LP:
		e = 1.0 - (double)c / (m->n + 1.0);
		m->err.push_back(e);
		sz = m->err.size();
		w = sz / 2;
		if (w > (size_t)LP_WINDOW)
			w = LP_WINDOW;
		older = 0.0;
		recent = 0.0;
		for (i = 0; i < w; i++) {
			recent += m->err[sz - 1 - i];
			older += m->err[sz - 1 - w - i];
		}
		if (w > 0)
			r = (older - recent) / w;
		break;
	default:
		break;
	}

	/* Incorporate the observed transition into the model. */
	if (found == m->succ.size()) {
		Succ ns;
		ns.key = spk;
		ns.count = 1;
		m->succ.push_back(ns);
	} else {
		m->succ[found].count++;
	}
	m->n++;

	if (cfg->kind == P_TPIGE) {
		pa = pig(s, a);
		r = pb - pa;
	}

	if (cfg->kind == P_RANDOM || cfg->kind == P_PIG)
		return;

	if (cfg->clip && r < 0.0)
		r = 0.0;

	qsa = q(s, a);
	if (cfg->backend == 1)
		target = r + cfg->gamma * qsa;
	else
		target = r + ((cfg->gamma > 0.0) ? cfg->gamma * maxQ(sp) : 0.0);
	Q[k] = qsa + cfg->alpha * (target - qsa);
}

/* ---------------------------------------------------------------------- */

static void runTrial(Experiment *ex, int trial)
{
	Simulation sim(ex->simFile, trial);
	Agent agent(ex, trial);
	int ***T;
	int nS, step, a, s, sp, x, tvCount, undiscovered, counter, nsa;
	unsigned int envSeed;
	double err, tv;
	State st, nst;
	std::vector<int> phys;  /* phys[(s*A + a)*nS + s'] */
	std::vector<double> &out = ex->results[trial];

	nS = sim.getNumStates();
	T = sim.getTransitions();
	phys.assign((size_t)nS * ACTION_SIZE * nS, 0);
	out.assign((size_t)ex->steps * 3, 0.0);
	envSeed = (unsigned int)trial * 7919u + 104729u;
	tvCount = 0;
	counter = 0;

	sim.setCurState(5);
	st.StateId = 5;
	st.Noise = 0;
	for (step = 0; step < ex->steps; step++) {
		/* Metrics on the fixed support of true (s,a,s') transitions,
		   computed from experience collapsed over channels. */
		undiscovered = 0;
		err = 0.0;
		for (s = 0; s < nS; s++)
			for (a = 0; a < ACTION_SIZE; a++) {
				nsa = 0;
				for (x = 0; x < nS; x++)
					nsa += phys[((size_t)s * ACTION_SIZE + a) * nS + x];
				tv = 0.0;
				for (x = 0; x < nS; x++) {
					if (T[s][a][x] > 0 && phys[((size_t)s * ACTION_SIZE + a) * nS + x] == 0)
						undiscovered++;
					if (nsa > 0)
						tv += fabs((double)T[s][a][x] / T[s][a][nS]
							- (double)phys[((size_t)s * ACTION_SIZE + a) * nS + x] / nsa);
				}
				err += (nsa > 0) ? 0.5 * tv : 1.0;
			}
		out[(size_t)step * 3 + 0] = tvCount;
		out[(size_t)step * 3 + 1] = undiscovered;
		out[(size_t)step * 3 + 2] = err / (nS * ACTION_SIZE);

		a = agent.act(st);
		sim.moveState(Action(a));
		sp = sim.getCurStateIndex();
		nst.StateId = sp;
		nst.Noise = 0;
		if (sim.isNoisyMove(st, Action(a))) {
			tvCount++;
			if (ex->K == 0) {
				counter++;
				nst.Noise = counter;
			} else {
				nst.Noise = 1 + (int)(rand_r(&envSeed) % (unsigned int)ex->K);
			}
		}
		phys[((size_t)st.StateId * ACTION_SIZE + a) * nS + sp]++;
		agent.update(st, a, nst);
		st = nst;
	}
}

static std::mutex qMutex;
static std::vector<std::pair<int, int> > jobs;
static size_t nextJob = 0;
static std::vector<Experiment> experiments;

static void worker()
{
	std::pair<int, int> j;
	int more;

	more = 1;
	while (more) {
		{
			std::lock_guard<std::mutex> lock(qMutex);
			if (nextJob < jobs.size()) {
				j = jobs[nextJob];
				nextJob++;
			} else {
				more = 0;
			}
		}
		if (more)
			runTrial(&experiments[j.first], j.second);
	}
}

static PolicyKind parseKind(const std::string &p)
{
	if (p == "PIG") return P_PIG;
	if (p == "TPIG") return P_TPIG;
	if (p == "TPIGE") return P_TPIGE;
	if (p == "PIGQ") return P_PIGQ;
	if (p == "ZEROQ") return P_ZEROQ;
	if (p == "LP") return P_LP;
	return P_RANDOM;
}

static void writeResults(const Experiment &ex, const std::string &dir)
{
	FILE *f;
	int t, m, i;
	double v, sum[3], sq[3], mean;

	f = fopen((dir + "/" + ex.label + ".dat").c_str(), "w");
	fprintf(f, "# %s sim=%s K=%d alpha=%g gamma=%g eps=%g clip=%d ties=%d backend=%d trials=%d\n",
		ex.label.c_str(), ex.simFile.c_str(), ex.K, ex.alpha, ex.gamma, ex.epsilon,
		ex.clip, ex.ties, ex.backend, ex.trials);
	fprintf(f, "# t tv_mean tv_sd undisc_mean undisc_sd err_mean err_sd\n");
	for (t = 0; t < ex.steps; t++) {
		for (m = 0; m < 3; m++) {
			sum[m] = 0.0;
			sq[m] = 0.0;
			for (i = 0; i < ex.trials; i++) {
				v = ex.results[i][(size_t)t * 3 + m];
				sum[m] += v;
				sq[m] += v * v;
			}
		}
		fprintf(f, "%d", t + 1);
		for (m = 0; m < 3; m++) {
			mean = sum[m] / ex.trials;
			fprintf(f, " %.6f %.6f", mean, sqrt(fmax(0.0, sq[m] / ex.trials - mean * mean)));
		}
		fprintf(f, "\n");
	}
	fclose(f);

	f = fopen((dir + "/" + ex.label + "_final.dat").c_str(), "w");
	fprintf(f, "# trial tv undisc err (at last step)\n");
	for (i = 0; i < ex.trials; i++)
		fprintf(f, "%d %g %g %.6f\n", i,
			ex.results[i][(size_t)(ex.steps - 1) * 3 + 0],
			ex.results[i][(size_t)(ex.steps - 1) * 3 + 1],
			ex.results[i][(size_t)(ex.steps - 1) * 3 + 2]);
	fclose(f);
}

int main(int argc, char **argv)
{
	std::ifstream spec;
	std::string line, pol;
	std::vector<std::thread> threads;
	int nThreads, t, i;
	size_t e;

	if (argc < 3) {
		fprintf(stderr, "usage: %s spec outdir [threads]\n", argv[0]);
		return 1;
	}
	nThreads = (argc > 3) ? atoi(argv[3]) : (int)std::thread::hardware_concurrency();
	if (nThreads < 1)
		nThreads = 1;

	spec.open(argv[1]);
	while (std::getline(spec, line)) {
		if (!line.empty() && line[0] != '#') {
			std::istringstream in(line);
			Experiment ex;
			in >> ex.label >> ex.simFile >> ex.K >> pol >> ex.alpha >> ex.gamma
				>> ex.epsilon >> ex.clip >> ex.ties >> ex.backend >> ex.trials >> ex.steps;
			if (!in.fail()) {
				ex.kind = parseKind(pol);
				ex.results.resize(ex.trials);
				experiments.push_back(ex);
			}
		}
	}
	for (e = 0; e < experiments.size(); e++)
		for (i = 0; i < experiments[e].trials; i++)
			jobs.push_back(std::make_pair((int)e, i));

	fprintf(stderr, "%zu experiments, %zu trials, %d threads\n",
		experiments.size(), jobs.size(), nThreads);
	for (t = 0; t < nThreads; t++)
		threads.push_back(std::thread(worker));
	for (t = 0; t < nThreads; t++)
		threads[t].join();

	for (e = 0; e < experiments.size(); e++)
		writeResults(experiments[e], argv[2]);
	return 0;
}
