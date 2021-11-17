// ------------------------------------------------------------------------------------------------
//
//
//                                     w a t c h d o g . h
//
//
// ------------------------------------------------------------------------------------------------

#ifndef WATCHDOG_H			// compile guard
#define WATCHDOG_H


//  w d o g   I n i t   W a t c h d o g   T i m e r   A n d   A c t i v a t e
//  Activates the ARM's Internal Watchdog system and configures the prescalar and reload value.
void wdogInitWatchdogTimerAndActivate( void );


//  w d o g   R e l o a d   W a t c h d o g   T i m e r
//  Tend to the watchdog by reloading a fresh "full" timeout period into the watchdog's count
//  down register.  As long as we keep returning here and reloading the counter before it ever
//  reaches 0, we hold off the watchdog reset.  If we are ever held off so long in a long loop
//  or infinite loop that we do not tend the watchdog in time, it will generate a hardware
//  interrupt and will reset the system.
void wdogReloadWatchdogTimer( void );


#endif  // compile guard

//  end of file