/* See LICENSE file for copyright and license details */
#ifndef APSO_H
#define APSO_H

#include <stdlib.h>

/* Asynchronous Particle Swarm Optimization. A concurrent implementation
 * of Particle Swarm Optimization.
 *
 * params:
 *	- n_thread: Number of threads used for algorithm.
 *	- n_iteration: How many iterations should be performed on each particle?
 *	- n_particle: Number of particles to simulate.
 *	- n_dimension: Dimensionality of particles and fitness function.
 *	- b_lo: Lower boundry of the fitness function.
 *	- b_up: Upper boundry of the fitness function.
 *	- phi: Percentage of particle momentum maintained while updating velocity.
 *	- alpha: Percentage of particle velocity influenced by local best.
 *	- beta: Percentage of particle velocity influenced by swarm best.
 *	- fitness: Function that accepts n_dimension floating point numbers, and
 *		returns a floating point number in return.
 *
 * return: A dynamically allocated array of n_dimension floating points. This
 *	array must be freed by the caller. NULL is returned on failure.
 */
float *
apso(size_t n_thread,
     size_t n_iteration,
     size_t n_particle,
     size_t n_dimension,
     int b_lo, int b_up,
     float phi, float alpha, float beta,
     void *fitness_arg,
     float (*fitness)(void *arg, float const *argv));

/* Scatter the particles of every running swarm, by giving each a random push
 * the next time it moves. Useful when the fitness function has changed.
 *
 * params:
 *	- amount: Standard deviation of the push, as a fraction of the distance
 *		between the swarm's boundries.
 */
void
apso_scatter(float amount);

#endif
