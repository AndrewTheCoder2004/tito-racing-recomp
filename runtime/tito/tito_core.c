#include "tito_runtime.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <limits.h>

void tito_reset(Tito *t) {
    void *host = t->host;
    memset(t, 0, sizeof(*t));
    t->host = host;
}
void tito_dispose(Tito *t) {
    unsigned i;
    for (i = 0; i < 14000; ++i) free(t->strings[i]);
}
int32_t tito_i(const Tito *t, unsigned cell) {
    int32_t value;
    memcpy(&value, &t->cells[cell].u, sizeof(value));
    return value;
}
float tito_f(const Tito *t, unsigned cell) {
    float value;
    memcpy(&value, &t->cells[cell].u, sizeof(value));
    return value;
}
void tito_set_float(Tito *t, unsigned cell, float value) {
    memcpy(&t->cells[cell].u, &value, sizeof(value));
}
int32_t tito_to_int(float value) {
    /* The original MSVC _ftol truncates and returns INT_MIN on overflow. */
    if (!isfinite(value) || value >= 2147483648.0f || value < -2147483648.0f)
        return INT32_MIN;
    return (int32_t)value;
}
float tito_divide(Tito *t, float a, float b) {
    if (b == 0) { tito_fail(t, "Division by zero"); return 0; }
    return a / b;
}
const char *tito_string(const Tito *t, unsigned cell) {
    return t->strings[cell] ? t->strings[cell] : "";
}
void tito_set_string(Tito *t, unsigned cell, const char *value) {
    size_t size = strlen(value) + 1;
    char *copy = (char *)malloc(size);
    if (!copy) { tito_fail(t, "Out of memory for string"); return; }
    memcpy(copy, value, size);
    free(t->strings[cell]);
    t->strings[cell] = copy;
}
void tito_call(Tito *t, unsigned target, unsigned next) {
    if (t->depth >= 128) { tito_fail(t, "GOSUB stack overflow"); return; }
    t->returns[t->depth++] = next;
    t->pc = target;
}
void tito_return(Tito *t) {
    if (!t->depth) { tito_fail(t, "RETURN without GOSUB"); return; }
    t->pc = t->returns[--t->depth];
}
void tito_fail(Tito *t, const char *message) {
    fprintf(stderr, "Tito: original line %u, word %u: %s\n", t->source_line, t->pc, message);
    t->halted = 1;
}
