/* See LICENSE file for copyright and license details */
#ifndef REGION_H
#define REGION_H

#include <stdlib.h>

/* Compute how much of a region an allocation of _n_ bytes takes up. Use this to
 * calculate the size to create a region with. */
size_t
region_align(size_t n);

/* Allocate _n_ bytes, aligned for any type. Returns NULL if out of space */
void *
region_alloc(void *region, size_t n);

/* Reset a region for re-use */
void
region_clear(void *region);

void *
region_create(size_t n);

void
region_destroy(void const *region);

size_t
region_size();

#endif
