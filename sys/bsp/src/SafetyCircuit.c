// SafetyCircuit.c
// BSP files for checking if heat safety circuit is tripped or not tripped.

// CMSIS includes
#include <stm32f2xx.h>

#include "SafetyCircuit_public.h"

// application includes
#include "LovBoard.h"

// Function prototypes:
uint8_t GetSafetyCircuitStatus (uint8_t side);
void initSafetyCircuits (void);

// ----------------------------------------------------------------------------------------------------------
// initSafetyCircuits
// 
// Set up both safety circuit monitoring pins as inputs.
// ----------------------------------------------------------------------------------------------------------

void initSafetyCircuits (void)
{
	// Make the pins inputs by clearing their mode pins.
	GPIOC->MODER &= ~GPIO_MODER_MODER3;		// Right/Full vat safety circuit.
	GPIOF->MODER &= ~GPIO_MODER_MODER10;	// Left vat safety circuit.
	
	// Set ports to slowest speed by clearing the 2 speed cfg pins (b'00').
	GPIOC->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR3;
	GPIOF->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR10;
	
	// Disable pull ups/downs.
	GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR3;
	GPIOF->PUPDR &= ~GPIO_PUPDR_PUPDR10;
}	

// ----------------------------------------------------------------------------------------------------------
// GetSafetyCircuitStatus
// ----------------------------------------------------------------------------------------------------------

uint8_t GetSafetyCircuitStatus (uint8_t side)
{
	if (side == LEFT_SAFETY_CIRCUIT)
	{
		if (GPIOF->IDR & BIT10) return (SC_TRIPPED);
		else return (SC_NORMAL);
	}
	else // RIGHT_SAFETY_CIRCUIT.
	{	
		if (GPIOC->IDR & BIT3) return (SC_TRIPPED);
		else return (SC_NORMAL);		
	}
}	