/* See LICENSE file for copyright and license details */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "apso.h"

char *argv0;

void
usage()
{
	fprintf(stderr, "usage: %s <number of particles> <number of iterations>\n", argv0);
	exit(EXIT_FAILURE);
}

float
distance_fitness(void *arg, float const *position)
{
	(void)arg;

	return -sqrt(pow(500 - position[0], 2) + pow(500 - position[1], 2));

}

int
main(int argc, char **argv)
{
	long n_particle;
	long n_iteration;
	float *best;

	srand(time(NULL));
	argv0 = argv[0];
	if (argc != 3)
		usage();
	n_particle = strtol(argv[1], NULL, 10);
	n_iteration = strtol(argv[2], NULL, 10);
	if (n_particle <= 0 || n_iteration <= 0)
		usage();
	best = apso(4, n_iteration, n_particle, 2, -8000, 8000, 0.8, 0.1, 0.2,
			NULL, distance_fitness);
	if (!best) {
		fprintf(stderr, "error: Failed to run the swarm\n");
		return EXIT_FAILURE;
	}
	printf("best position: (%f, %f)\n",
			best[0],
			best[1]);
	free(best);
	return 0;
}
