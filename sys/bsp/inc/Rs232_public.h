// Rs232_public.h

#ifndef RS232_PUBLIC_H
#define RS232_PUBLIC_H

//  R S 2 3 2   T x   S t a t e   E n u m

typedef enum
{
	rs232_TX_OFF = 0,			// Com port is closed -- turned off

	rs232_TX_IDLE,				// Not transmitting anything, nothing to send

	rs232_TX_SENDING,			// Actively transmitting data

	rs232_TX_WAITING_TC,		// All pending data has been sent, waiting on Transmit Complete

} Rs232TxState;

//  R S - 2 3 2   S t a t s
//  These stats variables are updated by the UART routines as characters are sent or received.
//  Values are automatically reset to 0's at power up and whenever the RS232 com port is opened.
//  Values are retained after closing the com port.  Since this is a global variable, the
//  application can reset values to 0's at will.
typedef struct
{
	uint16_t		txCharCount;					// Total number of characters sent

	uint16_t		txLineCount;					// Number of "new lines" ('\n') sent in the output stream

	uint16_t		rxCharCount;					// Total number of characters received

	uint16_t		rxLineCount;					// Number of "new lines" ('\n') read in the input stream

	uint16_t		rxUartFramingErrorCount;	// Char had stop bit = 0 (maybe mismatched BAUD?)

	uint16_t		rxUartNoiseFlagCount;		// RX sampling at middle of bit was inconsistent

	uint16_t		rxUartOverrunCount;			// Number of UART overrun events.  2nd char rcvd before
														//	prev char was retrieved from UART data register.
														// Each count here could represent MULTIPLE lost chars.

	uint16_t		rxBufferOverrunCount;		// Char rcvd but no room in our rs232RcvBuf to hold it.

} Rs232Stats;

//  This is a global variable.  Items can be reset at will by application.
extern Rs232Stats  rs232Stats;


// FUNCTION PROTOTYPES:

//  Note: The Tx State value can be accessed only via the rs232GetTxState() routine.

//  R S 2 3 2   P o w e r   U p   I n i t
//  Initializes stats, buffers, UART pins and registers, but keeps everything turned off.
void rs232PowerUpInit( void );

//  R S 2 3 2   O p e n   C o m   P o r t
//  Initializes the buffers and the UART pins and registers.  Enables the "rcv" interrupt.
int16_t rs232OpenComPort( void );

//  R S 2 3 2   C l o s e   C o m   P o r t
//  The UART is shutdown and RS232 activity is ceased.  All UART-related interrupts are disabled.
void rs232CloseComPort( void );

//  R S 2 3 2   G e t   T x   S t a t e
//  Returns the state of the RS232 transmitter.  State enums are defined in the rs232.h file.
Rs232TxState rs232GetTxState( void );

//  R S 2 3 2   G e t   T x    B u f   C h a r   C o u n t
//  Returns the number of chars currently in the RS232 transmit buffer
uint16_t rs232GetTxBufCharCount( void );

//  R S 2 3 2   T r y   T o   S e n d
//  The caller passes a pointer-to-an-array-of-chars, and the number of chars to be sent.
//  If there is room to move that many bytes into the xmit buffer, the bytes are placed into the
//  buffer, transmission is begun (if the transmitter isn't already active) and a 0 result code
//  (success) is returned.  If there isn't enough room in the xmit buffer to receive all of the
//  bytes the caller wants to send, then none of the bytes are transfered and a -1 result code
//  is returned.
//
//  Note: This routine should not be called until the RS232 port has been properly opened.
int16_t rs232TryToSend(char* charPtr, uint16_t charCount);

//  R S 2 3 2   G e t   C h a r   F r o m   R x   B u f
//  If buffer is not empty, returns the next byte from the buffer (FIFO).
//  If buffer is empty, returns -1.
int16_t rs232GetCharFromRxBuf( void );					// NOTE: Return value is a signed 16 bit.

#endif // RS232_PUBLIC_H