/* See LICENSE file for copyright and license details */
#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "heap.h"
#include "region.h"

typedef struct Particle Particle;
typedef struct Swarm Swarm;
typedef struct wq WorkQueue;

struct Particle {
	size_t iter; /* Iteration number */
	unsigned scatter; /* Last apso_scatter() applied */
	float *p;    /* Last known best position */
	float *x;    /* Position */
	float *v;    /* Velocity */
};

struct Swarm{
	/* Synchronization */
	pthread_mutex_t g_lock;
	pthread_mutex_t queue_lock;
	WorkQueue *queue; /* WorkQueue of particles */

	/* Parameters */
	size_t n_iteration;
	int bl;
	int bu;
	float phi;
	float alpha;
	float beta;
	void *fitness_arg;
	float (*fitness)(void *arg, float const *argv);

	/* Swarm state */
	size_t n_dimension;
	/* Swarm best position */
	float *g;
};

/* Set by apso_scatter(), applied to each particle the next time it moves */
static pthread_mutex_t scatter_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned scatter_gen;
static float scatter_amount;

static int
particle_cmp(Particle const *a, Particle const *b)
{
	return a->iter - b->iter;
}

HEAP_INSTANTIATE(wq, Particle *, malloc, particle_cmp)

/* Thread-safe queue push() operation */
static int
swarm_queue_push(Swarm *s, Particle *p)
{
	int err;

	pthread_mutex_lock(&s->queue_lock);
	err = wq_push(s->queue, p);
	pthread_mutex_unlock(&s->queue_lock);
	return err;
}

/* Thread-safe queue pop() operation */
static int
swarm_queue_pop(Swarm *s, Particle **ret)
{
	int err;

	pthread_mutex_lock(&s->queue_lock);
	err = wq_pop(s->queue, ret);
	pthread_mutex_unlock(&s->queue_lock);
	return err;
}

int
rfrand(int lower, int upper)
{
	long limit = (RAND_MAX / abs(upper - lower))*abs(upper - lower);
	int r;
	while (true){
		r = rand();
		if(r < limit) break;
	}
	return (float)((r % (upper + 1 - lower)) + lower) / 1000000;
}

/* Generate a random number between [lower, upper] */
static float
rfrange(int lower, int upper)
{
	/* lower *= 1000; */
	/* upper *= 1000; */

	/* return (float)((rand() % (upper + 1 - lower)) + lower) / 1000; */
	return lower + ((double)upper - lower) * rand() / RAND_MAX;
}

/* Generate a normally distributed random number with a standard deviation of 1 */
static float
rfnorm()
{
	return sqrt(-2 * log((rand() + 1.0) / (RAND_MAX + 1.0)))
		* cos(2 * acos(-1) * rand() / RAND_MAX);
}

/* Intialize the swarm */
static Swarm *
swarm_create(
		size_t n_iteration,
		size_t n_particle,
		size_t n_dimension,
		int bl, int bu,
		float phi, float alpha, float beta,
		void *fitness_arg,
		float (*fitness)(void *arg, float const *argv))
{
	size_t i, j;
	Swarm *ret;
	Particle *pt;
	void *r = region_create(
		region_align(sizeof(*ret))
		+ region_align(sizeof(*ret->g) * n_dimension)
		+ region_align(sizeof(*pt)) * n_particle
		+ region_align(sizeof(*pt->p) * n_dimension) * n_particle
		+ region_align(sizeof(*pt->x) * n_dimension) * n_particle
		+ region_align(sizeof(*pt->v) * n_dimension) * n_particle);

	if (!r)
		return NULL;
	ret = region_alloc(r, sizeof(*ret));

	/* Configure the swarm */
	ret->n_iteration = n_iteration;
	ret->n_dimension = n_dimension;
	ret->bl = bl;
	ret->bu = bu;
	ret->phi = phi;
	ret->alpha = alpha;
	ret->beta = beta;
	ret->fitness_arg = fitness_arg;
	ret->fitness = fitness;
	ret->g = region_alloc(r, sizeof(*ret->g) * n_dimension);
	ret->queue = wq_create(n_particle);
	if (!ret->queue) {
		region_destroy(r);
		return NULL;
	}
	pthread_mutex_init(&ret->queue_lock, NULL);
	pthread_mutex_init(&ret->g_lock, NULL);

	/* Initialize the particles of the swarm */
	for (i = 0; i < n_particle; ++i) {
		pt = region_alloc(r, sizeof(*pt));
		pt->iter = 1;
		pthread_mutex_lock(&scatter_lock);
		pt->scatter = scatter_gen;
		pthread_mutex_unlock(&scatter_lock);
		pt->p = region_alloc(r, sizeof(*pt->p) * n_dimension);
		pt->x = region_alloc(r, sizeof(*pt->x) * n_dimension);
		pt->v = region_alloc(r, sizeof(*pt->v) * n_dimension);
		for (j = 0; j < n_dimension; ++j) {
			pt->x[j] = rfrange(bl, bu);
			pt->p[j] = pt->x[j];
		}
		for (j = 0; j < n_dimension; ++j) {
			pt->v[j] = rfrange(-abs(bu - bl), abs(bu - bl));
		}
		swarm_queue_push(ret, pt);
	}

	/* Initialize the best global position to a random vector within the
	 * search space */
	for (i = 0; i < n_dimension; ++i) {
		ret->g[i] = rfrange(bl, bu);
	}

	return ret;
}

static void
swarm_destroy(Swarm *s)
{
	wq_destroy(s->queue);
	region_destroy(((uint8_t *)s) - region_size());
}

static void *
apso_work(void *arg)
{
	bool same;
	float r1, r2, kick;
	Particle *pt;
	Swarm *s = arg;
	float *g = malloc(sizeof(*g) * s->n_dimension);

	if (!g)
		return NULL;

	/* Continously move and evaluate the particles */
	while (0 == swarm_queue_pop(s, &pt)) {
		pthread_mutex_lock(&s->g_lock);
		memcpy(g, s->g, sizeof(*g) * s->n_dimension);
		pthread_mutex_unlock(&s->g_lock);

		/* Update the particle's velocity. The random factors are shared by
		 * every dimension, otherwise movement is biased towards the axes */
		r1 = rfrange(0, 1);
		r2 = rfrange(0, 1);
		pthread_mutex_lock(&scatter_lock);
		kick = pt->scatter != scatter_gen ? scatter_amount : 0;
		pt->scatter = scatter_gen;
		pthread_mutex_unlock(&scatter_lock);
		for (size_t i = 0; i < s->n_dimension; ++i) {
			/* The magical velocity formula */
			pt->v[i] = 0.001 * rfrange(s->bl, s->bu)
				+ (kick ? kick * abs(s->bu - s->bl) * rfnorm() : 0)
				+ s->phi * pt->v[i]
				+ s->alpha * r1
				* (pt->p[i] - pt->x[i])
				+ s->beta * r2
				* (g[i] - pt->x[i]);
		}

		/* Update the particle's position */
		for (size_t i = 0; i < s->n_dimension; ++i)
			pt->x[i] += pt->v[i];

		/* Evaluate the new fitness of the particle */
		if (s->fitness(s->fitness_arg, pt->x)
		  > s->fitness(s->fitness_arg, pt->p)) {
			memcpy(pt->p, pt->x, sizeof(*pt->p) * s->n_dimension);
			while (s->fitness(s->fitness_arg, pt->x)
			     > s->fitness(s->fitness_arg, g)) {
				pthread_mutex_lock(&s->g_lock);
				/* Only replace the position that was compared
				 * against. If another thread has changed it,
				 * compare again with the new one. */
				same = 0 == memcmp(g, s->g, sizeof(*g)
						* s->n_dimension);
				memcpy(same ? s->g : g, same ? pt->x : s->g,
						sizeof(*g) * s->n_dimension);
				pthread_mutex_unlock(&s->g_lock);
				if (same)
					break;
			}
		}

		if (0 == s->n_iteration || pt->iter < s->n_iteration) {
			pt->iter += 1;
			swarm_queue_push(s, pt);
		}
	}
	free(g);
	return NULL;
}

void
apso_scatter(float amount)
{
	pthread_mutex_lock(&scatter_lock);
	scatter_gen += 1;
	scatter_amount = amount;
	pthread_mutex_unlock(&scatter_lock);
}

float *
apso(
		size_t n_thread,
		size_t n_iteration,
		size_t n_particle,
		size_t n_dimension,
		int b_lo, int b_up,
		float phi, float alpha, float beta,
		void *fitness_arg,
		float (*fitness)(void *arg, float const *argv))
{
	size_t i;
	size_t n_started;
	Swarm *s;
	pthread_t *tid;
	float *ret;

	tid = malloc(sizeof(*tid) * n_thread);
	if (!tid)
		goto except;

	s = swarm_create(n_iteration, n_particle, n_dimension, b_lo, b_up,
			phi, alpha, beta, fitness_arg, fitness);

	if (!s)
		goto cleanup_tid;

	/* Begin the swarm. If a thread fails to start, the work is shared by the
	 * threads that did. */
	for (n_started = 0; n_started + 1 < n_thread; ++n_started) {
		if (pthread_create(&tid[n_started], NULL, apso_work, (void *) s))
			break;
	}
	apso_work(s);

	/* End the swarm */
	for (i = 0; i < n_started; ++i)
		pthread_join(tid[i], NULL);

	ret = malloc(sizeof(*ret) * s->n_dimension);
	if (!ret)
		goto cleanup_swarm;

	memcpy(ret, s->g, sizeof(*ret) * s->n_dimension);
	swarm_destroy(s);
	free(tid);

	return ret;

cleanup_swarm:
	swarm_destroy(s);
cleanup_tid:
	free(tid);
except:
	return NULL;
}
