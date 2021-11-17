// ------------------------------------------------------------------------------------------------
//
//
//                                  m b M o d b u s C o m . h
//
//  This module implements the low-level Modbus protocol for sending and receiving packets.
//  Modbus is a Master-Slave protocol, and we are acting as the slave device, responding to
//  commands received from a master device.
//
// ------------------------------------------------------------------------------------------------

#include <stm32f2xx.h> 
#include <string.h>					//  needed for memcpy()
#include "MyDefs.h"
#include "GPTimer7-Modbus.h"		//  Timer interrupt used for Modbus protocol
#include "mbModbusCom.h"
#include "mbModbusPacketHandler.h"

#include "Usart3_rs485.h"

//*************************************************************************************************
//
//										L O C A L   V A R I A B L E S
//
//*************************************************************************************************

//  m o d b u s   d a t a   s t r u c t u r e
//  This data structure holds the send/receive sequencing state, as well as the actual packet data
//  that we are sending or receiving.

Modbus 		modbus;



//*************************************************************************************************
//
//						R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  PUBLIC ROUTINES

void mbAckPacket( void );
void mbClearRcvdGoodPacketFlag( void );
void mbModbusPowerUpInit( void );
void mbRunModbusCommunications( uint16_t enabled, int16_t mainSlaveAddress, int16_t altSlaveAddress );
void mbResetModbusStats( void );

//  PRIVATE ROUTINES

static void activateModbusCommunications( void );
static void deactivateModbusCommunications( void );
static void activateModbusIdleLineTimer( void );
static void deactivateModbusIdleLineTimer( void );
static void restartModbusIdleLineTimer( void );


//*************************************************************************************************
//
//				   						P U B L I C   R O U T I N E S
//
//*************************************************************************************************

void mbAckPacket( void )
{
	modbus.stats.rcvdGoodPacket = FALSE;	// Reset flag for next received good packet.
}

// ------------------------------------------------------------------------------------------------
//  m b M o d b u s P o w e r U p I n i t ( )
// ------------------------------------------------------------------------------------------------
void mbModbusPowerUpInit( void )
{
	modbus.state = mbs_OFF;		// Modbus system is currently OFF (inactive)

	deactivateRs485Uart();		// Init pins & registers and keep UART TX & RX operation inactive

	deactivateModbusIdleLineTimer();		// Keep the "idle line" timer interrupt disabled

	mbResetModbusStats();					// Reset the modbus packet stats
}

// ------------------------------------------------------------------------------------------------
// mbProcessModbusPacket()
// ------------------------------------------------------------------------------------------------

void mbProcessModbusPacket( void )
{
	uint16_t  calcdCrc;
	uint16_t	 rcvdCrc;

	//  Only messages addressed to us (or to "broadcast") are received by our low-level
	//  Modbus communications routines and passed on to us.  We don't need to verify address.
	//  We DO need to validate the checksum.
	modbus.state = mbs_PROCESSING;

	//  For diagnostic display, copy the first 10 bytes to a "rcvd data" array
	if ( modbus.packet.dataCount <= 10 )
		modbus.stats.rcvdData10Count = modbus.packet.dataCount;
	else
		modbus.stats.rcvdData10Count = 10;

	memcpy( modbus.stats.rcvdData10, modbus.packet.data, modbus.stats.rcvdData10Count );

	//  The CRC value is in the last two bytes in the packet, in crc-LO, crc-HI order.
	rcvdCrc = (256 * modbus.packet.data[modbus.packet.dataCount-1])
					   + modbus.packet.data[modbus.packet.dataCount-2];

	calcdCrc = crc16fast( &modbus.packet.data[0], modbus.packet.dataCount-2 );

	// if ( (rcvdCrc == calcdCrc) || (rcvdCrc == 0) ) // Debug:  accepting Checksum == 0.
	if (rcvdCrc == calcdCrc)
	{
		modbus.stats.goodChecksumCount++;

      modbus.stats.rcvdGoodPacket = TRUE;		//  These "good packet" items used for info displays
		modbus.stats.rcvdGoodPacket16Hz = 0;
		modbus.stats.rcvdGoodPacketCmd = modbus.packet.data[1];

		processModbusCommand();		//  Process the packet, respond to command, etc.

		//  On return, modbus.state will be set to "NO_REPLY" or to "READY_TO_SEND".
		//  If ready to send, the modbus.packet has already been updated with the appropriate reply
		//	 message.  Interrupt routine will take over from here.  (Could be already in motion...)
	}
	else
	{												//  If bad checksum: simply ignore packet -- no reply.
		modbus.stats.badChecksumCount++; //  (This is Modbus standard procedure)

		modbus.state = mbs_NO_REPLY;  	//  No message to send back.  Modbus communications
	}												//  routines will immediately take control again.
}

// ------------------------------------------------------------------------------------------------
// getRcvdGoodPacketStats
//
// Copy the 3 modbus received good packet statistics into the pointed to values.
// ------------------------------------------------------------------------------------------------

void getRcvdGoodPacketStats(uint8_t * dataPtr1, uint8_t * dataPtr2, uint16_t * dataPtr3) 
{
	*dataPtr1 = modbus.stats.rcvdGoodPacket;
	*dataPtr2 = modbus.stats.rcvdGoodPacketCmd; 
	*dataPtr3 = modbus.stats.rcvdGoodPacket16Hz;
}	

// ------------------------------------------------------------------------------------------------
//  m b   R u n   M o d b u s   C o m m u n i c a t i o n s ( )
//
//  This routine is called each pass through the Legacy Main Loop.  It monitors the settings that
//  specify whether the modbus system should be running or not, and takes care of activating and
//  deactivating the UART and system as needed.
//
//  If the Modbus system is active and the low-level routines have received a packet intended
//  for this control, this routine takes care of calling the "process packet" routine.
// ------------------------------------------------------------------------------------------------

void mbRunModbusCommunications( uint16_t enabled, int16_t mainSlaveAddress, int16_t altSlaveAddress )
{
	modbus.mainSlaveAddress = mainSlaveAddress;
	modbus.altSlaveAddress = altSlaveAddress;
	
	//  Called every pass through the Legacy Main Loop
	if ( enabled )
	{
		if ( modbus.state == mbs_OFF )			// SHOULD be enabled: if OFF, turn it ON
		{
			activateModbusCommunications();
		}

		if ( modbus.state == mbs_PACKET_RCVD )	// If we have received a packet intended for us...
		{
			mbProcessModbusPacket();	// ...process the packet.  Processor will construct
		}										// a reply packet and initiate transmission if needed.
	}
	else
	{
		if ( modbus.state != mbs_OFF )			// Should NOT be enabled: if ON, turn it OFF
		{
			deactivateModbusCommunications();
		}
	}
}




// ------------------------------------------------------------------------------------------------
//  m b   R e s e t   M o d b u s   S t a t s
//
//  Resets the entire modbus packet stats data (chars sent, chars rcvd, etc.) to 0's.
//  Resets the entire rs485 communications stats data (chars sent, chars rcvd, etc.) to 0's.
// ------------------------------------------------------------------------------------------------
void mbResetModbusStats( void )
{
	memset( &modbus.stats, 0, sizeof(modbus.stats) );

	clearRs485Stats();
	
	
}




//*************************************************************************************************
//
//										P R I V A T E   R O U T I N E S
//
//*************************************************************************************************

// ------------------------------------------------------------------------------------------------
//  a c t i v a t e M o d b u s C o m m u n i c a t i o n s ( )
// ------------------------------------------------------------------------------------------------
static void activateModbusCommunications( void )
{
	// start out in the "synch" state -- looking for 3.5 char period "gap" between packets
	// (i.e. could start out in middle of a packet.  discard chars until we locate first gap.)
	modbus.state = mbs_SYNCH;

	mbResetModbusStats();

	activateModbusIdleLineTimer();	// Enable the "idle line" timer interrupt

	activateRs485Uart();					// Init and activate the UART hardware (no IRQs enabled yet)

	ENABLE_RX_REG_FULL_INTERRUPT;	   // Enable the "character received" interrupts -- ready to go
}


// ------------------------------------------------------------------------------------------------
//  d e a c t i v a t e M o d b u s C o m m u n i c a t i o n s ( )
// ------------------------------------------------------------------------------------------------
static void deactivateModbusCommunications( void )
{
	//  Modbus operation now turned off
	modbus.state = mbs_OFF;

	//  Disable all UART interrupts and TX & RX operation.  Keep TX as output, set high (idle),
	//  and keep RX as input (to avoid conflict with whatever might be driving the RX input).
	deactivateRs485Uart();

	//  Disable the "idle line" timer interrupt
	deactivateModbusIdleLineTimer();
}


// ------------------------------------------------------------------------------------------------
//  a c t i v a t e M o d b u s I d l e L i n e T i m e r
//
//  The end of a Modbus packet is recognized only by observing 3.5 character periods of idle time
//  with no more characters coming in.  We use a dedicated timer for this purpose.
//
//  Each time we receive a character, we restart this timer -- postponing its activation further
//  and further into the future with each new character received.  If the timer ever triggers its
//  interrupt, we know that we have just gone 3.5 character periods without receiving a character.
//
//  While receiving a packet, we use this timer interrupt to determine the end of the packet
//  reception.  However, if the line remains idle, we continue to get timer interrupts every 3.5
//  character periods, and we use this as the "keep alive" interrupt for the Modbus protocol.
//
//  For example, once a packet is received, we pass it to higher level routines for processing.
//  If the higher level routines construct a reply, they eventually set the modbus.state =
//  "Reply Ready".  While the packet is being processed, we continue to invoke the "Idle Line"
//  timer interrupt routine, which monitors the modbus.state variable.  When the timer interrupt
//  routine sees the "Reply Ready" status, it takes over and initiates the transmission of the
//  reply packet by transitioning to "Sending" mode and enabling the appropriate USART interrupts.
//
//  This routine initializes the timer registers, sets the timeout period to 3.5 characters long,
//  and enables the timer interrupt.  From this point on, we expect to receive timer interrupts
//  each time no characters have been sent or received for 3.5 character periods.
// ------------------------------------------------------------------------------------------------

// This define is for the time in usec that 3.5 characters take at 9600 baud.
#define MODBUS_IDLE_LINE_USEC ((uint32_t)(3.5*(1000000.0/960)))

//  "3.5" because we want 3.5 character periods (this is the Modbus spec for gap between packets)
//  "1000000.0" = 1,000,000 usec per second (as a float)
//  "960" because 9600 BAUD ==> 960 chars per sec (8 data bits + start bit + stop bit)

static void activateModbusIdleLineTimer( void )
{
	//  Specify timeout period in microSeconds.
	TIM7_enableTimerInterrupts( MODBUS_IDLE_LINE_USEC );
}



// ------------------------------------------------------------------------------------------------
//  d e a c t i v a t e M o d b u s I d l e L i n e T i m e r
//
// ------------------------------------------------------------------------------------------------

static void deactivateModbusIdleLineTimer( void )
{
	//  Specify timeout period in microSeconds.
	TIM7_disableTimerInterrupts();
}




// ------------------------------------------------------------------------------------------------
//  r e s t a r t M o d b u s I d l e L i n e T i m e r
//
// ------------------------------------------------------------------------------------------------

static void restartModbusIdleLineTimer( void )
{
	//  Specify timeout period in microSeconds.
	TIM7_restartTimer();
}






//*************************************************************************************************
//
//									I N T E R R U P T   R O U T I N E S
//
//*************************************************************************************************

// ------------------------------------------------------------------------------------------------
//  m b M o d b u s I d l e L i n e T i m e o u t
//
//  This routine is called directly from the TIM7 timer interrupt routine.  Eventually we will
//  probably have code in our Modbus init routine that "registers" this handler for the TIM7
//  timeout, but for now it has a dedicated, hardcoded call to this routine.
// ------------------------------------------------------------------------------------------------

void mbModbusIdleLineTimeout( void )
{
	//  " I d l e   L i n e "   T i m e o u t
	//  This routine is called by timer ISR routine each time we see no characters sent or received
	//  for 3.5 character periods.  At 9600 BAUD, this amounts to interrupts about every 3.5 ms.
	switch ( modbus.state )
	{

		//  -- IDLE --  Waiting to receive start of next packet
		case mbs_IDLE:
			//  Nothing special to do while idle...  We'll keep getting "idle" interrupts.

			//  As a safety -- to guard against a glitch messing things up -- we make sure the
			//  RS-485 TX drive is turned off (so we aren't driving the Modbus com line),
			//  and make sure the RX drive from the RS-485 chip to the CPU is turned on
			//  (so we can see the incoming characters and can receive them).
			ENABLE_RX_TO_CPU_CIRCUIT;			//  Incoming RS485 sent on through to CPU RX pin
			DISABLE_TX_DRIVE_CIRCUIT;			//  Keep the RS-485 TX drive circuit off
			break;


		//  -- RCVING --  Actively receiving an incoming packet (packet intended for us).
		//  This interrupt indicates no chars rcvd for 3.5 char periods: END OF PACKET FOUND!
		case mbs_RCVING:
			if ( modbus.packet.dataCount < MODBUS_MIN_VALID_PACKET_SIZE )
			{
				modbus.stats.shortPacketsCount++;//  Packet invalid -- too short  (See Note 1 below)

				modbus.stats.shortData3[0] = modbus.packet.data[0];	//  Save a copy of the short
				modbus.stats.shortData3[1] = modbus.packet.data[1];	//  packet for diagnostic display
				modbus.stats.shortData3[2] = modbus.packet.data[2];
				modbus.stats.shortData3Count = modbus.packet.dataCount;

				modbus.state = mbs_IDLE;			//  Discard packet -- go back to wait for next one
			}
			else
			{
				modbus.stats.rcvdPacketsCount++;	//  We've "received" another packet (for us).
				modbus.state = mbs_PACKET_RCVD;	//  Signal to packet handler routine that a packet
			}												//  is ready for validation and processing.
			break;


		//  -- IGNORING --  Packet not for us, or packet overran buffer so we are discarding it.
		//  -- SYNCH --     Initial power up: waiting for "gap" to synch to start of a packet.
		case mbs_IGNORING:
		case mbs_SYNCH:
			modbus.state = mbs_IDLE;			//  Gap between packets detected -- back to Idle state
			break;


		//  -- PACKET RCVD --	We rcvd a packet and passed it on to packet handler for processing
		//  -- PROCESSING --		Packet handler is currently processing the packet
		case mbs_PACKET_RCVD:
		case mbs_PROCESSING:
			//  Nothing to do here -- waiting on packet handler routine to process the packet,
			//  prepare a reply packet, and transition to "Ready to Send", or simply transition
			//  to the "No Reply" state if we don't have a reply to send (invalid, or broadcast msg)
			break;


		//  -- NO REPLY --		Rcvd a packet, gave it to packet handler routine.
		//								Packet handler is indicating that there is no reply packet to send.
		case mbs_NO_REPLY:
			modbus.state = mbs_IDLE;			//  Back to Idle: watch for start of next incoming packet
			break;


		//  -- READY TO SEND --	Rcvd a packet, gave it to packet handler routine.
		//								Packet handler is giving us reply packet to send.
		case mbs_READY_TO_SEND:
			//  Packet handler has already constructed the reply packet in the modbus.packet.data[]
			//  array, and has set modbus.packet.dataCount to indicate number of bytes to send.
			modbus.state = mbs_SENDING;
			modbus.rxCount = 0;
			modbus.txCount = 0;

			ENABLE_TX_DRIVE_CIRCUIT;			//  Turn on the RS-485 TX drive circuit
			ENABLE_TX_REG_EMPTY_INTERRUPT;	//  Enable TX empty interrupt -- this starts transmission
			DISABLE_TX_COMPLETE_INTERRUPT;	//  (See Note 2 below)
			break;


		//  -- SENDING --         	Transmitting a packet
		//  -- WAIT ALL SENT --   	We *were* transmitting -- last chars being sent now
		//  -- ALL SENT WAIT LAST RCVD --    Sent last char, waiting to rcv it.
		//  We restart the idle line timer with each character we send.  After last character is
		//  written to TX Data Register, we should get TX Complete interrupt within 2 char periods.
		//  If we get Timeout during Send or Wait All Sent, something is wrong.  Maybe an interrupt
		//  has accidentally been disabled?  Safest recourse is to transition back to Idle state.
		case mbs_SENDING:
		case mbs_WAIT_ALL_SENT:
		case mbs_ALL_SENT_WAIT_LAST_RCVD:
			modbus.state = mbs_IDLE;			//  Unexpected timeout here -- go to Idle
			break;


		//  -- OFF --				Modbus system is OFF -- shouldn't be getting this timer interrupt
		case mbs_OFF:
			deactivateModbusCommunications();
			break;


		//  -- OTHER --
		//  All valid modbus states are handled above.
		//  If we find an invalid state here, turn the modbus system off.
		default:
			deactivateModbusCommunications();	//  Disables UART, Timer interrupts; sets state = OFF.
			break;
	}

	//  Start the "3.5 character periods" idle line timer.  In addition to detecting the end
	//  of a *received* packet, this timer interrupt is our "keep alive" interrupt for the
	//  Modbus protocol.  It will interrupt every so often if nothing is going on with
	//  characters being sent or received.
	restartModbusIdleLineTimer();

}

//  NOTE 1: Min Packet Size
//  Valid modbus packets must be at least 4 bytes long: addr, cmd, crc-lo, crc-hi.
//  When packet is less than 4 bytes, it is rejected by UART and counted as "short packet".

//  NOTE 2: Begin transmitting reply packet
//  When we see that we have a reply packet to send, we simply enable the "TX Data Reg Empty"
//  interrupt.  Assuming we aren't already sending data (we shouldn't be), this interrupt will
//  kick in almost immediately and the IRQ  will retrieve the first character from the packet
//  and write it to the transmit data register.  The TX DR is instantly transferred to the output
//  shifter, and a second interrupt occurs immediately to retrieve the second char of the packet
//  and write it to the TX data register.




// ------------------------------------------------------------------------------------------------
//  g i v e R x C h a r T o M o d b u s
//
//  Called by UART routine when another incoming character has been received via the RS485 port.
//  Generally triggered by an "RX Reg Full" interrupt.
//
//  If we are in "IDLE" state, this rx char is the first character of a new Modbus packet --
//  the "slave address" byte.  If this packet is for us, we save the char into the packet and
//  transition to the "RECEIVING" state.  If the packet is NOT for us, we discard the character
//  and transition to the "IGNORING" state (ignore/discard the rest of this packet).
//
//  If already in "RECEIVING" state and there is room in the modbus packet to hold this character,
//  the character is added to the packet.  If this char would overflow the packet data buffer,
//  we transition to the "IGNORING" state and ignore the rest of this packet (packet discarded).
//
//  If we are in the "SENDING" state and receiving our own transmission characters, this routine
//  compares the received char to the same char in the packet we are transmitting.  If the chars
//  don't match, a stats "mismatch" count is incremented, but no other action is taken.
//
//  In ALL cases, receiving this character causes us to restart the "packet gap-detect timer"
//  with a full, 3.5 character timeout period.
//  
// ------------------------------------------------------------------------------------------------
void giveRxCharToModbus( int16_t rxChar )
{
	//  H a n d l e   R e c e i v e d   C h a r a c t e r
	//  This routine is called by UART routine each time a new character is received.
	switch ( modbus.state )
	{

		//  -- IDLE --  Waiting to receive start of next packet (just got it)
		case mbs_IDLE:
			//  First byte of a Modbus packet is always the Slave Address.  If this char
			//  matches MY ADDR, or is the Broadcast Address, we need to capture this packet.
			if ( (rxChar == modbus.mainSlaveAddress) || (rxChar == modbus.altSlaveAddress) || 
				  (rxChar == MODBUS_BROADCAST_ADDR) )
			{
				modbus.state = mbs_RCVING;		//  Packet IS intended for us -- start capturing data
				modbus.stats.forMeCount++;

				modbus.packet.data[0] = rxChar;
				modbus.packet.dataCount = 1;
				modbus.rxCount = 1;
				modbus.txCount = 0;
			}
			else
			{
				modbus.state = mbs_IGNORING;	//  Packet is NOT for us -- ignore rest of this packet
				modbus.stats.notForMeCount++;

				modbus.rxCount = 1;				//  Ignore: don't save chars, but we'll count them --
				modbus.txCount = 0;				//              mainly just for debug purposes
			}
			break;


		//  -- RCVING --  Actively receiving an incoming packet (packet intended for us)
		case mbs_RCVING:
			modbus.rxCount++;

			if ( modbus.packet.dataCount < sizeof(modbus.packet.data) )
			{
				modbus.packet.data[modbus.packet.dataCount] = rxChar;
				modbus.packet.dataCount++;
			}
			else
			{
				modbus.stats.longPacketsCount++;	//  Packet overflow -- this packet too long for us!
				modbus.state = mbs_IGNORING;		//  Ignore the rest of this packet / discard packet
			}
			break;


		//  -- IGNORING --  Packet not for us, or packet overran buffer so we are discarding it
		//  -- SYNCH --     Initial power up: waiting for "gap" to synch to start of next packet
		case mbs_IGNORING:
		case mbs_SYNCH:

			modbus.rxCount++;			// Discard chars until next "gap between packets" observed.

			break;


		//  -- SENDING --         	Transmitting a packet & rcving our own output chars
		//  -- WAIT ALL SENT --   	We *were* sending -- last chars being transmitted now
		//  We must be receiving our own characters while transmitting.  Check to see if what we
		//  receive is what we actually sent.  If mismatch, increment count, but no other action.
		case mbs_SENDING:
		case mbs_WAIT_ALL_SENT:
			modbus.rxCount++;			//  Just received the char we just sent

			if ( modbus.rxCount <= modbus.packet.dataCount )
			{
				if ( rxChar != modbus.packet.data[modbus.rxCount-1] )
				{
					modbus.stats.sentCharsMismatchCount++;
				}
			}
			break;


		//  -- ALL SENT WAIT LAST RCVD -- Transmitting: just waiting for last sent char to be rcvd.
		//  Last packet char has cleared the transmit shifter -- just waiting to receive it here.
		case mbs_ALL_SENT_WAIT_LAST_RCVD:
			modbus.rxCount++;			//  Just received the char we just sent

			if ( modbus.rxCount <= modbus.packet.dataCount )
			{
				if ( rxChar != modbus.packet.data[modbus.rxCount-1] )
				{
					modbus.stats.sentCharsMismatchCount++;
				}
			}

			if ( modbus.rxCount >= modbus.packet.dataCount )
			{
				modbus.state = mbs_IDLE;	//  If we've received everything we sent, go to Idle.
			}										//  Transmitter TX Drive has already been turned off.
			break;


		//  -- OTHER --
		//  We shouldn't receive chars during "off" and "packet processing" modes, etc.,
		//  but if we do we will simply ignore them, discard them here.
		default:
			modbus.rxCount++;
			break;
	}


	//  G a p   D e t e c t   T i m e r
	//  Restart the 3.5 character period "gap detect" timer interrupt.  Each time we receive a
	//  character, we restart this timer for a full 3.5 character timeout period -- continually
	//  postponing it further into the future.  If the timer interrupt ever triggers, it means
	//  we didn't receive any characters here for 3.5 character periods (depends on BAUD rate).
	restartModbusIdleLineTimer();

}




// ------------------------------------------------------------------------------------------------
//  g e t T x C h a r F r o m M o d b u s
//
//  Called by UART routine to fetch the next character to be transmitted out the RS485 port.
//  Generally triggered by a "TX Reg Empty" interrupt.  The TX Reg Empty interrupt should be
//  enabled ONLY when we are actually intending to transmit data, which is when we are in the
//  SENDING state and we still have packet data left to send.
//
//  If no characters left to transmit, returns -1 to UART so the UART knows to not send anything.
//
//  If currently in SENDING state, the next packet character is returned to the UART routine so
//  that the UART will write it to the transmit register.  If no characters left to transmit,
//  returns -1 to UART so the UART knows to not send anything.  If this is the last character to
//  send, or if somehow we come here with no chars left to send, this routine takes care of
//  disabling the "TX Reg Empty" interrupt and enabling the "Transmit Complete" interrupt.
//
//  If currently in the "WAIT TX COMPLETE" state, we should not be sending any more chars so
//  "-1" is returnd to the UART, the TX Reg Empty interrupt is disabled (it should have been
//  disabled already), and the Transmit Complete interrupt is enabled (it should be already).
//
//  In any other state, we should not be transmitting characters and should not be waiting on
//  Transmit Complete, so both TX Reg Empty and Transmit Complete interrupts are disabled.
//  This would be abnormal, however because TX Empty shouldn't be enabled in such a situation.
// ------------------------------------------------------------------------------------------------
int16_t getTxCharFromModbus( void )
{
	int16_t  txChar;

	//  D e l i v e r   N e x t   C h a r a c t e r   F o r   T r a n s m i t
	//  This routine called by UART routine when we are transmitting data and UART is ready for
	//	 for the next char to be sent.

	switch ( modbus.state )
	{

		//  -- SENDING --         	Actively transmitting a Modbus packet
		case mbs_SENDING:
			if ( modbus.txCount < modbus.packet.dataCount )
			{
				txChar = modbus.packet.data[modbus.txCount];		// Give UART next char to send
				modbus.txCount++;
			}
			else
			{
				txChar = -1;							// Else tell UART "don't send anything"
			}

			//  If no more chars to send, switch over to "Wait Transmit Complete" mode
			if ( modbus.txCount >= modbus.packet.dataCount )
			{
				modbus.state = mbs_WAIT_ALL_SENT;
				DISABLE_TX_REG_EMPTY_INTERRUPT;
				ENABLE_TX_COMPLETE_INTERRUPT;
			}
			break;


		//  -- WAIT ALL SENT -- (Abnormal)  We *were* sending -- last chars being transmitted now
		case mbs_WAIT_ALL_SENT:
			txChar = -1;								// Tell UART "don't send anything"

			DISABLE_TX_REG_EMPTY_INTERRUPT;		// Note: We should NOT be coming back like this
			ENABLE_TX_COMPLETE_INTERRUPT;			//       if already in "Wait Complete" mode.
															// Fix the Interrupt Enable bits as they should be.
			break;


		//  -- OTHER -- (Abnormal)
		//  We shouldn't be sending characters in any other mode!
		//  Make sure both TX interrupts are disabled.
		default:
			txChar = -1;								// Tell UART "don't send anything"
			DISABLE_TX_REG_EMPTY_INTERRUPT;
			DISABLE_TX_COMPLETE_INTERRUPT;
			break;
	}


	//  Start the "3.5 character periods" idle line timer.  In addition to detecting the end
	//  of a *received* packet, this timer interrupt is our "keep alive" interrupt for the
	//  Modbus protocol.  It will interrupt every so often if nothing is going on with
	//  characters being sent or received.
	restartModbusIdleLineTimer();


	//  R e t u r n   " N e x t   T X   C h a r "
	//  Tell UART what char to send next, else -1 means don't send anything.
	return( txChar );

}




// ------------------------------------------------------------------------------------------------
//  n o t i f y T x C o m p l e t e T o M o d b u s
//
//  Called by UART routine when the "Transmit Complete" condition occurs.  Transmit Complete
//  occurs when the Tx Complete Interrupt is enabled and no more characters are left in
//  in the transmit data register or the transmit data shifter.  All characters that were to
//  be sent have been sent and have cleared the shifter output.
//
//  If currently in the "WAIT TX COMPLETE" state, this is exactly what we are waiting for.
//  This routine disables the RS485 output driver and transitions back to "IDLE" state.
//
//  If currently in the "SENDING" state, we should have not yet enabled the "Wait Tx Complete"
//  interrupt.  We'll simply disable the Wait Tx Complete interrupt and make sure the Tx Reg Empty
//  interrupt is enabled -- finish sending the current packet data.
//
//  In any other state, we should not be getting a Transmit Complete interrupt, so both the
//  TX Reg Empty and Transmit Complete interrupts are disabled.  This would be abnormal, however,
//  because they shouldn't be enabled in such a situation.
// ------------------------------------------------------------------------------------------------
void notifyTxCompleteToModbus( void )
{
	//  This routine called by UART routine when our transmission has been completely sent.

	switch ( modbus.state )
	{

		//  -- WAIT ALL SENT --   	This is what we were waiting for.  All done sending.
		case mbs_WAIT_ALL_SENT:
			DISABLE_TX_DRIVE_CIRCUIT;
			DISABLE_TX_REG_EMPTY_INTERRUPT;
			DISABLE_TX_COMPLETE_INTERRUPT;

	      //  If we've received a char for every char we sent except last one, we'll wait for it.
			if ( modbus.rxCount == (modbus.packet.dataCount - 1) )
			{
				modbus.state = mbs_ALL_SENT_WAIT_LAST_RCVD;
			}
			//  Else go to Idle state now.  Got all chars, or having issues getting them.
			else
			{
				modbus.state = mbs_IDLE;
			}
			break;

		//  -- SENDING -- (Abnormal)		Actively transmitting a Modbus packet
		case mbs_SENDING:
			ENABLE_TX_DRIVE_CIRCUIT;
			ENABLE_TX_REG_EMPTY_INTERRUPT;	//  We should not get "TX Complete"	while still sending
			DISABLE_TX_COMPLETE_INTERRUPT;	//  the packet.  Fix the interrupts as they should be.
			break;

		//  -- OTHER -- (Abnormal)
		//  We shouldn't be waiting on TX Complete in any other mode!
		//  Make sure both TX interrupts are disabled.
		default:
			DISABLE_TX_DRIVE_CIRCUIT;
			DISABLE_TX_REG_EMPTY_INTERRUPT;
			DISABLE_TX_COMPLETE_INTERRUPT;
			break;
	}

	//  Start the "3.5 character periods" idle line timer.  In addition to detecting the end
	//  of a *received* packet, this timer interrupt is our "keep alive" interrupt for the
	//  Modbus protocol.  It will interrupt every so often if nothing is going on with
	//  characters being sent or received.
	restartModbusIdleLineTimer();
}

//  end of file
