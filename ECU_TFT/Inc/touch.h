#ifndef TOUCH_H
#define TOUCH_H

#include <stdint.h>

uint8_t TOUCH_IsPressed(void);

uint8_t TOUCH_ReadRaw(
    uint16_t *x,
    uint16_t *y
);

uint8_t TOUCH_RawToPixel(
    uint16_t raw_x,
    uint16_t raw_y,
    uint16_t *pixel_x,
    uint16_t *pixel_y
);

#endif /* TOUCH_H */
