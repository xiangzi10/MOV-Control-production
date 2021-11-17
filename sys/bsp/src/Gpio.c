/*
//  Gpio.c                              (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   LOV Control - ARM - BSP
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  Initializers for the 16 bit, General Purpose IO Ports A through I. Each
//  port initializer (A - I) resets the IO port then sets up the pins on that
//  port as input or output. Only the pins used as bit IO are setup here.
//
//  IO pins that are utilized as alternate functions for peripheral modules
//  are set up by the peripheral module initializer that will control that
//  pin.
//
//  This module also containes the ISR functions for the enabled EXTIs (IO pin
//  external interrupt IRQs).
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/

// CMSIS includes
#include <stm32f2xx.h>

// application includes
#include "Gpio.h"


// Module function prototypes
void InitGpioA(void);             // IO port A initialization
void InitGpioB(void);             // IO port B initialization
void InitGpioC(void);             // IO port C initialization
void InitGpioD(void);             // IO port D initialization
void InitGpioE(void);             // IO port E initialization
void InitGpioF(void);             // IO port F initialization
void InitGpioG(void);             // IO port G initialization
void InitGpioH(void);             // IO port H initialization
void InitGpioI(void);             // IO port I initialization



// Module variables
//

void InitGpioA(void)
/*
// Initialize port A for use on the LOV ARM Control Board. JTAG signals exist
// on port a bits 13, 14 and 15 these port pins are not used by the application.
// Care must be taken to not alter these pin configuration bit fields.
//
// Any alternate function pin remaping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  	// enable the clock to port a
  	RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

  	// reset io port a
  	RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOARST;
  	RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOARST;
}


void InitGpioB(void)
/*
// Initialize port B for use on the LOV ARM Control Board. JTAG signals exist
// on port b bits 3 & 4. These port pins are not used by the application. Care
// must be taken to not alter these pin configuration bit fields.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port b
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

  // reset io port b
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOBRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOBRST;
}


void InitGpioC(void)
/*
// Initialize port C for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port c
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOCEN;

  // reset io port c
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOCRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOCRST;
}


void InitGpioD(void)
/*
// Initialize port D for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  	// enable the clock to port d
  	RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;

  	// reset io port d
  	RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIODRST;
  	RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIODRST;
}


void InitGpioE(void)
/*
// Initialize port E for use on the LOV ARM Control Board. TRACE signals exist
// on port E bits 2 - 6. These port pins are not used by the application. Care
// must be taken to not alter these pin configuration bit fields.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  	// enable the clock to port e
  	RCC->AHB1ENR |= RCC_AHB1ENR_GPIOEEN;

  	// reset io port e
  	RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOERST;
  	RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOERST;

	// TRACE PORT SETUP:

	// Add in the trace port setup if trace capability is needed.

	// AND off any previous mode setup
	GPIOE->MODER &= ~(GPIO_MODER_MODER2 | GPIO_MODER_MODER3 | GPIO_MODER_MODER4 | GPIO_MODER_MODER5 | GPIO_MODER_MODER6 );    	
	// Set mode to alternate function.
	GPIOE->MODER |= (GPIO_MODER_MODER2_1 | GPIO_MODER_MODER3_1 | GPIO_MODER_MODER4_1 | GPIO_MODER_MODER5_1 | GPIO_MODER_MODER6_1);
	
	// Set port speed to fastest speed.
	GPIOE->OSPEEDR |= (GPIO_OSPEEDER_OSPEEDR2 | GPIO_OSPEEDER_OSPEEDR3 | GPIO_OSPEEDER_OSPEEDR4 | GPIO_OSPEEDER_OSPEEDR5 | GPIO_OSPEEDER_OSPEEDR6);

	// NOTE:  The alternate function register is cleared on a reset of the port and the Trace alternate function is setting 0.
	// So, no need to clear GPIOE_AFRL, b2-b6 settings.
	// OTYPER setting is cleared on reset as well.	

	// END OF TRACE PORT SETUP.
}


void InitGpioF(void)
/*
// Initialize port F for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port f
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOFEN;

  // reset io port f
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOFRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOFRST;
}


void InitGpioG(void)
/*
// Initialize port G for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port g
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;

  // reset io port g
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOGRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOGRST;
}


void InitGpioH(void)
/*
// Initialize port H for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port h
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOHEN;

  // reset io port h
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOHRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOHRST;

// >>> This line might not be needed, check with Harold.  cjv.
// >>> This port had some external interrupts associated with it on the Tiger project.  
  
  GPIOH->BSRRH = 0xffff;         // reset all output bits
}


void InitGpioI(void)
/*
// Initialize port I for use on the LOV ARM Control Board.
//
// Any alternate function pin remapping is performed by the peripheral
// initialization routine requiring the remap.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // enable the clock to port i
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOIEN;

  // reset io port i
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOIRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOIRST;
}


