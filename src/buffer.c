// Sınırlı tampon ve senkronizasyon işlemleri.
// Bütün ortak veriler s->mutex ile korunur. Tampon kilidi "owner" alanıdır.
#include "system.h"
#include <stdarg.h>

// Olay günlüğü. Çağıran taraf s->mutex'i tutuyor olmalıdır.
void event(System *s, const char *fmt, ...) {
    va_list ap;
    fprintf(s->log, "[%9.3f ms] ", (now_ns() - s->start) / (double)MS);
    va_start(ap, fmt);
    vfprintf(s->log, fmt, ap);
    va_end(ap);
    fputc('\n', s->log);
}

// Ortak mutex'i alır ve alma süresini ölçer.
void enter(Worker *w) {
    int64_t t = now_ns();
    check(pthread_mutex_lock(&w->sys->mutex), "lock");
    w->mutex_ns += now_ns() - t;
    ++w->entries;
}

void leave(System *s) {
    check(pthread_mutex_unlock(&s->mutex), "unlock");
}

bool active(System *s) {
    return !s->stop && now_ns() < s->end;
}

// Koşul değişkeninde bekler. İzleyici için neyin beklendiği kaydedilir.
void wait_for(Worker *w, State state, int buffer, pthread_cond_t *cv) {
    int64_t t = now_ns();
    w->state = state;
    w->target = buffer;
    check(pthread_cond_wait(cv, &w->sys->mutex), "cond_wait");
    w->state = RUN;
    w->target = NONE;
    w->blocked += now_ns() - t;
    ++w->waits;
}

// Serbest olduğu bilinen tampon kilidini alır.
void reserve(Worker *w, int b) {
    w->sys->buffers[b].owner = w->index;
    event(w->sys, "%s, %c kilidini aldı", w->id, 'A' + b);
}

// Kilidi bırakır ve o tamponda bekleyen herkesi uyandırır.
void release(Worker *w, int b) {
    w->sys->buffers[b].owner = NONE;
    event(w->sys, "%s, %c kilidini bıraktı", w->id, 'A' + b);
    check(pthread_cond_broadcast(&w->sys->buffers[b].changed), "broadcast");
}

// put doğruysa ekler, değilse çıkarır. Süre dolarsa false döner.
bool transfer(Worker *w, bool put, int *value) {
    System *s = w->sys;
    int b = put ? w->output : w->input;
    Buffer *q = &s->buffers[b];
    bool done = false;
    enter(w);
    while (active(s)) {
        if (q->owner != NONE) {
            ++w->contentions;
            wait_for(w, LOCK, b, &q->changed);
        } else if (put ? q->count == q->capacity : q->count == 0) {
            wait_for(w, put ? FULL : EMPTY, b, &q->changed);
        } else {
            reserve(w, b);
            if (put) {
                q->data[(q->head + q->count) % q->capacity] = *value;
                ++q->count; ++q->added; ++w->puts;
            } else {
                *value = q->data[q->head];
                q->head = (q->head + 1) % q->capacity;
                --q->count; ++q->removed; ++w->gets;
            }
            event(s, "%s %c tamponu: %s %d (dolu %d/%d)", w->id, 'A' + b,
                  put ? "EKLEDİ" : "ALDI", *value, q->count, q->capacity);
            release(w, b);
            done = true;
            break;
        }
    }
    leave(s);
    return done;
}
