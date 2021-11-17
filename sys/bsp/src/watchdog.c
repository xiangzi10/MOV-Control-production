// ------------------------------------------------------------------------------------------------
//
//
//                                     w a t c h d o g . c
//
//
// ------------------------------------------------------------------------------------------------

#define WATCHDOG_C

#include <stm32f2xx.h>

#include "Watchdog_public.h"


// --------------------------  E x t e r n a l   V a r i a b l e s  -------------------------------


// -----------------------------  L o c a l   V a r i a b l e s  ----------------------------------



//*************************************************************************************************
//
//					R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  Public routines
void wdogInitWatchdogTimerAndActivate( void );
void wdogReloadWatchdogTimer( void );

//  Private routines



//*************************************************************************************************


#define WDOG_PRESCALAR	(0x0004)		//  Prescalar bits = '100' ==> each count = 2 ms @32 KHz
												//  Prescalar bits = '011' ==> each count = 1 ms @32 KHz

#define WDOG_TIMEOUT_COUNT (4000)	//  Timeout count = 4000 ==> watchdog period = 8.0 sec @32 KHz
												//							 	 ==> watchdog period = 4.3 sec @60 KHz

//  w d o g   I n i t   W a t c h d o g   T i m e r   A n d   A c t i v a t e
//  Activates the ARM's Independent Watchdog system and configures the prescalar and reload value.
//
//  The watchdog system runs from its own 40 Khz (approx) RC oscillator.  The actual frequency
//  can range from 30 KHz to 60 KHz.
//
//  The system consists of a 12-bit watchdog countdown timer, a timer Prescalar (PR) register,
//  a timer Reload (RLR) register, and a Key (KR) register.
//
//  The Key register is written with various special values as follows:
//	 - write 0x5555 to KR to enable write access to the Prescalar register
//	 - write 0x5555 to KR to enable write access to the Reload register
//	 - write 0xCCCC to KR to to initiate watchdog timer countdown (activate the watchdog system)
//	 - write 0xAAAA to KR to to reload the watchdog timer with the value from the Preload register.
//
//  If the "hardware watchdog" bit is enabled in the ARM device congiguration bits, the watchdog
//  timer starts counting down from 0xFFF immediately at hard power on, at the default Prescalar
//  setting of 0000 (/4), which would produce a watchdog timeout in approximately 512 ms if the
//  RC frequency is 32 Khz (example given in the ARM data sheet).  Since the RC can range from
//  30 Khz to 60 Khz, the actual timeout range from 0xFFF to 0x000 is 273 mS to 546 mS.
//
//  The normal procedure is to activate the watchdog at power up and establish values for the
//  Prescalar and Reload registers.  Then, periodic calls are made to a routine that reloads
//  the watchdog timer from the value in the Reload register.  If the periodic reload routine
//  doesn't occur in time -- due to an infinite loop in the software, for example -- and the
//  watchdog timer is ever allowed to count all the way down to 000, then a hardware reset
//  is generated and the control completely resets and powers up again.

void wdogInitWatchdogTimerAndActivate( void )
{
	//  NOTE: If "hardware watchdog" bit is enabled in device configuration bits, the watchdog
	//  system starts running immediately at power up.  Otherwise, watchdog system starts
	//  here when we write 0xCCCC to the key register.
   IWDG->KR = 0xCCCC;		//  Start the watchdog system running

	//  "Prescalar" and "Reload" registers:
	//  Must first write 0x5555 to the "key" register in order to write to Prescalar or Reload reg.
	//  Also, must make sure no update is already in progress.  Update in progress could take
	//  up to 5 RC clock cycles -- i.e. could take 625 usec if RC = 32 Khz.

	while ( IWDG->SR & IWDG_SR_PVU );      //  Make sure no Prescalar Value Update in progress

	IWDG->KR = 0x5555;							//  Enable Prescalar register write access

	IWDG->PR = WDOG_PRESCALAR;

	while ( IWDG->SR & IWDG_SR_RVU );      //  Make sure no Reload Value Update in progress

	IWDG->KR = 0x5555;							//  Enable Reload register write access

	IWDG->RLR = WDOG_TIMEOUT_COUNT;

	//  Finally, write 0xAAAA to the key register to force the initial load of the watchdog
	//  timeout period.  This causes the "Reload" register value to be transferred to the
	//  actual watchdog countdown register.  If that countdown register ever counts all the way
	//  down to 0, a hardware reset is generated.
	IWDG->KR = 0xAAAA;							//  Start the first time-out period

}



//  w d o g   R e l o a d   W a t c h d o g   T i m e r
//  Tend to the watchdog by reloading a fresh "full" timeout period into the watchdog's count
//  down register.  As long as we keep returning here and reloading the counter before it ever
//  reaches 0, we hold off the watchdog reset.  If we are ever held off so long in a long loop
//  or infinite loop that we do not tend the watchdog in time, it will generate a hardware
//  reset and will reset the entire system.
void wdogReloadWatchdogTimer( void )
{
	//  Write 0xAAAA to the key register to again force the pre-programmed reload value
	//  to be transferred into the watchdog countdown register.

	IWDG->KR = 0xAAAA;							//  Reload timer with "full timeout period" value

}




//  end of file
