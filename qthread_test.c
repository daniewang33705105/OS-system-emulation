/*
 * file:        test.c
 * description: Lab 3 test framework
 *              CS 5600 Lab 3, Fall 2025
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdint.h>
#include "qthread.h"
/************************************************************************

NOTE 1 - only one thread can run at a time, so after creating a thread
you typically have to call yield() to give it a chance to run.

NOTE 2 - in the first 3 tests I'm deliberately ignoring the return value
from qthread_create, because I'm assuming you may not have written 
qthread_join yet. (and if I don't call it, the compiler complains about 
an unused variable)

************************************************************************/

/* test1 - simplest thread creation test
 * requires: qthread_create, qthread_yield. thread func returns
 */
bool test1_flag = false;
void *test1_fn(void *unused)
{
    test1_flag = true;
    qthread_yield();
    return NULL;
}

void test1(void)
{
    qthread_create(test1_fn, NULL);
    qthread_yield();            /* give it a chance to run */
    assert(test1_flag);
}

/* test2 - simple thread creation, test that exit yields
 */
bool test2_flag = false;
void *test2_fn(void *unused)
{
    test2_flag = true;
    qthread_exit(NULL);         /* doesn't call yield() */
    assert(false);              /* should not be reached */
    return NULL;                /* remove compiler warning */
}

void test2(void)
{
    qthread_create(test2_fn, NULL);
    qthread_yield();            /* give it a chance to run */
    assert(test2_flag);
}

/* test3 - like test2, but return NULL instead of exit
 */
bool test3_flag = false;
void *test3_fn(void *unused)
{
    test3_flag = true;
    return NULL;                /* doesn't call yield() */
}

void test3(void)
{
    qthread_create(test3_fn, NULL);
    qthread_yield();            /* give it a chance to run */
    assert(test3_flag);
}

unsigned char test4_flag = 0;
qthread_mutex_t *mutex;

void *thread_func1(void *arg) {
	qthread_mutex_lock(mutex);
	test4_flag |= 0x22;
	qthread_mutex_unlock(mutex);
	return NULL;
}

void *thread_func2(void *arg) {
        qthread_mutex_lock(mutex);
        test4_flag |= 0x44;
        qthread_mutex_unlock(mutex);
        return NULL;
}

void *thread_func3(void *arg) {
        qthread_mutex_lock(mutex);
        test4_flag |= 0x88;
        qthread_mutex_unlock(mutex);
        return NULL;
}

void test4(void) {
	mutex = qthread_mutex_create();
	test4_flag = 0;

	qthread_t th1 = qthread_create(thread_func1, NULL);
	qthread_t th2 = qthread_create(thread_func2, NULL);
	qthread_t th3 = qthread_create(thread_func3, NULL);

	qthread_join(th1);
	qthread_join(th2);
	qthread_join(th3);
	assert(test4_flag == 0xEE);
}
static qthread_cond_t *cv;
static int shared_val = 0;
void *wait_thread(void *arg){
	qthread_mutex_lock(mutex);
	while (shared_val == 0) {
		qthread_cond_wait(cv, mutex);
	}
	shared_val = 10;
	qthread_mutex_unlock(mutex);
	return NULL;
}

void *signal_thread(void *arg){
	qthread_mutex_lock(mutex);
	shared_val = 1;
	qthread_cond_signal(cv);
	qthread_mutex_unlock(mutex);
	return NULL;
}

void test5(void) {
	mutex = qthread_mutex_create();
	cv = qthread_cond_create();
	shared_val = 0;

	qthread_t wait = qthread_create(wait_thread, NULL);
	qthread_t signal = qthread_create(signal_thread,NULL);
	qthread_join(signal);
	qthread_join(wait);

	assert(shared_val == 10);
}

int sleep_step;
void *test_sleep1(void *arg) {
	qthread_usleep(10000);
	sleep_step = 1;
	return NULL;
}

void *test_sleep2(void *arg) {
	qthread_usleep(5000);
	assert(sleep_step == 0);
	sleep_step = 2;
	return NULL;
}

void test6() {
	sleep_step = 0;

	qthread_t sleep1 = qthread_create(test_sleep1, NULL);
	qthread_t sleep2 = qthread_create(test_sleep2, NULL);

	qthread_join(sleep1);
	qthread_join(sleep2);

	assert(sleep_step == 1);
}

void *test7_fn1 (void *arg) {
	qthread_mutex_lock(mutex);
	qthread_mutex_unlock(mutex);
	return (void*)50;
}

void *test7_fn2 (void *arg) {
	qthread_mutex_lock(mutex);
	qthread_mutex_unlock(mutex);
	return (void*)10;
}

void test7 (void) {
	qthread_t th1 = qthread_create(test7_fn1,NULL);
	qthread_t th2 = qthread_create(test7_fn2,NULL);

	qthread_join(th1);
	intptr_t val =(intptr_t)qthread_join(th2);
	assert(val == 10);
}
/* additional tests to consider:
 * - th = create(), join(th)
 * - create, exit(val), val2 = join(), assert(val == val2)
 * - test join before exit (parent calls create then join)
 *   test after exit (parent calls create, yield, yield, join)
 * - create 2 threads, join each, verify join returns correct value
 */

/* mutex:
 * - create mutex, lock it, unlock it, destroy it
 * - create mutex, lock it, start thread which does /lock/flag=T/unlock,
 *   yield, check flag=F, unlock, yield, check flag=T, join
 * - similar test, but with 2 other threads. 
 * - 2 threads, verify they are granted lock in correct order
 */

/* cond var:
 * - create cv, signal it (no waiters), destroy it
 * - create cv, create thread that waits on cv then sets flag=T, yield
 *   and check flag==F, signal+yield and check flag=T
 * - signal releases one thread:
 *    - create cv, 2 threads that wait on cv then do flag++. 
 *    - signal cv, yield, check flag=1. 
 *    - signal again, yield, check flag=2
 * - wait unlocks mutex:
 *    - parent locks m, starts thread 1, yield
 *    - thread 1 calls wait(c, m)
 *    - parent starts thread 2 {lock(m), flag=T, unlock(m)}, then yields
 *    - parent checks flag=T. Then cleanup (signal, join, etc.)
 * - broadcast wakes all waiting threads: 
 *    - exercise for the reader
 */
int main(int argc, char** argv)
{
    qthread_init();
    test1();
    test2();
    test3();
    test4();
    test5();
    test6();
    test7();
    printf("PASSED\n");         /* if we didn't crash in an assert */
}
