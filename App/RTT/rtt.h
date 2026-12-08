#ifndef RTT_H
#define RTT_H

#include <stddef.h>

void RTT_Write(const char *data, size_t length);
void RTT_WriteString(const char *string);
int SEGGER_RTT_printf(unsigned buffer_index, const char *format, ...);

#endif /* RTT_H */
