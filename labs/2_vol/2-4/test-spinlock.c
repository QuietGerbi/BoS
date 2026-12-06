#include <pthread.h>
#include <stdio.h>
#include "my_spinlock.h"

#define ITER 1000000

my_spinlock_t spinlock;
long counter = 0; 

void *worker(void *arg) {
    (void)arg;
    for (long i = 0; i < ITER; i++) {
        my_spinlock_lock(&spinlock);
        counter++;
        my_spinlock_unlock(&spinlock);
    }
    return NULL;
}

int main(void) {
    my_spinlock_init(&spinlock);

    pthread_t a, b;
    pthread_create(&a, NULL, worker, NULL);
    pthread_create(&b, NULL, worker, NULL);
    pthread_join(a, NULL);
    pthread_join(b, NULL);

    printf("counter = %ld, expected = %d -> %s\n",
           counter, 2 * ITER,
           counter == 2L * ITER ? "OK" : "FAIL");
    return counter == 2L * ITER ? 0 : 1;
}