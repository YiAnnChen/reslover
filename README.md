# easyresolver

## DAC to ADC loopback

Connect `PA4 (DAC_OUT1)` directly to `PA0 (ADC1_IN0)`, then run:

```sh
make
make flash
make monitor
```

The firmware generates a 10 kHz sine wave on PA4 and reports 512-sample ADC
minimum, maximum, and average values through RTT every 250 ms. With a 3.3 V
reference, the nominal readings are about 449 (362 mV), 3647 (2939 mV), and
2048 (1650 mV), respectively.
