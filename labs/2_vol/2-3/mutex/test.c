#include "linked_list_mutex.h"

#define MODE_GR 0
#define MODE_LE 1
#define MODE_EQ 2

atomic_long inc_num_le;
atomic_long inc_num_eq;
atomic_long inc_num_gr;

atomic_long swaps_num;

typedef struct {
    Storage *storage;
    int mode; 
} ReaderArgs;

void *list_monitor(void *arg)
{
	printf("qmonitor: [%d %d %d]\n", getpid(), getppid(), gettid());

	while (1) {
		printf("le=%ld gr=%ld eq=%ld swaps=%ld\n",
               atomic_load(&inc_num_le),
               atomic_load(&inc_num_gr),
               atomic_load(&inc_num_eq),
               atomic_load(&swaps_num));
		sleep(1);
	}

	return NULL;
}

void *reader(void *arg)
{
    ReaderArgs *args = (ReaderArgs *)arg;

    while(1)
    {
        storage_count_pairs(args->storage, args->mode);
        switch (args->mode) {
            case MODE_LE:
                atomic_fetch_add(&inc_num_le, 1);
                break;
            case MODE_GR:
                atomic_fetch_add(&inc_num_gr, 1);
                break;
            case MODE_EQ:
                atomic_fetch_add(&inc_num_eq, 1);
                break;
        }
    }

    return NULL;
}

void *swapper(void *arg)
{
    Storage *list = (Storage *)arg;

    while(1)
    {
        long n = storage_swap(list);
        atomic_fetch_add(&swaps_num, n);
    }

    return NULL;
}

int main()
{
    srand((unsigned int)time(NULL));
    Storage *list = storage_init(100000);

    pthread_t threads[7];

    ReaderArgs args[3] = {
        { .storage = list, .mode = MODE_LE },
        { .storage = list, .mode = MODE_GR },
        { .storage = list, .mode = MODE_EQ}
    };

    for (int i = 0; i < 3; i++)
    {
        pthread_create(&threads[i], NULL, reader, &args[i]);
    }
    
    for (int i = 3; i < 6; i++)
    {
        pthread_create(&threads[i], NULL, swapper, list);
    }

    pthread_create(&threads[6], NULL, list_monitor, NULL);

    for (int i = 0; i < 7; i++)
    {
        pthread_join(threads[i], NULL);
    }

    return 0;
}