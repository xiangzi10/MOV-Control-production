// Usart3_rs485.c

#include <stm32f2xx.h> 
#include <string.h>					//  needed for memcpy()
#include "mbModbusCom.h"
#include "Usart3_rs485.h"

// Locals:

//  R S 4 8 5   S t a t s
//  This is a global variable, declared in rs485.h.  Items can be reset at will by application.

Rs485Stats  rs485Stats;


// BAUD Rates for APBx CLK @ 36MHz
// #define BR_2400_APB_CLK_36MHZ     ((937 << 4) + 8)		//  15000
// #define BR_4800_APB_CLK_36MHZ     ((468 << 4) + 12)	//   7500
// #define BR_9600_APB_CLK_36MHZ     ((234 << 4) + 6)		//   3750
// #define BR_19200_APB_CLK_36MHZ    ((117 << 4) + 3)		//   1875
// #define BR_38400_APB_CLK_36MHZ    ((58 << 4) + 10)		//    938
// #define BR_57600_APB_CLK_36MHZ    ((39 << 4) + 1)     //	   625
// #define BR_115200_APB_CLK_36MHZ   ((19 << 4) + 9)     //    313


//  B A U D   R A T E S   (if BAUD oversampling set to x16 like normal)
//  The STM32F20x Data Sheet seems to overcomplicate the specification of a BAUD rate.
//  The following values will work just fine when written to the BRR as a regular 16-bit value.
//  (See Note 1 below for further details)
#define APB1_CLK  ((uint32_t)18000000)			//  USART3 uses APB1

#define USART3_BAUD_RATE_2400		(APB1_CLK/2400)	//  for 36 MHz: 15000
#define USART3_BAUD_RATE_4800		(APB1_CLK/4800)	//					  7500
#define USART3_BAUD_RATE_9600		(APB1_CLK/9600)   //					  3750
#define USART3_BAUD_RATE_19200	(APB1_CLK/19200)	//					  1875
#define USART3_BAUD_RATE_38400	(APB1_CLK/38400)	//					   937 (937.5)
#define USART3_BAUD_RATE_57600	(APB1_CLK/57600)  //						625
#define USART3_BAUD_RATE_115200	(APB1_CLK/115200)	//					   312 (312.5)

//  Note 1: If you do the math, you will see that the above #defines -- APB Clock Rate / BAUD --
//  work just fine if written to the USARTx_BRR as a simple 16-bit value (or 32-bit).
//  The discussion in the data sheet wants to calculate the divider for the *sample* rate as
//  16x the BAUD rate (assuming normal 16x oversampling), so it has you further divide the number
//  by 16, but keep the fractional bits.  When you write the BRR register, you write the integer
//  portion in the top 12 bits, and the fractional portion in the bottom 4 bits.  Effectively,
//  you multiple the floating point number by 16 to create a fixed-point value with 4 fractional
//  bits.   So BRR = ((float)(Clk/BAUD)/16) * 16;    "/16" followed by "*16" cancel each other.

// Function prototypes:

static void    updateRs485RxStats( uint32_t usart_SR );
void   USART3_IRQHandler(void);

// ------------------------------------------------------------------------------------------------
// clearRs485Stats
// ------------------------------------------------------------------------------------------------

void clearRs485Stats ( void )
{
	memset( &rs485Stats, 0, sizeof(rs485Stats) );		
}	

// ------------------------------------------------------------------------------------------------
//  u p d a t e R s 4 8 5 R x S t a t s
//
//  This routine is called each time we receive a new character via a "Rcv Data Register".
//  It increments the received character count, then checks the passed USARTx_SR status register
//  bits to see if any other counts -- ie error counts -- need to be incremented.
// ------------------------------------------------------------------------------------------------
static void updateRs485RxStats( uint32_t usart_SR )
{
	if ( usart_SR & USART_SR_RXNE )
	{	
		rs485Stats.rxCharCount++;
	}	

	if ( usart_SR & USART_SR_NE)
	{
		rs485Stats.rxUartNoiseFlagCount++;
	}

	if ( usart_SR & USART_SR_FE)
	{
		rs485Stats.rxUartFramingErrorCount++;
	}

	if ( usart_SR & USART_SR_ORE)
	{
		rs485Stats.rxUartOverrunCount++;
	}

}

// ------------------------------------------------------------------------------------------------
//  U S A R T 3 _ I R Q H a n d l e r
//
//  Interrupt handler for USART3.  All RS485 UART Xmit and Rcv interrupts activate this routine.
//
//  NOTE: The Modbus routines are responsible for enabling and disabling the TX Drive Circuit,
//  Enabling and Disabling the RX Interrupt, TX Reg Empty interrupt, & TX Complete interrupt.
// ------------------------------------------------------------------------------------------------
void USART3_IRQHandler(void)
{
	uint32_t  	saved_SR;			//  local copy of USART3 Status Register

	int16_t		txChar;				//  Use int's for chars so "-1" dummy value can be used.
	int16_t		rxChar;

	// R e c e i v e d   C h a r ?
	// If "Rcv reg Not Empty" flag: rcvd char waiting in data register
	saved_SR = USART3->SR;
	if ( saved_SR & (USART_SR_RXNE | USART_SR_ORE) )
	{
		rxChar = USART3->DR;  					// get the received char from data reg...
		updateRs485RxStats( saved_SR );

		// It is possible, but rare, to have ORE (overrun) bit set even though RXNE (rx not empty) is 0.
		// If character received RXNE is set.
		if ( saved_SR & USART_SR_RXNE )
		{
			giveRxCharToModbus( rxChar );			// ... and give it to Modbus rcv char routine
		}
	}

   // T r a n s m i t   C h a r ?
	// If TX Reg Empty & TX Empty interrupt is enabled:
	// transmit data reg is ready for next char, if any more chars to send
  	if ( (USART3->SR & USART_SR_TXE) && (USART3->CR1 & USART_CR1_TXEIE) )
	{
		txChar = getTxCharFromModbus();		//  Ask Modbus to give us next char to transmit
		if ( txChar != -1 )
		{
			USART3->DR = txChar;
			rs485Stats.txCharCount++;
		}
	}

	// T r a n s m i t   C o m p l e t e ?
   // If "Transmit Complete" and Tx Complete interrupt is enabled:
	// transmit data reg is empty and data we were sending has cleared the shifter
	if ( (USART3->SR & USART_SR_TC) && (USART3->CR1 & USART_CR1_TCIE) )
   {
		notifyTxCompleteToModbus();
	}
}

// ------------------------------------------------------------------------------------------------
//  A c t i v a t e   R S 4 8 5   U A R T
//  Takes care of all hardware register initialization to activate the USART3 uart.
//  At exit, the UART and pins are configured and ready for operation, the overall UART interrupt
//  vector is enabled, but no individual interrupts (TX, TC, RX, PE, IDLE) are yet enabled.
// ------------------------------------------------------------------------------------------------
void activateRs485Uart( void )	// >>> Eventually should pass BAUD, Parity, etc. as parms
{
	// TRANCEIVER CHIP CONTROLS: RS485 driver chip "Drive Enable" & "RCV Enable".
	// Set PORTE bits PE14 and PE15 as Gen Purpose OUTPUTS: Mode = '01'
	GPIOE->MODER &= ~(GPIO_MODER_MODER14_1 | GPIO_MODER_MODER15_1);
	GPIOE->MODER |= (GPIO_MODER_MODER14_0 | GPIO_MODER_MODER15_0);

	GPIOE->OTYPER &= ~(GPIO_OTYPER_OT_14 | GPIO_OTYPER_OT_15);	// '0' = push-pull (not open drain)
	GPIOE->PUPDR &= ~(GPIO_PUPDR_PUPDR14 | GPIO_PUPDR_PUPDR15);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOE->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR14 | GPIO_OSPEEDER_OSPEEDR15);

	DISABLE_TX_DRIVE_CIRCUIT;		// RS-485 TX drive circuit turned off
   ENABLE_RX_TO_CPU_CIRCUIT;		// Incoming RS485 sent on through to CPU RX pin

	// RESET AND INITIALIZE THE UART:
   // Note: Resetting the USART causes its TX output to be disabled (goes low).  Enabling
	// the TE bit again activates the TX line *but not until the start of the next bit period* !
	// Consequently, we inadvertently would get a whole bit-period at logic 0, which looks like
	// a start bit.  The receiving device/PC would receive an unintentional 255 char (looks like ÿ)
	//	each time we called this "activate uart" function.

	//  Solution to avoid this phantom character each time UART is activated is this:
	//  1. Set the TX output pin as a GPIO output, set to 1
	//  2. Reset the UART block
	//  3. Set the BUAD rate to fastest possible value.
	//  4. Enable the TE output bit. TX pin functions takes over at next BAUD clock, which
	//     should be pretty fast since BAUD register is set to be very, very fast.
	//  5. Perform other inits as needed.
	//  6. Finally, change the TX pin from GPIO output to Alternate Function (usart).
	//     By now the TX function has hopefully taken over and is driving the output high.
	//  7. Set the desired BAUD rate.

	// PB10 is USART3 Tx, PB11 is USART3 Rx
	// To start with, keep PB10 as GPIO output set high, and PB11 as GPIO input.
	GPIOB->BSRRL = 0x0400;		// Set output data register BIT10 high
	GPIOB->MODER &= ~(GPIO_MODER_MODER10_1);	// TX: PB10 mode '01' ==> GPIO output.
	GPIOB->MODER |= (GPIO_MODER_MODER10_0);
	GPIOB->MODER &= ~(GPIO_MODER_MODER11_1 | GPIO_MODER_MODER11_0); // RX: PB11 '00' ==> GPIO input.

   // Do the "reset USART" next, set super fast BAUD rate, and enable the TE output.
	// NOTE: TX doesn't actually affect output pin yet because pin still set as GPIO output.
	RCC->APB1ENR |= RCC_APB1ENR_USART3EN;     // turn on the clock to usart3

	RCC->APB1RSTR |= RCC_APB1RSTR_USART3RST;  // reset usart3
	RCC->APB1RSTR &= ~RCC_APB1RSTR_USART3RST;

	// NOTE: Set the BAUD rate to highest possible rate, as described above.
	USART3->BRR = 0x0010;

	// CR1: Set Uart Enable, Transmitter Enable, and Receiver Enable to 1's.
	// Set "M" (word length) to 0 for 8-bits data.  Set PCE/PS to 0's for Parity disabled.
	// All interrupt control bits set to 0's for disabled.
	USART3->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;

	// NOTE: We have just enabled the TX output, and it should take over at the end of the next
	// bit period (which should be soon).  In the mean time, we'll do other inits that we need.

	// CR2: Set to all 0's to select 1 Stop Bit, and to keep LIN and Clock modes disabled.
	USART3->CR2 = 0;

	// CR3: Set to all 0's to select Full Duplex, and keep hardware RTS/CTS, DMA, SmartCard disabled.
	USART3->CR3 = 0;

	// GTPR: Set to all 0's.  Guard Time & Prescalar only used for SmartCard and IrDA modes.
	USART3->GTPR = 0;

	// Further initialization of the TX and RX pins (still set as GPIO's)
	GPIOB->OTYPER &= ~(GPIO_OTYPER_OT_10 | GPIO_OTYPER_OT_11);	// '0' = push-pull (not open drain)
	GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR10 | GPIO_PUPDR_PUPDR11);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOB->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR10 | GPIO_OSPEEDER_OSPEEDR11);

	// Select the '0111' AF7 alternate function mode for each ('0111' = USART3 TX/RX)
	GPIOB->AFR[1] &= (uint32_t) 0xffff00ff; // and off the alternate function select bits
	GPIOB->AFR[1] |= (uint32_t) 0x00007700; // now set each to '0111'

	// Finally, activate Alternate Function mode for PB10 and PB11: '10' for each = "Alt Func".
	GPIOB->MODER |= (GPIO_MODER_MODER10_1 | GPIO_MODER_MODER11_1);
	GPIOB->MODER &= ~(GPIO_MODER_MODER10_0 | GPIO_MODER_MODER11_0);

	//  >>> FOR NOW: Hardcoded to 9600/8/N/1
	//  Set the desired BAUD rate via the BRR register
	USART3->BRR = USART3_BAUD_RATE_9600;

	// Enable the IRQ for this USART.  We use the same priority for the Timer Interrupt priority.
	NVIC_SetPriority( USART3_IRQn, MODBUS_NVIC_PRIORITY );	// set the usart3 IRQ priority
	NVIC_EnableIRQ( USART3_IRQn );									// and unmask it

}




// ------------------------------------------------------------------------------------------------
//  D e a c t i v a t e   R S 4 8 5   U A R T
//  Disables all UART interrupts and disables the RS-485 chip's output driver.  Disables TX and RX
//  operation and returns the TX and RX pins to GPIO operation.  The TX pin is set as a GPIO output
//  and is set to the '1' output state, so it continues to indicate an "idle line" even after the
//  UART is disabled.  The RX pin is set as a GPIO input.
// ------------------------------------------------------------------------------------------------
void deactivateRs485Uart()
{
	// Disable all USART3 IRQ's at the interrupt controller level
	NVIC_DisableIRQ(USART3_IRQn);

	// TRANCEIVER CHIP CONTROLS: RS485 driver chip "Drive Enable" & "RCV Enable".
	// Init PORTE bits PE14 and PE15 as Gen Purpose OUTPUTS: Mode = '01'
	GPIOE->MODER &= ~(GPIO_MODER_MODER14 | GPIO_MODER_MODER15);		// clear each to 00
	GPIOE->MODER |= (GPIO_MODER_MODER14_0 | GPIO_MODER_MODER15_0);	// now OR each to 01

	GPIOE->OTYPER &= ~(GPIO_OTYPER_OT_14 | GPIO_OTYPER_OT_15);	// '0' = push-pull (not open drain)
	GPIOE->PUPDR &= ~(GPIO_PUPDR_PUPDR14 | GPIO_PUPDR_PUPDR15);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOE->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR14 | GPIO_OSPEEDER_OSPEEDR15);

	DISABLE_TX_DRIVE_CIRCUIT;		// RS-485 TX drive circuit turned off
   ENABLE_RX_TO_CPU_CIRCUIT;		// Incoming RS485 sent on through to CPU RX pin (but RX inactive)

	// PB10 is USART3 Tx, PB11 is USART3 Rx
	// Keep PB10 as GPIO output set high, so we are still supplying an "ilde line" output.
	GPIOB->BSRRL = 0x0400;			// Set output data register BIT10 high
	GPIOB->MODER &= ~(GPIO_MODER_MODER10_1);	// TX: PB10 mode '01' ==> GPIO output.
	GPIOB->MODER |= (GPIO_MODER_MODER10_0);
	GPIOB->MODER &= ~(GPIO_MODER_MODER11_1 | GPIO_MODER_MODER11_0); // RX: PB11 '00' ==> GPIO input.

	//  Push-pull for each output, no pull-up or pull-down
	GPIOB->OTYPER &= ~(GPIO_OTYPER_OT_10 | GPIO_OTYPER_OT_11);	// '0' = push-pull (not open drain)
	GPIOB->PUPDR &= ~(GPIO_PUPDR_PUPDR10 | GPIO_PUPDR_PUPDR11);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOB->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR10 | GPIO_OSPEEDER_OSPEEDR11);

	// Now we can disable the UART system
	// CR1: Turn everything off: UART Enable, RE, TE, interrupt enables, etc., all turned OFF
	USART3->CR1 = 0;

	// Turn off the clock to the UART system
	RCC->APB1ENR &= ~(RCC_APB1ENR_USART3EN);

}