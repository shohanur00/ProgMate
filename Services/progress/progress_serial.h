#ifndef PROGRESS_SERIAL_H
#define PROGRESS_SERIAL_H

#include <stdint.h>

void ProgressSink_Serial(uint8_t percent, const char *stage, void *context);

#endif /* PROGRESS_SERIAL_H */