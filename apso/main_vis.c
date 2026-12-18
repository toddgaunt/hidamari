/* See LICENSE file for copyright and license details */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <semaphore.h>
#include <pthread.h>
#include <stdint.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>

#include "apso.h"

char *argv0;

#define RENDER_D 540.0

size_t const n_thread = 4;
int const bl = -2160;
int const bu = 2160;

typedef struct {
	float diff;
	float x;
	float y;
} FitnessTarget;

typedef struct {
	size_t cnt;
	char pos[(int)RENDER_D][(int)RENDER_D];
	uint8_t color[(int)RENDER_D][(int)RENDER_D][3];
} Buffer;

Buffer buf;
FitnessTarget dst;
size_t n_particle;

void
update_target(SDL_Window *screen)
{
	int x, y, w, h;

	SDL_GetMouseState(&x, &y);
	SDL_GetWindowSize(screen, &w, &h);
	dst.diff = abs(bu - bl);
	dst.x = (float)x / ((float)w / RENDER_D);
	dst.y = (float)y / ((float)h / RENDER_D);
	dst.x = dst.x * (dst.diff / RENDER_D) - dst.diff / 2.0;
	dst.y = dst.y * (dst.diff / RENDER_D) - dst.diff / 2.0;
}


void
render(SDL_Renderer *renderer)
{
	size_t i, j;
	SDL_Rect dest_r = {.h = 2, .w = 2, .x = 0, .y = 0};

	SDL_RenderClear(renderer);
	if (buf.cnt > n_particle) {
		for (i = 0; i < RENDER_D; ++i) {
			for (j = 0; j < RENDER_D; ++j) {
				if (51 < buf.color[i][j][0]) {
					buf.color[i][j][0] -= 51;
				} else {
					buf.color[i][j][0] = 0;
				}
				if (20 < buf.color[i][j][1]) {
					buf.color[i][j][1] -= 20;
				} else {
					buf.color[i][j][2] = 0;
					buf.pos[i][j] = ' ';
				}
				if (10 < buf.color[i][j][2]) {
					buf.color[i][j][2] -= 10;
				} else {
					buf.color[i][j][2] = 0;
					buf.pos[i][j] = ' ';
				}
			}
		}
		buf.cnt = 0;
	}
	/* Render the static grid */
	for (i = 0; i < RENDER_D; ++i) {
		for (j = 0; j < RENDER_D; ++j) {
			if ('*' != buf.pos[i][j])
				continue;
			dest_r.x = i - 1;
			dest_r.y = j - 1;
			SDL_SetRenderDrawColor(renderer,
					buf.color[i][j][0],
					buf.color[i][j][1],
					buf.color[i][j][2], 255);
			SDL_RenderFillRect(renderer, &dest_r);
		}
	}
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
	SDL_Renderer *renderer = SDL_CreateRenderer(screen, -1, 0);
	if (!renderer)
		exit(EXIT_FAILURE);
	/* Set window properties */
	SDL_RenderSetLogicalSize(renderer, RENDER_D, RENDER_D);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, 0);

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
						update_target(screen);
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

	int ret;
	int x, y;

	ret = -sqrt(pow(dst.x - position[0], 2.0)
	          + pow(dst.y - position[1], 2.0));
	/* if (ret > -0.02 * dst.diff) */
	/* 	ret = -0.02 * dst.diff; */
	x = (dst.diff / 2.0 + position[0]) / (dst.diff / RENDER_D);
	y = (dst.diff / 2.0 + position[1]) / (dst.diff / RENDER_D);
	if (x < RENDER_D && x >= 0.0
	&&  y < RENDER_D && y >= 0.0) {
		buf.pos[x][y] = '*';
		buf.color[x][y][0] = 255;
		buf.color[x][y][1] = 200;
		buf.color[x][y][2] = 100;
		buf.cnt += 1;
	}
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

	dst.diff = abs(bu - bl);
	dst.x = 0;
	dst.y = 0;
	pthread_create(&pid, NULL, render_work, NULL);
	best = apso(n_thread, 0, n_particle, 2, bl, bu, 0.8, 0.4, 0.4,
			NULL, apso_vis_fitness);
	pthread_join(pid, NULL);

	free(best);
	return 0;
}
