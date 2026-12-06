#define _GNU_SOURCE
#include <pthread.h>
#include <assert.h>

#include "queue.h"

void *qmonitor(void *arg) {
	queue_t *q = (queue_t *)arg;

	printf("qmonitor: [%d %d %d]\n", getpid(), getppid(), gettid());

	while (1) {
		queue_print_stats(q);
		sleep(1);
	}

	return NULL;
}

queue_t* queue_init(int max_count) {
	int err;

	queue_t *q = malloc(sizeof(queue_t));
	if (!q) {
		printf("Cannot allocate memory for a queue\n");
		abort();
	}

	q->first = NULL;
	q->last = NULL;
	q->max_count = max_count;
	q->count = 0;

	q->add_attempts = q->get_attempts = 0;
	q->add_count = q->get_count = 0;

	// err = pthread_spin_init(&q->lock, PTHREAD_PROCESS_PRIVATE); // #1 SPINлок 
    // if (err != 0) {
    //     fprintf(stderr, "pthread_spin_init: %s\n", strerror(err));
    //     free(q);
    //     abort();
    // }

	// err = pthread_mutex_init(&q->lock, NULL); // #2 Mutex
	// if (err != 0) {
	// 	fprintf(stderr, "pthread_mutex_init: %s\n", strerror(err));
	// 	free(q);
	// 	abort();
	// }

	// err = pthread_mutex_init(&q->lock, NULL); // #3 Condition variable
	// if (err != 0) {
	// 	fprintf(stderr, "pthread_mutex_init: %s\n", strerror(err));
	// 	free(q);
	// 	abort();
	// }

	// err = pthread_cond_init(&q->cond_add, NULL); // #3 Condition variable
	// if (err != 0) {
	// 	fprintf(stderr, "pthread_cond_init (add): %s\n", strerror(err));
	// 	free(q);
	// 	abort();
	// }

	// err = pthread_cond_init(&q->cond_get, NULL); // #3 Condition variable
	// if (err != 0) {
	// 	fprintf(stderr, "pthread_cond_init (get): %s\n", strerror(err));
	// 	free(q);
	// 	abort();
	// }

	err = sem_init(&q->sem, 0, 1); // #4 Semaphore
	if (err != 0) {
		printf("sem_init: %s\n", strerror(err));
		abort();
	}

	err = pthread_create(&q->qmonitor_tid, NULL, qmonitor, q);
	if (err) {
		printf("queue_init: pthread_create() failed: %s\n", strerror(err));
		abort();
	}

	return q;
}

void queue_destroy(queue_t *q) {
	if (q == NULL)
        return;

    // pthread_cancel(q->qmonitor_tid);
	// pthread_join(q->qmonitor_tid, NULL);

	qnode_t *tmp = q->first;
	while (tmp) {
		qnode_t *next = tmp->next;
		free(tmp);
		tmp = next;
	}

	// pthread_spin_destroy(&q->lock);  // #1 SPINлок
	// pthread_mutex_destroy(&q->lock); // #2 Mutex
	// pthread_cond_destroy(&q->cond_add); // #3 Condition variable
	// pthread_cond_destroy(&q->cond_get); // #3 Condition variable
	// pthread_mutex_destroy(&q->lock); // #3 Condition variable
	sem_destroy(&q->sem); // #4 Semaphore
	free(q);

}

int queue_add(queue_t *q, int val) {
	qnode_t *new = malloc(sizeof(qnode_t));
	if (!new) {
		printf("Cannot allocate memory for new node\n");
		abort();
	}

	new->val = val;
	new->next = NULL;

	// pthread_spin_lock(&q->lock); // #1 SPINлок
	// pthread_mutex_lock(&q->lock); // #2 Mutex
	// pthread_mutex_lock(&q->lock); // #3 Condition variable
	sem_wait(&q->sem); // #4 Semaphore

	q->add_attempts++;

	assert(q->count <= q->max_count);

	if (q->count == q->max_count)
	{
		// pthread_spin_unlock(&q->lock); // #1 SPINлок
		// pthread_mutex_unlock(&q->lock); // #2 Mutex
		sem_post(&q->sem); // #4 Semaphore
		return 0;
	}

	// while (q->count == q->max_count) { // #3 Condition variable
	// 	pthread_cond_wait(&q->cond_add, &q->lock);
	// }

	if (!q->first)
		q->first = q->last = new;
	else {
		q->last->next = new;
		q->last = q->last->next;
	}

	q->count++;
	q->add_count++;

	// pthread_spin_unlock(&q->lock); // #1 SPINлок
	// pthread_mutex_unlock(&q->lock); // #2 Mutex
	// pthread_cond_signal(&q->cond_get); // #3 Condition variable
	// pthread_mutex_unlock(&q->lock); // #3 Condition variable
	sem_post(&q->sem); // #4 Semaphore
	return 1;
}

int queue_get(queue_t *q, int *val) {
	// pthread_spin_lock(&q->lock); // #1 SPINлок
	// pthread_mutex_lock(&q->lock); // #2 Mutex
	// pthread_mutex_lock(&q->lock); // #3 Condition variable
	sem_wait(&q->sem); // #4 Semaphore

	q->get_attempts++;

	assert(q->count >= 0);

	if (q->count == 0)
	{
		// pthread_spin_unlock(&q->lock); // #1 SPINлок
		// pthread_mutex_unlock(&q->lock); // #2 Mutex
		sem_post(&q->sem); // #4 Semaphore
		return 0;
	}

	// while (q->count == 0) { // #3 Condition variable
	// 	pthread_cond_wait(&q->cond_get, &q->lock);
	// }

	qnode_t *tmp = q->first;

	*val = tmp->val;
	q->first = q->first->next;

	q->count--;
	q->get_count++;

	// pthread_spin_unlock(&q->lock); // #1 SPINлок
	// pthread_mutex_unlock(&q->lock); // #2 Mutex
	// pthread_cond_signal(&q->cond_add); // #3 Condition variable
	// pthread_mutex_unlock(&q->lock); // #3 Condition variable
	sem_post(&q->sem); // #4 Semaphore
	free(tmp);
	return 1;
}

void queue_print_stats(queue_t *q) {
	// pthread_spin_lock(&q->lock); // #1 SPINлок
	// pthread_mutex_lock(&q->lock); // #2 Mutex
	// pthread_mutex_lock(&q->lock); // #3 Condition variable
	sem_wait(&q->sem); // #4 Semaphore
	printf("queue stats: current size %d; attempts: (%ld %ld %ld); counts (%ld %ld %ld)\n",
		q->count,
		q->add_attempts, q->get_attempts, q->add_attempts - q->get_attempts,
		q->add_count, q->get_count, q->add_count -q->get_count);
	// pthread_spin_unlock(&q->lock); // #1 SPINлок
	// pthread_mutex_unlock(&q->lock); // #2 Mutex
	// pthread_mutex_unlock(&q->lock); // #3 Condition variable
	sem_post(&q->sem); // #4 Semaphore
}

