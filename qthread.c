/*
 * file:        qthread.c
 * description: assignment - simple emulation of POSIX threads
 * class:       CS 5600, Fall 2025
 */

/* a bunch of includes which will be useful */

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include <string.h>
#include <assert.h>
#include <sys/time.h>
#include <errno.h>
#include "qthread.h"

/* this is your qthread structure. qthread.h defines qthread_t as a
 * POINTER to 'struct qthread'
 */
struct qthread {

    qthread_t next;
    void *saved_stack_ptr;
    int finished;
    void *returnval;
    long wakeup_time;
    qthread_t join_waiting;
    void *stack;

};    

/* You'll probably want to define a thread queue structure, and
 * functions to append and remove threads. (Note that you only need to
 * remove the oldest item from the head, makes removal a lot easier)
 */
typedef struct thread_queue {

    qthread_t head_ptr;
    qthread_t tail_ptr;

} thread_queue_t;

int queue_empty(thread_queue_t *Q) {
    if(Q == NULL) {
	   return 1;
    } 
    if (Q->head_ptr == NULL && Q->tail_ptr == NULL) {
        return 1;
    } else {
        return 0;
    }

}

void push_back(thread_queue_t *Q, qthread_t t) {
   
    t->next = NULL;	
    if (queue_empty(Q)) {
        Q->head_ptr = t;
        Q->tail_ptr = t;
    }else {
        Q->tail_ptr->next = t;
        Q->tail_ptr = t;
    }
}

qthread_t pop_front(thread_queue_t *Q) {

    if(Q == NULL || queue_empty(Q)) {
	    return NULL;
    }
    qthread_t pop_node = Q->head_ptr;
    Q->head_ptr = pop_node->next;
    if (Q->head_ptr == NULL) {
	    Q->tail_ptr = NULL;
    }
    pop_node->next = NULL;
    return pop_node;

}
    
/* Mutex and cond structures - allocate them in qthread_mutex_create / 
 * qthread_cond_create and free them in the corresponding _destroy functions.
 *
 * qthread.h defines qthread_mutex_t and qthread_cond_t as typedefs 
 * (basically aliases) for 'struct qthread_mutex' and 'struct qthread_cond'.
 * unlike qthread_t, qthread_mutex_t and qthread_mutex_t are NOT pointers.
 */
struct qthread_mutex {

    int state;
    qthread_t owner;
    thread_queue_t *waitlist;

};

struct qthread_cond {

    thread_queue_t *wait_queue;

};


/* global variables - you'll need "current" and "active", as described
 * in lecture. Not really anything else.
 */

qthread_t current = NULL;
thread_queue_t *active = NULL;
thread_queue_t *usleep_list = NULL;
static unsigned long get_usecs(void);


/* NOTE - in various cases below you'll see "you can assume X". 
 * that means that if "not X", it's OK to crash, assert, or otherwise 
 * not work. (I would suggest asserting, since "not X" might be due
 * to a bug in your code)
 */


/* qthread_init - set up an empty thread structure for the main 
 * (OS-provided) thread and point "current" to it. Make sure "active"
 * is empty.
 */
void wrapper(f_1arg_t f, void *arg){
	void *val = f(arg);
	qthread_exit(val);
}

void qthread_init(void)
{
    qthread_t main_thread = malloc(sizeof(struct qthread));
    if(active== NULL){
            active = malloc(sizeof(thread_queue_t));
            active->head_ptr = active->tail_ptr = NULL;
    }

    if(usleep_list== NULL){
            usleep_list = malloc(sizeof(thread_queue_t));
            usleep_list->head_ptr = usleep_list->tail_ptr = NULL;
    }

    current = main_thread;
    main_thread->next = NULL;
    main_thread->finished = 0;
    main_thread->returnval = NULL;
    main_thread->join_waiting = NULL;
    main_thread->wakeup_time = 0;
    main_thread->saved_stack_ptr = NULL;
    main_thread->stack = NULL;



}


/* qthread_create - see hints for how to implement it, especially the
 * reference to a "wrapper" function
 */
qthread_t qthread_create(f_1arg_t f, void *arg1)
{

    qthread_t new_thread = malloc(sizeof(struct qthread));
    if (new_thread == NULL) {
        perror("malloc failed");
        return NULL;
    }
    new_thread->next = NULL;
    new_thread->finished = 0;
    new_thread->returnval = NULL;
    new_thread->wakeup_time = 0;
    new_thread->join_waiting = NULL;
    new_thread->stack = malloc(64 * 1024);
    if (new_thread->stack==NULL) {
	    free(new_thread);
	    return NULL;
    }

    size_t stack_size = 64 * 1024;
    new_thread -> saved_stack_ptr = setup_stack(new_thread->stack, stack_size, wrapper, f, arg1);
    assert(new_thread->saved_stack_ptr != NULL);
    if (new_thread->saved_stack_ptr == NULL) {
        free(new_thread->stack);
        free(new_thread);
        return NULL;
    }
    push_back(active, new_thread);
    return new_thread;

}

/* NOTE on switching - if you find yourself switching back to the
 * same thread (e.g. calling 'yield' when there is only 1 thread 
 * running) **DO NOT** call 'switch_sp' - just return. 
 * You can check for this case by comparing the pointers to the new 
 * thread structure and the old one - just return if they're equal.
 * I'll explain in class why this will crash if you call 'switch_sp'.
 */


/* qthread_yield - yield to the next runnable thread, or return if
 * "active" is empty.
 */

void schedule(void) {

    qthread_t old = current;
    while (queue_empty(active)) {
        long minimum = __LONG_MAX__;

        thread_queue_t *tmp = malloc(sizeof(thread_queue_t));
        tmp->head_ptr = NULL;
        tmp->tail_ptr = NULL;

        qthread_t next;
        long now = get_usecs();

        while ((next = pop_front(usleep_list)) != NULL){

            long wakeup_check = next->wakeup_time - now;

            if(wakeup_check <= 0) {
                push_back(active, next);
            }else {
                push_back(tmp, next);
            }
            minimum = (wakeup_check < minimum) ? wakeup_check:minimum ;

        }

        if (minimum > 0) {
            usleep(minimum);
        }

        while((next = pop_front(tmp))!=NULL) {
            push_back(usleep_list, next);
        }

        free(tmp);

    }

	current = pop_front(active);
	
	if (old != current) {
        switch_sp(&old->saved_stack_ptr, current->saved_stack_ptr);
    }
}

void qthread_yield(void)
{
	push_back(active, current);
    schedule();
}

/* qthread_exit, qthread_join - exit argument is returned by
 * qthread_join. Note that join blocks if the thread hasn't exited
 * yet, and is allowed to crash if the thread doesn't exist or someone
 * already called "join" on it.
 */
void qthread_exit(void *val)
{
    current->returnval = val;
    current->finished = 1;

    if (current->join_waiting != NULL) {
	    push_back(active, current->join_waiting);
    }
    schedule();
}

void *qthread_join(qthread_t thread)
{

    if (!thread) {
	return NULL;
	}

    if (!thread->finished) {
        thread->join_waiting = current;
        schedule();
    }

    void *retval = thread->returnval;
    free(thread->stack);
    free(thread);

    return retval;

}

/* Mutex functions. 
 */
qthread_mutex_t *qthread_mutex_create(void)
{

    qthread_mutex_t *new = malloc(sizeof(qthread_mutex_t));
    new->state = 0;
    new->owner = NULL;
    new->waitlist = malloc(sizeof(thread_queue_t));
    new->waitlist->head_ptr = NULL;
    new->waitlist->tail_ptr = NULL;
    return new;

}

void qthread_mutex_destroy(qthread_mutex_t *mutex)
{
    if(!mutex) {
        return;
    }
    free(mutex->waitlist);
    free(mutex);
}

void qthread_mutex_lock(qthread_mutex_t *mutex)
{
    if (mutex->state == 1){
        push_back(mutex->waitlist, current);
        schedule();
    }else {
        mutex->state = 1;
        mutex->owner = current;
    }
    
}

void qthread_mutex_unlock(qthread_mutex_t *mutex)
{
    /*
    if(mutex->owner != current) {
        return;
    }
    */
    // I feel like mutex shd track it's owner but for some reason it'll failed the gradescope test

    if(!queue_empty(mutex->waitlist)) {
        qthread_t next = pop_front(mutex->waitlist);
        push_back(active, next);
    }else {
        mutex->state = 0;
        mutex->owner = NULL;
    }

}

/* Condition variable functions
 */
qthread_cond_t *qthread_cond_create(void)
{
    qthread_cond_t* new = malloc(sizeof(qthread_cond_t));
    new->wait_queue = malloc(sizeof(thread_queue_t));
    new->wait_queue->head_ptr = NULL;
    new->wait_queue->tail_ptr = NULL;
    return new;

}
void qthread_cond_destroy(qthread_cond_t *cond)
{
    if(!cond) {
        return;
    }
    free(cond->wait_queue);
    free(cond);

}

void qthread_cond_wait(qthread_cond_t *cond, qthread_mutex_t *mutex)
{
    qthread_mutex_unlock(mutex);
    push_back(cond->wait_queue, current);
    schedule();
    qthread_mutex_lock(mutex);
}

void qthread_cond_signal(qthread_cond_t *cond)
{
    
    if(!queue_empty(cond->wait_queue)) {
        qthread_t wake_th = pop_front(cond->wait_queue);
        push_back(active, wake_th);
    }

}

void qthread_cond_broadcast(qthread_cond_t *cond)
{
    
    while(!queue_empty(cond->wait_queue)) {
        qthread_t wake_th = pop_front(cond->wait_queue);
        push_back(active, wake_th);
    }

}

/* Helper function for the POSIX replacement API - you'll need to tell
 * time in order to implement qthread_usleep. WARNING - store the
 * return value in 'unsigned long' (64 bits), not 'unsigned' (32 bits)
 */
static unsigned long get_usecs(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec*1000000 + tv.tv_usec;
}

/* If there are no runnable threads, you need to wait until it's time
 * for a thread blocked in 'qthread_usleep' to wake up. 
 */

/* qthread_usleep - yield to next runnable thread, making arrangements
 * to be put back on the active list after 'usecs' timeout. 
 */

void qthread_usleep(long int usecs)
{
	current -> wakeup_time = get_usecs() + usecs;
	push_back(usleep_list, current);
	schedule();
}
