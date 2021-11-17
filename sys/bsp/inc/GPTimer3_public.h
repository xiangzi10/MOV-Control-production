// GPTimer3_public.h

#ifndef GP_TIMER3_PUBLIC_H
#define GP_TIMER3_PUBLIC_H

#include <stdint.h>

// Variables:

/*  The main loop will monitor the TIM3_alive and TIM5_alive flags  */
/*  to assure that TIM3 / TIM5 timer interrupts do not somehow get  */
/*  disabled.  These flags are SET byte ISR routines, and may  	  */
/*  be cleared by main loop or other validation monitoring code.    */
extern uint8_t TIM3_300hz_alive;

// Function prototypes:

void TIM3_CallBack(void);
void TIM3_Enable300HzTimerInterrupts(void);
void TIM3_Disable300HzTimerInterrupts( void );

#endif // GP_TIMER3_PUBLIC_H