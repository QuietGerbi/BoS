#include <stdio.h>
#include <pthread.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>     
#include <sys/types.h>  
#include <sys/syscall.h>
#include <stdatomic.h>

typedef struct Node {
    char value[100];
    struct Node* next;
    pthread_spinlock_t sync;
    size_t len;
} Node;

typedef struct Storage {
    Node *first;
} Storage;

Storage *storage_init(int n);      
void storage_destroy(Storage *s);
long storage_count_pairs(Storage *s, int mode);
long storage_swap(Storage *s);