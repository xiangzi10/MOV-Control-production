/* *********************************************************************** */
/*                                                                         */
/*                               A D C . C                                 */
/*                                                                         */
/*  This file supplies the analog-to-digital interface and conversion      */
/*  routines to read the internal temperature of the ARM CPU               */
/* *********************************************************************** */

#include "MyDefs.h"
#include "stm32f2xx.h"
#include "ADC.h"
#include "ADC_public.h"

// Function prototypes:
void getCpuTemperatureADCbits( uint16_t *result_4f );
int16_t convertCPUBitsToF ( uint16_t adcBits );
void InitADC (void);

#define V25 760							//	Constant conversion factor for Voltage at 25 deg C.  V25 = 0.76V or 760 mV.
												// V25 is 0.76 from data sheet; but, set to 760 for calculation in millivolts.
#define AVG_SLOPE 2.5					// slope of conversion line to convert voltage to Celsius

// >>> Need a method of timing out if cpu doesn't return cpu adc reading in reasonable time or ever. cjv.
//#define CPU_TEMP_TIMEOUT	100		// Outrageously large delay allowed when reading CPU Temperature

//  I n t e r n a l   S T M 3 2   A - t o - D   C h a r a c t e r i s t i c s
//  These values define the internal ADC provided on the STM32 CPU.
#define STM32_ADC_MIN_BITS  0
#define STM32_ADC_MAX_BITS  4095     //  12-bit a-to-d converter

#define STM32_VREF_NEG_MV  0     //  0000mv = grounded Vref-
#define STM32_VREF_POS_MV  3300  //  3300mV = 3.300 volt Vref+


//-----------------------------------------------------------------------------------------------------------
// g e t C p u T e m p e r a t u r e A D C b i t s
// 
//	This routine reads the internal ARM cpu adc channel.
// The latest 12 bit left aligned value is returned in the pointed to CPU ADC bits register.
// Therefore the bottom 4 bits of the result are always zero.
// This [12i:4f] form is used to facilitate fractional bit values with a 1/16 resolution for the calling routine.
//
// Receives:  Pointer to CPU ADC bits register.
//
// Returns:   void - cpu adc bits value is returned by way of the passed pointer.
//-----------------------------------------------------------------------------------------------------------

void getCpuTemperatureADCbits( uint16_t *result_4f )
{
	// The ADC clock for driving the adc conversions is derived from PCLK2 and a prescaler.
	// There are 4 possible prescalers configurable from the ADCPRE bits in the ADC_CCR register:
	// 00 - PCLK2/2, 01 - PCLK2/4, 10 - PCLK2/6, 11 - PCLK2/8.
	// This software expects PCLK2 = 36 MHz.
	// So, available ADC clock speeds are: 18 MHz, 9 MHz, 6 MHz, and 4.5 MHz.
	
	// >>> Steps 1 & 2:  Registers should be set up by InitADC and then locked. 

	//	1. Select ADC1_IN16 input channel.  Each conversion in the sequence can read one of 19 channels with an
	// index of 0-18.  Set this sequence of conversions to sample channel 16 (and no other channels) one time.
	ADC1->SQR1 = 0;					// One conversion, b20-23 = 0.  Sequence 16,15,14,13 = 0, no channels read.
	ADC1->SQR2 = 0;					// Sequence 12, 11, 10, 9, 8, 7 = 0, no channels read.
	ADC1->SQR3 = ADC_SQR3_SQ1_4;	// Sequence 6, 5, 4, 3, 2 = 0, no channels read.  Sequence 1 = cpu temperature channel 16.

	//	2.	Select a sampling time greater than 2.2 µs.  This software expects an ADC clock of 18 MHz.
	// 	18 MHz x 2.2 µs = 39.6 or round up to 40 cycles.
	//		Need more than 28 cycles, so use next choice of 56 cycles for a sampling time of 3.1 usec.
	ADC1->SMPR1 &= ~ADC_SMPR1_SMP16;			// clear out previous setting for this ADC channel
	ADC1->SMPR1 |= (ADC_SMPR1_SMP16_0 | ADC_SMPR1_SMP16_1);			// set ADC sample time to 56 cycles

	//	3. Enable the CPU temp, Vref, and Vbat on ADC1 Ch 16, 17, 18.
	
	// NOTE:  The InitADC routine handles enabling these channels. 
   // They are ready to use when this function is called.
	// 
   // ADC->CCR |= (ADC_CCR_TSVREFE | ADC_CCR_VBATE);

	//	4. Start the ADC conversion by setting the SWSTART bit.

		ADC1->CR2  |= ADC_CR2_SWSTART;

	//	5. Read the resulting VSENSE data (CPU temp adc bits) in the ADC data register

	// >>> Put a time out here.  cjv.		
	
		while(!( ADC->CSR & ADC_CSR_EOC1  ) );

		// Get the raw adc bit value.  The value is 12 bits left aligned.
		*result_4f = ADC1->DR;				// Read A to D output data
}

/** ---------------------------------------------------------------------------- 
 * Convert the CPU bits to a fahrenheit value.
 * ----------------------------------------------------------------------------- 
*/

int16_t VSense;      //  Millivolts -- i.e. 2345  ==>  2345 mV  ==>  2.345 V
int16_t TmpF;

int16_t convertCPUBitsToF ( uint16_t adcBits )
{
   //  T e m p e r a t u r e   S e n s o r   B u i l t   i n t o   A R M   C o r t e x
   //
   //  Temperature (in °C) = 25°C + {(VSense - V25) / AvgSlope}
   //
   //     where:  VSense is the voltage we read from the temperature sensor
   //             V25 = 0.76V, which is the voltage of the sensor at 25°C
   //             AvgSlope = 2.5mV/degree C

   //  First, calculate the millivolts we read from the temp sensor:
   //     millivolts = 3300 mv * BitsRead / MaxBits;    (our Vref = 3.3 v = 3300 mV)
   //   (for best precision, multiply into long first, then do divide)
   VSense = ( (uint32_t)STM32_VREF_POS_MV  *  adcBits ) / STM32_ADC_MAX_BITS;

   //  Now calculate temperature as described above, using millivolts instead of volts:
   //   TmpC =  25°C + ((VSense - 760 mV) / (2.5 mV / DegC));
   //   TmpF = 9/5 * TmpC  +  32;
   TmpF = (uint16_t)( (9.0/5.0) * ( 25 + ((VSense - V25) / (AVG_SLOPE)) )  + 32 );

	return (TmpF);
}	

//-----------------------------------------------------------------------------------------------------------
// InitADC
//
// Initializes ADC1 out of power up or reset.
// Also configures ADCCLK which is common to all ADC modules to be 18 MHz based on an expected
// PCLK2 value of 36 MHz.
//
// Receives:	void
//
// Returns:		void
//-----------------------------------------------------------------------------------------------------------

void InitADC (void)
{
	// The clock for the analog circuitry is derived from PCLK2 and the ADCPRE bits in ADC_CCR.
	// The ADC clock for driving the adc conversions is derived from PCLK2 and a prescaler.
	// There are 4 possible prescalers configurable by the ADCPRE bits in the ADC_CCR register:
	// 00 - PCLK2/2, 01 - PCLK2/4, 10 - PCLK2/6, 11 - PCLK2/8.
	// This software expects PCLK2 = 36 MHz.
	// So, available ADC clock speeds are: 18 MHz, 9 MHz, 6 MHz, and 4.5 MHz.

	// This system will use an ADC clock of 18 MHz.  So clear the ADCPRE bits on reset.
	// A hardware reset will clear the ADCPRE bits; but, it is possible to get to this 
	// code after the bootloader which is allowed to set the ADC clock to whatever speed it needs.
	// So, clear ADCPRE bits here.  
	// Expected values:  PCLK2 = 36 MHz.  ADCPRE = '00'.  ADCCLK = 18 MHz.
	
	RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;				// Enable ADC1 clock.
	
	// Enable CPU Temperature Sensor, VRefInt, and VBat channels (for reading by ADC).
	// This also clears the ADCPRE bits (PCLK2/2) which indirectly chooses an 18 MHz ADCCLK.
	ADC->CCR = (ADC_CCR_TSVREFE | ADC_CCR_VBATE);
	
	ADC1->CR1 = 0;
	ADC1->CR2 = (ADC_CR2_ADON | ADC_CR2_ALIGN);	// Power ADC1 & left align returned data from ADC [12i:4f].
}
