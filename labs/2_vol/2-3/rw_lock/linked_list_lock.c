#include "linked_list_lock.h"

#define MODE_GR 0
#define MODE_LE 1
#define MODE_EQ 2

Storage *storage_init(int n)
{
    if (!n)
    {
        printf("n must be greater than 0\n");
        return NULL;
    }

    Storage *s = (Storage *)malloc(sizeof(Storage));
    if (!s)
    {
        printf("Cannot allocate memory for a linked list\n");
		abort();
    }

    s->first = NULL;

    for (int i= 0; i < n; i++)
    {
        Node *new_node = (Node *)malloc(sizeof(Node));
        if (!new_node)
        {
            printf("Cannot allocate memory for a linked list node\n");
            storage_destroy(s);
            abort();
        }

       int len = rand() % 99;
        memset(new_node->value, 'a', len);
        new_node->value[len] = '\0';
        new_node->next = s->first;
        new_node->len = len;
        int err = pthread_rwlock_init(&new_node->sync, NULL);
        if (err!=0)
        {
            printf("rwlock initialize failed\n");
            abort();
        }
        s->first = new_node; 
    }

    return s;
}

void storage_destroy(Storage *s)
{
    if (!s)
    {   
        printf("no storage\n");
        return;
    }

    Node *current = s->first;
    while (current)
    {
        Node *next = current->next;
        pthread_rwlock_destroy(&current->sync);
        free(current);
        current = next;
    }

    free(s);
}

int values_compare(size_t a, size_t b, int mode)
{
    switch (mode) {
        case MODE_GR: return a < b;
        case MODE_LE: return a > b;
        case MODE_EQ:  return a == b;
    }
    printf("Invalid mode\n");
    return 0;
}

long storage_count_pairs(Storage *s, int mode)
{
    long pairs = 0;
    if (!s)
    {   
        printf("no storage\n");
        return 0;
    }

    Node *current = s->first;
    if (!current)
    {
        printf("no nodes\n");
        return 0;
    }

    pthread_rwlock_rdlock(&current->sync);
    while (current != s->first)
    {
        pthread_rwlock_unlock(&current->sync);
        current = s->first;
        pthread_rwlock_rdlock(&current->sync);
    }

    Node *next = current->next;
    if (!next)
    {
        pthread_rwlock_unlock(&current->sync);
        return 0;
    }

    while (next)
    {
        pthread_rwlock_rdlock(&next->sync);

        if (values_compare(current->len, next->len, mode))
        {
            pairs++;
        }

        pthread_rwlock_unlock(&current->sync);
        current = next;
        next = current->next;
    }
    pthread_rwlock_unlock(&current->sync);
    return pairs;
}

long storage_swap(Storage *s)
{
    long swaps = 0;
    if (!s)
    {   
        printf("no storage\n");
        return 0;
    }

    Node *prev = NULL;
    Node *current = s->first;
    if (!current)
    {
        printf("no nodes\n");
        return 0;
    }

    pthread_rwlock_wrlock(&current->sync);
    while (current != s->first) 
    {
        pthread_rwlock_unlock(&current->sync);
        current = s->first;
        pthread_rwlock_wrlock(&current->sync);
    }

    while (1)
    {
        Node *next = current->next;
        if (!next)
        {
            if (prev)
            {
                pthread_rwlock_unlock(&prev->sync);
            }
            pthread_rwlock_unlock(&current->sync);
            break;
        }

        pthread_rwlock_wrlock(&next->sync);

        if (rand() % 100 < 42)
        {
            if (prev) 
            {
                prev->next = next;
            } 
            else 
            {
                s->first = next;
            }

            current->next = next->next;
            next->next = current;

            swaps++;

            pthread_rwlock_unlock(&next->sync);
            if (prev)
            {
                pthread_rwlock_unlock(&prev->sync);
            }
            prev = current;
            current = current->next;
            if (!current)
            {
                pthread_rwlock_unlock(&prev->sync);
                break;
            }
            pthread_rwlock_wrlock(&current->sync);
        }
        else 
        {
            if (prev)
            {
                pthread_rwlock_unlock(&prev->sync);
            }
            prev = current;
            current = next;
        }
    }

    return swaps;
}