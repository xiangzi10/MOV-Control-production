// ================================================================================================
//
//
//                              G P T i m e r 7 - M o d b u s . h
//
//
// ================================================================================================

#ifndef GPTIMER7_MODBUS_H		//  include guard
#define GPTIMER7_MODBUS_H


//  >>> These variables used only for initial debugging purposes
//extern uint32_t	modbusIsrCount;
//extern uint32_t	modbusIsrCountHold;

//#define MODBUS_TIMEOUT_USEC (3646)		// 9600 BAUD = 960 chars per second = 1/960 = 1042 usec/char
													// 3.5 * char period = 3646 usec

#define MODBUS_TIMEOUT_USEC (10000000)		//  ISR every 10 seconds (psc = inc every msec)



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

// This is a private routine to the GPTimer7-Modbus.c file.

//#define TIM7_MAX_PERIOD_USEC  65535000
//#define TIM7_MIN_PERIOD_USEC  100

//void TIM7_setTimerPeriodInMicroSeconds( uint32_t timerPeriodInUsec );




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

void TIM7_restartTimer( void );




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
void TIM7_enableTimerInterrupts( uint32_t timerPeriodInUsec );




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
void TIM7_disableTimerInterrupts( void );




// ------------------------------------------------------------------------------------------------
//  T I M 7 _ D A C 2 _ I R Q H a n d l e r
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

void TIM7_DAC2_IRQHandler(void);




#endif		//  include guard


// end of file
