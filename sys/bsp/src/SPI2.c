/*
//  SPI2.c                              (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Drivers and API for the SPI #2 port. This port is used to clock dot data
//  out to the display hardware.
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

#include "MyDefs.h"

// CMSIS includes
#include <stm32f2xx.h>

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>

// application includes
#include "LovBoard.h"
#include "SPI2.h"

// Function prototypes:

void SPI2_IRQHandler(void);
void SPI2_TxISR(void);
uint8_t SPI2PutWchar(uint16_t);
void SPI2PutString(uint8_t *, uint8_t);
void InitSPI2(void);

// Module variables:

uint8_t spi2_txbuf_in;
uint8_t spi2_txbuf_out;
uint8_t spi2_txbuf_count;
uint8_t spi2_active;
uint16_t spi2_txbuf[MAX_SPI_DISP_BUFS + 1];


void SPI2_IRQHandler(void)
/*
// Determines the cause of the interrupt request and calls the appropriate
// IRQ handler.
//
//  Receives: not applicable to an ISR
//
//  returns:  not applicable to an ISR
*/
{
uint16_t spi2_status;

  	spi2_status = SPI2->SR;      // read the spi`s status register

  	if(spi2_status & BIT1)       // if Tx buf empty interrupt
	{
		SPI2_TxISR();              // transmit next char if available
	}
}


void SPI2_TxISR(void)
//
// SPI2 Transmitter interrupt service routine. Retreives a char from the
// transmitter ring buffer and writes it to the transmitter data register.
//
//
// Receives:  void
//
// Returns:   void
//
{
	// if the Tx buffer is empty, flag the transmitter as inactive
	// and return
	if(spi2_txbuf_count == 0)
	{
		// Disable interrupt first in code.  It was found that if the TXE interrupt was disabled on the 
		// last step here then the interrupt would still be active and code would come back here one
		// more time after TXE interrupt was disabled.  In this code order, the transmission
		// "reloading" is complete when the interrupt is disabled first.
		SPI2_TX_INT_DISABLE;			// disable interrupt first and then cfg.    
		spi2_active = FALSE;			// tx machine no longer sending data
	  	return;                   	// and exit
	}
	
	// Tx buffer not empty, transmit the next byte
	SPI2->DR = spi2_txbuf[spi2_txbuf_out++];
	--spi2_txbuf_count;          // decrement the tx buffer counter
	
	// check buffer array bounds and reset if necessary
	if(spi2_txbuf_out > MAX_SPI_DISP_BUFS)
	  spi2_txbuf_out = 0;
}


uint8_t SPI2PutWchar(uint16_t wch)
/*
// Places a wide character (16 bit) in the Tx buffer for transmission. If the
// interrupt driven process is inactive it is re-started.
//
// Receives:  wch   - The character to be transmitted
//
// Returns:   TRUE  - if there was room in the Tx buffer for the character
//            FALSE - if the Tx buffer was full
*/
{
  // if the Tx buffer is full return FALSE, char was not sent
  if(spi2_txbuf_count > MAX_SPI_DISP_BUFS)
    return FALSE;

  // place the character in the Tx buffer
  spi2_txbuf[spi2_txbuf_in++] = wch;
  ++spi2_txbuf_count;          // increment the Tx buffer count

  // check buffer array bounds and reset if necessary
  if(spi2_txbuf_in > MAX_SPI_DISP_BUFS)
    spi2_txbuf_in = 0;

  return TRUE;                // character was placed, return true
}


void SPI2PutString(uint8_t *dat, uint8_t bcnt)
/*
// Places data from uint8 dat[] in the Tx buffer for transmission. Uses bcnt
// for the quantity to place.
//
// Receives:  dat  - a pointer to the data array to be sent
//            bcnt - the number of bytes to send
//            cs   - the chip select to use for this transmission
//
// Returns:   void
*/
{
uint8_t i;
uint8_t status;
uint16_t wch;

  i = 0;                      // init the string index

  while(i < bcnt)             // while there are characters left to send
  {
    wch = (dat[i] << 8);
    wch |= dat[i + 1];

    status = FALSE;

    // attempt to place a character in the Tx buffer
    while(status == FALSE)
    {
      status = SPI2PutWchar(wch);

      if(!status)
		{   
			taskYIELD();
		}	
	}

    // attempt to place a character in the Tx buffer


    if(status)                // if the character was placed
      i += 2;                 // index the next wide character
  }

  	spi2_active = TRUE;         // flag Tx machine as active
  	SPI2_TX_INT_ENABLE;         // enable the spi interrupt
}


void InitSPI2(void)
/*
// Initializes the SPI2 port to write display data to the display.
// SPI clk is 4.5 MHz (fpclk (18MHz) / 4 = 4.5 MHz)
// fpclk = HSE / 4 = 72 MHz / 4 = 18 MHz.
//
//
//  Receives: void
//
//  Returns:  void
*/
{
	// enable the clock to the SPI2 controller
	RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;
	
	// reset the SPI2 module
	RCC->APB1RSTR |= RCC_APB1RSTR_SPI2RST;
	RCC->APB1RSTR &= ~RCC_APB1RSTR_SPI2RST;
	
	// ------------------------PORT B ----------------------------------------------------
	// init PORTB bits 13 and 15 as alternate function pins
	// AND off the old mode configuration for pins PB13 and PB15
	GPIOB->MODER &= ~(GPIO_MODER_MODER13 | GPIO_MODER_MODER15);
	
	// PORTB bits 13 and 15 will be alternate function pins (SPI2)
	GPIOB->MODER |= (GPIO_MODER_MODER13_1 | GPIO_MODER_MODER15_1);
	
	// PB13 is SPI2 CLK, an alternate function output
	// PB15 is SPI2 MOSI, an alternate function output
	GPIOB->OTYPER &= ~GPIO_OTYPER_OT_13;
	GPIOB->OTYPER &= ~GPIO_OTYPER_OT_15;
	
	// no pull-up or pull-down resistor for these pins
	GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR13 | GPIO_PUPDR_PUPDR15);
	
	// set these output pins to 25MHz medium speed
	GPIOB->OSPEEDR |= (GPIO_OSPEEDER_OSPEEDR13_0 | GPIO_OSPEEDER_OSPEEDR15_0);
	
	// set the alternate function for PB13 and PB15 to AF5 (SPI)
	GPIOB->AFR[1] &= (uint32_t) 0x0f0fffff; // and off the alternate function select bits
	GPIOB->AFR[1] |= (uint32_t) 0x50500000; // now set PB13 & 15 to 5, SPI.

	// -----------------------------------------------------------------------------------	
	// PortB, b14 is display data strobe.
	GPIOB->MODER &= ~GPIO_MODER_MODER14;		// Set mode bits = '01' ==> output
	GPIOB->MODER |= GPIO_MODER_MODER14_0;
	// set the output type to push/pull
  	GPIOB->OTYPER &= ~GPIO_OTYPER_OT_14;

	// >>> Init value??? cjv.
	
	// -----------------------------------------------------------------------------------	
 	// PortG, b4 is display driver enable.
	GPIOG->MODER &= ~GPIO_MODER_MODER4;			// Set mode bits = '01' ==> output
	GPIOG->MODER |= GPIO_MODER_MODER4_0;     
	GPIOG->OTYPER &= ~GPIO_OTYPER_OT_4;
	GPIOG->ODR &= ~BIT4;	
	// -----------------------------------------------------------------------------------	
	
	// 1 wire bidirectional, Tx, 16 bit, master, pclk/8, cpol & cpha = 00
//	SPI2->CR1 = 0xc814;   // 1100 1000 0001 0100;

  // 1 wire bidirectional, Tx, 16 bit, master, pclk/8, cpol & cpha = 00
  // orig:  SPI2->CR1 = 0xc814;   // 1100 1000 0001 0100;
  SPI2->CR1 = SPI_CR1_BIDIMODE | SPI_CR1_BIDIOE // Single wire (bidirectional) mode, Outp enabled
            | SPI_CR1_DFF                       // DFF = 1  ==>  send 16 bits at a time
            | SPI_CR1_SSM | SPI_CR1_SSI         // Software Slave Mgmt, int SS = 1 (not slave)
            | SPI_CR1_BR_0                      // Baud 001 = Fpclk / 4 = 18 MHz / 4 = 4.5 MHz. 
            | SPI_CR1_MSTR;                     // We are Master
	
  // NOTE:  Fpclk = 72 Mhz / PPRE bit value = 72 Mhz / 4 = 18 Mhz.
  
  // set the SSOE bit for proper opperation
	SPI2->CR2 = SPI_CR2_SSOE;   // 0000 0100;
	
	// initialize all of the buffers, indexes and counts used
	spi2_txbuf_in = 0;          // used to place bytes into the Tx buffer
	spi2_txbuf_out = 0;         // used to retrieve bytes from the Tx buffer;
	spi2_txbuf_count = 0;       // Tx buffer byte count;
	
	NVIC_SetPriority(SPI2_IRQn, 2);		// set the SPI2 IRQ priority
	NVIC_EnableIRQ(SPI2_IRQn);          // and unmask it
	
	// enable SPI2
	SPI2->CR1 |= SPI_CR1_SPE;       // 0000 0000 0100 0000;
}

