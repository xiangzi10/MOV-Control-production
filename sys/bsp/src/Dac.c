/*
//  Dac.c                               (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//
//
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/

// CMSIS includes
#include <stm32f2xx.h>

// application includes
#include "LovBoard.h"
#include "Dac.h"

// Function prototypes:
void SetAudioVolume(uint8_t volumeDAC);
void SetDacVout1(float vout);
void InitDac1(void);


// Module variables:
uint16_t AudioVolume;

// Vref/DAC_MAX_VAL = 3.3VDC/4095 = DACout voltage change per each lsb change
#define DAC_STEP_VAL    .00080586


void SetAudioVolume(uint8_t volumeDAC)
/*
//  Sets the audio volume from the argument passed in, 0 (min vol) to 100 (max vol).
//  The DAC level in the audio circuit actually works as an *attenuator* setting.
//  Attenuation setting is from 0 to 100, where 0 produces max volume and 100 is "off".
//
//
// Receives:  volume - volume of audio signal expressed as a percentage
//                     from 0 to 100
//
// Returns:   void
*/
{
float t1, t2;
uint16_t ui1;

	// If the volume argument is out of range adjust to max limit.
	if(volumeDAC > 100)
	{	
		volumeDAC = 100;
	}
	
	// set the *attenuation* of the audio signal
	AudioVolume = volumeDAC;
	t1 = (float)((float)(100-volumeDAC) / 100); // convert volume --> attenuation
	t2 = (float)((float)4095 * t1);             // calc dac value
	ui1 = (uint16_t) t2;                        // convert to uint16_t
	DAC->DHR12R1 = ui1;                         // and write it
}



void SetDacVout1(float vout)
/*
// Calculates the dac out value from the desired voltage 'vout' and
// writes this value to the dac output register.
//
//
// Receives:  void
//
// Returns:   void
*/
{
uint32_t dor1;

  // calculate the 12 bit DAC value for the desired output voltage
  dor1 = (uint32_t)((float)vout/(float)DAC_STEP_VAL);

  // set the DAC output voltage
  DAC->DHR12R1 = dor1;
}


void InitDac1(void)
/*
// Performs the initialization of DAC1.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // PORTA bit 4 is the DAC1 output pin and is initialized here
  // as an analog pin (mode 3).
  GPIOA->MODER |= GPIO_MODER_MODER4;

  // enable the clock to the DAC module interface
  RCC->APB1ENR |= RCC_APB1ENR_DACEN;

  // reset the dacs
  RCC->APB1RSTR |= RCC_APB1RSTR_DACRST;
  RCC->APB1RSTR &= ~RCC_APB1RSTR_DACRST;

  // set the dac trigger mode to "software triggered"
  DAC->CR |= (DAC_CR_TSEL1_0 | DAC_CR_TSEL1_1 | DAC_CR_TSEL1_2);

  // set the DAC output to zero
  DAC->DHR12R1 = 0;

  // enable DAC1
  DAC->CR |= DAC_CR_EN1;
}


