// LEDFlasher.c

// CMSIS includes
#include <stm32f2xx.h>

#include "LovBoard.h"

// Function prototypes:
void toggleAliveLED(void);
void initLedPort(void);

void toggleAliveLED(void)
{
	GPIOE->ODR ^= BIT9;         // toggle the LED on/off
}
	
void initLedPort(void)
{
	// PORTE bit 9 is the Heart Beat LED output; 0 = on, 1 = off.
  	GPIOE->MODER &= ~GPIO_MODER_MODER9;
  	GPIOE->MODER |= GPIO_MODER_MODER9_0;

  	// set the output type to push/pull
  	GPIOE->OTYPER &= ~GPIO_OTYPER_OT_9;

	// reset heartbeat led output pin (low turns the LED on)	
  	GPIOE->BSRRH = BIT9;
}	