#ifndef UTILS_H
#define UTILS_H
#include <stdint.h>
#include <pthread.h>
#define MS INT64_C(1000000)
#define SEC INT64_C(1000000000)
int64_t now_ns(void);
void delay_until(int64_t end);
void check(int error, const char *where);
#endif
