/* See LICENSE file for copyright and license details */
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "region.h"

#define REGION_ALIGN _Alignof(max_align_t)

/* The header is aligned so that the memory directly following it is too */
typedef struct {
	_Alignas(max_align_t) uint8_t *mem;
	size_t sp;
	size_t size;
} Region;

static bool
overflows(size_t a, size_t b)
{
	return a > SIZE_MAX - b ? true: false;
}

size_t
region_align(size_t n)
{
	return (n + REGION_ALIGN - 1) / REGION_ALIGN * REGION_ALIGN;
}

void *
region_alloc(void *handle, size_t n)
{
	void *ret;
	Region *region = handle;

	if (overflows(n, REGION_ALIGN - 1))
		return NULL;
	n = region_align(n);
	if (overflows(region->sp, n) || region->sp + n > region->size) {
		return NULL;
	}
	ret = &region->mem[region->sp];
	region->sp += n;
	return ret;
}

void
region_clear(void *handle)
{
	Region *region = handle;

	region->sp = 0;
}

void *
region_create(size_t n)
{
	Region *region;

	if (overflows(sizeof(*region), n))
		return NULL;
	region = malloc(sizeof(*region) + n);
	if (!region)
		return NULL;
	region->mem = (uint8_t *) (region + 1);
	region->sp = 0;
	region->size = n;
	return region;
}

void
region_destroy(void const *region)
{
	free((void *)region);
}

size_t
region_size()
{
	return sizeof(Region);
}
