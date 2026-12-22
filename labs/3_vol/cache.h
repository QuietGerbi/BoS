#ifndef CACHE_H
#define CACHE_H

#include <pthread.h>
#include "constants.h"
#include "proxy.h"

typedef struct cache_entry cache_entry_t;

typedef struct block {
    char data[BUFFER_SIZE];
    size_t size;
    struct block *next;
} block_t;

struct cache_entry {
    http_request_t request;
    block_t *first;
    block_t *last;
    int done;               
    int failed;               
    int refs;                 
    pthread_cond_t changed;   
    cache_entry_t *next;
};

cache_entry_t *cache_get(const http_request_t *request);
void cache_append(cache_entry_t *entry, block_t *block);
void cache_finish(cache_entry_t *entry, int failed);
void send_cached(int client_sock, cache_entry_t *entry);
void cache_release(cache_entry_t *entry);

#endif
