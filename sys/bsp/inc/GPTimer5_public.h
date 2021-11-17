// GPTimer5_public.h

#ifndef GP_TIMER5_PUBLIC_H
#define GP_TIMER5_PUBLIC_H

#include <stdint.h>

// Variables:

//  The main loop will monitor the TIM3_alive and TIM5_alive flags
//  to assure that TIM3 / TIM5 timer interrupts do not somehow get
//  disabled.  These flags are SET byte ISR routines, and may  	
//  be cleared by main loop or other validation monitoring code.  
extern uint8_t TIM5_16hz_alive;

// Function prototypes:

void TIM5_CallBack(void);
void TIM5_Enable16HzTimerInterrupts( void );
void TIM5_Disable16HzTimerInterrupts( void );

#endif // GP_TIMER5_PUBLIC_H