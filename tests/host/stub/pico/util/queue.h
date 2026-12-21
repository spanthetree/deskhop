#pragma once
#include <stdbool.h>
typedef struct { int unused; } queue_t;
bool queue_try_add(queue_t *, const void *);
bool queue_try_peek(queue_t *, void *);
bool queue_try_remove(queue_t *, void *);
