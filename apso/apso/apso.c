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
	size_t iter;
	float *p; /* Last known best position */
	float *x; /* Position */
	float *v; /* Velocity */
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
	float *g;           /* Swarm best position */
};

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
	lower *= 100000;
	upper *= 100000;
	long limit = (RAND_MAX / abs(upper - lower))*abs(upper - lower); 
	int r; 
	while (true){
		r = rand();
		if(r < limit) break;
	}
	return (float)((r % (upper + 1 - lower)) + lower) / 100000; 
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
		sizeof(*ret)
		+ sizeof(*ret->g) * n_dimension
		+ sizeof(*pt) * n_particle
		+ sizeof(*pt->p) * n_dimension * n_particle
		+ sizeof(*pt->x) * n_dimension * n_particle
		+ sizeof(*pt->v) * n_dimension * n_particle);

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
	pthread_mutex_init(&ret->queue_lock, NULL);
	pthread_mutex_init(&ret->g_lock, NULL);

	/* Initialize the particles of the swarm */
	for (i = 0; i < n_particle; ++i) {
		pt = region_alloc(r, sizeof(*pt));
		pt->iter = 1;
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
		ret->g[i] = rfrange(-abs(bu - bl), abs(bu - bl));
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
	size_t i;
	Particle *pt;
	Swarm *s = arg;
	float *g = malloc(sizeof(*g) * s->n_dimension);

	/* Continously move and evaluate the particles */
	while (0 == swarm_queue_pop(s, &pt)) {
		pthread_mutex_lock(&s->g_lock);
		memcpy(g, s->g, sizeof(*g) * s->n_dimension);
		pthread_mutex_unlock(&s->g_lock);
		/* Update the particle's velocity */
		for (i = 0; i < s->n_dimension; ++i) {
			/* The magical velocity formula */
			pt->v[i] =
				 + s->phi * pt->v[i]
			         + s->alpha * rfrange(0, 1)
				            * (pt->p[i] - pt->x[i])
				 + s->beta * rfrange(0, 1)
				           * (g[i] - pt->x[i]);
		}
		/* Update the particle's position */
		for (i = 0; i < s->n_dimension; ++i)
			pt->x[i] += pt->v[i];
		/* Evaluate the new fitness of the particle */
		if (s->fitness(s->fitness_arg, pt->x)
		  > s->fitness(s->fitness_arg, pt->p)) {
			memcpy(pt->p, pt->x, sizeof(*pt->p) * s->n_dimension);
			if (s->fitness(s->fitness_arg, pt->x)
			  > s->fitness(s->fitness_arg, g)) {
				pthread_mutex_lock(&s->g_lock);
				memcpy(s->g, pt->x, sizeof(float)
						  * s->n_dimension);
				pthread_mutex_unlock(&s->g_lock);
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
	Swarm *s;
	pthread_t *tid;
	float *ret;

	tid = malloc(sizeof(*tid) * n_thread);
	if (!tid)
		goto except;
	s = swarm_create(n_iteration, n_particle, n_dimension, b_lo, b_up,
			phi, alpha, beta, fitness_arg, fitness);
	if (!s) goto cleanup_tid;
	/* Begin the swarm */
	for (i = 0; i < n_thread - 1; ++i) {
		if (pthread_create(&tid[i], NULL, apso_work, (void *) s))
			goto cleanup_swarm;
	}
	apso_work(s);
	/* End the swarm */
	for (i = 0; i < n_thread - 1; ++i) {
		if (pthread_join(tid[i], NULL))
			goto cleanup_swarm;
	}
	free(tid);
	ret = malloc(sizeof(*ret) * s->n_dimension);
	if (!ret) goto cleanup_ret;
	memcpy(ret, s->g, sizeof(*ret) * s->n_dimension);
	swarm_destroy(s);
	return ret;
cleanup_ret:
	free(ret);
cleanup_swarm:
	swarm_destroy(s);
cleanup_tid:
	free(tid);
except:
	return NULL;
}
