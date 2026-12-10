#ifndef SOFT_H
#define SOFT_H
#include <stdint.h>
int soft_init(int w, int h);        /* 1 = basarili */
uint32_t *soft_pixels(void);        /* ARGB8888, satir sirali, w*h */
#endif
