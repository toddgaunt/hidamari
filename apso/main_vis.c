/* See LICENSE file for copyright and license details */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <semaphore.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>

#include "apso.h"

char *argv0;

#define DEBUG

#define RENDER_D 540.0

size_t const n_thread = 1; /* Drawing relies on there being only one */
unsigned const speed = 10; /* Swarm iterations per second */
int const bl = -2160;
int const bu = 2160;
// Computed in main()
int diff = 0;

typedef struct {
	float x;
	float y;
} FitnessTarget;

/* A particle, drawn gliding between its last two positions */
typedef struct {
	float const *id; /* Where the swarm stores the particle's position */
	float from[2];
	float to[2];
	uint32_t time;   /* When it began to move */
} Dot;

Dot *dots;
size_t n_dot;
pthread_mutex_t dot_lock = PTHREAD_MUTEX_INITIALIZER;
FitnessTarget dst;
size_t n_particle;

/* Move the target to a click. SDL has already scaled the click to RENDER_D, and
 * accounted for the bars at the sides of a window that isn't square */
void
update_target(int x, int y)
{
	dst.x = x * (diff / RENDER_D) - diff / 2.0;
	dst.y = y * (diff / RENDER_D) - diff / 2.0;

#ifdef DEBUG
	printf("Mouse (x, y)=(%d, %d)\n", x, y);
	printf("Computed Target (x, y)=(%f, %f)\n", dst.x, dst.y);
#endif

	/* Explode the swarm so it searches for the new target */
	apso_scatter(0.02);
}

/* Where a dot is along one axis, it takes one swarm iteration to arrive */
float
dot_pos(Dot const *d, int axis, uint32_t now)
{
	float t = (now - d->time) * speed / 1000.0;

	return t < 1 ? d->from[axis] + t * (d->to[axis] - d->from[axis]) : d->to[axis];
}

/* Begin moving a particle's dot. Once all have moved, wait for them to arrive */
void
move_dot(float const *position)
{
	static size_t moved;
	size_t i;
	uint32_t now = SDL_GetTicks();
	Dot *d;

	pthread_mutex_lock(&dot_lock);
	for (i = 0; i < n_dot && dots[i].id != position; ++i)
		;
	d = &dots[i];
	if (i == n_dot) {
		n_dot += 1;
		d->id = position;
		memcpy(d->to, position, sizeof(d->to));
	} else if (0 == memcmp(d->to, position, sizeof(d->to))) {
		/* Still the same step, the particle was only compared again */
		pthread_mutex_unlock(&dot_lock);
		return;
	}
	for (i = 0; i < 2; ++i) {
		d->from[i] = dot_pos(d, i, now);
		d->to[i] = position[i];
	}
	d->time = now;
	pthread_mutex_unlock(&dot_lock);
	if (++moved % n_particle == 0)
		usleep(1000000 / speed);
}

void
render(SDL_Renderer *renderer)
{
	size_t i;
	uint32_t now = SDL_GetTicks();
	SDL_FRect dest_r = {.h = 2, .w = 2, .x = 0, .y = 0};

	SDL_RenderClear(renderer);

	/* Render the particles */
	SDL_SetRenderDrawColor(renderer, 255, 200, 100, 255);
	pthread_mutex_lock(&dot_lock);
	for (i = 0; i < n_dot; ++i) {
		dest_r.x = (diff / 2.0 + dot_pos(&dots[i], 0, now)) / (diff / RENDER_D) - 1;
		dest_r.y = (diff / 2.0 + dot_pos(&dots[i], 1, now)) / (diff / RENDER_D) - 1;
		SDL_RenderFillRectF(renderer, &dest_r);
	}
	pthread_mutex_unlock(&dot_lock);
	/* Background color */
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	SDL_RenderPresent(renderer);
}

void *
render_work(void *arg)
{
	(void)arg;

	uint32_t acc, dt;
	uint32_t last;
	uint32_t now;
	uint32_t frame_time;
	SDL_Window *screen;
	SDL_Event event;
	dt = 1000 / 60; /* miliseconds / frames */

	if (0 > SDL_Init(SDL_INIT_VIDEO))
		exit(EXIT_FAILURE);
	screen = SDL_CreateWindow("Swarm - SDL2",
	                           SDL_WINDOWPOS_UNDEFINED,
	                           SDL_WINDOWPOS_UNDEFINED,
	                           512, 512,
	                           SDL_WINDOW_RESIZABLE |
	                           SDL_WINDOW_OPENGL);
	if (!screen)
		exit(EXIT_FAILURE);
	SDL_Renderer *renderer = SDL_CreateRenderer(screen, -1,
			SDL_RENDERER_PRESENTVSYNC);
	if (!renderer)
		exit(EXIT_FAILURE);
	/* Set window properties */
	SDL_RenderSetLogicalSize(renderer, RENDER_D, RENDER_D);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");

	acc = 0;
	last = SDL_GetTicks();
	for (;;) {
		now = SDL_GetTicks();
		frame_time = now - last;
		last = now;
		acc += frame_time;

		while (acc >= dt) {
			while (SDL_PollEvent(&event)) {
				switch (event.type) {
				case SDL_QUIT:
					exit(EXIT_SUCCESS);
				case SDL_MOUSEBUTTONDOWN:
					switch (event.button.button) {
					case SDL_BUTTON_LEFT:
						update_target(event.button.x, event.button.y);
						break;
					case SDL_BUTTON_RIGHT:
						break;
					}
					break;
				}
			}
			acc -= dt;
		}
		render(renderer);
	}
}

float
apso_vis_fitness(void *arg, float const *position)
{
	(void)arg;

	static size_t calls;
	int ret;

	/* apso() always compares a particle's position to one of the best
	 * positions, so every other call is for a particle itself */
	if (calls++ % 2 == 0)
		move_dot(position);

	ret = -sqrt(pow(dst.x - position[0], 2.0)
	          + pow(dst.y - position[1], 2.0));

	/* if (ret > -0.02 * diff) */
	/* 	ret = -0.02 * diff; */

	return ret;
}

void
usage()
{
	fprintf(stderr, "usage: %s <number of particles>\n", argv0);
	exit(EXIT_FAILURE);
}

int
main(int argc, char **argv)
{
	float *best;
	pthread_t pid;

	srand(time(NULL));
	argv0 = argv[0];
	if (argc != 2)
		usage();

	n_particle = strtol(argv[1], NULL, 10);
	dots = calloc(n_particle, sizeof(*dots));
	if (!n_particle || !dots)
		usage();
	printf("Particles = %zu\n", n_particle);

	dst.x = 0;
	dst.y = 0;
	diff = abs(bu - bl);

	pthread_create(&pid, NULL, render_work, NULL);
	best = apso(n_thread, 0, n_particle, 2, bl, bu, 0.8, 0.4, 0.4,
			NULL, apso_vis_fitness);
	pthread_join(pid, NULL);

	free(best);
	return 0;
}
