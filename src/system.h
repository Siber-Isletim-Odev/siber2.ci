#ifndef SYSTEM_H
#define SYSTEM_H
#include "common/utils.h"
#include <stdbool.h>
#include <stdio.h>
#define MAX_WORKERS 64
#define NONE (-1)

typedef struct {
    int *data;
    // head sıradaki öğenin indisi. owner, tamponu tutan iş parçacığının
    // indisi, tampon serbestse NONE.
    int capacity, head, count, owner;
    long long added, removed;
    pthread_cond_t changed;
} Buffer;

typedef enum { RUN, EMPTY, FULL, LOCK, GATE, DONE } State;
typedef struct System System;
typedef struct {
    System *sys;
    char id[12];
    int index, input, output, ms;
    pthread_t tid;
    // İzleyici, kimin hangi tamponu beklediğini state ve target'tan okur.
    // Bu iki alanı sistemin mutex'i altında birlikte güncelliyoruz.
    State state;
    int target;
    bool paired, attempted, backoff;
    long long puts, gets, waits, entries, contentions;
    int64_t blocked, mutex_ns;
} Worker;

struct System {
    pthread_mutex_t mutex;
    pthread_cond_t start_cv, pair_cv;
    Buffer buffers[2];
    Worker workers[MAX_WORKERS];
    // ready tüm iş parçacıklarını sayar. arrived yalnızca
    // üçüncü deneydeki iki aktarıcının buluştuğu aşamada kullanılır.
    int n, duration, ready, arrived;
    char pair[2][12];
    bool started, stop, in_cycle, stalled;
    int64_t start, end;
    long long cycles, stalls;
    FILE *log;
};

bool parse_config(System *s, const char *path);
void event(System *s, const char *fmt, ...);
void enter(Worker *w);
bool active(System *s);
void leave(System *s);
void wait_for(Worker *w, State state, int buffer, pthread_cond_t *cv);
bool transfer(Worker *w, bool put, int *value);
void reserve(Worker *w, int b);
void release(Worker *w, int b);
void paired_transfer(Worker *w);
void inspect_graph(System *s);
void *worker_main(void *arg);
void produce(Worker *w);
void consume(Worker *w);
bool pause_worker(Worker *w);
bool report(System *s, const char *path, double cpu);
#endif
