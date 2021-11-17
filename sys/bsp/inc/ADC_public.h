// ADC_public.h

#ifndef ADC_PUBLIC_H
#define ADC_PUBLIC_H

// Function prototypes:
void getCpuTemperatureADCbits( uint16_t *result_4f );
int16_t convertCPUBitsToF ( uint16_t adcBits );

#endif // ADC_PUBLIC_H