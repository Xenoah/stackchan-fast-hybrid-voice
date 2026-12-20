#ifndef SC_BUBBLE_H
#define SC_BUBBLE_H
#ifdef __cplusplus
extern "C" {
#endif
/* UTF-8 output NUL terminated; at most 34 half-width cells per row. */
void sc_bubble_wrap(const char *input, char out[2][105]);
#ifdef __cplusplus
}
#endif
#endif
