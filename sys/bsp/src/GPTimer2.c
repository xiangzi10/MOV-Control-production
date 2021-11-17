/*
//  GPTimer2.c                          (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Drivers and API for the General Purpose Timer #2. This timer drives 8
//  software timers with a tick period of 100uS. These 8 software timers are
//  for general purpose use by the application programmer.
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
#include "GPTimer2.h"


#if (MAX_SYS_TIMERS != 0)
// NOTE: MAX_SYS_TIMERS is defined in GPTimer2.h.

// Module function prototypes:
void TIM2_IRQHandler(void);   // timer2 isr
uint8_t StartTimer(uint32_t, SYSTMR *);
void AbortTimer(SYSTMR *);
void Delay(uint32_t);
void InitTimer2(void);        // initialize and start timer2

// Module variables:
//uint8_t DisplayPeriodCounter;
uint32_t Timers[MAX_SYS_TIMERS];
volatile uint32_t *Tstatus[MAX_SYS_TIMERS];



void TIM2_IRQHandler(void)
/*
// TIMER2 ISR
//
// This ISR has a period of 100 micro seconds and a frequency of 10 KHz. It
// manages and updates the 8 system software timers. If a system timer has not
// reached zero it is decremented.
//
// The display period timer is also managed within this ISR. The display task
// is unblocked for execution every 1.1 mille seconds (909 Hz).
//
//
// Receives: not applicable to an ISR
//
// Returns:  not applicable to an ISR
*/
{
uint8_t i;

	TIM2->SR &= ~BIT0;          // reset TIM2 IRQ pending status
  
	// update the system software timers
  for(i = 0; i < MAX_SYS_TIMERS; i++)
  {
    if(Timers[i] > 0)         // if this timer is still counting down
    {
      --Timers[i];            // decrement this timer
      --*Tstatus[i];          // and this timer`s status variable

      if(Timers[i] == 0)      // if this timer has reached zero
        Tstatus[i] = 0;       // NULL this timer`s status pointer
    }
  }
}


uint8_t StartTimer(uint32_t tval, SYSTMR *status)
/*
// Start a system timer for the calling function. Return Success or Failure
// status. Failure to start a timer is possible if all 8 system timers are
// in use.
//
//
// Receives: tval - the time value of the timer to start
//           *status - a pointer to the status var the calling function uses
//
// Returns:   Success = timer number used (0 - 7)
//            Failure = NO_TIMER (defined as 0xff)
*/
{
uint8_t i;

  i = 0;                      // init i for while()

  while(i < MAX_SYS_TIMERS)  // look for an unused timer
  {
    if(Timers[i] == 0)        // if this timer is unused
    {
      *status = tval;         // set the timer status to equal tval
      Tstatus[i] = status;    // status pointer for this timer, updated by ISR
      Timers[i] = tval;       // copy in this timer`s value
      break;                  // timer found and started, leave while() loop
    }

    ++i;                      // unused timer not found yet, look at next timer
  }

  if(i >= MAX_SYS_TIMERS)     // if no unused timer found
    return NO_TIMER;          // return "no timer found"

  return i;                   // timer started, return the timer number
}


void AbortTimer(SYSTMR *status)
/*
// Prematurely stops a timer and releases it back to the system for use.
//
//
// Receives: *status, timer status for the calling function
//
// Returns:  void
*/
{
uint8_t i;

  i = 0;                      // init i for while()

  // find the timer to be released
  while(i < MAX_SYS_TIMERS)
  {
    if(Tstatus[i] == status)  // if this is the timer to be released
    {
      Timers[i] = 0;          // zero the timer
      Tstatus[i] = 0;         // and NULL its status pointer
      break;                  // and exit
    }
  }
}


void Delay(uint32_t td)
/*
// starts a timer for the time indicated by 'td'. waits on the timer to
// lapse then returns.
//
//
// Receives:  td - timer time value * 100us
//
// Returns:   void
*/
{
volatile SYSTMR tmr;

  // attempt to start a timer until a timer is started
  while(StartTimer(td, &tmr) == NO_TIMER)
    ;

  // spin here until the timer lapses
  while(tmr > 0)
    ;
}


void InitTimer2(void)
/*
// Timer2 provides an IRQ every 100us. It is initialized to count down and
// generate an interrupt on zero then reload and
// and cycle again continuously.
//
// 8 general purpose software timers are available from this one timer for use
// by the application software.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  RCC->APB1ENR |= BIT0;       // turn on the clock to timer2
  RCC->APB1RSTR |= BIT0;      // reset timer2
  RCC->APB1RSTR &= ~BIT0;
  NVIC_ClearPendingIRQ(TIM2_IRQn);  // clear any pending IRQ in the NVIC

  // interrupt on overflow/underflow only,
  // counting down, auto preload/reload enabled
  TIM2->CR1 = 0x0094;           // 0000000010010100;

  // no options selected
  TIM2->CR2 = 0x0000;           // 0b0000000000000000;

  // slave modes disabled
  TIM2->SMCR = 0x0000;          // 0b0000000000000000;

  // interrupt on update only (overflow or underflow set in CR1)
  TIM2->DIER = 0x0001;          // 0b0000000000000001;

  // reset all status bits
  TIM2->SR = 0x0000;            // 0b0000000000000000;

  // no events generated by software at init time
  TIM2->EGR = 0x0000;           // 0b0000000000000000;

  // capture/compare mode set as output but irrelevant, not used
  TIM2->CCMR1 = 0x0000;         // 0b0000000000000000;

  // capture/compare mode set as output but irrelevant, not used
  TIM2->CCMR2 = 0x0000;         // 0b0000000000000000;

  // all timer outputs disabled
  TIM2->CCER = 0x0000;          // 0b0000000000000000;

  // count reg performs a 10 count then reloads every 100us
  // For use with period = 100 usec, use value 9-0, 100KHz prescaler f / 10 = 10KHz, p=100us
  // For use with period = 1000 usec, use value 99-0.
  
  TIM2->CNT = 99; // was 9.

  // prescaler set to clock the count register every 10us
  // 36MHz timer clk / 360 = 100KHz
  TIM2->PSC = 359;

  // automatic reload register reloads the count reg when count = 0
  // For use with period = 100 usec, 100KHz prescaler f / 10 = 10KHz, p=100us
  // For use with period = 1000 usec (1 msec), 100KHz / 100 = 1 KHz, p=1000usec.
  TIM2->ARR = 99;	// was 9.
  TIM2->CCR1 = 0x0000;   // capture/compare channel 1 value
  TIM2->CCR2 = 0x0000;   // capture/compare channel 2 value
  TIM2->CCR3 = 0x0000;   // capture/compare channel 3 value
  TIM2->CCR4 = 0x0000;   // capture/compare channel 4 value

  // DMA not used with this timer
  TIM2->DCR = 0x0000;    // 0b0000000000000000;
  TIM2->DMAR = 0x0000;   // DMA not used with this timer

  NVIC_SetPriority(TIM2_IRQn, 12);  // set the timer2 IRQ priority
  NVIC_EnableIRQ(TIM2_IRQn);        // and unmask it
  TIM2->CR1 |= BIT0;                // enable the timer

//  DisplayPeriodCounter = 0;        // init the display period time counter
}

#endif
