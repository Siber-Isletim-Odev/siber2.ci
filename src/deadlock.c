// Bekleme grafiği (wait-for graph) ile kilitlenme tespiti.
#include "system.h"

// i'nci iş parçacığının beklediği kilidin sahibi. Kenar yoksa NONE.
static int waits_on(System *s, int i) {
    Worker *w = &s->workers[i];
    return w->state == LOCK ? s->buffers[w->target].owner : NONE;
}

// Bulunan çevrimi günlüğe ve terminale yazar.
static void print_cycle(System *s, int first) {
    int i = first;
    do {
        int j = waits_on(s, i);
        event(s, "GRAF %s -[%c]-> %s", s->workers[i].id,
              'A' + s->workers[i].target, s->workers[j].id);
        printf("%s -[%c]-> %s    ", s->workers[i].id,
               'A' + s->workers[i].target, s->workers[j].id);
        i = j;
    } while (i != first);
    putchar('\n');
}

// Her düğümden en fazla bir kenar çıktığı için zinciri izlemek yeterlidir.
static int find_cycle(System *s) {
    for (int first = 0; first < s->n; ++first) {
        int i = waits_on(s, first);
        for (int step = 0; i != NONE && step < s->n; ++step) {
            if (i == first) return first;
            i = waits_on(s, i);
        }
    }
    return NONE;
}

// Ana iş parçacığı mutex'i tutarken çağırır.
void inspect_graph(System *s) {
    int first = find_cycle(s);
    int blocked = 0;
    for (int i = 0; i < s->n; ++i)
        if (s->workers[i].state != RUN && s->workers[i].state != DONE) ++blocked;

    if (first == NONE) {
        s->in_cycle = false;
        // Çevrim yokken herkes bekliyorsa bu bir tıkanmadır.
        if (blocked == s->n && !s->stalled) {
            ++s->stalls;
            event(s, "TIKANMA: %d iş parçacığının tümü bekliyor", blocked);
        }
        s->stalled = blocked == s->n;
        return;
    }
    if (s->in_cycle) return;
    s->in_cycle = true;
    ++s->cycles;
    event(s, "DEADLOCK tespit edildi (bloke: %d)", blocked);
    printf("DEADLOCK tespit edildi\n");
    print_cycle(s, first);

    // Kurtarma yalnızca deney çifti için: biri kilidini bırakır.
    Worker *w = &s->workers[first];
    if (w->paired && s->workers[waits_on(s, first)].paired) {
        w->backoff = true;
        event(s, "KURTARMA: %s geri çekilecek", w->id);
        check(pthread_cond_broadcast(&s->buffers[w->target].changed), "backoff");
    }
}
