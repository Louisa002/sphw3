#include "threadtools.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// Tasks must explicitly call worker_return(val), worker_yield(), or worker_join(task_id). No natural returns allowed.

static int is_prime(int n) {
    if (n < 2) {
        return 0;
    }
    for (int d = 2; d * d <= n; d++) {
        if (n % d == 0) {
            return 0;
        }
    }
    return 1;
}

void worker_main(int worker_id) {
    // worker init
    worker_init(worker_id);
    while (1) {
        // worker got task id, task type, task args
        if (CURRENT_TASK->type == 1) {
            // Fibonacci
            CURRENT_TASK->i++;
            if (CURRENT_TASK->i <= 2) {
                CURRENT_TASK->x = CURRENT_TASK->y = 1;
            } else {
                /* We don't need to save tmp, so it's safe to declare it locally. */
                int tmp = CURRENT_TASK->y;
                CURRENT_TASK->y = CURRENT_TASK->x + CURRENT_TASK->y;
                CURRENT_TASK->x = tmp;
            }
            printf("[Worker %d]Task %d (Fibonacci): f(%d) = %d\n", CURRENT_WORKER_ID, CURRENT_TASK->id, CURRENT_TASK->i, CURRENT_TASK->y);
            sleep(1);
            if (CURRENT_TASK->i == CURRENT_TASK->arg) {
                worker_return(CURRENT_TASK->y);
            } else {
                worker_yield();
            }
        } else if (CURRENT_TASK->type == 2) {
            // Factorial
            CURRENT_TASK->i++;
            if (CURRENT_TASK->i == 1) {
                CURRENT_TASK->x = 1;
            } else {
                CURRENT_TASK->x *= CURRENT_TASK->i;
            }
            printf("[Worker %d]Task %d (Factorial): %d! = %d\n", CURRENT_WORKER_ID, CURRENT_TASK->id, CURRENT_TASK->i, CURRENT_TASK->x);
            sleep(1);
            if (CURRENT_TASK->i == CURRENT_TASK->arg) {
                worker_return(CURRENT_TASK->x);
            } else {
                worker_yield();
            }
        } else if (CURRENT_TASK->type == 3) {
            // Find nth prime
            CURRENT_TASK->i++;
            int candidate = (CURRENT_TASK->x < 2) ? 2 : CURRENT_TASK->x + 1;
            while (!is_prime(candidate)) {
                candidate++;
            }
            CURRENT_TASK->x = candidate;
            printf("[Worker %d]Task %d (Prime): Found #%d -> %d\n", CURRENT_WORKER_ID, CURRENT_TASK->id, CURRENT_TASK->i, CURRENT_TASK->x);
            sleep(1);
            if (CURRENT_TASK->i == CURRENT_TASK->arg) {
                worker_return(CURRENT_TASK->x);
            } else {
                worker_yield();
            }
        } else if (CURRENT_TASK->type == 4) {
            // Adder
            if (CURRENT_TASK->i == 0) {
                CURRENT_TASK->i = 1;
                int a = (CURRENT_TASK->arg >> 16) & 0xFFFF;
                printf("[Worker %d]Task %d (Adder): Waiting for target#%d value...\n", CURRENT_WORKER_ID, CURRENT_TASK->id, a);
                worker_join(a);
            }
            if (CURRENT_TASK->i == 1) {
                CURRENT_TASK->i = 2;
                int b = CURRENT_TASK->arg & 0xFFFF;
                printf("[Worker %d]Task %d (Adder): Waiting for target#%d value...\n", CURRENT_WORKER_ID, CURRENT_TASK->id, b);
                worker_join(b);
            }
            int a = (CURRENT_TASK->arg >> 16) & 0xFFFF;
            int b = CURRENT_TASK->arg & 0xFFFF;
            int sum = task_return_values[a] + task_return_values[b];
            printf("[Worker %d]Task %d (Adder): target#%d + target#%d = %d\n", CURRENT_WORKER_ID, CURRENT_TASK->id, a, b, sum);
            sleep(1);
            worker_return(sum);
        } else {
            fprintf(stderr, "Error: Unknown task type %d.\n", CURRENT_TASK->type);
            worker_return(-1);
        }
    }
}
