#include "threadtools.h"
#include <sys/signal.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

void assign_jmp_buf(jmp_buf *dest, jmp_buf *src) {
    // usage: assign_jmp_buf(&dest, &src);
    // If src is NULL, dest will be set to all zeros.
    // otherwise, dest will be set to the value of src.
    if (dest == NULL) {
        fprintf(stderr, "Error: NULL pointer passed to assign_jmp_buf\n");
        exit(EXIT_FAILURE);
    }
    if (src == NULL) {
        memset(dest, 0, sizeof(jmp_buf));
    } else {
        memcpy(dest, src, sizeof(jmp_buf));
    }
}

static struct tcb *get_task(void) {
    struct tcb *t = dequeue(&ready_queue_high);
    if (t == NULL) {
        t = dequeue(&ready_queue_low);
    }
    return t;
}

static void put_back(struct tcb *t) {
    if (t->priority == 0) {
        enqueue(&ready_queue_high, t);
    } else {
        enqueue(&ready_queue_low, t);
    }
}

static int switch_worker(void) {
    for (int offset = 1; offset <= num_worker; offset++) {
        int next_id = (CURRENT_WORKER_ID + offset) % num_worker;
        if (workers[next_id]->has_job) {
            CURRENT_WORKER_ID = next_id;
            CURRENT_TASK = workers[next_id]->current_task;
            return 1;
        }
    }
    CURRENT_TASK = NULL;
    return 0;
}

/*
 * Print out the signal you received.
 * If SIGALRM is received, reset the alarm here.
 * After handling a scheduling signal, hand control back to the scheduler.
 */
void sighandler(int signo) {
    sigprocmask(SIG_SETMASK, &base_mask, NULL);
    if (signo == SIGTSTP) {
        printf("Caught SIGTSTP\n");
        longjmp(sched_buf, SCHED_TSTP);
    } else if (signo == SIGALRM) {
        printf("Caught SIGALRM\n");
        alarm(timeslice);
        longjmp(sched_buf, SCHED_ALRM);
    }
}

/*
 * Prior to calling this function, both SIGTSTP and SIGALRM should be blocked.
 */
void scheduler() {
    int status = setjmp(sched_buf);
    sigprocmask(SIG_SETMASK, &base_mask, NULL);

    if (status == 0) {
        // Start scheduling: Workers 0, 1, ... each take a task
        for (int w = 0; w < num_worker; w++) {
            struct tcb *t = get_task();
            if (t == NULL) {
                break;
            }
            workers[w]->current_task = t;
            workers[w]->has_job = 1;
        }
        if (workers[0]->has_job) {
            CURRENT_WORKER_ID = 0;
            CURRENT_TASK = workers[0]->current_task;
        } else {
            printf("All tasks have completed. Exiting program.\n");
            exit(0);
        }
    } else if (status == SCHED_ALRM) {
        // SIGALRM: keep current task on worker, rotate to next busy worker
        if (!switch_worker()) {
            printf("All tasks have completed. Exiting program.\n");
            exit(0);
        }
    } else if (status == SCHED_TSTP) {
        // SIGTSTP: flip priority -> put back -> refill current worker -> switch
        struct tcb *t = workers[CURRENT_WORKER_ID]->current_task;
        t->priority = (t->priority == 0) ? 1 : 0;
        put_back(t);

        struct tcb *next_t = get_task();
        if (next_t != NULL) {
            workers[CURRENT_WORKER_ID]->current_task = next_t;
            workers[CURRENT_WORKER_ID]->has_job = 1;
        } else {
            workers[CURRENT_WORKER_ID]->current_task = NULL;
            workers[CURRENT_WORKER_ID]->has_job = 0;
        }

        if (!switch_worker()) {
            printf("All tasks have completed. Exiting program.\n");
            exit(0);
        }
    } else if (status == SCHED_RETURN) {
        // Return: wake waiting tasks in original order -> free worker -> refill from Worker 0 -> switch
        int finished_id = CURRENT_TASK->id;
        free(CURRENT_TASK);
        CURRENT_TASK = NULL;

        int n = waiting_queue.size;
        for (int i = 0; i < n; i++) {
            struct tcb *t = dequeue(&waiting_queue);
            if (t->waiting_for == finished_id) {
                t->waiting_for = -1;
                put_back(t);
            } else {
                enqueue(&waiting_queue, t);
            }
        }

        workers[CURRENT_WORKER_ID]->current_task = NULL;
        workers[CURRENT_WORKER_ID]->has_job = 0;

        for (int w = 0; w < num_worker; w++) {
            if (!workers[w]->has_job) {
                struct tcb *t = get_task();
                if (t == NULL) {
                    break;
                }
                workers[w]->current_task = t;
                workers[w]->has_job = 1;
            }
        }

        if (!switch_worker()) {
            printf("All tasks have completed. Exiting program.\n");
            exit(0);
        }
    } else if (status == SCHED_JOIN) {
        // Join (target not finished): enqueue to waiting -> refill current worker -> switch
        enqueue(&waiting_queue, CURRENT_TASK);

        struct tcb *next_t = get_task();
        if (next_t != NULL) {
            workers[CURRENT_WORKER_ID]->current_task = next_t;
            workers[CURRENT_WORKER_ID]->has_job = 1;
        } else {
            workers[CURRENT_WORKER_ID]->current_task = NULL;
            workers[CURRENT_WORKER_ID]->has_job = 0;
        }

        if (!switch_worker()) {
            printf("All tasks have completed. Exiting program.\n");
            exit(0);
        }
    }

    if (CURRENT_TASK->has_env) {
        longjmp(CURRENT_TASK->environment, 1);
    } else {
        longjmp(workers[CURRENT_WORKER_ID]->tmp_env, 1);
    }
}
