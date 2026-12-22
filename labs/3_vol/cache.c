#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cache.h"

static cache_entry_t *cache = NULL;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;


cache_entry_t *cache_get(const http_request_t *request)
{
    pthread_mutex_lock(&mutex);

    for (cache_entry_t *e = cache; e; e = e->next) {
        if (!strcasecmp(e->request.host, request->host) &&
            !strcmp(e->request.port, request->port) &&
            !strcmp(e->request.path, request->path)) {
            e->refs++;
            pthread_mutex_unlock(&mutex);
            return e;
        }
    }

    cache_entry_t *entry = calloc(1, sizeof(*entry));
    if (!entry) {
        pthread_mutex_unlock(&mutex);
        return NULL;
    }

    if (pthread_cond_init(&entry->changed, NULL) != 0) {
        free(entry);
        pthread_mutex_unlock(&mutex);
        return NULL;
    }

    entry->request = *request;
    entry->refs = 2; 

    pthread_t thread;
    if (pthread_create(&thread, NULL, download_thread, entry) != 0) {
        pthread_cond_destroy(&entry->changed);
        free(entry);
        pthread_mutex_unlock(&mutex);
        return NULL;
    }

    pthread_detach(thread);
    entry->next = cache;
    cache = entry;
    pthread_mutex_unlock(&mutex);
    return entry;
}

void cache_append(cache_entry_t *entry, block_t *block)
{
    pthread_mutex_lock(&mutex);
    if (entry->last) {
        entry->last->next = block;
    } else {
        entry->first = block;
    }
    entry->last = block;
    pthread_cond_broadcast(&entry->changed);
    pthread_mutex_unlock(&mutex);
}

void cache_finish(cache_entry_t *entry, int failed)
{
    pthread_mutex_lock(&mutex);
    entry->done = 1;
    entry->failed = failed || entry->first == NULL;

    if (entry->failed) {
        if (cache == entry) {
            cache = entry->next;
        } else {
            cache_entry_t *prev = cache;
            while (prev->next != entry) {
                prev = prev->next;
            }
            prev->next = entry->next;
        }
    }
    pthread_cond_broadcast(&entry->changed);
    pthread_mutex_unlock(&mutex);

    if (entry->failed) {
        cache_release(entry); 
    }
}

void send_cached(int client_sock, cache_entry_t *entry)
{
    block_t *previous = NULL;

    while (1) {
        pthread_mutex_lock(&mutex);
        while (previous == entry->last && !entry->done) {
            pthread_cond_wait(&entry->changed, &mutex);
        }
        block_t *block = entry->first;
        if (previous) {
            block = previous->next;
        }
        int failed = entry->failed;
        pthread_mutex_unlock(&mutex);

        if (!block) {
            if (failed && !previous) {
                dprintf(client_sock, "HTTP/1.0 502 Bad Gateway\r\nContent-Length: 0\r\n\r\n");
            }
            return;
        }

        if (send_all(client_sock, block->data, block->size) == -1) {
            return;
        }
        previous = block;
    }
}

void cache_release(cache_entry_t *entry)
{
    pthread_mutex_lock(&mutex);
    entry->refs--;
    int unused = entry->refs == 0;
    pthread_mutex_unlock(&mutex);

    if (unused) {
        while (entry->first) {
            block_t *block = entry->first;
            entry->first = block->next;
            free(block);
        }
        pthread_cond_destroy(&entry->changed);
        free(entry);
    }
}
