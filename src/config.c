#include "system.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// Örneğin "10ms" yazılmışsa başındaki 10'u geçerli bir süre saymıyoruz.
static int number(const char *p, int max) {
    if (!isdigit((unsigned char)*p)) return 0;
    long value = strtol(p, NULL, 10);
    while (isdigit((unsigned char)*p)) ++p;
    return !*p && value > 0 && value <= max ? (int)value : 0;
}

static int buffer_id(const char *p) {
    return !strcmp(p, "A") ? 0 : !strcmp(p, "B") ? 1 : NONE;
}

// P1'in süresi bağlantısından önce de yazılabilir. İki satırı da
// aynı kayıtta topluyor, eksik kalan alanlara dosya bitince bakıyoruz.
static Worker *worker(System *s, const char *id) {
    if ((*id != 'P' && *id != 'C') || id[1] == '0' ||
        !number(id + 1, 999999999)) return NULL;
    for (int i = 0; i < s->n; ++i)
        if (!strcmp(s->workers[i].id, id)) return &s->workers[i];
    if (s->n == MAX_WORKERS) return NULL;
    Worker *w = &s->workers[s->n];
    w->sys = s;
    w->index = s->n++;
    w->input = w->output = w->target = NONE;
    strcpy(w->id, id);
    return w;
}

static bool line_config(System *s, char *p) {
    size_t n = strlen(p);
    if (n >= 4 && p[1] == '[' && p[n-1] == ']') {
        p[1] = p[n-1] = 0;
        int b = buffer_id(p);
        if (b == NONE || s->buffers[b].capacity) return false;
        s->buffers[b].capacity = number(p+2, 1000000);
        return s->buffers[b].capacity > 0;
    }
    char *q = strchr(p, ':');
    if (q) {
        *q++ = 0;
        if (!strcmp(p, "t") && !s->duration) {
            s->duration = number(q, 86400);
            return s->duration > 0;
        }
        // Üçüncü deneyde kilitleri ters sırayla alacak iki tüketiciyi seçiyoruz.
        if (!strcmp(p, "deadlock") && !s->pair[0][0]) {
            char *r = strchr(q, ',');
            if (!r) return false;
            *r++ = 0;
            if (*q != 'C' || *r != 'C' || !strcmp(q, r) ||
                !worker(s, q) || !worker(s, r)) return false;
            strcpy(s->pair[0], q);
            strcpy(s->pair[1], r);
            return true;
        }
        Worker *w = worker(s, p);
        if (!w || w->ms) return false;
        w->ms = number(q, 3600000);
        return w->ms > 0;
    }
    q = strchr(p, '>');
    if (!q) return false;
    *q++ = 0;
    int in = NONE, out = NONE;
    Worker *w;
    if (*p == 'P') {
        w = worker(s, p);
        out = buffer_id(q);
        if (out == NONE) return false;
    } else {
        in = buffer_id(p);
        if (in == NONE || *q != 'C') return false;
        char *r = strchr(q, '>');
        if (r) {
            *r++ = 0;
            out = buffer_id(r);
            if (out == NONE || out == in) return false;
        }
        w = worker(s, q);
    }
    if (!w || w->input != NONE || w->output != NONE) return false;
    w->input = in;
    w->output = out;
    return true;
}

bool parse_config(System *s, const char *path) {
    FILE *fp = fopen(path, "r");
    if (!fp) { perror(path); return false; }
    char buf[1024];
    int line = 0;
    bool ok = true;
    while (fgets(buf, sizeof buf, fp)) {
        ++line;
        if (!strchr(buf, '\n') && !feof(fp)) { ok = false; break; }
        char *comment = strstr(buf, "//");
        if (comment) *comment = 0;
        char *d = buf;
        char *p = buf;
        // Bazı editörler UTF-8 dosyasının başına üç baytlık bir imza ekler.
        if (line == 1 && !strncmp(p, "\xef\xbb\xbf", 3)) p += 3;
        for (; *p; ++p)
            if (!isspace((unsigned char)*p)) *d++ = *p;
        *d = 0;
        if (*buf && !line_config(s, buf)) { ok = false; break; }
    }
    if (ferror(fp)) ok = false;
    if (fclose(fp) || !ok) {
        fprintf(stderr, "%s:%d: geçersiz, yinelenen veya uzun satır.\n", path, line);
        return false;
    }
    if (!s->duration || s->n < 3) {
        fprintf(stderr, "Süre ve en az üç iş parçacığı gerekli.\n");
        return false;
    }
    for (int i = 0; i < s->n; ++i) {
        Worker *w = &s->workers[i];
        int a = w->input, b = w->output;
        if (!w->ms || (a == NONE && b == NONE) ||
            (a != NONE && !s->buffers[a].capacity) ||
            (b != NONE && !s->buffers[b].capacity)) {
            fprintf(stderr, "%s: süre, bağlantı veya tampon eksik.\n", w->id);
            return false;
        }
    }
    if (s->pair[0][0]) {
        Worker *x = worker(s, s->pair[0]), *y = worker(s, s->pair[1]);
        if (x->output != y->input || y->output != x->input) {
            fprintf(stderr, "Deney çifti ters yönlü iki aktarıcı olmalı.\n");
            return false;
        }
        x->paired = y->paired = true;
    }
    return true;
}
