#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <linux/futex.h> 
#include <sys/syscall.h>
#include <unistd.h>
#include <stdatomic.h>
#include "my_spinlock.h"

void my_spinlock_init(my_spinlock_t *spinlock) {
    spinlock->lock = 1;
}

void my_spinlock_lock(my_spinlock_t *spinlock) {
    while(1){
        int one = 1;
        if (atomic_compare_exchange_strong(&spinlock->lock, &one, 0))
            break;
    }
} 

void my_spinlock_unlock(my_spinlock_t *spinlock) {
    int zero = 0;
    atomic_compare_exchange_strong(&spinlock->lock, &zero, 1);
}