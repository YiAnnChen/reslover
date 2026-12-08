#include "resolver.h"

#include <math.h>

/* Board and resolver calibration. A negative scale reverses that channel. */
#define ADC_REFERENCE_MV 3300U
#define SIN_SCALE 1.0f
#define COS_SCALE 1.0f
#define MECHANICAL_ZERO_DEG 0.0f
#define MIN_AMPLITUDE_COUNTS 20.0f

enum { ADC_MAX = 4095U };

static uint16_t ToMillivolts(uint16_t counts)
{
  return (uint16_t)(((uint32_t)counts * ADC_REFERENCE_MV + ADC_MAX / 2U) / ADC_MAX);
}

ResolverReading Resolver_Decode(uint32_t positive, uint32_t negative)
{
  const uint16_t sin_positive = (uint16_t)positive;
  const uint16_t sin_negative = (uint16_t)negative;
  const uint16_t cos_positive = (uint16_t)(positive >> 16U);
  const uint16_t cos_negative = (uint16_t)(negative >> 16U);
  ResolverReading reading = {
    .sin_positive_mv = ToMillivolts(sin_positive),
    .sin_negative_mv = ToMillivolts(sin_negative),
    .cos_positive_mv = ToMillivolts(cos_positive),
    .cos_negative_mv = ToMillivolts(cos_negative),
  };

  if (sin_positive == 0U || sin_positive >= ADC_MAX ||
      sin_negative == 0U || sin_negative >= ADC_MAX ||
      cos_positive == 0U || cos_positive >= ADC_MAX ||
      cos_negative == 0U || cos_negative >= ADC_MAX)
  {
    reading.status = RESOLVER_ADC_CLIPPED;
    return reading;
  }

  /* Half the peak-to-peak difference removes each channel's DC bias. */
  const float sine = 0.5f * ((float)sin_positive - (float)sin_negative) * SIN_SCALE;
  const float cosine = 0.5f * ((float)cos_positive - (float)cos_negative) * COS_SCALE;
  if (sine * sine + cosine * cosine < MIN_AMPLITUDE_COUNTS * MIN_AMPLITUDE_COUNTS)
  {
    reading.status = RESOLVER_LOW_SIGNAL;
    return reading;
  }

  reading.rotor_deg = atan2f(sine, cosine) * 57.295779513f;
  reading.absolute_deg = fmodf(reading.rotor_deg - MECHANICAL_ZERO_DEG, 360.0f);
  if (reading.absolute_deg < 0.0f)
  {
    reading.absolute_deg += 360.0f;
  }
  if (reading.absolute_deg >= 360.0f)
  {
    reading.absolute_deg = 0.0f;
  }
  reading.status = RESOLVER_OK;
  return reading;
}
