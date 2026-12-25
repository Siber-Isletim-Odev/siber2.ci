// Deney sonunda ölçümleri hesaplar ve CSV dosyasına yazar.
#include "system.h"

bool report(System *s, const char *path, double cpu) {
    long long produced = 0, sink = 0, held = 0, removed = 0;
    long long waits = 0, entries = 0, contention = 0;
    int64_t blocked = 0, mutex_ns = 0;

    printf("\n%-10s %10s %10s %12s\n", "Kimlik", "Ekledi", "Aldi", "Bloke ms");
    for (int i = 0; i < s->n; ++i) {
        Worker *w = &s->workers[i];
        printf("%-10s %10lld %10lld %12.1f\n", w->id, w->puts, w->gets,
               w->blocked / (double)MS);
        if (w->input == NONE) produced += w->puts;
        else if (w->output == NONE) sink += w->gets;
        else held += w->gets - w->puts;   // aktarıcının elinde kalan
        waits += w->waits;
        entries += w->entries;
        contention += w->contentions;
        blocked += w->blocked;
        mutex_ns += w->mutex_ns;
    }
    long long queued = 0;
    bool balanced = true;
    for (int i = 0; i < 2; ++i) {
        Buffer *q = &s->buffers[i];
        queued += q->count;
        removed += q->removed;
        balanced = balanced && q->added - q->removed == q->count;
    }
    // Üretilen her öğe ya tüketildi, ya tamponda ya da bir aktarıcıda.
    balanced = balanced && produced == sink + queued + held;

    double rate = removed / (double)s->duration;
    double final_rate = sink / (double)s->duration;
    double blocked_ms = blocked / (double)MS;
    double avg_ms = waits ? blocked_ms / waits : 0;
    double mutex_avg = entries ? mutex_ns / (double)entries / MS : 0;
    double per_min = s->cycles * 60.0 / s->duration;

    printf("\nÜretilen=%lld tüketilen=%lld tamponda=%lld elde=%lld denge=%d\n",
           produced, sink, queued, held, balanced);
    printf("Verim=%.1f/sn (son %.1f/sn) | bloke=%.1f ms (ort %.3f) | CPU=%%%.2f\n",
           rate, final_rate, blocked_ms, avg_ms, cpu);
    printf("Çekişme=%lld | kilitlenme=%lld (%.2f/dk) | tıkanma=%lld\n",
           contention, s->cycles, per_min, s->stalls);

    FILE *fp = fopen(path, "w");
    if (!fp) { perror(path); return false; }
    fprintf(fp, "verim_sn,son_sn,bloke_ms,ort_ms,mutex_ort_ms,cekisme,"
                "kilitlenme,olay_dk,tikanma,cpu_yuzde,denge\n");
    fprintf(fp, "%.2f,%.2f,%.2f,%.4f,%.6f,%lld,%lld,%.2f,%lld,%.2f,%d\n",
            rate, final_rate, blocked_ms, avg_ms, mutex_avg, contention,
            s->cycles, per_min, s->stalls, cpu, balanced);
    bool ok = !ferror(fp);
    return !fclose(fp) && ok && balanced;
}
