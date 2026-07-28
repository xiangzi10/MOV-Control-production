/*
//  SPI1.c                              (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   LOV Control - ARM - BSP
//  Author:    Harold Ritter, Craig Vagedes, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  Drivers and API for the SPI #1 port. This port is used to transmit and
//  receive IO data to/from the IO board.
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2013.03.15: Started
//    CJV - 2013.04.01: Revised.
//
// ***************************************************************************
*/

// CMSIS includes
#include <stm32f2xx.h>

#include "MyDefs.h"

// application includes
#include "LovBoard.h"
#include "SPI1_public.h"

// Function prototypes:

uint8_t SPI1ReadDigitalInputs (uint8_t * readBuffer);
void SPI1ClockDataToOutpDriverChips(uint8_t Data1, uint8_t Data2, uint8_t Data3);
void DoAToDSpiTransfer( uint16_t *result_4f, uint8_t convReqCode );
void SPI1SendData (uint8_t *DataBuf, uint8_t NumBytes);
void InitSPI1(void);

// Defines for chip selects, strobe lines, shift load lines, etc.
#define ADC_CS			BIT0	// PC0

// LOV:
#define OUTPUTS_ENABLE BIT0	// PORTF,b0.
#define OUTPUTS_STROBE BIT1	// PORTF,b1.

// ************************************************************************************************
// >>> NOTE: The interrupt driven, buffered SPI system is not currently being used for SPI1.
// >>>       Individual users of the SPI do a local busy-wait on the data transfers.
// ************************************************************************************************


// -------------------------------------------------------------------------------------------
// SPI1ReadDigitalInputs:
// Read in 3 bytes of data into 3 consecutive bytes pointed to by the caller.
// -------------------------------------------------------------------------------------------

uint8_t SPI1ReadDigitalInputs (uint8_t * readBuffer)
{
   // This variable always produces a warning because it is used to clear the
   // RXNE bit below.  So it is "set" but never used.  This is ok.
   // Use volatile to suppress warning, compiler is not allowed to optimize code
   // with respect to this variable.
   //volatile uint8_t  temp;

   //  Shift registers have been in "load" mode since we left here last time.
   //  Take the "Shift/Load*" signal back high -- puts regs in "shift" mode...
   //  Setting this high also turns on the data line drive circuit.
   //  NOTE: We must otherwise keep S/L LOW (when we leave here) to keep MISO tristated!
   GPIOC->BSRRL = BIT4;       // HIGH ==> shift mode, enable drive

   //  S e n d / R e c e i v e   t h r e e   b y t e s . . .
   //temp = SPI1->DR;     //  Make sure RXNE bit is clear to start with
   (void)SPI1->DR;   // Read and discard data register to clear RXNE bit in status register.

   //  We send "junk" 0x80's data in order to drive the MOSI/MISO transfer
   //  (0x80 makes it easy to see start of each byte on the oscilloscope)
   SPI1->DR = 0x80;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );      // busy-wait on "Rcv Not Empty" bit
   //  Get the data shifted in...
   *readBuffer = SPI1->DR;

   //  S e c o n d   b y t e . . .
   SPI1->DR = 0x80;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );
   *(readBuffer+1) = SPI1->DR;

   //  T h i r d   b y t e . . .
   SPI1->DR = 0x80;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );
   *(readBuffer+2) = SPI1->DR;

   //  Set the shift registers Shift/Load line LOW in order to tristate the shift reg data line.
   //  Shift regs are in "load" mode the entire time we're gone.
   GPIOC->BSRRH = BIT4;       // LOW ==> reset SHIFT/LOAD* to LOAD* state

	//  S h i f t   R e g i s t e r s   A b n o r m a l ?
   //  >>> Don't really have this feature at the moment -- keep it disabled
   //shift_regs_abnormal_yn = YN_NO;
   return YN_NO;  // Return NO, shift registers read correctly (No error).
}

// -------------------------------------------------------------------------------------------
// SPI1ClockDataToOutpDriverChips:
// Send out 3 bytes of data.  Order sent out is Data1 then Data2 then Data3.	
// -------------------------------------------------------------------------------------------

void SPI1ClockDataToOutpDriverChips(uint8_t Data1, uint8_t Data2, uint8_t Data3)
{
	uint8_t volatile temp;

	//  S e n d   D a t a   t o   U L N 5 8 9 1 / 5 8 4 1   d r i v e r   c h i p s
   //  We have a mix of three ULN5891/5841 chips chained together, so we need to
   //  clock out three bytes of data, then assert the "Strobe" (latch in) signal.

   //  ULN5891 data sheet specifies xxx (X MHz) clk rate.  However, chips are
   //  located remotely on I/O board, over a cable, so we'll go slower.

   //  We'll use the "Rcv Not Empty" bit to indicate when each byte transfer
   //  is complete, even though we don't really care about the data we receive here.
   temp = SPI1->DR;     //  Make sure RXNE bit is clear to start with

   //  Send the first byte
   SPI1->DR = Data1;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );  //  Wait on "Rcvd" flag (rcv not empty)
   temp = SPI1->DR;                          //  Read data register to clear "Rcvd" flag

   //  Send the second byte
   SPI1->DR = Data2;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );
   temp = SPI1->DR;

   //  Send the third byte
   SPI1->DR = Data3;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 );
   temp = SPI1->DR;


   //  Now assert the strobe pulse to lock in sent 3 bytes.
   GPIOF->BSRRL = OUTPUTS_STROBE;        // set strobe output high

   for( temp = 0; temp < 6; temp++ );

   GPIOF->BSRRH = OUTPUTS_STROBE;        // set the strobe low again


   //  Make sure the outputs are enabled for these drivers (active low).
   GPIOF->BSRRH = OUTPUTS_ENABLE;
}


//-------------------------------------------------------------------------------------------------
//  D o A T o D S p i T r a n s f e r
//
//  This routine sends the "next" request to the a-to-d chip, while clocking in the previous
//  a-to-d conversion result.
//
//  The data is transferred immediately, using busy-waiting (not interrupts) to tranfer successive
//  bytes.  The caller must pass the channel request code in the convReqCode parameter.
//
//  After returning from this call, the result of the PREVIOUS a-to-d conversion is available in
//  the result_4f variable.  This result is a left-justified [12i:4f] value.
//
// ------------------------------------------------------------------------------------------------

void DoAToDSpiTransfer( uint16_t *result_4f, uint8_t convReqCode )

{
   uint8_t volatile temp;
   uint16_t rcvdData;

   //  Select the appropriate SPI rate, etc.
   //  >>> We SHOULD have something here to set the SPI transfer rate...

   //  Chip-select the a-to-d
   GPIOC->BSRRH = ADC_CS;          // set the CS output LOW to select the A-to-D

   //  NOTE: TLC2543 data sheet indicates a delay of at least 1.425uS is required from CS low
   //  to 1st clock edge!  This helps reduce noise on CS from affecting the conversion result.
   //  2012.04.20: Via scope, 50 loops takes about 8.9 us.  10 loops should be 1.78 us.
   // >>> NEED A BETTER "NOP" HERE -- NEED TO KILL ABOUT 1.5 USEC
   for ( temp = 0; temp < 10; temp++ );

   //  T w o   B y t e   t r a n s m i s s i o n
   //   send:     Channel Code, don't care byte;
   //   receive:  high byte, low byte of prev result.
   temp = SPI1->DR;     //  Read Data Reg to make sure RXNE bit is clear to start with

   //  Send conversion request code, wait for rcv complete, grab high byte of prev conv
   SPI1->DR = convReqCode;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 )
   {
   	// wait for byte to be sent
   }

   // High byte of data.
	rcvdData = (SPI1->DR) << 8;

   //  Send 0 for second byte (don't care), wait for rcv complete, grab low byte of prev conv
   SPI1->DR = 0;
   while ( (SPI1->SR & SPI_SR_RXNE) == 0 )
   {
   	// wait for byte to be sent
   }

   // Low byte of data.
	rcvdData += SPI1->DR;

   //  Deselect the a-to-d chip
   GPIOC->BSRRL = ADC_CS;          // set the CS output HIGH to deselect the A-to-D

   //  Send the received data back in the "result" variable
   *result_4f = rcvdData;

}

// ------------------------------------------------------------------------------------------------
// SPI1SendData - Send out a number of bytes.
//
// Receives: Transmission data pointer, number of data bytes to send.
// Returns:  void - could have pointer to receiving buffer.
// ------------------------------------------------------------------------------------------------
 
void SPI1SendData (uint8_t *DataBuf, uint8_t NumBytes) 
{
    uint8_t  temp;

    //  We'll use the "Rcv Not Empty" bit to indicate when each byte transfer
    //  is complete, even though we don't really care about the data we receive here.
    (void)SPI1->DR; // Read DR (and throw away result) to clear RXNE

    for ( temp = 0; temp < NumBytes; temp++)
    {
        //  Send data:
        SPI1->DR = *(DataBuf + temp);
        while ( (SPI1->SR & SPI_SR_RXNE) == 0 );  //  Wait on "Rcvd" flag (rcv not empty)
        (void)SPI1->DR; // Read DR to clear RXNE
    }
}

// ------------------------------------------------------------------------------------------------
// InitSPI1:
// Set up SPI1, Gain Amp/Mux CS, EEProm CS, ADC CS, and shift/load line.  
// LOV: Output Enable, Output data strobe.
// ------------------------------------------------------------------------------------------------

void InitSPI1(void)
/*
// Initializes the SPI1 port as a master for reading and writing the IO on
// the IO board.
//
//
//  Receives: void
//
//  Returns:  void
*/
{
	// ---------------------- PORTA -----------------------------------------------------------
	// init PORTA bits 5, 6 and 7 as alternate function pins
	// AND off the old mode configuration for pins PA 5, 6 & 7
	GPIOA->MODER &= ~(GPIO_MODER_MODER5 | GPIO_MODER_MODER6 | GPIO_MODER_MODER7);
	
	// PORTA bits 5, 6 and 7 will be Alternate function 5 - SPI1
	GPIOA->MODER |= (GPIO_MODER_MODER5_1 | GPIO_MODER_MODER6_1 | GPIO_MODER_MODER7_1);
	
	// PA5 is SPI1 CLK, an alternate function output
	// PA6 is SPI1 MISO, an alternate function input
	// PA7 is SPI1 MOSI, an alternate function output
	GPIOA->OTYPER &= ~(GPIO_OTYPER_OT_5 | GPIO_OTYPER_OT_7);
	
	// no pull-up or pull-down resistor for these pins
	GPIOA->PUPDR &= ~(GPIO_PUPDR_PUPDR5 | GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR7);
	
	// set the output speed to 100MHz High speed
	GPIOA->OSPEEDR |= (GPIO_OSPEEDER_OSPEEDR5 | GPIO_OSPEEDER_OSPEEDR7);
	
	// set the alternate function for PA 5, 6 & 7 to AF? (SPI1)
	GPIOA->AFR[0] &= (uint32_t) 0x000fffff; // and off the alternate function select bits
	GPIOA->AFR[0] |= (uint32_t) 0x55500000; // now set PA 5, 6 & 7 to AF5 (SPI1)
	// ----------------------------------------------------------------------------------------
	
	// ---------------------- PORTD -----------------------------------------------------------
	// The output enable line (PF0) and output data strobe (PF1) are fed into a translator chip.
	// The direction of that translator chip is controlled by PD3.  Configure PD3 as an output and
	// set the line high so that the translator pins are outputs.
	
	// set the output high
	GPIOD->BSRRL = BIT3;
	// AND off the old mode configuration.
	GPIOD->MODER &= ~(GPIO_MODER_MODER3);
	// and or in the setup desired (output).
	GPIOD->MODER |= (GPIO_MODER_MODER3_0);
	// set the output type to push/pull (clear bit).
	GPIOD->OTYPER &= ~(GPIO_OTYPER_OT_3);
	// no pull-up or pull-down
	GPIOD->PUPDR &= ~(GPIO_PUPDR_PUPDR3);
	// ----------------------------------------------------------------------------------------
	

	// ---------------------- PORTF -----------------------------------------------------------
	// PORTF BIT0 is the enable signal for the output data and must be low to enable outputs.
	// PORTF BIT1 is the output data strobe and must be set up as an output. 
	
	// AND off any previous mode setup
	// PORTF BIT2 is the output driver chip select (Not used on LOV but used on C8000).
	// PORTF BIT7 is the gain amp chip select output.
	// PORTF BIT9 is the EEProm chip select.  Set as output and high.
	
	// LOV:
	// PF0 - Output driver chips start out in shift mode by setting this pin low. (5891 strobe)	
	// PF1 - Disable the outputs on the IO board on init by setting this pin high. (5891 output enable) 
	// PF2 - Active low (output driver cs).  Set high for reset.	
	// PF7 - Active low (gain amp cs).  Set high for reset.
	// PF9 - Active low (EEProm cs).  Set high for reset.
	GPIOF->BSRRH =  OUTPUTS_STROBE;           					// set the output low (reset)
	GPIOF->BSRRL = ( OUTPUTS_ENABLE | BIT2 | BIT7 | BIT9 );  // set the outputs high (reset)

	// NOTE:  Change defines above for STROBE and ENABLE pins if switching between projects.

	// AND off the old mode configuration.
	GPIOF->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER1 | GPIO_MODER_MODER2 | GPIO_MODER_MODER7 | GPIO_MODER_MODER9);					// >>> LOV will not need bit 2.
	
	// and or in the setup desired (all outputs).
	GPIOF->MODER |= (GPIO_MODER_MODER0_0 | GPIO_MODER_MODER1_0 | GPIO_MODER_MODER2_0 | GPIO_MODER_MODER7_0 | GPIO_MODER_MODER9_0);
	
	// set the output type to push/pull (clear bit).
	GPIOF->OTYPER &= ~(GPIO_OTYPER_OT_0 | GPIO_OTYPER_OT_1 | GPIO_OTYPER_OT_2 | GPIO_OTYPER_OT_7 | GPIO_OTYPER_OT_9);
  
  	// no pull-up or pull-down
	GPIOF->PUPDR &= ~(GPIO_PUPDR_PUPDR0 | GPIO_PUPDR_PUPDR1 | GPIO_PUPDR_PUPDR2 | GPIO_PUPDR_PUPDR7 | GPIO_PUPDR_PUPDR9);	
	// ----------------------------------------------------------------------------------------
	
	// ---------------------- PORTC -----------------------------------------------------------
	// PORTC BIT0 is the ADC chip select output.  Active low.  Set high for reset.
	// PORTC BIT4 is the input data SHIFT/LOAD* signal output.  Set low for reset.

	GPIOC->BSRRH = BIT4;		// set the shift load line output LO for reset.
	GPIOC->BSRRL = BIT0;		// set the ADC chip select output HI for reset.

	GPIOC->MODER &= ~(GPIO_MODER_MODER0 | GPIO_MODER_MODER4);    	// AND off any previous mode setup
	GPIOC->MODER |= (GPIO_MODER_MODER0_0 | GPIO_MODER_MODER4_0);	// set both pins to outputs.
	
	// set the output type to push/pull (clear bits)
	GPIOC->OTYPER &= ~(GPIO_OTYPER_OT_0 | GPIO_OTYPER_OT_4);

	// no pull-up or pull-down
   GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR0 | GPIO_PUPDR_PUPDR4);
	// ----------------------------------------------------------------------------------------
	
	// ...... SPI SYSTEM CONTROLS ......
	// enable the clock to the SPI1 controller
	RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
	
	// reset the SPI1 module
	RCC->APB2RSTR |= RCC_APB2RSTR_SPI1RST;
	RCC->APB2RSTR &= ~RCC_APB2RSTR_SPI1RST;
	
	// 2 line unidirectional, 8 bit, master, msb first, pclk/16, cpol & cpha = 00
   // pclk = APB2 clk = 36MHz, divided by 32 = 1.125MHz = spi1 clk										<<< why is the new spi rate slower than previous version below.
   SPI1->CR1 = SPI_CR1_MSTR             //  Master mode
         | SPI_CR1_SSM | SPI_CR1_SSI   //  Software Slave Mode, set internal SS high
         | SPI_CR1_BR_2;               //  BaudRate = 100 = Fpclk / 32  (1.125 MHz)

	// set the SSOE bit for proper operation																		<<< error interrupt is not enabled ???
   SPI1->CR2 = SPI_CR2_SSOE;


	// 2 line unidirectional, 8 bit, master, lsb first, pclk/16, cpol & cpha = 00
	// pclk = APB2 clk = 36MHz, divided by 16 = 2.25MHz = spi1 clk											<<< previous spi rate 2.25 MHz.
	//SPI1->CR1 = 0x009c;   // 0000 0000 1001 1100;
	
	// set the SSOE bit for proper opperation
	// and enable the error interrupt for proper error processing
	//SPI1->CR2 = (SPI_CR2_SSOE | SPI_CR2_ERRIE); // 0000 0000 0000 0100
	
	/* Comment out interrupt driven variables not used in this version.
	// initialize all of the buffers, indexes and counts used
	spi1_txbuf_in = 0;          // used to place bytes into the Tx buffer
	spi1_txbuf_out = 0;         // used to retrieve bytes from the Tx buffer;
	spi1_txbuf_count = 0;       // Tx buffer byte count;
	spi1_rxbuf_in = 0;
	spi1_rxbuf_out = 0;
	spi1_rxbuf_count = 0;
	Spi1Error = FALSE;
	*/
	
	// >>> NOTE: Currently we are NOT doing interrupt-driven SPI1 transfers.
   // >>>       Users of the SPI1 interface do a local busy-wait on the transfer.
	// >>>	NVIC_SetPriority(SPI1_IRQn, 0x8); // set the SPI1 IRQ priority
	// >>>	NVIC_EnableIRQ(SPI1_IRQn);         // and unmask it
	
	// enable SPI1
	SPI1->CR1 |= SPI_CR1_SPE;       // 0000 0000 0100 0000;
}

