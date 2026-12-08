#ifndef RESOLVER_H
#define RESOLVER_H

#include <stdint.h>

typedef enum
{
  RESOLVER_OK,
  RESOLVER_LOW_SIGNAL,
  RESOLVER_ADC_CLIPPED
} ResolverStatus;

typedef struct
{
  uint16_t sin_positive_mv;
  uint16_t sin_negative_mv;
  uint16_t cos_positive_mv;
  uint16_t cos_negative_mv;
  float rotor_deg;
  float absolute_deg;
  ResolverStatus status;
} ResolverReading;

/* Each ADC common data word holds ADC1 in bits 15:0 and ADC2 in bits 31:16. */
ResolverReading Resolver_Decode(uint32_t positive, uint32_t negative);

#endif /* RESOLVER_H */
