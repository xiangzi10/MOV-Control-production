// ================================================================================================
//
//
//                              G P T i m e r 7 - M o d b u s . c
//
//
// ================================================================================================

// CMSIS includes
#include "stm32f2xx.h"
#include "mbModbusCom.h"

//*************************************************************************************************
//
//					R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  Public routines
void TIM7_restartTimer( void );
void TIM7_enableTimerInterrupts( uint32_t timerPeriodInUsec );
void TIM7_disableTimerInterrupts( void );

//  Interrupt Routines (public)
void TIM7_IRQHandler(void);

//  Private Routines
#define TIM7_MAX_PERIOD_USEC  65535000
#define TIM7_MIN_PERIOD_USEC  100
void TIM7_setTimerPeriodInMicroSeconds( uint32_t timerPeriodInUsec );


// ------------------------------------------------------------------------------------------------
//  T I M 7 _ s e t T i m e r P e r i o d I n M i c r o S e c o n d s
//
//	 Loads the TIM7 Prescalar (PSC) and Auto-Reload Register (ARR) with values to generate the
//  specified time-out period, which is specified in microseconds (up to 65,535,000 usec -- 65 sec).
//
//  For timeout periods up to 65535 microseconds, the timeout resolution is 1 usec.
//  For periods from 65536 to 655350, the resolution is within 10 usec.  Max period = approx 655 ms.
//  For periods from 655351 to 6553500, the resolution is within 100 usec.  Max = approx 6.553 ms.
//  For periods from 6553501 to 65535000, the resolution is within 1 msec.	 Max = approx 65.536 sec.
//
//  Receives:  timerPeriodInUsec -- desired timeout period in microseconds
//					If requested period is above max period, it is set for max period.
//					If requested period is below min period, it is set for min period.
//
//  Returns:   void
// ------------------------------------------------------------------------------------------------

void TIM7_setTimerPeriodInMicroSeconds( uint32_t timerPeriodInUsec )
{
	//  >>> NOTE: This code assumes a system clock of 36 MHZ!
	//  >>> This should really be handled by a #define for the system clock!

	//  Max value we can accomodate is 65,535,000 microseconds (over 65 seconds).
	//  Min value we will accomodate is 100 microseconds.
	if ( timerPeriodInUsec > TIM7_MAX_PERIOD_USEC )
		timerPeriodInUsec = TIM7_MAX_PERIOD_USEC;
	else if ( timerPeriodInUsec < TIM7_MIN_PERIOD_USEC )
		timerPeriodInUsec = TIM7_MIN_PERIOD_USEC;

	//  NOTE: PSC and ARR registers want values 1 less than desired period.
	//	 Want to count "N" clocks? Counter goes from 0 to N-1 and repeats.  Load ARR with N-1.

	//  On TIM7 timer, PSC and ARR are 16-bit registers.  Keep values <= 0xFFFF.
	if ( timerPeriodInUsec <= 0xFFFF )
	{													//  For periods <= 65535 (65 msec), set prescalar to
		TIM7->PSC = 36-1;							//  div by 36 so we get 1 MHz (1 usec) clk into counter,
		TIM7->ARR = timerPeriodInUsec-1;		//  then ARR counts period directly, in microseconds
	}
	else if ( timerPeriodInUsec <= 10*0xFFFF )
	{														//  For periods up to 655350 usec (655 msec)
		TIM7->PSC = 360-1;							//  we set prescalar ouput to clock every 10 usec,
		TIM7->ARR = (timerPeriodInUsec/10)-1;	//  then set ARR = periodInUsec/10.
	}
	else if ( timerPeriodInUsec <= 100*0xFFFF )
	{														//  For periods up to 6553500 usec (6.55 sec),
		TIM7->PSC = 3600-1;							//  we set prescalar ouput to clock every 100 usec,
		TIM7->ARR = (timerPeriodInUsec/100)-1;	//  then set ARR = periodInUsec/100.
	}
	else
	{														//  For periods up to 65535000 usec (65.5 sec),
		TIM7->PSC = 36000-1;							//  we set prescalar ouput to clock every 1000 usec,
		TIM7->ARR = (timerPeriodInUsec/1000)-1;//  then set ARR = periodInUsec/1000.
	}

}




// ------------------------------------------------------------------------------------------------
//  T I M 7 _ r e s t a r t T i m e r
//
//  Restarts the TIM7 timeout period, with fresh starts on Prescalar and Counter, without
//  triggering an interrupt here.  The new timeout period uses whatever values are already
//  in the PSC prescalar and ARR auto-reload registers.  Also, all other aspects of the TIM7
//  timer must have already been configured by the "enable Timer Interrupts" routine.
//
//  Receives:  void
//
//  Returns:   void
// ------------------------------------------------------------------------------------------------

void TIM7_restartTimer( void )
{
   //  Restart the timeout period by forcing the UG (update generation) bit.
	//  This causes the PSC prescalar and ARR auto-reload registers to be reloaded from
	//  their buffered values (which must have been set already), and forces the CNT register
	//  to restart at 0.  However, since we operate in "CR1.URS = 1" mode, writing the UG bit
	//  and restarting the timer does NOT generate an interrupt here.  Only counter overflow
	//  (counting up to ARR value) triggers an interrupt.

	TIM7->EGR |= TIM_EGR_UG;	//  Set the UG bit.  Will be cleared by hardware response.

	TIM7->SR &= ~TIM_SR_UIF;	//  reset TIM7 IRQ pending status, in case it had already triggered
}




// ------------------------------------------------------------------------------------------------
//  T I M 7 _ e n a b l e T i m e r I n t e r r u p t s
//
//	 GPTimer7 is used to generate timer interrupts for the Modbus protocol state machine.
//
//  Receives:  timerPeriodinUsec -- desired timeout period in microseconds
//					If requested period is above max period, it is set for max period.
//					If requested period is below min period, it is set for min period.
//
//  Returns:   void
// ------------------------------------------------------------------------------------------------
void TIM7_enableTimerInterrupts( uint32_t timerPeriodInUsec )
{
	RCC->APB1ENR |= RCC_APB1ENR_TIM7EN;			// turn on the clock to timer7
	RCC->APB1RSTR |= RCC_APB1RSTR_TIM7RST;		// reset timer7
	RCC->APB1RSTR &= ~RCC_APB1RSTR_TIM7RST;
	NVIC_ClearPendingIRQ(TIM7_IRQn);  			// clear any pending IRQ in the NVIC

	// CR1:
	// TIM7 always counts UP, from 0.  Does not have a TIM_CR1_DIR bit (forced 0 ==> upcount).
	// "Upcount only" also means no TIM_CR1_CMS alignment mode.
	// ARPE = 1 ==> buffered Auto Reload Register (though we won't likely change ARR)
	// URS = 1 ==> interrupt on overflow/underflow only (not on setting UG bit, or slave mode)
	TIM7->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;		// CEN = 0 for now ==> counter not running

	// CR2: no options selected
	// MMS for "Master Mode Selection" is only option, we have have no need for it
	TIM7->CR2 = 0x0000;

	// SMCR: TIM7 timer does not have a Slave Modes Control Register

	// DIER: DMA/Interrupt Enable Register
	// UIE = 1 ==> interrupt on update event only (counter overflow)
	TIM7->DIER = TIM_DIER_UIE;

	// SR: reset all status bits
	// TIM7 has only one status bit: UIF -- "Update" Interrupt Flag
	TIM7->SR = 0x0000;

	// EGR: TIM7 has only one bit here: "UG" bit can be set to 1 to force an immediate reload event.
	// We will use the UG bit below when we start the timer running
	TIM7->EGR = 0x0000;

	// CCMR1, CCMR2, CCER, CCR1, CCR2, CCR3, CCR4:  Capture/Compare Registers
	// TIM7 does not have capture/compare functions -- no CCMR1, CCMR2, CCER, or CCRx registers.

	// DCR, DMAR: TIM7 does not have any DMA capabilities

	// Configure the requested timeout period, via Prescalar (PSC) and Auto-Reload (ARR) registers.
	TIM7_setTimerPeriodInMicroSeconds( timerPeriodInUsec );

	// Set the counter to 0 and reload the prescalar (UG bit does this) and start the timer running.
	TIM7->EGR |= TIM_EGR_UG;		//  Set the UG bit.  Will be cleared by hardware response.
	TIM7->CR1 |= TIM_CR1_CEN;

	// Configure and enable the Interrupt Vector.  We use the same priority for the UART interrupts.
	NVIC_SetPriority( TIM7_IRQn, MODBUS_NVIC_PRIORITY );		// set the timer7 IRQ priority
	NVIC_EnableIRQ( TIM7_IRQn );										// and unmask it

}




// ------------------------------------------------------------------------------------------------
//  T I M 7 _ d i s a b l e T i m e r I n t e r r u p t s
//
//  GPTimer7 is used to generate timer interrupts for the Modbus communication protocol.
//  This routine disables interrupts and stops the timer.
//
//  Receives:  void
//
//  Returns:   void
// ------------------------------------------------------------------------------------------------
void TIM7_disableTimerInterrupts( void )
{

	NVIC_DisableIRQ( TIM7_IRQn );				// disable the TIM7 interrupt

	TIM7->DIER &= ~TIM_DIER_UIE;				// disable timer's "update event" interrupt

	TIM7->SR &= ~TIM_SR_UIF;					// reset TIM7 IRQ pending status

	TIM7->CR1 &= ~TIM_CR1_CEN;					// stop the timer from counting

}




// ------------------------------------------------------------------------------------------------
//  void TIM7_IRQHandler(void)
//
//  This interrupt routine is triggered when Timer 7 counts up to its reload value.
//  In normal modbus operation, this occurs only when we are not receiving characters.
//  This timer is normally reset to 0 each time we receive a character, so this timer interrupt
//  occurs only when we HAVEN'T received a character for a certain amount of time.
//
//  The normal timeout period is the equivalent of 3.5 character periods at the current modbus
//  BAUD rate.  As specified by the modbus protocol, the end of a packet is indicated when no
//  additional characters are received for a period of 3.5 character transmission periods.
//
//  In addition to using this timer to mark the end of a received modbus packet, we also use it
//  to keep calling the modbus state machine.  When a packet it received by the low-level comms
//  routines, they set a flag to notify the high level routines that a packet is ready for
//  processing.  When the high level routines have finished processing the packet, they set
//  the modbus state to indicate that a reply packet is ready to be sent, or perhaps they reset
//  the modbus state back to an idle mode if no reply is needed.  Regardless, it is this timer
//  interrupt that continues to call the modbus state machine, so that a reply will be
//  transmitted when appropriate.
// ------------------------------------------------------------------------------------------------

void TIM7_IRQHandler(void)
{
	if (TIM7->SR & TIM_SR_UIF)
	{
		TIM7->SR &= ~TIM_SR_UIF;					// reset TIM7 IRQ pending status

   	mbModbusIdleLineTimeout();
	}
}




// end of file
