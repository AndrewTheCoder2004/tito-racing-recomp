#ifndef TITO_RUNTIME_H
#define TITO_RUNTIME_H
#include <stdint.h>
#include <stddef.h>

typedef struct { uint32_t u; } TitoCell;
typedef struct Tito {
    TitoCell cells[14000];
    char *strings[14000];
    unsigned pc, source_line, returns[128], depth;
    int halted, yielded;
    void *host;
} Tito;

void tito_reset(Tito *t);
void tito_dispose(Tito *t);
int32_t tito_i(const Tito *t, unsigned cell);
float tito_f(const Tito *t, unsigned cell);
void tito_set_float(Tito *t, unsigned cell, float value);
int32_t tito_to_int(float value);
float tito_divide(Tito *t, float a, float b);
const char *tito_string(const Tito *t, unsigned cell);
void tito_set_string(Tito *t, unsigned cell, const char *value);
void tito_call(Tito *t, unsigned target, unsigned next);
void tito_return(Tito *t);
void tito_fail(Tito *t, const char *message);
void tito_command(Tito *t, unsigned opcode, const unsigned *args);
void tito_program_init(Tito *t);
void tito_program_step(Tito *t, unsigned budget);
#endif
