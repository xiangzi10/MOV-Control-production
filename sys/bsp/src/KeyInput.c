// ---------------------------------------------------------------------------------
// KeyInput.c 
// ---------------------------------------------------------------------------------

#include <stm32f2xx.h>
#include "LovBoard.h"
#include "MyDefs.h"
#include "KeyInput.h"  // Port mask definitions.

// ---------------------------------------------------------------------------------
// GetNewKeyCodeBitsSample
//
// This BSP routine is responsible for reading in all the available switches on 
// all the available hardware ports.  Each switch is read into a unique bit in 
// the 32 bit SwitchSample variable.  The order of the bits is defined in KeyInput.h.
// 24 unique switch readings are returned by this routine.  32 unique switch readings
// are possible if any additional switches are added to the hardware.
// ---------------------------------------------------------------------------------


uint32_t GetNewKeyCodeBitsSample( void )
{
uint32_t SwitchSample;

	// Read in all the possible switches and put into one 32 bit variable.
	// Each switch input will end up in a unique position.
	// NOTE:  See KeyInput.h for switch order in return value.
	
	// Read in and adjust position of Port B key inputs.
	SwitchSample = (GPIOB->IDR & PORTB_SWITCH_MASK);
	if(SwitchSample & BIT5)      // if bit5 is hi
  	{
   	SwitchSample |= BIT10;     // copy it to bit10
    	SwitchSample &= ~BIT5;     // and erase bit5
  	}
  	if(SwitchSample & BIT12)     // if bit12 is hi
  	{
   	SwitchSample |= BIT11;     // copy it to bit11
   	SwitchSample &= ~BIT12;    // and erase bit12
  	}	

	// Read in and adjust position of Port D key inputs.
	SwitchSample |= ((GPIOD->IDR & PORTD_SWITCH_MASK) << 8);
	
	// Read in Port E key inputs.  No position adjustment is necessary.
	SwitchSample |= (GPIOE->IDR & PORTE_SWITCH_MASK);
	
	// Read in and adjust position of Port F key inputs.
	SwitchSample |= ((GPIOF->IDR & PORTF_SWITCH_MASK) << 1);
	
	// Read in Port G key inputs.  No position adjustment is necessary.
	SwitchSample |= (GPIOG->IDR & PORTG_SWITCH_MASK);

	return (SwitchSample);
}


void InitKeyPorts (void)
{
	// Need all port pins to be inputs with pull down enabled.
	// Keys read in on Ports B, D, E, F, and G.
	// Keys can run at lowest speed.
	
	// Make the switch pins inputs by clearing their mode pins.
	GPIOB->MODER &= ~(GPIO_MODER_MODER5 | GPIO_MODER_MODER7 | GPIO_MODER_MODER8 | GPIO_MODER_MODER9 | GPIO_MODER_MODER12 );
	GPIOD->MODER &= ~(GPIO_MODER_MODER8 | GPIO_MODER_MODER9 | GPIO_MODER_MODER10 | GPIO_MODER_MODER11 | GPIO_MODER_MODER12 | 
							GPIO_MODER_MODER13 | GPIO_MODER_MODER14 | GPIO_MODER_MODER15 );
	GPIOE->MODER &= ~(GPIO_MODER_MODER12 | GPIO_MODER_MODER13 );
	GPIOF->MODER &= ~(GPIO_MODER_MODER4 | GPIO_MODER_MODER5 );
	GPIOG->MODER &= ~(GPIO_MODER_MODER2 | GPIO_MODER_MODER14 | GPIO_MODER_MODER15 );
	

	// >>> DEBUG for C8000 board.
	// ---------------------------------------------------------------------
//	GPIOE->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER1);
//	GPIOF->MODER &= ~(GPIO_MODER_MODER3);
//	GPIOG->MODER &= ~(GPIO_MODER_MODER3);
	// ---------------------------------------------------------------------

	// Set ports to slowest speed by clearing the 2 speed cfg pins (b'00').
	GPIOB->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR5 | GPIO_OSPEEDER_OSPEEDR7 | GPIO_OSPEEDER_OSPEEDR8 | GPIO_OSPEEDER_OSPEEDR9 | GPIO_OSPEEDER_OSPEEDR12 );
	GPIOD->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR8 | GPIO_OSPEEDER_OSPEEDR9 | GPIO_OSPEEDER_OSPEEDR10 | GPIO_OSPEEDER_OSPEEDR11 | GPIO_OSPEEDER_OSPEEDR12 | 
							  GPIO_OSPEEDER_OSPEEDR13 | GPIO_OSPEEDER_OSPEEDR14 | GPIO_OSPEEDER_OSPEEDR15 );
	GPIOE->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR12 | GPIO_OSPEEDER_OSPEEDR13 );
	GPIOF->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR4 | GPIO_OSPEEDER_OSPEEDR5 );
	GPIOG->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR2 | GPIO_OSPEEDER_OSPEEDR14 | GPIO_OSPEEDER_OSPEEDR15 );
	
	// Enable pull downs on all switch port pins.
	GPIOB->PUPDR &= ~( GPIO_PUPDR_PUPDR5 | GPIO_PUPDR_PUPDR7 | GPIO_PUPDR_PUPDR8 | GPIO_PUPDR_PUPDR9 | GPIO_PUPDR_PUPDR12 );
   GPIOB->PUPDR |= ( GPIO_PUPDR_PUPDR5_1 | GPIO_PUPDR_PUPDR7_1 | GPIO_PUPDR_PUPDR8_1 | GPIO_PUPDR_PUPDR9_1 | GPIO_PUPDR_PUPDR12_1 );
	
	GPIOD->PUPDR &= ~( GPIO_PUPDR_PUPDR8 | GPIO_PUPDR_PUPDR9 | GPIO_PUPDR_PUPDR10 | GPIO_PUPDR_PUPDR11 | GPIO_PUPDR_PUPDR12 | 
							 GPIO_PUPDR_PUPDR13 | GPIO_PUPDR_PUPDR14 | GPIO_PUPDR_PUPDR15 );
	GPIOD->PUPDR |= ( GPIO_PUPDR_PUPDR8_1 | GPIO_PUPDR_PUPDR9_1 | GPIO_PUPDR_PUPDR10_1 | GPIO_PUPDR_PUPDR11_1 | GPIO_PUPDR_PUPDR12_1 | 
							 GPIO_PUPDR_PUPDR13_1 | GPIO_PUPDR_PUPDR14_1 | GPIO_PUPDR_PUPDR15_1 );
	
   GPIOE->PUPDR &= ~( GPIO_PUPDR_PUPDR12 | GPIO_PUPDR_PUPDR13 );
	GPIOE->PUPDR |= ( GPIO_PUPDR_PUPDR12_1 | GPIO_PUPDR_PUPDR13_1 );

	GPIOF->PUPDR &= ~( GPIO_PUPDR_PUPDR4 | GPIO_PUPDR_PUPDR5 );
	GPIOF->PUPDR |= ( GPIO_PUPDR_PUPDR4_1 | GPIO_PUPDR_PUPDR5_1 );
	
	GPIOG->PUPDR &= ~( GPIO_PUPDR_PUPDR2 | GPIO_PUPDR_PUPDR14 | GPIO_PUPDR_PUPDR15 );
	GPIOG->PUPDR |= ( GPIO_PUPDR_PUPDR2_1 | GPIO_PUPDR_PUPDR14_1 | GPIO_PUPDR_PUPDR15_1 );

	// >>> DEBUG for C8000 board.
	// ---------------------------------------------------------------------
//	GPIOE->PUPDR &= ~( GPIO_PUPDR_PUPDR0 | GPIO_PUPDR_PUPDR1);
//	GPIOE->PUPDR |= ( GPIO_PUPDR_PUPDR0_1 | GPIO_PUPDR_PUPDR1_1);
//	GPIOF->PUPDR &= ~( GPIO_PUPDR_PUPDR3);
//	GPIOF->PUPDR |= ( GPIO_PUPDR_PUPDR3_1 );
//	GPIOG->PUPDR &= ~( GPIO_PUPDR_PUPDR3);
//	GPIOG->PUPDR |= ( GPIO_PUPDR_PUPDR3_1 );
	// ---------------------------------------------------------------------
	

}	
