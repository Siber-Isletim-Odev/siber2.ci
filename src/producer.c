// Üretici iş parçacığı.
#include "system.h"

// İş parçacığının süresi kadar uyur. Deney bitişini aşmaz.
bool pause_worker(Worker *w) {
    int64_t next = now_ns() + w->ms * MS;
    delay_until(next < w->sys->end ? next : w->sys->end);
    return now_ns() < w->sys->end;
}

void produce(Worker *w) {
    // Her üreticinin sayıları farklı aralıktan başlar.
    int value = w->index * 1000000;
    while (pause_worker(w)) {
        ++value;
        if (!transfer(w, true, &value)) break;
    }
}
