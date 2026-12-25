#include "system.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void *worker_main(void *arg) {
    Worker *w = arg;
    System *s = w->sys;
    check(pthread_mutex_lock(&s->mutex), "start_lock");
    ++s->ready;
    check(pthread_cond_broadcast(&s->start_cv), "ready");
    while (!s->started)
        check(pthread_cond_wait(&s->start_cv, &s->mutex), "start_wait");
    leave(s);
    if (w->input == NONE) produce(w);
    else consume(w);
    check(pthread_mutex_lock(&s->mutex), "done_lock");
    w->state = DONE;
    leave(s);
    return NULL;
}

static void setup(System *s) {
    check(pthread_mutex_init(&s->mutex, NULL), "mutex_init");
    check(pthread_cond_init(&s->start_cv, NULL), "start_init");
    check(pthread_cond_init(&s->pair_cv, NULL), "pair_init");
    for (int i = 0; i < 2; ++i) {
        Buffer *q = &s->buffers[i];
        q->owner = NONE;
        check(pthread_cond_init(&q->changed, NULL), "cond_init");
        if (q->capacity) {
            q->data = calloc((size_t)q->capacity, sizeof(int));
            if (!q->data) check(errno, "calloc");
        }
    }
    for (int i = 0; i < s->n; ++i) {
        Worker *w = &s->workers[i];
        check(pthread_create(&w->tid, NULL, worker_main, w), "pthread_create");
    }
}

static double simulate(System *s) {
    check(pthread_mutex_lock(&s->mutex), "main_lock");
    // Son iş parçacığı da hazır olunca herkes için süreyi başlatıyoruz.
    while (s->ready < s->n)
        check(pthread_cond_wait(&s->start_cv, &s->mutex), "ready_wait");
    clock_t cpu = clock();
    s->start = now_ns();
    s->end = s->start + SEC * s->duration;
    s->started = true;
    event(s, "BAŞLANGIÇ işçi=%d süre=%d sn", s->n, s->duration);
    check(pthread_cond_broadcast(&s->start_cv), "start");
    // Ana iş parçacığı iki tarama arasında mutex'i bırakır. Böylece
    // 25 ms beklerken üreticiler ve tüketiciler çalışmaya devam eder.
    while (active(s)) {
        int64_t next = now_ns() + 25 * MS;
        leave(s);
        delay_until(next < s->end ? next : s->end);
        check(pthread_mutex_lock(&s->mutex), "monitor");
        if (active(s)) inspect_graph(s);
    }
    s->stop = true;
    event(s, "SÜRE DOLDU");
    // Artık yeni öğe gelmeyecek. Kuyrukta veya eşini beklerken uyuyan
    // bir iş parçacığı kalırsa aşağıdaki pthread_join tamamlanmaz.
    check(pthread_cond_broadcast(&s->pair_cv), "stop_pair");
    for (int i = 0; i < 2; ++i)
        check(pthread_cond_broadcast(&s->buffers[i].changed), "stop_queue");
    leave(s);
    for (int i = 0; i < s->n; ++i)
        check(pthread_join(s->workers[i].tid, NULL), "pthread_join");
    event(s, "BİTİŞ tüm işçiler katıldı");
    return 100.0 * (clock() - cpu) / CLOCKS_PER_SEC / s->duration;
}

static void cleanup(System *s) {
    for (int i = 0; i < 2; ++i) {
        check(pthread_cond_destroy(&s->buffers[i].changed), "destroy_queue");
        free(s->buffers[i].data);
    }
    check(pthread_cond_destroy(&s->pair_cv), "destroy_pair");
    check(pthread_cond_destroy(&s->start_cv), "destroy_start");
    check(pthread_mutex_destroy(&s->mutex), "destroy_mutex");
}

int main(int argc, char **argv) {
    System s = {0};
    if (argc < 2 || argc > 4) {
        fprintf(stderr, "Kullanım: %s ayar [olay.log [ozet.csv]]\n", argv[0]);
        return 2;
    }
    if (!parse_config(&s, argv[1])) return 2;
    const char *log = argc >= 3 ? argv[2] : "olay.log";
    const char *csv = argc == 4 ? argv[3] : "ozet.csv";
    if (!strcmp(log, csv) || !strcmp(log, argv[1]) || !strcmp(csv, argv[1])) {
        fprintf(stderr, "Girdi ve çıktı yolları farklı olmalı.\n");
        return 2;
    }
    s.log = fopen(log, "w");
    if (!s.log) { perror(log); return 1; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("Ayar=%s | süre=%d sn | işçi=%d | A[%d] B[%d]\nGünlük=%s | CSV=%s\n",
           argv[1], s.duration, s.n, s.buffers[0].capacity, s.buffers[1].capacity, log, csv);
    setup(&s);
    double cpu = simulate(&s);
    bool ok = !ferror(s.log);
    if (fclose(s.log) || !ok) { fprintf(stderr, "Günlük yazılamadı.\n"); ok = false; }
    cleanup(&s);
    return report(&s, csv, cpu) && ok ? 0 : 1;
}
