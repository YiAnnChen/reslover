#include "rtt.h"

#include "stm32f4xx.h"

#include <stdarg.h>
#include <stdint.h>

#define RTT_UP_BUFFER_SIZE 1024U
#define RTT_DOWN_BUFFER_SIZE 16U

typedef struct
{
  const char *name;
  char *buffer;
  uint32_t size;
  volatile uint32_t write_offset;
  volatile uint32_t read_offset;
  uint32_t flags;
} RTT_Buffer;

typedef struct
{
  char id[16];
  uint32_t max_up_buffers;
  uint32_t max_down_buffers;
  RTT_Buffer up[1];
  RTT_Buffer down[1];
} RTT_ControlBlock;

static char rttUpBuffer[RTT_UP_BUFFER_SIZE];
static char rttDownBuffer[RTT_DOWN_BUFFER_SIZE];

/* The linker places this symbol at 0x20000000, matching `make monitor`. */
__attribute__((section(".rtt"), used)) RTT_ControlBlock _SEGGER_RTT = {
  .id = "SEGGER RTT",
  .max_up_buffers = 1U,
  .max_down_buffers = 1U,
  .up = {{
    .name = "Terminal",
    .buffer = rttUpBuffer,
    .size = RTT_UP_BUFFER_SIZE,
    .write_offset = 0U,
    .read_offset = 0U,
    .flags = 0U,
  }},
  .down = {{
    .name = "Terminal",
    .buffer = rttDownBuffer,
    .size = RTT_DOWN_BUFFER_SIZE,
    .write_offset = 0U,
    .read_offset = 0U,
    .flags = 0U,
  }},
};

void RTT_Write(const char *data, size_t length)
{
  RTT_Buffer *up = &_SEGGER_RTT.up[0];
  uint32_t write_offset = up->write_offset;
  const uint32_t read_offset = up->read_offset;

  while (length > 0U)
  {
    uint32_t next_offset = write_offset + 1U;
    if (next_offset == up->size)
    {
      next_offset = 0U;
    }
    if (next_offset == read_offset)
    {
      break;
    }

    up->buffer[write_offset] = *data++;
    write_offset = next_offset;
    --length;
  }

  __DMB();
  up->write_offset = write_offset;
}

void RTT_WriteString(const char *string)
{
  const char *end = string;
  while (*end != '\0')
  {
    ++end;
  }
  RTT_Write(string, (size_t)(end - string));
}

static unsigned RTT_WriteUnsigned(unsigned value)
{
  char digits[10];
  unsigned count = 0U;

  do
  {
    digits[count++] = (char)('0' + (value % 10U));
    value /= 10U;
  } while (value != 0U);

  for (unsigned left = 0U, right = count - 1U; left < right; ++left, --right)
  {
    const char digit = digits[left];
    digits[left] = digits[right];
    digits[right] = digit;
  }

  RTT_Write(digits, count);
  return count;
}

int SEGGER_RTT_printf(unsigned buffer_index, const char *format, ...)
{
  if (buffer_index != 0U || format == NULL)
  {
    return -1;
  }

  va_list arguments;
  va_start(arguments, format);
  int written = 0;

  while (*format != '\0')
  {
    const char *text = format;
    while (*format != '\0' && *format != '%')
    {
      ++format;
    }
    if (format != text)
    {
      const size_t length = (size_t)(format - text);
      RTT_Write(text, length);
      written += (int)length;
    }

    if (*format == '\0')
    {
      break;
    }

    ++format;
    if (*format == 'u')
    {
      written += (int)RTT_WriteUnsigned(va_arg(arguments, unsigned));
    }
    else if (*format == 's')
    {
      const char *string = va_arg(arguments, const char *);
      const char *end = string;
      while (*end != '\0')
      {
        ++end;
      }
      const size_t length = (size_t)(end - string);
      RTT_Write(string, length);
      written += (int)length;
    }
    else if (*format == '%')
    {
      RTT_Write("%", 1U);
      ++written;
    }
    else
    {
      RTT_Write("%", 1U);
      RTT_Write(format, 1U);
      written += 2;
    }

    if (*format != '\0')
    {
      ++format;
    }
  }

  va_end(arguments);
  return written;
}
