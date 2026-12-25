// Tüketici ve aktarıcı iş parçacıkları.
#include "system.h"

// Üçüncü deney: iki aktarıcı kendi giriş kilidini tutarken diğerininkini ister.
void paired_transfer(Worker *w) {
    System *s = w->sys;
    int in = w->input, out = w->output, value;
    Buffer *src = &s->buffers[in], *dst = &s->buffers[out];
    w->attempted = true;

    enter(w);
    while (active(s) && (src->owner != NONE || !src->count))
        wait_for(w, src->owner != NONE ? LOCK : EMPTY, in, &src->changed);
    if (!active(s)) { leave(s); return; }
    reserve(w, in);
    value = src->data[src->head];
    src->head = (src->head + 1) % src->capacity;
    --src->count; ++src->removed; ++w->gets;
    event(s, "%s %c tamponu: ALDI %d", w->id, 'A' + in, value);

    // Eşi de kendi kilidini alana kadar bekle.
    ++s->arrived;
    check(pthread_cond_broadcast(&s->pair_cv), "pair");
    while (s->arrived < 2 && active(s))
        wait_for(w, GATE, NONE, &s->pair_cv);

    // Giriş kilidi bırakılmadan çıkış kilidi istenir: döngüsel bekleme.
    while (active(s) && dst->owner != NONE && !w->backoff) {
        ++w->contentions;
        wait_for(w, LOCK, out, &dst->changed);
    }
    if (w->backoff)
        event(s, "%s GERİ ÇEKİLDİ, %d sayısını saklıyor", w->id, value);
    release(w, in);
    leave(s);

    // Elde tutulan sayı tek kilitle, normal yoldan yazılır.
    ++value;
    transfer(w, true, &value);
}

void consume(Worker *w) {
    int value;
    if (w->paired && !w->attempted) paired_transfer(w);
    while (transfer(w, false, &value)) {
        if (!pause_worker(w)) break;   // hesaplama benzetimi
        if (w->output != NONE) {
            ++value;
            if (!transfer(w, true, &value)) break;
        }
    }
}
