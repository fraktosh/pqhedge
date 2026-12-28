#include "hss_thread.h"

#if defined(HSS_USE_PTHREADS)

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

struct work_item {
    void (*function)(const void *detail, struct thread_collection *col);
    void *detail;
    struct work_item *next;
};

struct thread_collection {
    pthread_mutex_t queue_lock;
    pthread_cond_t  queue_cond;
    pthread_mutex_t write_lock;
    struct work_item *head;
    struct work_item *tail;
    int shutdown;
    unsigned num_threads;
    pthread_t *threads;
};

static unsigned resolve_threads(int num_thread) {
    if (num_thread > 0) return (unsigned)num_thread;
    const char *env = getenv("HSS_THREADS");
    if (env && *env) {
        int v = atoi(env);
        if (v > 0 && v <= 256) return (unsigned)v;
    }
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    long n = (long)si.dwNumberOfProcessors;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    if (n > 0 && n <= 256) return (unsigned)n;
    return 1;
}

static void *worker_main(void *arg) {
    struct thread_collection *col = (struct thread_collection *)arg;
    for (;;) {
        pthread_mutex_lock(&col->queue_lock);
        while (!col->head && !col->shutdown) {
            pthread_cond_wait(&col->queue_cond, &col->queue_lock);
        }
        struct work_item *item = col->head;
        if (item) {
            col->head = item->next;
            if (!col->head) col->tail = NULL;
        } else if (col->shutdown) {
            pthread_mutex_unlock(&col->queue_lock);
            break;
        }
        pthread_mutex_unlock(&col->queue_lock);

        if (item) {
            item->function(item->detail, col);
            free(item->detail);
            free(item);
        }
    }
    return NULL;
}

struct thread_collection *hss_thread_init(int num_thread) {
    unsigned n = resolve_threads(num_thread);
    if (n <= 1) return 0;

    struct thread_collection *col = (struct thread_collection *)calloc(1, sizeof(*col));
    if (!col) return 0;

    col->threads = (pthread_t *)calloc(n, sizeof(pthread_t));
    if (!col->threads) {
        free(col);
        return 0;
    }
    if (pthread_mutex_init(&col->queue_lock, NULL) != 0) {
        free(col->threads);
        free(col);
        return 0;
    }
    if (pthread_mutex_init(&col->write_lock, NULL) != 0) {
        pthread_mutex_destroy(&col->queue_lock);
        free(col->threads);
        free(col);
        return 0;
    }
    if (pthread_cond_init(&col->queue_cond, NULL) != 0) {
        pthread_mutex_destroy(&col->write_lock);
        pthread_mutex_destroy(&col->queue_lock);
        free(col->threads);
        free(col);
        return 0;
    }

    unsigned created = 0;
    for (unsigned i = 0; i < n; i++) {
        if (pthread_create(&col->threads[i], NULL, worker_main, col) == 0) {
            created++;
        } else {
            break;
        }
    }
    if (created == 0) {
        pthread_cond_destroy(&col->queue_cond);
        pthread_mutex_destroy(&col->write_lock);
        pthread_mutex_destroy(&col->queue_lock);
        free(col->threads);
        free(col);
        return 0;
    }
    col->num_threads = created;
    return col;
}

void hss_thread_issue_work(struct thread_collection *collect,
            void (*function)(const void *detail,
                             struct thread_collection *col),
            const void *detail, size_t size_detail_structure) {
    if (!collect) {
        function(detail, collect);
        return;
    }
    struct work_item *item = (struct work_item *)malloc(sizeof(*item));
    void *copy = (size_detail_structure > 0) ? malloc(size_detail_structure) : NULL;
    if (!item || (size_detail_structure > 0 && !copy)) {
        free(copy);
        free(item);
        function(detail, collect);
        return;
    }
    if (size_detail_structure > 0) memcpy(copy, detail, size_detail_structure);
    item->function = function;
    item->detail = copy;
    item->next = NULL;

    pthread_mutex_lock(&collect->queue_lock);
    if (collect->tail) collect->tail->next = item;
    else collect->head = item;
    collect->tail = item;
    pthread_cond_signal(&collect->queue_cond);
    pthread_mutex_unlock(&collect->queue_lock);
}

void hss_thread_done(struct thread_collection *collect) {
    if (!collect) return;
    pthread_mutex_lock(&collect->queue_lock);
    collect->shutdown = 1;
    pthread_cond_broadcast(&collect->queue_cond);
    pthread_mutex_unlock(&collect->queue_lock);

    for (unsigned i = 0; i < collect->num_threads; i++) {
        pthread_join(collect->threads[i], NULL);
    }
    pthread_cond_destroy(&collect->queue_cond);
    pthread_mutex_destroy(&collect->write_lock);
    pthread_mutex_destroy(&collect->queue_lock);
    free(collect->threads);
    free(collect);
}

void hss_thread_before_write(struct thread_collection *collect) {
    if (collect) pthread_mutex_lock(&collect->write_lock);
}

void hss_thread_after_write(struct thread_collection *collect) {
    if (collect) pthread_mutex_unlock(&collect->write_lock);
}

unsigned hss_thread_num_tracks(int num_thread) {
    return resolve_threads(num_thread);
}

#else

struct thread_collection *hss_thread_init(int num_thread) { (void)num_thread; return 0; }
void hss_thread_issue_work(struct thread_collection *collect,
            void (*function)(const void *detail,
                             struct thread_collection *col),
            const void *detail, size_t size_detail_structure) {
    (void)size_detail_structure;
    function(detail, collect);
}
void hss_thread_done(struct thread_collection *collect) { (void)collect; }
void hss_thread_before_write(struct thread_collection *collect) { (void)collect; }
void hss_thread_after_write(struct thread_collection *collect) { (void)collect; }
unsigned hss_thread_num_tracks(int num_thread) { (void)num_thread; return 1; }

#endif
