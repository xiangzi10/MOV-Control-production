/*
//  GPTimer4.c                          (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Drivers and API for the General Purpose Timer #4. This timer is dedicated
//  to driving the audio output utilizing PWM Channel 1.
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
#include "GPTimer4.h"
#include "Dac.h"
#include "Dac_public.h"			// Volume control.

// Module function prototypes:

void TurnAudio(uint8_t);
void SetAudioFrequency(uint16_t);
void SetAudioDutyCycle(uint16_t);
void SetAudioParameters(uint16_t, uint8_t, uint8_t);
void InitSpeakerParms(void);
void InitTimer4(void);


// Module variables:

uint16_t AudioFrequency;
uint16_t AudioDutyCycle;
uint16_t FreqMaxCount;



void TurnAudio(uint8_t audioswitch)
//
// Turns the audio on by enabling timer 4 to count. The frequency,
// duty cycle and gain must also be set for proper opperation.
//
//
// Receives:  audioswitch - 0 = OFF, > 0 = ON
//
// Returns:   void
//
{
	if(audioswitch > 0)     // if ON is indicated
	{
		// Transfer preload registers (frequency and volume periods) to shadow registers by
		// causing an update event (UEV) on timer 4 channel 1 before starting timer.
		TIM4->EGR |= TIM_EGR_UG;		// Update generation, 
		TIM4->CR1 |= TIM_CR1_CEN;    	// enable timer 4 counting
	}
	else                    // else OFF is indicated
	{
		TIM4->CR1 &= ~1;     // disable timer 4 counting

		TIM4->CCR1 = 0;		// Force PWM output low.
//		TIM4->ARR = 50;		// Set to (quickest possible period / 2) for quick response when turned
									// back on.  Could be as low as 1.
		
// The PWM output is on in PWM mode 1 when timer4 < timer 4 CCR1.
// In other words the output is on if the timer is less than the duty cycle.
// The PWM output can be forced low by setting TIM4_CCR1 = 0.
// The PWM output can be forced high by setting TIM4_CCR1 = the current freq. period + 1.
// An update event (UEV) must occur for the new TIM4_CCR1 value to be loaded into the active register.
// The timer can probably be left alone.

// Could set CCR1 to 0 and ARR to 1 to turn off pwm.  However, can't use pwm interrupt with 
// this set up.  Setting ARR to 1 allows quicker response on next new frequency.

	}
}


void SetAudioFrequency(uint16_t frequency)
/*
// sets the audio frequency from the argument 'frequency' passed in.
//
// Receives:  frequency - real frequency desired in Hz (31 - 20000)
// 31 is lowest allowable value otherwise run over 65535 value.
// ARR is only 16 bits wide.

// Returns:   void
*/
{
	uint16_t dutyCounts;

	// if the frequency argument is out of range return
	if(frequency < 31 || frequency > 20000)
		return;

	// sets the frequency of the PWM output
	AudioFrequency = frequency;                 // store as current frequency
	FreqMaxCount = ((2000000 / frequency) - 1); // calculate reload reg val
	
	AudioDutyCycle = 50;              	// Force 50% duty
	dutyCounts = FreqMaxCount >> 1;
	
	TIM4->ARR = FreqMaxCount;                   // and write it to the reload reg

	// the duty cycle is reset here. The percentage remains as it was but
	// must be recalculated and set for the new frequency setting
	// SetAudioDutyCycle(AudioDutyCycle);
	TIM4->CCR1 = dutyCounts;   			// (duty = half of total period)

  
}


void SetAudioDutyCycle(uint16_t dutycycle)
/*
// sets the audio duty cycle from the argument 'dutycycle' passed in. The duty
// cycle on Timer-4 Channel-1 out is set with a resolution of 1% regardless of
// the pwm frequency.
//
//
// Receives:  dutycycle - duty cycle of audio signal expressed as a percentage
//                        from 0 to 100
//
// Returns:   void
*/
{
float t1, t2;
uint16_t ui1;

  // if the duty cycle argument is out of range return
  if(dutycycle > 100)
    return;

  // sets the duty cycle
  AudioDutyCycle = dutycycle;                   // store as current duty cycle
  t1 = (float)((float)dutycycle / 100);         // make duty cycle real
  t2 = (float)((float)(FreqMaxCount + 1) * t1); // calc ccr1 reg val
  ui1 = (uint16_t) t2;                          // convert to uint16_t
  TIM4->CCR1 = ui1;                             // and write it
}


void SetAudioParameters(uint16_t Afrequency, uint8_t Adutycycle, uint8_t requestedVolume)
/*
// sets the audio frequency, duty cycle and gain from the arguments passed in
//
//
// Receives:  Afrequency - real frequency desired in Hz (31 - 20000)
//            Adutycycle - duty cycle of the PWM audio signal as a percentage
//            requestedVolume    - volume expressed as a percentage (0 - 100)
//
// Returns:   void
*/
{
//float t1, t2;
//uint16_t ui1;

	// if the requested frequency, duty cycle, or volume argument is out of range, set volume to 0. 
	// if the requested frequency or volume = 0, set volume to 0.
	if((Afrequency < 31) || (Afrequency > 20000) || (Adutycycle > 100) || (requestedVolume > 100) ||
		(requestedVolume == 0))
	{
		requestedVolume = 0;
		SetAudioVolume(requestedVolume);
		// Turn off PWM?
		
		AudioFrequency = 0;
		TIM4->CCR1 = 0;
		TIM4->ARR = 50;		// Set to (quickest possible period / 2) for quick response when turned
									// back on.  Could be as low as 1.
		return;
	}

	// If change in volume, update to requested .
   if ( AudioVolume != requestedVolume )
   {
		SetAudioVolume(requestedVolume);
   }	

	// If change in frequency, update to requested.
	if (AudioFrequency != Afrequency)	
	{
		// SetAudioFrequency automatically adjusts the duty cycle hardware register based
		// on current requested frequency and duty cycle.
		AudioDutyCycle = Adutycycle;
		SetAudioFrequency(Afrequency); 
	}
	// No change in frequency; but, duty cycle has been changed. 	
	else if (AudioDutyCycle != Adutycycle) 
	{
		SetAudioDutyCycle(Adutycycle);
	}

	// If this far than there is a valid frequency and volume.
	// Make sure PWM is on.
	if ((TIM4->CR1 & TIM_CR1_CEN) != TIM_CR1_CEN) 
	{
		// Transfer preload registers (frequency and volume periods) to shadow registers by
		// causing an update event (UEV) on timer 4 channel 1 before starting timer.
		TIM4->EGR |= TIM_EGR_UG;
		TIM4->CR1 |= TIM_CR1_CEN;    	// enable timer 4 counting
	}
	
}


void InitSpeakerParms(void)
{
	InitTimer4();
	AudioFrequency = 0;
	AudioDutyCycle = 0;
	AudioVolume = 0;
}

void InitTimer4(void)
/*
// Initializes TIMER4 as a PWM output on channel 4 for audio.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // init PORTB bit 6 as an alternate function pin
  // AND off the old mode configuration for pin PB6
  GPIOB->MODER &= ~GPIO_MODER_MODER6;

  // PORTB bit 6 will be an alternate function pin (TIM4 - CH1 Out)
  GPIOB->MODER |= GPIO_MODER_MODER6_1;

  // PB6 is TIM4 - CH1 Out, an alternate function output
  GPIOB->OTYPER &= ~GPIO_OTYPER_OT_6;

  // no pull-up or pull-down resistor for this pin
  GPIOB->PUPDR &= ~GPIO_PUPDR_PUPDR6;

  // set the output speed to 2MHz low speed
  GPIOB->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR6;

  // set the alternate function of PB6 to AF2 (TIM4 - CH1 Out)
  GPIOB->AFR[0] &= (uint32_t) 0xf0ffffff; // and off the alternate function select bits
  GPIOB->AFR[0] |= (uint32_t) 0x02000000; // and set PB6 AF to 2, TIM4 - CH1 Out

  RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;     // turn on the clock to timer4
  RCC->APB1RSTR |= RCC_APB1RSTR_TIM4RST;  // reset timer4
  RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM4RST;
  NVIC_ClearPendingIRQ(TIM4_IRQn);        // clear any pending IRQ in the NVIC

  // up counter, auto preload/reload (of TIM4_ARR - pwm period) enabled, edge aligned mode (not center aligned).
  // TIM4_ARR register is buffered so that changing the pwm period doesn't cause glitches
  // in the signal.  The last tone (period) will finish, a UEV (Update EVent) will occur, and
  // the new period value will be loaded.
  // b7 - 1.  		ARPE:	Auto-Reload Preload Enable:  1 - TIM4_ARR register is buffered.  
  //							This prevents glitches when changing period (frequency).
  // b6,b5 - 0.	CMS:  Center-Aligned Mode Selection:  0 - Edge aligned mode.  Non zero values chose center aligned modes.
  // b4 - 0.		DIR:	DIRection.  0 - Up counter.
  // b3 - 0.		OPM:	One Pulse Mode: 0 - disabled.  Counter is not stopped at update event.
  // b2 - 0.		URS:	Update Request Source:  0 - Chooses UEV event sources as counter overflow/underflow, 
  //							setting the UG bit, update generation through the slave mode controller.
  // b1 - 0.		UDIS:	Update DISable:  0 - UEV is enabled and triggered by sources from b2 choices.  Buffered registers are then loaded
  //							with their preload values on a UEV.
  // 							Set this bit to 1 when loading new values of duty cycle and period at the same time.
  //							Otherwise, the timer could hit a UEV and update one of the registers; but, not the other (until next UEV).
  // b0 - 0.		CEN:	Counter ENable:  0 - counter disabled, 1 - counter enabled.
  
  TIM4->CR1 = 0x0080;           // 0b0000000010000000;

  // no options selected
  TIM4->CR2 = 0x0000;           // 0b0000000000000000;

  // slave modes disabled
  TIM4->SMCR = 0x0000;          // 0b0000000000000000;

  // No interrupts or dma requests are used with this timer.
  TIM4->DIER = 0x0000;          // 0b0000000000000000;

  // reset all status bits
  TIM4->SR = 0x0000;            // 0b0000000000000000;

  // set PWM mode 1 on channel 1 and set the capture compare on
  // channel 1 as an output
  TIM4->CCMR1 = 0x0068;         // 0b0000000001101000;

  // capture/compare mode set as output on ch3 & 4
  // but irrelevant, not used
  TIM4->CCMR2 = 0x0000;         // 0b0000000000000000;

  // enable the output of timer 4 channel 1
  TIM4->CCER = 0x0001;          // 0b0000000000000001;

  // no events generated by software at init time
  TIM4->EGR = 0x0000;           // 0b0000000000000000;

  // the clock on the APB1 bus is 18MHz. This clock is doubled
  // to 36MHz to all of the timers on the APB1 bus.
  //
  // The prescaler is set to clock the timer 4 count register at a
  // frequency of 2MHz
  //
  // PSC = ((APB1 CLK / DESIRED PRESCALER OUT FREQ) - 1)
  // PSC = ((36000000 / 2000000) - 1) = 17
  //
  TIM4->PSC = 17;

  // This register sets the frequency of the PWM signal on timer 4 channel 1
  // It is initialized to zero here and will be changed by the application
  // for the various sounds played
  TIM4->ARR = 0;

  // This register sets the duty cycle of the PWM signal on timer 4 channel 1
  // It is initialized to zero here and will be changed by the application
  // for the various sounds played
  TIM4->CCR1 = 0x0000;

  // init the timer counter reg to zero
  TIM4->CNT = 0;

  // DMA not used with this timer
  TIM4->DCR = 0x0000;    // 0b0000000000000000;
  TIM4->DMAR = 0x0000;   // DMA not used with this timer
}



