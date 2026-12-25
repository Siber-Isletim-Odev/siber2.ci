#include "utils.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

void check(int error, const char *where) {
    if (error) {
        fprintf(stderr, "%s: %s\n", where, strerror(error));
        exit(EXIT_FAILURE);
    }
}

// Deney sırasında sistem saati değişse bile geçen süre doğru ölçülsün.
int64_t now_ns(void) {
#ifdef _WIN32
    // Windows'ta sistem saatinden etkilenmeyen yüksek çözünürlüklü sayaç.
    LARGE_INTEGER counter, frequency;
    if (!QueryPerformanceFrequency(&frequency) ||
        !QueryPerformanceCounter(&counter)) {
        fprintf(stderr, "QueryPerformanceCounter başarısız.\n");
        exit(EXIT_FAILURE);
    }
    return (int64_t)((counter.QuadPart / frequency.QuadPart) * SEC +
                      ((counter.QuadPart % frequency.QuadPart) * SEC) / frequency.QuadPart);
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) check(errno, "clock_gettime");
    return ts.tv_sec * SEC + ts.tv_nsec;
#endif
}

// sleep yalnızca tam saniye kabul eder. Kalan süreyi nanosleep ile
// bekliyoruz. Bir sinyal araya girerse bitiş zamanını değiştirmiyoruz.
void delay_until(int64_t end) {
    for (;;) {
        int64_t left = end - now_ns();
        if (left <= 0) return;
#ifdef _WIN32
        // Sleep milisaniye kabul eder; kısa aralıklar için en az 1 ms bekler.
        DWORD milliseconds = (DWORD)((left + MS - 1) / MS);
        Sleep(milliseconds ? milliseconds : 1);
#else
        if (left >= SEC) {
            sleep((unsigned)(left / SEC));
        } else {
            struct timespec ts = {0, (long)left};
            if (nanosleep(&ts, NULL) == 0) return;
            if (errno != EINTR) check(errno, "nanosleep");
        }
#endif
    }
}
