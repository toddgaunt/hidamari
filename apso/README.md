# APSO - Asynchronous Particle Swarm Optimization
This is a small library implementing asynchronous particle swarm optimization.
Particle swarm optimization can be used to find the maxima or minima of a
function by exploring the function space with a swarm of particles. This
implementation searches for the maximum, so negate a function to find its
minimum.
Traditionally PSO is a serial algorithm, processing each particle in the swarm
one-by-one. APSO is a modification of the algorithm that can create any number
of threads requested by the user to process any amount of particles
asynchronously.

In this implementation the threads share a single work-queue which prioritizes
particles that have been iterated on the fewest amount of times. Prioritizing
in this way attempts to prevent any particles from being iterated to completion
before the rest get a chance to be processed.

## Usage
Simply include the library header and use the function. You must provide a
fitness function for the swarm to use. The result must be freed by the caller,
and is NULL if the swarm couldn't be run.

``` C
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#include <apso.h>

float
fitness(void *arg, float const *position)
{
        return -sqrt(pow(500 - position[0], 2) + pow(500 - position[1], 2));
}

int
main(int argc, char **argv)
{
        float *best;

        best = apso(4,      /* Number of worker threads to use. This will utilize the calling thread to do work. */
                    1000,   /* Number of iterations to perform on each particle in the swarm until completion, 0 runs forever. */
                    50,     /* Number of particles to use in the swarm */
                    2,      /* Number of dimensions in the problem. This example uses (x,y), but any number can be used */
                    -8000,  /* Lower boundry of the function space to start in. Particles may leave it. */
                    8000,   /* Upper boundry of the function space to start in. */
                    0.4,    /* Phi, the percentage of momentum that should be preserved by the particle. */
                    0.1,    /* Alpha, the percentage of velocity to add from the distance to the particle's best position */
                    0.2,    /* Beta, the percentage of velocity to add from the distance to the swarm's best position */
                    NULL,   /* The argument that should be passed to the first argument of the fitness function */
                    fitness /* The fitness function that the swarm should use to explore */
                   );
        printf("best position: (%f, %f)\n",
                        best[0],
                        best[1]);
        free(best);
        return 0;
}
```

## Example programs
- `apso-tool <number of particles> <number of iterations>` runs an example like
  the one above and prints the result. It is built by `make`.
- `apso-tool-vis <number of particles>` draws the swarm as it searches for the
  point you last clicked on, and runs until its window is closed. Each click
  scatters the swarm with `apso_scatter()`. It needs SDL2 and SDL2_image, and is
  built with `make apso-tool-vis`.

## Installation
No external dependencies are required for this library other than a C11 compliant libc, make, and a C compiler.
``` bash
make clean all
sudo make install
```

This installs `apso.h` and `libapso.a` under `/usr/local`, as set in
`config.mk`. Link with `-lapso -lpthread -lm`:
``` bash
cc -o program program.c -lapso -lpthread -lm
```
