// Usart3_rs485.h

#ifndef USART3_RS485_H
#define USART3_RS485_H

//  E n a b l e / D i s a b l e   T r a n s m i t t e r
//  ARM port E pin PE14 turns the RS485 transmit driver (to connected device) on and off (1 = on).
//  ARM port E pin PE15 turns the RS485 receiver circuit (to CPU) on and off (0 = on).

#define TX_CTRL_BIT (0x4000)	// 485_DE on schematic.
#define RX_CTRL_BIT (0x8000)	// 485_RE on schematic.

#define ENABLE_TX_DRIVE_CIRCUIT		  GPIOE->BSRRL = TX_CTRL_BIT		// BSRRL <-- 1:  set pin HIGH
#define DISABLE_TX_DRIVE_CIRCUIT		  GPIOE->BSRRH = TX_CTRL_BIT		// BSRRH <-- 1:  set pin LOW
#define ENABLE_RX_TO_CPU_CIRCUIT		  GPIOE->BSRRH = RX_CTRL_BIT		// BSRRH <-- 1:  set pin LOW
#define DISABLE_RX_TO_CPU_CIRCUIT	  GPIOE->BSRRL = RX_CTRL_BIT		// BSRRL <-- 1:  set pin HIGH

//  I n t e r r u p t   E n a b l e / D i s a b l e   M a c r o s
//  These are defined as macros and use generic UART terms in order to improve the readability
//  of the code and to make it easier if we change to a different UART.

#define ENABLE_UART_INTERRUPTS  				NVIC_EnableIRQ(USART3_IRQn)
#define DISABLE_UART_INTERRUPTS  			NVIC_DisableIRQ(USART3_IRQn)
#define ENABLE_TX_REG_EMPTY_INTERRUPT  	USART3->CR1 |= USART_CR1_TXEIE
#define DISABLE_TX_REG_EMPTY_INTERRUPT 	USART3->CR1 &= ~USART_CR1_TXEIE
#define ENABLE_TX_COMPLETE_INTERRUPT  		USART3->CR1 |= USART_CR1_TCIE
#define DISABLE_TX_COMPLETE_INTERRUPT  	USART3->CR1 &= ~USART_CR1_TCIE
#define ENABLE_RX_REG_FULL_INTERRUPT  		USART3->CR1 |= USART_CR1_RXNEIE
#define DISABLE_RX_REG_FULL_INTERRUPT 		USART3->CR1 &= ~USART_CR1_RXNEIE

//  R S - 4 8 5   S t a t s
//  These stats variables are updated by the UART routines as characters are sent or received.
//  Values are automatically reset to 0's at power up and whenever the RS485 com port is opened.
//  Values are retained after closing the com port.  Since this is a global variable, the
//  application can reset values to 0's at will.  A function is provided for this purpose.
typedef struct
{
	uint16_t		txCharCount;					// Total number of characters sent

	uint16_t		rxCharCount;					// Total number of characters received

	uint16_t		rxUartFramingErrorCount;	// Char had stop bit = 0 (maybe mismatched BAUD?)

	uint16_t		rxUartNoiseFlagCount;		// RX sampling at middle of bit was inconsistent

	uint16_t		rxUartOverrunCount;			// Number of UART overrun events.  2nd char rcvd before
														//	prev char was retrieved from UART data register.
														// Each count here could represent MULTIPLE lost chars.
} Rs485Stats;

//  This is a global variable.  Items can be reset at will by application.
extern Rs485Stats  rs485Stats;

void clearRs485Stats ( void );
void activateRs485Uart( void );
void deactivateRs485Uart( void );

#endif // USART3_RS485_H