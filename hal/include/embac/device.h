#ifndef EMBAC_DEVICE_H
#define EMBAC_DEVICE_H
#include "hal/types.h"
#include <embac_device_defs.h>
const char* embac_device_name(void);
void embac_device_on_irq(uint32_t irqn);
bool embac_device_pin_available(embac_pin_t pin);
#endif
