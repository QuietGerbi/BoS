#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <errno.h>
#include <linux/futex.h> 
#include <sys/syscall.h>
#include <unistd.h>
#include "my_mutex.h"

void my_mutex_init(my_mutex_t *mutex){
    mutex->lock = 1;
}

void my_mutex_lock(my_mutex_t *mutex){
    long err;

    while(1){
        int one = 1;
        if (atomic_compare_exchange_strong(&mutex->lock, &one, 0))
            break;

        err = syscall(SYS_futex, &mutex->lock, FUTEX_WAIT, 0, NULL, NULL, 0);
        if (err == -1 && errno != EAGAIN && errno != EINTR) {
            printf("my_mutex_lock: syscall FUTEX_WAIT failed");
            abort();
        }
    }
}

void my_mutex_unlock(my_mutex_t *mutex){ 
    int zero = 0;

    if (atomic_compare_exchange_strong(&mutex->lock, &zero, 1)) {
        long err;
        err = syscall(SYS_futex, &mutex->lock, FUTEX_WAKE, 1, NULL, NULL, 0);
        if (err == -1) {
            printf("my_mutex_unlock: syscall FUTEX_WAKE failed");
            abort();
        }
    }
}