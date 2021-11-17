// -------------------------------------------------------------------------------------------------
//
//
//                                    U s a r t 6 _ r s 2 3 2 . c
//
//
// -------------------------------------------------------------------------------------------------


#include <stm32f2xx.h>

#include <string.h>			//  needed for memcpy()

#include "myDefs.h"

#include "Rs232_public.h"

#include "rs232.h"


//*************************************************************************************************
//
//										L O C A L   V A R I A B L E S
//
//*************************************************************************************************


//  R S 2 3 2   C o m   P o r t   O p e n
//  This variable simply indicates whether or not the RS232 com port is currently "open".
uint8_t  rs232ComPortOpen;			//  TRUE ==> port has been opened; else FALSE.



//  R S 2 3 2   T x  S t a t e
//  Our RS232 link can support XON/XOFF flow control.  When we receive an XOFF character, we
//  pause our transmitter.  When we receive an XON character, we un-pause the transmitter.
//  Note: the xmit state enum is global so that the application code can inquire about the
//  current transmitter state.  However, the state variable itself is private here, so the
//  application must access the state via the rs232GetXmitState() routine.

//  Rs232XmitState enums are defined in rs232.h

Rs232TxState rs232TxState;


//  R S 2 3 2   S t a t s
//  This is a global variable, declared in rs232.h.  Items can be reset at will by application.

Rs232Stats  rs232Stats;



//  r s 2 3 2 T r i g g e r 1 H z
//  Set TRUE by interrupt once per second.
//  Instructs main loop to call the "rs232Do1HzActivity()" again.
// uint8_t  rs232Trigger1Hz;
// >>> Now handled directly in BSP.  cjv.


//  R S - 2 3 2   D a t a   B u f f e r s
//  These transmit and receive buffers are used by the RS-232 system.  The buffers are not
//  directly accessible by outside routines.  Application code must call the provided routines
//  to put data into the xmit (transmit) buffer or to retrieve data from the rcv buffer.
//
//  The following rules must be preserved:
//
//  1. Application code can only put data INTO the xmit buffer, by calling the provided routines.
//  The RS232 UART interrupt code can only take data OUT of the xmit buffer, to send it out the
//  RS232 port.
//
//  2. The RS232 UART interrupt code can only put data INTO the rcv buffer, i.e. when another char
//  is received.  Application code can only get data OUT of the rcv buffer, by calling the provided
//  routines.
//
//  3. Since the routines that put data into a buffer and the routines that take data out of that
//  same buffer both modify the value of the xxxBuf.dataCount, care must be taken by code
//  executing from the application realm to assure exclusive access to the count such that an
//  interrupt cannot occur while it is in the process of updating the xxxBuf.dataCount.
//
//  4. Since routines that put data into the buffer affect only the xxxBuf.in index, and routines
//  that take data out of the buffer affect only the xxxBuf.out index, the in and out indices
//  do not require a similar exclusivity guard as described for the xxxBuf.dataCount above.
//
//  5. Application code can reset the entire buffer (rcvBuf or xmitBuf) at will, by calling the
//  appropriate routine provided here.  If the xmitBuf is reset while transmitting data, the next
//  xmit interrupt will immediately realize there is no more data to send.  If the rcvBuf is reset
//  while receiving data, the rcvBuf.dataCount could immediately increment and the buffer could
//  start filling again as soon as the next char is rcvd.
//

#define TX_BUF_BYTES 400
#define TX_BUF_MAX_INDEX (TX_BUF_BYTES-1)

static struct
{
	uint16_t		in;			// Index to where the next char should be placed into the data[].
									// To put char into buffer:  data[in] = char;  in++;  dataCount++

	uint16_t		out;			// Index to the next char to be transmitted from the xmit data[].
									// To get char out of buffer: char = data[out]; out++; dataCount--;

	uint16_t		dataCount;	// How many bytes are currently in buffer, waiting to be transmitted.

	char			data[TX_BUF_BYTES];

	char			overrunDetect;		// Detect buffer overrun -- if write past end of data buffer

} txBuf;



#define RX_BUF_BYTES 400
#define RX_BUF_MAX_INDEX (RX_BUF_BYTES-1)

static struct
{
	uint16_t		in;			// Index to where the next char should be placed into the data[].
									// To put char into buffer:  data[in] = char;  in++;  dataCount++

	uint16_t		out;			// Index to the next char to be transmitted from the xmit data[].
									// To get char out of buffer: char = data[out]; out++; dataCount--;

	uint16_t		dataCount;	// How many bytes are currently in buffer, waiting to be retrieved.

	char			data[RX_BUF_BYTES];

	char			overrunDetect;		// Detect buffer overrun -- if write past end of data buffer

} rxBuf;


//  Notes:
//  We could calculate "number of items in buffer" by comparing in and out indices, but it's
//  more efficient to maintain an independent dataCount that we increment when placing chars
//  into the buffer and decrement when removing chars from the buffer.
//
//  "in" index shows where the next data byte will go.  "out" index shows the next byte to be
//  transmitted.  If in == out, there is no data in the buffer and the dataCount should be 0.
//
//  When a byte is placed into the buffer, it is placed at data[in] and the dataCount is
//  incremented to 1.  "in" is then incremented to the next buffer slot, wrapping around to 0
//  when incrementing from the last slot.
//
//  If the dataCount is > 0 and the comm port is ready to transmit the next byte, the byte at
//  data[out] is fetched and transmitted, then the dataCount is decremented by 1 and "out"
//  index is advanced.
//
//  OverrunDetect is simply a variable used to detect situations where the buffer routines write
//  past the end of the data buffer.  OverrunDetect is reset to 0 at initialization.  If it ever
//  holds a value other than 0, it indicates that the code putting data into the buffer may have
//  written past the end of the buffer.  For example, for an N-slot array, the code may have put
//  the last byte into slot[N] before wrapping around to slot[0], whereas slot[N-1] is actually
//  the last slot in the array.  Writing to slot[N] would write the value into overrunDetect.



//  X O N / X O F F   F l o w   C o n t r o l
//  The device we are sending to can send us the XOFF character (DC3 = 0x13 = Ctrl-S) to ask us
//  to stop transmitting for a while.  When it is ready to receive more data from us it sends
//  the XON character (DC1 = 0x11 = Ctrl-Q) to let us know that we can resume transmitting.
//
//  The only risk here is that through some glitch we could mistakenly receive an XOFF character
//  -- so we stop sending -- but since the receiver never sent us an XOFF, it won't be sending us
//  a corresponding XON character, so we would never resume sending.  Likewise, the receiver
//  might actually send us XOFF to pause our transmission, but then through some glitch the XON
//  character is lost and never received by us.  Again, we would be paused and would never
//  resume (though in such a case the receiver *might* be smart enough to send another XON).
//  To avoid such lockouts we will automatically resume sending after a certain time period.
//  If the receiver still cannot accept data, it should send another XOFF and we'll pause again.

#define XOFF_char 0x13
#define XON_char  0x11

static uint8_t	 txPausedByXoff;			//  TRUE ==> XOFF rcvd -- need to pause our transmitter

static uint16_t txPausedSeconds;			//  Reset to 0 when XOFF rcvd.  Counts up by rs232 1Hz rtn.

#define XOFF_MAX_PAUSE_SECONDS (10)		//  If XOFF rcvd and no XON within 10 seconds, automatically
													//  try sending again.  Receiver could send another XOFF
													//  if they really don't want us to be transmitting.



//  I n t e r r u p t   E n a b l e / D i s a b l e   M a c r o s
//  These are defined as macros and use generic UART terms in order to improve the readability
//  of the code and to make it easier if we change to a different UART.

//  >>> MAYBE THESE SHOULD BE INLINE ROUTINES?

#define ENABLE_UART_INTERRUPTS  				NVIC_EnableIRQ(USART6_IRQn)

#define DISABLE_UART_INTERRUPTS  			NVIC_DisableIRQ(USART6_IRQn)

#define ENABLE_TX_REG_EMPTY_INTERRUPT  	USART6->CR1 |= USART_CR1_TXEIE

#define DISABLE_TX_REG_EMPTY_INTERRUPT 	USART6->CR1 &= ~USART_CR1_TXEIE

#define ENABLE_TX_COMPLETE_INTERRUPT  		USART6->CR1 |= USART_CR1_TCIE

#define DISABLE_TX_COMPLETE_INTERRUPT  	USART6->CR1 &= ~USART_CR1_TCIE

#define ENABLE_RX_REG_FULL_INTERRUPT  		USART6->CR1 |= USART_CR1_RXNEIE

#define DISABLE_RX_REG_FULL_INTERRUPT 		USART6->CR1 &= ~USART_CR1_RXNEIE


//  E n a b l e / D i s a b l e   T r a n s m i t t e r
//  ARM port pin PF9 sends the CPU's RS232 output through to the RS-232 driver chip
//  and likewise sends the driver chips RS-232 input through to the CPU's RX input.

// >>> The drive pin needs redefined for LOV.  cjv.

//#define TX_RX_CTRL_BIT (0x0200)			//  Bit 9

//#define ENABLE_TX_RX_DRIVE_CIRCUITS	  GPIOF->BSRRL = TX_RX_CTRL_BIT	// BSRRL <-- 1:  set pin HIGH

//#define DISABLE_TX_RX_DRIVE_CIRCUITS  GPIOF->BSRRH = TX_RX_CTRL_BIT	// BSRRH <-- 1:  set pin LOW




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
#define APB2_CLK  ((uint32_t)36000000)			//  USART6 uses APB2

#define USART6_BAUD_RATE_2400		(APB2_CLK/2400)		//  for 36 MHz: 15000
#define USART6_BAUD_RATE_4800		(APB2_CLK/4800)		//					  7500
#define USART6_BAUD_RATE_9600		(APB2_CLK/9600)		//					  3750
#define USART6_BAUD_RATE_19200	(APB2_CLK/19200)		//					  1875
#define USART6_BAUD_RATE_38400	(APB2_CLK/38400)		//					   937 (937.5)
#define USART6_BAUD_RATE_57600	(APB2_CLK/57600)		//						625
#define USART6_BAUD_RATE_115200	(APB2_CLK/115200)		//					   312 (312.5)

//  Note 1: If you do the math, you will see that the above #defines -- APB Clock Rate / BAUD --
//  work just fine if written to the USARTx_BRR as a simple 16-bit value (or 32-bit).
//  The discussion in the data sheet wants to calculate the divider for the *sample* rate as
//  16x the BAUD rate (assuming normal 16x oversampling), so it has you further divide the number
//  by 16, but keep the fractional bits.  When you write the BRR register, you write the integer
//  portion in the top 12 bits, and the fractional portion in the bottom 4 bits.  Effectively,
//  you multiple the floating point number by 16 to create a fixed-point value with 4 fractional
//  bits.   So BRR = ((float)(Clk/BAUD)/16) * 16;    "/16" followed by "*16" cancel each other.



//*************************************************************************************************
//
//					R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  Application routines
void     rs232PowerUpInit(void);
int16_t  rs232OpenComPort(void);
void 		rs232Do1HzActivity(void);
void     rs232CloseComPort(void);
void     rs232ResetComStats(void);

void     rs232ResetTxBuf(void);
Rs232TxState rs232GetTxState(void);
uint16_t rs232GetTxBufCharCount(void);
int16_t  rs232PutCharIntoTxBuf(char txChar);
int16_t  rs232TryToSend(char* charPtr, uint16_t charCount);
uint8_t	rs232GetTxPausedByXoff(void);

void     rs232ResetRxBuf(void);
uint16_t rs232GetRxBufCharCount(void);
int16_t  rs232GetCharFromRxBuf(void);

//  Private Routines
static void activateRs232Uart( void );	// >>> Eventually should pass BAUD, Parity, etc. as parms
static void deactivateRs232Uart();

//  Interrupt Routines
static int16_t IRQ_GetCharFromTxBuf( void );
static int16_t IRQ_PutCharIntoRxBuf( char rxChar );
static void    IRQ_UpdateRxStats(uint32_t usart_SR, char rxChar, int16_t rxBufResult);

void   USART6_IRQHandler(void);

void psp_uart_send(unsigned char *str, unsigned long len);



//*************************************************************************************************
//
//									A P P L I C A T I O N   R O U T I N E S
//
//*************************************************************************************************



//  R S 2 3 2   P o w e r   U p   I n i t
//  Initializes stats, buffers, UART pins and registers, but keeps everything turned off.
void rs232PowerUpInit( void )
{
	//  Com Port is not "open" until application specifically opens it
	rs232ComPortOpen = FALSE;

	// Init pins and registers but keep UART TX & RX operation inactive
	deactivateRs232Uart();

	// Reset the stats and the xmit and rcv buffers
	rs232ResetComStats();
	rs232ResetTxBuf();
	rs232ResetRxBuf();

	//  Reset the transmit state info
	txPausedByXoff = FALSE;
	rs232TxState = rs232_TX_OFF;
}



//  R S 2 3 2   O p e n   C o m   P o r t
//  Initializes the buffers and the UART pins and registers.  Enables the "rcv" interrupt.
int16_t rs232OpenComPort( void )   		// >>> EVENTIALLY WE SHOULD PASS BAUD, DATA BITS, PARITY,
{                                      //     AND STOP BIT SETTINGS HERE!
	// Reset the xmit and rcv buffers
	rs232ResetComStats();
	rs232ResetTxBuf();
	rs232ResetRxBuf();

	//  Reset the transmit state info
	txPausedByXoff = FALSE;
	rs232TxState = rs232_TX_IDLE;

   // Take care of pin definitions, register inits, etc., for UART assigned to RS232
	// >>> NOTE: Eventually we should be sending BAUD, Data bits, Parity, and Stop Bit settings
	activateRs232Uart();

   // Enable the "character received" interrupts
	ENABLE_RX_REG_FULL_INTERRUPT;

	rs232ComPortOpen = TRUE;

	return 0;

}



//  R S 2 3 2   D o   1   H z   A c t i v i t y
//  This routine should be called from the legacy main loop exactly once per second,
//  but ONLY if the com port is currently "open".
//
//  This routine performs general maintenance items associated with the RS232 port.  For example,
//  if the com port is in use and an XOFF character has been received to pause the transmitter,
//  this routine will automatically resume the transmitter after a given time to prevent permanent
//  lockout in the event the XON character to resume transmission had been sent but was lost due
//  to a glitch.
void rs232Do1HzActivity(void)
{
	//  If transmitter currently paused by XOFF character: automatically cancel "paused" status
	//  if maximum pause delay expires without receiving an XON character to resume.
	if (txPausedByXoff)
	{
		txPausedSeconds++;
		if (txPausedSeconds >= XOFF_MAX_PAUSE_SECONDS)
		{
			txPausedByXoff = FALSE;
      }
	}

   //  If not currently paused and we have data waiting to be sent, enable the "TX reg empty"
	//  interrupt again.  This should result in an immediate interrupt to fetch & xmit next char.
	if ((txBuf.dataCount > 0) && (txPausedByXoff == FALSE))
	{
		ENABLE_TX_REG_EMPTY_INTERRUPT;	// (should already be enabled)
	}

	// Note: Because of the way the above code is structured, a paused transmitter will resume
	// sending after a certain time even if no XON is received, but also -- if we have an invalid
	// value in the "paused" flag, or if we have data to send and the TX Reg Empty interrupt is
	// somehow turned off, we will eventually resume transmitting again automatically.

}



//  R S 2 3 2   C l o s e   C o m   P o r t
//  The UART is shutdown and RS232 activity is ceased.  All UART-related interrupts are disabled.
void rs232CloseComPort( void )
{
   rs232ComPortOpen = FALSE;

	DISABLE_UART_INTERRUPTS;

	//  Disable all UART interrupts and TX & RX operation, but keep TX as output set high
	//	(idle) and keep RX as input (to avoid conflict with whatever might be driving the RX input).
	deactivateRs232Uart();

	//  Reset our TX state
	rs232TxState = rs232_TX_OFF;
}



//  R S 2 3 2   R e s e t   C o m   S t a t s
//  Resets the RS232 communications stats (chars sent, chars rcvd, etc.) to 0's.
void rs232ResetComStats( void )
{
	rs232Stats.txCharCount = 0;
	rs232Stats.txLineCount = 0;
	rs232Stats.rxCharCount = 0;
	rs232Stats.rxLineCount = 0;

	rs232Stats.rxUartFramingErrorCount = 0;
	rs232Stats.rxUartNoiseFlagCount = 0;
	rs232Stats.rxUartOverrunCount = 0;
	rs232Stats.rxBufferOverrunCount = 0;
}



//  R S 2 3 2   R e s e t   T x   B u f
//  Reset the xmit buffer to an empty state
void rs232ResetTxBuf( void )
{
	txBuf.in = 0;
	txBuf.out = 0;
	txBuf.dataCount = 0;
	txBuf.overrunDetect = 0;
}



//  R S 2 3 2   G e t   T x   S t a t e
//  Returns the state of the RS232 transmitter.  State enums are defined in the rs232.h file.
Rs232TxState rs232GetTxState( void )
{
	return rs232TxState;
}



//  R S 2 3 2   G e t   T x   B u f   C h a r   C o u n t
//  Returns the number of bytes currently in the RS232 transmit buffer
uint16_t rs232GetTxBufCharCount( void )
{
	return txBuf.dataCount;
}



//  R S 2 3 2   P u t   C h a r   I n t o   T x   B u f
//  If buffer is not full, puts another char into the RS232 transmit buffer and returns an
//  error return code of 0 (success).  If the transmitter needs to be reactivated, this routine
//  takes care of it.  If the buffer is already full when this routine is called, the new data is
//  rejected and the routine returns a -1 error return code.
//
//  Note: This routine should not be called until the RS232 port has been properly opened.
int16_t rs232PutCharIntoTxBuf( char txChar )		// NOTE: Return value is a signed 16 bit.
{
	int16_t  result;

	if (txBuf.dataCount >= TX_BUF_BYTES)
	{
		result = -1;							//  See Note 1 below
	}
	else
	{
		txBuf.data[txBuf.in++] = txChar;

		if (txBuf.in > TX_BUF_MAX_INDEX)
		{
			txBuf.in = 0;
		}

		DISABLE_UART_INTERRUPTS;			//  UART IRQ can mess with xmitBuf.dataCount.
		txBuf.dataCount++;					//  We need to update dataCount here without risk
		ENABLE_UART_INTERRUPTS;				//  of an xmit interrupt occuring while doing so.

		result = 0;
	}

	if (txPausedByXoff==FALSE)
	{
		ENABLE_TX_REG_EMPTY_INTERRUPT;	//  If not already transmitting, this should generate
	}												//  an immediate interrupt to fetch & xmit first char.

	return result;

}

//  Note 1: If the buffer is already full, the new char will be lost and the buffer contents
//  and indices will remain unchanged.  A -1 error code is returned.  However, calling this
//  routine will still result in restarting the transmitter if needed -- i.e. if we somehow
//  have data in the buffer waiting to be sent but the TX REG EMPTY interrupt is turned off.
//
//  We return '0' for success and non-zero otherwise because eventually we might have other
//  error codes: buffer full, port uninitialized, flow control blocked for too long, etc.


//  R S 2 3 2   T r y   T o   S e n d
//  The caller passes a pointer-to-an-array-of-chars, and the number of chars to be sent.
//  If there is room to move that many bytes into the xmit buffer, the bytes are placed into the
//  buffer, transmission is begun (if the transmitter isn't already active) and a 0 result code
//  (success) is returned.  If there isn't enough room in the xmit buffer to receive all of the
//  bytes the caller wants to send, then none of the bytes are transfered and a -1 result code
//  is returned.
//
//  Note: This routine should not be called until the RS232 port has been properly opened.
int16_t rs232TryToSend(char* charPtr, uint16_t charCount)
{
	int16_t  result;
	int16_t  n;					//  Number of bytes to copy when doing it in two pieces

	if (charCount > (TX_BUF_BYTES - txBuf.dataCount))		//  CharsToSend > RoomInBuffer?
	{
		result = -1;			//  Not enough room in buffer
	}
	else
	{
		//  This routine is typically called to write long text strings -- 50 - 80 chars or more.
		//  For speed, copy the data via memcpy rather than looping X times for X characters.
		if ((txBuf.in + charCount - 1) <= TX_BUF_MAX_INDEX)
		{
			//  Can do it all in one move without exceeding end of array
			memcpy(&(txBuf.data[txBuf.in]), charPtr, charCount);
		}
		else
		{
			//  Move will hit end and need to wrap to beginning: do the move in two pieces
			n = TX_BUF_MAX_INDEX - txBuf.in + 1;    // calc num chars from 'in' to end of buffer
			memcpy(&(txBuf.data[txBuf.in]), charPtr, n);			// fill to end of buffer
			memcpy(&(txBuf.data[0]), charPtr+n, charCount-n);	// put rest at start of buffer
		}
		txBuf.in += charCount;
		if (txBuf.in > TX_BUF_MAX_INDEX)
		{
			txBuf.in -= TX_BUF_BYTES;
		}

		DISABLE_UART_INTERRUPTS;				//  UART IRQ can mess with xmitBuf.dataCount.
		txBuf.dataCount += charCount;			//  We need to update dataCount here without risk
		ENABLE_UART_INTERRUPTS;					//  of an xmit interrupt occuring while doing so.

		if (txPausedByXoff==FALSE)
		{
			ENABLE_TX_REG_EMPTY_INTERRUPT;	//  If not already transmitting, this should generate
		}												//  an immediate interrupt to fetch & xmit first char.

		result = 0;				//  success
	}

	return result;
}

//  E x a m p l e s   f o r   T r y T o S e n d :
//  Assume 1000-slot buffer array.  Assume current xmitBuf.in index = 990.
//  XMIT_BUF_BYTES = 1000.  MAX_BUF_MAX_INDEX = 999.
//  If in=990, there are 10 slots left at the end of the buffer ([990]-[999]) before the
//  buffer needs to wrap around to slot [0].
//
//  Sending an 8-character message:
//  if ((990+count-1) <= 999) ==> if ((990+8-1) <= 999)  ==>   if (997 <= 999)  ==>  do 1st option
//  	memcpy(xmitBuf.data[990], charPtr, 8);			// fills slots 990..997
//		xmitBuf.in += 8  ==>  xmitBuf.in = 998
//
//  Sending a 10-character message:
//  if ((990+count-1) <= 999) ==> if ((990+10-1) <= 999)  ==>  if (999 <= 999)  ==>  do 1st option
//  	memcpy(xmitBuf.data[990], charPtr, 10);		// fills slots 990..999
//		xmitBuf.in += 10  ==>  xmitBuf.in = 1000  ==>  xmitBuf.in -= 1000  ==>  xmitBuf.in = 0
//
//  Sending a 25-character message:
//  if ((990+count-1) <= 999) ==> if ((990+25-1) <= 999)  ==>  if (1014 <= 999) ==>  do 2nd option
//    n = 999 - 990 + 1  ==>  n = 10
//  	memcpy(xmitBuf.data[990], charPtr, 10);			//  fills slots 990..999
//  	memcpy(xmitBuf.data[0], charPtr+10, (25-10));	//  fills slots 000..014
//		xmitBuf.in += 25  ==>  xmitBuf.in = 1015  ==>  xmitBuf.in -= 1000  ==>  xmitBuf.in = 15
//



//  R S 2 3 2   G e t   T x P a u s e d B y X o f f
//  Returns the status of the "paused by XOFF" flag.
uint8_t	rs232GetTxPausedByXoff(void)
{
	return txPausedByXoff;
}



//  R S 2 3 2   R e s e t   R x   B u f
//  Reset the receive buffer to an empty state
void rs232ResetRxBuf( void )
{
	rxBuf.in = 0;
	rxBuf.out = 0;
	rxBuf.dataCount = 0;
	rxBuf.overrunDetect = 0;
}


//  R S 2 3 2   G e t   R x   B u f   C h a r   C o u n t
//  Returns the number of bytes currently in the RS232 receive buffer
uint16_t rs232GetRxBufCharCount( void )
{
	return( rxBuf.dataCount );
}


//  R S 2 3 2   G e t   C h a r   F r o m   R x   B u f
//  If buffer is not empty, returns the next byte from the buffer (FIFO).
//  If buffer is empty, returns -1.
int16_t rs232GetCharFromRxBuf( void )					// NOTE: Return value is a signed 16 bit.
{
	int16_t  result;

	if ( rxBuf.dataCount == 0 )
	{
		result = -1;								//  buffer is empty
	}
	else
	{
		result = rxBuf.data[rxBuf.out++];

		if ( rxBuf.out > RX_BUF_MAX_INDEX )
		{
			rxBuf.out = 0;
		}

		DISABLE_UART_INTERRUPTS;				//  UART IRQ can mess with xmitBuf.dataCount.
		rxBuf.dataCount--;						//  We need to update dataCount here without risk
		ENABLE_UART_INTERRUPTS;					//  of a rcv interrupt occuring while doing so.
	}

	return result;
}



//*************************************************************************************************
//
//										P R I V A T E   R O U T I N E S
//
//*************************************************************************************************


//  A c t i v a t e   R S 2 3 2   U A R T
//  Takes care of all hardware register initialization to activate the USART6 uart.
//  At exit, the UART and pins are configured and ready for operation, the overall UART interrupt
//  vector is enabled, but no individual interrupts (TX, TC, RX, PE, IDLE) are yet enabled.

// >>> Would be really nice to pass the UART here and the drive pin.  cjv.

static void activateRs232Uart( void )	// >>> Eventually should pass BAUD, Parity, etc. as parms
{

/* >>> LOV uses PF9 for EECS.  Do we need to use another pin???  cjv.	

	// TRANCEIVER CHIP CONTROLS: RS232 driver chip "Drive Enable" & "RCV Enable" on PF9.
	// Set PORTF bit PF9 as Gen Purpose OUTPUT: Mode = '01'
	GPIOF->MODER &= ~(GPIO_MODER_MODER9_1);
	GPIOF->MODER |= (GPIO_MODER_MODER9_0);

	GPIOF->OTYPER &= ~(GPIO_OTYPER_OT_9);		// '0' = push-pull (not open drain)
	GPIOF->PUPDR &= ~(GPIO_PUPDR_PUPDR9);		// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOF->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR9);

	ENABLE_TX_RX_DRIVE_CIRCUITS;
	
*/	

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

	// PC6 is USART6 Tx, PC7 is USART6 Rx.
	// To start with, keep PC6 as GPIO output set high, and PC7 as GPIO input.
	GPIOC->BSRRL = 0x0040;		// Set output data register BIT6 high
	GPIOC->MODER &= ~(GPIO_MODER_MODER6_1);	// TX: PC6 mode '01' ==> GPIO output.
	GPIOC->MODER |= (GPIO_MODER_MODER6_0);
	GPIOC->MODER &= ~(GPIO_MODER_MODER7_1 | GPIO_MODER_MODER7_0);	// RX: PC7 '00' ==> GPIO input.

   // Do the "reset USART" next, set super fast BAUD rate, and enable the TE output.
	// NOTE: TX doesn't actually affect output pin yet because pin still set as GPIO output.
	RCC->APB2ENR |= RCC_APB2ENR_USART6EN;     // turn on the clock to usart6

	RCC->APB2RSTR |= RCC_APB2RSTR_USART6RST;  // reset usart6
	RCC->APB2RSTR &= ~RCC_APB2RSTR_USART6RST;

	// NOTE: Set the BAUD rate to highest possible rate, as described above.
	USART6->BRR = 0x0010;

	// CR1: Set Uart Enable, Transmitter Enable, and Receiver Enable to 1's.
	// Set "M" (word length) to 0 for 8-bits data.  Set PCE/PS to 0's for Parity disabled.
	// All interrupt control bits set to 0's for disabled.
	USART6->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;

	// NOTE: We have just enabled the TX output, and it should take over at the end of the next
	// bit period (which should be soon).  In the mean time, we'll do other inits that we need.

	// CR2: Set to all 0's to select 1 Stop Bit, and to keep LIN and Clock modes disabled.
	USART6->CR2 = 0;

	// CR3: Set to all 0's to select Full Duplex, and keep hardware RTS/CTS, DMA, SmartCard disabled.
	USART6->CR3 = 0;

	// GTPR: Set to all 0's.  Guard Time & Prescalar only used for SmartCard and IrDA modes.
	USART6->GTPR = 0;

	// Further initialization of the TX and RX pins (still set as GPIO's)
	GPIOC->OTYPER &= ~(GPIO_OTYPER_OT_6 | GPIO_OTYPER_OT_7);		// '0' = push-pull (not open drain)
	GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR7);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOC->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR6 | GPIO_OSPEEDER_OSPEEDR7);

	// Select the AF8 '1000' alternate function option for each ('1000' = USART6 TX/RX).
	GPIOC->AFR[0] &= (uint32_t) 0x00ffffff; // and off the alternate function select bits
	GPIOC->AFR[0] |= (uint32_t) 0x88000000; // now set each to '1000'

	// Finally, activate Alternate Function mode for PC6 and PC7: '10' for each = "Alt Func".
	GPIOC->MODER |= (GPIO_MODER_MODER6_1 | GPIO_MODER_MODER7_1);
	GPIOC->MODER &= ~(GPIO_MODER_MODER6_0 | GPIO_MODER_MODER7_0);

	//  >>> FOR NOW: Hardcoded to 9600/8/N/1
	//  Set the desired BAUD rate via the BRR register
	USART6->BRR = USART6_BAUD_RATE_9600;

	// Enable the IRQ for this USART
	NVIC_SetPriority(USART6_IRQn, 14);  // set the usart3 IRQ priority
	NVIC_EnableIRQ(USART6_IRQn);     	// and unmask it
}



//  D e a c t i v a t e   R S 2 3 2   U A R T
//  Disables all UART interrupts and disables TX and RX operation and returns the TX and RX
//  pins to GPIO operation.  The TX pin is set as a GPIO output and is set to the '1' output
//  state, so it continues to indicate an "idle line" even after the UART is disabled.
//  The RX pin is set as a GPIO input.
static void deactivateRs232Uart()
{
	// Disable all USART6 IRQ's at the interrupt controller level
	NVIC_DisableIRQ(USART6_IRQn);

/* >>> LOV uses PF9 for EECS.  Do we need to use another pin???  cjv.

	// TRANCEIVER CHIP CONTROLS: RS232 driver chip "Drive Enable" & "RCV Enable" on PF9.
	// Set PORTF bit PF9 as Gen Purpose OUTPUT: Mode = '01'
	GPIOF->MODER &= ~(GPIO_MODER_MODER9_1);
	GPIOF->MODER |= (GPIO_MODER_MODER9_0);

	GPIOF->OTYPER &= ~(GPIO_OTYPER_OT_9);		// '0' = push-pull (not open drain)
	GPIOF->PUPDR &= ~(GPIO_PUPDR_PUPDR9);		// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOF->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR9);

	ENABLE_TX_RX_DRIVE_CIRCUITS;
*/	

	// PC6 is USART6 Tx, PC7 is USART6 Rx:  Change back to GPIO operation.
	// Keep PC6 as GPIO output set high, so we are still supplying an "idle line" output.
	GPIOC->BSRRL = 0x0040;			// Set output data register BIT6 high
	GPIOC->MODER &= ~(GPIO_MODER_MODER6_1);	// TX: PC6 mode '01' ==> GPIO output.
	GPIOC->MODER |= (GPIO_MODER_MODER6_0);
	GPIOC->MODER &= ~(GPIO_MODER_MODER7_1 | GPIO_MODER_MODER7_0);	// RX: PC7 '00' ==> GPIO input.

	// Push-pull for each, no pull-up or pull-down
	GPIOC->OTYPER &= ~(GPIO_OTYPER_OT_6 | GPIO_OTYPER_OT_7);		// '0' = push-pull (not open drain)
	GPIOC->PUPDR &= ~(GPIO_PUPDR_PUPDR6 | GPIO_PUPDR_PUPDR7);	// '00' = no pull-up, no pull-down

	// Set each output speed to 2MHz low speed ('00' for each = 2MHz)
	GPIOC->OSPEEDR &= ~(GPIO_OSPEEDER_OSPEEDR6 | GPIO_OSPEEDER_OSPEEDR7);

	// Now we can disable the UART system
	// CR1: Turn everything off: UART Enable, RE, TE, interrupt enables, etc., all turned OFF
	USART6->CR1 = 0;

	// Turn off the clock to the UART system
	RCC->APB2ENR &= ~(RCC_APB2ENR_USART6EN);
}



//*************************************************************************************************
//
//									I N T E R R U P T   R O U T I N E S
//
//*************************************************************************************************


//  I R Q   G e t   C h a r   F r o m   T x   B u f
//  Note: This routine is called by RS232 xmit interrupt handler when ready to xmit another char!
//
//  If buffer is not empty, returns the next byte from the buffer (FIFO).
//  Else if buffer is empty, returns -1.
static int16_t IRQ_GetCharFromTxBuf( void )			// NOTE: Return value is a signed 16 bit.
{
	int16_t result;

	//  NOTE: We are already operating from inside an interrupt routine!
	if ( txBuf.dataCount == 0 )
	{
		result = -1;
	}
	else
	{
		result = txBuf.data[txBuf.out++];

		if ( txBuf.out > TX_BUF_MAX_INDEX )
		{
			txBuf.out = 0;
		}

		txBuf.dataCount--;
	}

	return result;			//  return char, else return -1 if buffer was empty
}




//  I R Q   P u t   C h a r   I n t o   R x   B u f
//  Note: This routine called by RS232 rcv interrupt handler when new char received!
//
//  If buffer is not full, puts another byte into the RS232 receive buffer and returns an
//  error return code of 0 (success).  If the buffer is already full when this routine is called,
//  the new data is rejected and the routine returns a -1 error return code.
static int16_t IRQ_PutCharIntoRxBuf( char rxChar )	// NOTE: Return value is signed 16 bit.
{
	int16_t  result;

	if ( rxBuf.dataCount >= RX_BUF_BYTES )
	{
		result = -1;				// buffer full
	}
	else
	{
		rxBuf.data[rxBuf.in++] = rxChar;

		if ( rxBuf.in > RX_BUF_MAX_INDEX )
		{
			rxBuf.in = 0;
		}

		rxBuf.dataCount++;

		result = 0;					// success
	}

	return result;
}



//  I R Q   U p d a t e R x S t a t s
//  This routine is called each time we receive a new character via a "Rcv Data Register".
//  It increments the received character count, then checks the passed status register and
//  buffer result variables to see if any other counts need to be incrmented.
static void IRQ_UpdateRxStats(uint32_t usart_SR, char rxChar, int16_t rxBufResult)
{
	rs232Stats.rxCharCount++;

   if (rxChar == '\n')
	{
		rs232Stats.rxLineCount++;
	}

	if ( usart_SR & USART_SR_NE)
	{
		rs232Stats.rxUartNoiseFlagCount++;
	}

	if ( usart_SR & USART_SR_FE)
	{
		rs232Stats.rxUartFramingErrorCount++;
	}

	if ( usart_SR & USART_SR_ORE)
	{
		rs232Stats.rxUartOverrunCount++;
	}

	if ( rxBufResult == -1)
	{
		rs232Stats.rxBufferOverrunCount++;
	}

}




//  U S A R T 6 _ I R Q H a n d l e r
//  Interrupt handler for USART6.  All RS232 UART Xmit and Rcv interrupts activate this routine.
void USART6_IRQHandler(void)
{
	uint32_t  	usart6_SR;			//  local copy of USART6 Status Register
	uint32_t  	usart6_CR1;			//  local copy of USART6 Control Register 1
	char			txChar;
   char			rxChar;
	int16_t		rxBufResult;

	//  Grab a copy of the SR Status Register and the CR1 Control Register
  	usart6_SR = USART6->SR;
  	usart6_CR1 = USART6->CR1;

   //  If "Rcv reg Not Empty": rcvd char waiting in data register
 	if (usart6_SR & USART_SR_RXNE)
	{
		rxChar = USART6->DR;  		// Get the received char
		if (rxChar == XOFF_char)
		{
			txPausedByXoff = TRUE;	// XOFF char = software flow control: stop sending
			txPausedSeconds = 0;
			DISABLE_TX_REG_EMPTY_INTERRUPT;  // - disable TX Reg Empty IRQ

		}
		else if (rxChar == XON_char)
		{
			txPausedByXoff = FALSE;	// XON char = software flow control: resume sending
			if (txBuf.dataCount > 0 )
			{
				ENABLE_TX_REG_EMPTY_INTERRUPT;
			}
		}
		else
		{									// Else this is data, not flow control: put rcvd char into buffer
			rxBufResult = IRQ_PutCharIntoRxBuf(rxChar);
  			IRQ_UpdateRxStats(usart6_SR,rxChar,rxBufResult);
		}
  	}

	// NOTE: It might be possible to have both a "TXE" interrupt and a "TC" interrupt at the same
	//	time.  In such a case, we always prioritize the TXE interrupt: if we have more data to send,
	// we make sure we send it.  See "Note 1" below.

   // If "Transmit reg Empty": transmit data reg is ready for next char, if any more chars to send
  	if ((usart6_SR & USART_SR_TXE) && (usart6_CR1 & USART_CR1_TXEIE))
	{
		if (txBuf.dataCount > 0)		// Reg *is* empty: more data to send?  (See "Note 2")
		{
			txChar = IRQ_GetCharFromTxBuf();	//  send the next char from the xmit buffer
			USART6->DR = txChar;
			rs232TxState = rs232_TX_SENDING;
			rs232Stats.txCharCount++;
			if (txChar == '\n')
			{
				rs232Stats.txLineCount++;
			}
      }

		if (txBuf.dataCount == 0)    // If that was last char we had to send:
		{
			DISABLE_TX_REG_EMPTY_INTERRUPT;  // - disable TX Reg Empty IRQ
			ENABLE_TX_COMPLETE_INTERRUPT;		// - enable Transmit Complete IRQ
			rs232TxState = rs232_TX_WAITING_TC;
		}
	}
   // "Transmit Complete": trans data reg empty and data we were sending has cleared the shifter
	else if ((usart6_SR & USART_SR_TC) && (usart6_CR1 & USART_CR1_TCIE))
   {
		DISABLE_TX_COMPLETE_INTERRUPT;		// - disable TX Complete IRQ
		rs232TxState = rs232_TX_IDLE;
	}
}

//  Note 1: It *might* be possible to have a TXE interrupt (transmit data register empty) and a
//  TC interrupt (transmit complete) at the same time.  Assume we have sent the last of our data
//  from the xmit buffer and we are waiting on TC Transmit Complete.  If the application now has
//  more data to send, it places it in the xmit buffer and enables the TXE interrupt.  If right
//  at that instant the Transmit Complete occurs, we might be able to enter this interrupt routine
//  and have BOTH conditions -- TXE and TC -- at the same time.

//  Note 2: Normally, when we put the last character into the TX Data Register, we disable the
//  TXE Data Reg Empty interrupt and enable the TC Transmit Complete interrupt.  In general, we
//  won't have a TXE interrupt bring us here unless we have more data to send -- dataCount > 0.
//
//  HOWEVER... the application can reset the xmit buffer anytime it wants, so if this happened
//  in the middle of transmitting data, we would suddenly arrive here via a TXE interrupt but we
//  would arrive here and discover we have no more data to send.  In such a case, we simply
//  disable TXE and enable TC.



// This function sends out text on the chosen U(S)ART.
// Harold mostly used it for debug information.
// Since we have now taken over USART6, we don't want extraneous data being sent to this USART.
// So, make a blank function so that the HCC callers of this function are satisfied.

void psp_uart_send(unsigned char *str, unsigned long len)
{
	//  Fake it with a routine that does nothing
}



//  end of file




