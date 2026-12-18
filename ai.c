#include <stdio.h>
#include <stdlib.h>
#include <string.h>
	
#include "ai.h"
#include "hidamari.h"
#include "region.h"

#define PLAN_DEPTH 1
#define DEPTH 2

/* Number of rotations and horizontal shifts tried for each hidamari */
#define N_ROTATE 3
#define N_SHIFT 6
/* Children of each node, and the most actions a single child can have */
#define N_BRANCH (N_ROTATE * N_SHIFT * 2)
#define MAX_ACTION (N_ROTATE + N_SHIFT - 1)

void
field_init(HidamariPlayField *field);

int
field_update(HidamariPlayField *field, Button act);

/* Allocate a new node with a copy of _init_ as its state */
FieldNode *
create_node(void *region, HidamariPlayField const *init)
{
	FieldNode *ret;

	ret = region_alloc(region, sizeof(*ret));
	if (!ret)
		return NULL;
	memset(ret, 0, sizeof(*ret));
	memcpy(&ret->field, init, sizeof(HidamariPlayField));
	return ret;
}

/* Derive a new state node from a parent node. The child will reflect
 * the state of the parent after taking _n_action_ actions.
 */
int
derive(void *region, FieldNode **stackp, FieldNode *parent,
		size_t n_action, Button *action)
{
	size_t i;
	FieldNode *child = create_node(region, &parent->field);

	if (!child)
		return -1;
	child->n_action = n_action;
	child->action = action;
	child->parent = parent;
	child->g = parent->g + 1;
	for (i = 0; i < n_action; ++i) {
		field_update(&child->field, action[i]);
	}
	child->next = *stackp;
	*stackp = child;
	return 0;
}

/* Expands a fieldnode by branching out on all possible permutations of the
 * current hidamari.
 *
 * Returns 0 if successful, or -1 if it runs out of memory.
 */
int
expand(void *region, FieldNode **stackp, FieldNode *parent)
{
	size_t i, j;
	Button *tmp;

	for (i = 0; i < N_ROTATE; ++i) {
		for (j = 0; j < N_SHIFT; ++j) {
			tmp = region_alloc(region, i + j + 1);
			if (!tmp)
				return -1;
			memset(tmp, BUTTON_R, i);
			memset(tmp + i, BUTTON_RIGHT, j);
			tmp[i + j] = BUTTON_B;
			if (0 > derive(region, stackp, parent, i + j + 1, tmp))
				return -1;
			tmp = region_alloc(region, i + j + 1);
			if (!tmp)
				return -1;
			memset(tmp, BUTTON_R, i);
			memset(tmp + i, BUTTON_LEFT, j);
			tmp[i + j] = BUTTON_B;
			if (0 > derive(region, stackp, parent, i + j + 1, tmp))
				return -1;
		}
	}
	return 0;
}

/* ---
 * Heuristics to evaluate how good a state is.
 */

/* Heuristic 1: Calculate the aggregate difference in height between all
 * columns.
 */
static int
h1(HidamariPlayField *field)
{
	int top;
	size_t i, j;
	int score = 0;
	int heights[HIDAMARI_WIDTH - 2];

	for (i = 0; i < HIDAMARI_WIDTH - 2; ++i) {
		top = 0;
		for (j = 0; j < HIDAMARI_HEIGHT; ++j) {
			if ((field->grid[j] & (2 << i)) == (2 << i)) {
				top = j;
			}
		}
		heights[i] = top;
	}
	for (i = 0; i < HIDAMARI_WIDTH - 3; ++i) {
		score += abs(heights[i] - heights[i + 1]);
	}
	return score;
}

/* Heuristic 2: Calculate the aggregate height of all columns. */
static int
h2(HidamariPlayField *field)
{
	int top;
	size_t i, j;
	int score = 0;

	for (i = 2; i < (1 << (HIDAMARI_WIDTH - 1)); i <<= 1) {
		top = 0;
		for (j = 0; j < HIDAMARI_HEIGHT; ++j) {
			if ((field->grid[j] & i) == i) {
				top = j;
			}
		}
		score += top;
	}
	return score;
}

/* Heuristic 3: Calculate the number of holes on the field. A hole is defined
 * as any open space with a filled space above it in the same column.
 */
static int
h3(HidamariPlayField *field)
{
	int cnt;
	size_t i, j;
	int score = 0;

	for (i = 0; i < HIDAMARI_WIDTH - 2; ++i) {
		cnt = 0;
		for (j = 0; j < HIDAMARI_HEIGHT; ++j) {
			if ((field->grid[j] & (2 << i)) == (2 << i)) {
				score += cnt;
				cnt = 0;
			} else {
				cnt += 1;
			}
		}
	}
	return score;
}

/* Main evaluation function for a given state. Each of the heuristics
 * is multiplied by a certain weight depending on how valuable it is deemed.
 */
static int
evaluate(HidamariPlayField *field, double weight[3])
{
	int score = 0;

	score += weight[0] * h1(field);
	score += weight[1] * h2(field);
	score += weight[2] * h3(field);
	return score;
}

/*
 *
 * The Main loop and plan deviser.
 *
 */

/* Given a FieldNode, trace back up the tree it was created from to allocate
 * and return a vector of actions that must be taken in order to achieve the
 * goal state from the initial state fed into the program.
 */
static Button *
mkplan(void *region, FieldNode *goal)
{
	Button *planstr;
	FieldNode *fp;
	size_t n_move = 0;
	size_t i;

	/* Move up the tree to the node where the plan will begin to be made */
	for (i = 0; i < DEPTH - PLAN_DEPTH; ++i) {
		goal = goal->parent;
	}
	for (fp = goal; fp->parent; fp = fp->parent) {
		n_move += fp->n_action;
	}
	planstr = region_alloc(region, n_move + 1);
	if (!planstr)
		return NULL;
	planstr[n_move--] = BUTTON_NONE;
	for (fp = goal; fp; fp = fp->parent) {
		for (i = 0; i < fp->n_action; ++i) {
			planstr[n_move - i] = fp->action[fp->n_action - i - 1];
		}
		n_move -= fp->n_action;
	}
	return planstr;
}

size_t
ai_size_requirement()
{
	size_t i;
	size_t n_node = 1;
	size_t size = region_align(sizeof(FieldNode));

	for (i = 0; i < DEPTH; ++i) {
		n_node *= N_BRANCH;
		size += n_node * (region_align(sizeof(FieldNode))
				+ region_align(MAX_ACTION));
	}
	/* The plan itself, along with its terminator */
	return size + region_align(DEPTH * MAX_ACTION + 1);
}

Button const *
ai_plan(void *region, double weight[3], HidamariPlayField const *init) {
	FieldNode *stack;
	FieldNode *goal;
	FieldNode *fp;
	Button *plan;

	stack = create_node(region, init);
	if (!stack)
		goto except;
	goal = NULL;
	while (stack) {
		fp = stack;
		stack = stack->next;
		if (DEPTH == fp->g) {
			/* Evaluate the current goal state for "goodness" */
			if (!goal) {
				goal = fp;
			} else if (evaluate(&fp->field, weight)
			         < evaluate(&goal->field, weight)) {
				goal = fp;
			}
		} else {
			if (0 > expand(region, &stack, fp))
				goto except;
		}
	}
	plan = mkplan(region, goal);
	if (!plan)
		goto except;
	return plan;

except:
	fprintf(stderr, "error: Ran out of memory during AI planning\n");
	exit(1);
}
