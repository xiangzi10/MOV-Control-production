/*
//  Gpio.c                              (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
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

#define gpioc 1               // for protos.h and vars.h

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// CMSIS includes
#include <stm32f2xx.h>

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>


// application includes
#include "TigerBrdA.h"
#include "Gpio.h"


// Module function prototypes
// void EXTI9_5_IRQHandler(void);    // external interrupts #5-9 ISR 		USED by TIGER encoder.
// void EXTI15_10_IRQHandler(void);  // external interrupts #10-15 ISR		USED by TIGER encoder.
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


/* Beginning (not completed) of interrupt handler for TIGER encoder.

void EXTI9_5_IRQHandler(void)

// ISR for EXTI 9-5, encoder channel B on PORTI Bit5
//
//
// Receives: not applicable to an ISR
//
// Returns:  not applicable to an ISR

{


  // clear the irq pending flag and exit
  EXTI->PR |= EXTI_PR_PR5;
}
*/


/* Beginning (not completed) of interrupt handler for TIGER encoder.
void EXTI15_10_IRQHandler(void)

// ISR for EXTI 15-10, encoder channel A on PORTH Bit13
//
//
// Receives: not applicable to an ISR
//
// Returns:  not applicable to an ISR

{


  // clear the irq pending flag and exit
  EXTI->PR |= EXTI_PR_PR13;
}
*/

void InitGpioA(void)
/*
// Initialize port A for use on the Tiger ARM Control Board. JTAG signals exist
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

  // PORTA bit 4 is the DAC1 output pin and is initialized here
  // as an analog pin
  GPIOA->MODER |= (GPIO_MODER_MODER4_0 | GPIO_MODER_MODER4_1);
}


void InitGpioB(void)
/*
// Initialize port B for use on the Tiger ARM Control Board. JTAG signals exist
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
  // enable the clock to port a
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

  // reset io port a
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOBRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOBRST;
}


void InitGpioC(void)
/*
// Initialize port C for use on the Tiger ARM Control Board.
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
// Initialize port D for use on the Tiger ARM Control Board.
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
  // enable the clock to port a
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;

  // reset io port a
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIODRST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIODRST;
}


void InitGpioE(void)
/*
// Initialize port E for use on the Tiger ARM Control Board. TRACE signals exist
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
  // enable the clock to port a
  RCC->AHB1ENR |= RCC_AHB1ENR_GPIOEEN;

  // reset io port a
  RCC->AHB1RSTR |= RCC_AHB1RSTR_GPIOERST;
  RCC->AHB1RSTR &= ~RCC_AHB1RSTR_GPIOERST;
}


void InitGpioF(void)
/*
// Initialize port F for use on the Tiger ARM Control Board.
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
// Initialize port G for use on the Tiger ARM Control Board.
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
// Initialize port H for use on the Tiger ARM Control Board.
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

/* Comments for TIGER encoder.  
  // PORTH bits 13 and 14 are inputs that monitors encoder signals
  // Channel A and Index. All port pins come out of reset as inputs.
*/
  
  GPIOH->BSRRH = 0xffff;         // reset all output bits

  /*
  // PORTH Bit 13 is the Encoder Channel A signal and will be set up
  // here to generate an interrupt on both rising and falling edges

  // clear the configuration bits fir the EXTI13 line
  SYSCFG->EXTICR[3] &= ~SYSCFG_EXTICR4_EXTI13;

  // assign the EXTI13 line to PORTH
  SYSCFG->EXTICR[3] |= SYSCFG_EXTICR4_EXTI13_PH;

  EXTI->RTSR |= EXTI_RTSR_TR13; // rising edge trigger enable
  EXTI->FTSR |= EXTI_FTSR_TR13; // falling edge trigger enable

  // ensure that the line 13 pending bit is cleared
  EXTI->PR |= EXTI_PR_PR13;

  // unmask the EXTI line 13 interrupt request at the EXTI module
  EXTI->IMR |= EXTI_IMR_MR13;

  // prioritize and enable the interrupt at the NVIC
  NVIC_SetPriority(EXTI15_10_IRQn, 0x03); // set interrupt priority
  NVIC_EnableIRQ(EXTI15_10_IRQn);         // and enable it
  */
}


void InitGpioI(void)
/*
// Initialize port I for use on the Tiger ARM Control Board.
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

  /*
  // PORTI bit 5 is an input that monitors encoder signal CHAN B
  // All port pins come out of reset as inputs.
  // PORTI bit 9 is LED3 driver, 1 = on, 0 = off
  GPIOI->MODER |= GPIO_MODER_MODER9_0;

  // set the output type to push/pull
  GPIOI->OTYPER &= ~GPIO_OTYPER_OT_9;

  GPIOI->BSRRH = 0xffff;         // reset all output bits

  // PORTI Bit 5 is the Encoder Channel B signal and will be set up
  // here to generate an interrupt on both rising and falling edges

  // clear the configuration bits fir the EXTI5 line
  SYSCFG->EXTICR[1] &= ~SYSCFG_EXTICR2_EXTI5;

  // assign the EXTI5 line to PORTI
  SYSCFG->EXTICR[1] |= SYSCFG_EXTICR2_EXTI5_PI;

  EXTI->RTSR |= EXTI_RTSR_TR5;  // rising edge trigger enable
  EXTI->FTSR |= EXTI_FTSR_TR5;  // falling edge trigger enable

  // ensure that the line 5 pending bit is cleared
  EXTI->PR |= EXTI_PR_PR5;

  // unmask the EXTI line 5 interrupt request at the EXTI module
  EXTI->IMR |= EXTI_IMR_MR5;

  // prioritize and enable the interrupt at the NVIC
  NVIC_SetPriority(EXTI9_5_IRQn, 0x04); // set interrupt priority
  NVIC_EnableIRQ(EXTI9_5_IRQn);         // and enable it
  */
}


