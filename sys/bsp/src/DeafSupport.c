// DeafSupport.c

#include <stm32f2xx.h>
#include "MyDefs.h"
#include "LovBoard.h"
#include "DeafSupport_public.h"

// Function prototypes:
void ToggleStrobeLight (uint8_t strobeLightRequest);
void InitStrobeLight (void);

// ----------------------------------------------------------------------------------------
// History:
// The LOV HC11 board used PSD PortA,b1 as the strobe light output.
//  S t r o b e   l i g h t s   f o r   H e a r i n g   D i s a b l e d
//  In France we have a customer that needs external strobe lights (24v) hooked up
//  to alert hearing impaired employees of the end of cycle, etc.
//  We are using the expansion connector (MOSI/MISO, etc.) to turn strobe on/off.
//  A LOW output on PA1 will turn the strobe on.  HIGH turns it off.
//#define STROBE_OUTP_DDR    psd_PADirection   //  1 = Output  0 = Input
//#define STROBE_OUTP_PORT   psd_PADataOut
//#define STROBE_OUTP        b1                //  PA1: LOW = strobe on, HIGH = strobe off
// ----------------------------------------------------------------------------------------
// ARM design:
// The same connector is used but the output is now sent through a 3.3 -> 5 volt translator.
// The output pin is now connected to PortF, b8 of the ARM.
// The original rules apply:  0 - On, 1 - Off.
// The direction pin for the translator chip is PF8.
// The direction pin is an output and is set high to choose 3.3 -> 5 volt translation.

// The expansion connector has an additional output on pin 8 that is also routed through the translator.
// The HC11 design used PSD PortA, b2 for this pin.
// This additional output is now routed to PortF, b6 on the ARM.

void ToggleStrobeLight (uint8_t strobeLightRequest)
{
	// Set the direction pin for the voltage translator to be an output (A->B, 3.3V -> 5V)
	GPIOC->BSRRL = BIT2;     //  BSRRL: set the indicated port bit HIGH.

	if (strobeLightRequest == STROBE_LIGHT_ON)
	{
		GPIOF->BSRRH = BIT8;     //  BSRRH: set the indicated port bit LOW.	
	}
	else // Turn it off.	
	{
		GPIOF->BSRRL = BIT8;     //  BSRRL: set the indicated port bit HIGH.	
	}
}	

void InitStrobeLight (void) /*(uint8_t strobeLightRequest)*/
{
	// ---------------------- PORTF ---------------------------------------------
	// Strobe light output pin:
	// Setup PortF,b8 as output.
	
	// Make sure strobe light is off when port pin is configured as output.
	GPIOF->BSRRL = BIT8;     //  BSRRL: set the indicated port bit HIGH.	
	
	// AND off the old mode configuration.
	GPIOF->MODER &= ~GPIO_MODER_MODER8;
	
	// and or in the setup desired (output) 
	GPIOF->MODER |= GPIO_MODER_MODER8_0;
	
	// set the output type to push/pull (clear bit). 
	GPIOF->OTYPER &= ~GPIO_OTYPER_OT_8; 
	
	// Slowest speed (clear bits):
	GPIOF->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR8;
	
	// no pull-up or pull-down (clear bits):
	GPIOF->PUPDR &= ~GPIO_PUPDR_PUPDR8; 
	// --------------------------------------------------------------------------

	// ---------------------- PORTC ---------------------------------------------	
	// Translator direction pin:
	// Setup PortC,b2 pin as output, then set high to choose 3.3 -> 5 volt translation.
	// PF6 and PF8 are attached to this translator.  
	// NOTE:  Pins PF6 (labeled PF1) and PF8 (labeled PF6) are mislabled but available on P10.
	
	// Set the direction pin for the voltage translator to be an output (A->B, 3.3V -> 5V)
	// Make sure direction is correct before configuring pin as output.
	GPIOC->BSRRL = BIT2;     //  BSRRL: set the indicated port bit HIGH.

	// AND off the old mode configuration.
	GPIOC->MODER &= ~GPIO_MODER_MODER2;
	
	// and or in the setup desired (output) 
	GPIOC->MODER |= GPIO_MODER_MODER2_0;
	
	// set the output type to push/pull (clear bit). 
	GPIOC->OTYPER &= ~GPIO_OTYPER_OT_2; 
	
	// Slowest speed (clear bits):
	GPIOC->OSPEEDR &= ~GPIO_OSPEEDER_OSPEEDR2;
	
	// no pull-up or pull-down (clear bits):
	GPIOC->PUPDR &= ~GPIO_PUPDR_PUPDR2; 	
	
	// --------------------------------------------------------------------------
	
	// NOTE:  The strobe light is off when exiting this routine.
	// ToggleStrobeLight(STROBE_LIGHT_OFF);
}	