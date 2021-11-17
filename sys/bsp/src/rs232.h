// -------------------------------------------------------------------------------------------------
//
//
//                                         r s 2 3 2 . h
//
//
// -------------------------------------------------------------------------------------------------

#ifndef RS232_H
#define RS232_H

#include "Rs232_public.h"





//  r s 2 3 2 T r i g g e r 1 H z
//  Set TRUE by interrupt once per second.
//  Instructs main loop to call the "rs232Do1HzActivity()" again.
//extern uint8_t  rs232Trigger1Hz;




//*************************************************************************************************
//
//									A P P L I C A T I O N   R O U T I N E S
//
//*************************************************************************************************



//  R S 2 3 2   P o w e r   U p   I n i t
//  Initializes stats, buffers, UART pins and registers, but keeps everything turned off.
void rs232PowerUpInit( void );



//  R S 2 3 2   O p e n   C o m   P o r t
//  Initializes the buffers and the UART pins and registers.  Enables the "rcv" interrupt.
int16_t rs232OpenComPort( void );



//  R S 2 3 2   D o   1   H z   A c t i v i t y
//  This routine should be called from the legacy main loop exactly once per second,
//  but ONLY if the com port is currently enabled (!= OFF).
//
//  This routine performs general maintenance items associated with the RS232 port.  For example,
//  if the com port is in use and an XOFF character has been received to pause the transmitter,
//  this routine will automatically resume the transmitter after a given time to prevent permanent
//  lockout in the event the XON character to resume transmission had been sent but was lost due
//  to a glitch.
void rs232Do1HzActivity(void);



//  R S 2 3 2   C l o s e   C o m   P o r t
//  The UART is shutdown and RS232 activity is ceased.  All UART-related interrupts are disabled.
void rs232CloseComPort( void );



//  R S 2 3 2   R e s e t   C o m   S t a t s
//  Resets the RS232 communications stats (chars sent, chars rcvd, etc.) to 0's.
void rs232ResetComStats( void );



//  R S 2 3 2   R e s e t   T x    B u f
//  Reset the xmit buffer to an empty state
void rs232ResetTxBuf( void );



//  R S 2 3 2   G e t   T x   S t a t e
//  Returns the state of the RS232 transmitter.  State enums are defined in the rs232.h file.
Rs232TxState rs232GetTxState( void );



//  R S 2 3 2   G e t   T x    B u f   C h a r   C o u n t
//  Returns the number of chars currently in the RS232 transmit buffer
uint16_t rs232GetTxBufCharCount( void );



//  R S 2 3 2   P u t   C h a r   I n t o   T x   B u f
//  If buffer is not full, puts another char into the RS232 transmit buffer and returns an
//  error return code of 0 (success).  If the transmitter needs to be reactivated, this routine
//  takes care of it.  If the buffer is already full when this routine is called, the new data is
//  rejected and the routine returns a -1 error return code.
//
//  Note: This routine should not be called until the RS232 port has been properly opened.
int16_t rs232PutCharIntoTxBuf( char txChar );		// NOTE: Return value is a signed 16 bit.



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



//  R S 2 3 2   R e s e t   R x   B u f
//  Reset the receive buffer to an empty state
void rs232ResetRxBuf( void );



//  R S 2 3 2   G e t   R x   B u f   C h a r   C o u n t
//  Returns the number of chars currently in the RS232 receive buffer
uint16_t rs232GetRxBufCharCount( void );



//  R S 2 3 2   G e t   C h a r   F r o m   R x   B u f
//  If buffer is not empty, returns the next byte from the buffer (FIFO).
//  If buffer is empty, returns -1.
int16_t rs232GetCharFromRxBuf( void );					// NOTE: Return value is a signed 16 bit.



//  end of file

#endif	// RS232_H