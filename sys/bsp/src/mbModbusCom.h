// ------------------------------------------------------------------------------------------------
//
//
//                                 m b M o d b u s C o m . h
//
//  This module implements the low-level Modbus protocol for sending and receiving packets.
//  Modbus is a Master-Slave protocol, and we are acting as the slave device, responding to
//  commands received from a master device.
//
// ------------------------------------------------------------------------------------------------

#ifndef MBMODBUSCOM_H			//  include guard
#define MBMODBUSCOM_H

//  First byte of a Modbus packet is normally the slave address.
//  We'll assume all radios are set to expect only a single slave to be attached.
// #define MODBUS_MY_DEVICE_ADDR (1)		//  One radio <==> one control.  Assume device addr = 1.

//  Alternatively, a value of '0' in the first byte can be specified for "broadcast" packets
//  that are intended for ALL slaves to receive.
#define MODBUS_BROADCAST_ADDR (0)

//  Valid modbus packets must be at least 4 bytes long: addr, cmd, crc-lo, crc-hi.
#define MODBUS_MIN_VALID_PACKET_SIZE (4)

//  Modbus Interrupt Priorities
//  We have two interrupt sources for Modbus: USART3 & GPTimer7.  We want both of these to
//  operate at the same priority level, so that one ISR won't interrupt the other.
#define MODBUS_NVIC_PRIORITY  (14)



//  M O D B U S   C O M M A N D S
//  We will not implement any of the "coil" or "input discrete" commands: 02, 01, 05, 0F.
//  We will not implement the "read/write multiple" and "mask write" commands: $17, $16.
//
//  The "Read Input Registers" and "Read/Write Holding Registers" all access the
//  exact, same address space.  Read Input Registers (cmd 03) is exactly the same as
//  Read Holding Registers (cmd 04).

#define MB_READ_INP_REGS           0x04      //  Read multiple registers
#define MB_READ_HOLDING_REGS       0x03      //  Same as "read inp regs"
#define MB_WRITE_SINGLE_REG        0x06      //  Write a single holding register
#define MB_WRITE_MULTIPLE_REGS     0x10      //  Write multiple holding registers



//  M O D B U S   E X C E P T I O N   C O D E S
//  These are from the official MODBUS Application Protocol Specification
#define MB_ILLEGAL_FUNCTION        0x01
#define MB_ILLEGAL_DATA_ADDR       0x02
#define MB_ILLEGAL_DATA_VALUE      0x03
#define MB_SLAVE_DEVICE_FAILURE    0x04
#define MB_ACKNOWLEDGE             0x05
#define MB_SLAVE_DEVICE_BUSY       0x06
#define MB_MEMORY_PARITY_ERROR     0x08
#define MB_GATEWAY_PATH_UNAVAIL                     0x0A
#define MB_GATEWAY_TARGET_DEVICE_FAILED_TO_RESPOND  0x05






//  m o d b u s   p a c k e t   t y p e
//  This is the actual packet data transmitted on or received from the bus.  This structure
//  can be used to hold the data actually received, to specify the data to be sent, or both.

#define MODBUS_PACKET_SIZE (170)			//  Max packet size, incl addr, cmd, data, crc-lo, crc-hi
typedef struct
{
	uint16_t	dataCount;						//  How many data bytes in the packet, rcvd, or to send

	uint8_t	data[MODBUS_PACKET_SIZE];	//  Up to 170 data bytes included in the message
													//  data[0] = addr, data[1] = cmd, data[num-1,num] = chksum

} ModbusPacket;




//  m o d b u s   p a c k e t    s t a t s ,   d i a g n o s t i c s
//  These variables track the performance of the protocol
typedef struct
{
													//  ----- THESE ITEMS MANAGED BY THE UART -----
	uint16_t		notForMeCount;				//  Addr at start of packet "not for me" => ignore (Note 1)

	uint16_t		forMeCount;					//  Started receiving a packet addressed to me or broadcast
	uint16_t		shortPacketsCount;		//  Packet shorter than minimum -- discarded (Note 2)
	uint16_t		longPacketsCount;			//  Packet longer than we can handle -- discarded (Note 3)
	uint16_t		rcvdPacketsCount;			//  Packet passed on to packet handler (not nec. valid yet)

	uint16_t		sentCharsMismatchCount;	//  If we hear our own transmissions: rcv char != sent char

													//  ----- THESE ITEMS MANAGED BY THE PACKET HANDLER -----
	uint16_t		badChecksumCount;			//  Packet (for me) had bad checksum
	uint16_t		goodChecksumCount;		//  Packet (for me) had good checksum

	uint16_t		commandErrorCount;		//  Packet (for me) had an invalid command code

	uint16_t		errorRepliesCount;		//  Sent an "error" reply back to the master device
	uint16_t		goodRepliesCount;			//  Sent a "good" reply back to the master device

	uint8_t		rcvdData10[10];			//  Copy of the first 10 bytes of the most recently
	uint8_t		rcvdData10Count;			//  processed packet -- whether good or bad, etc.

	uint8_t		replyData10[10];			//  Copy of the first 10 bytes of the most recent reply
	uint8_t		replyData10Count;			//  packet -- whether good or error reply, sent or not.

	uint8_t		shortData3[3];				//  Short packets are addressed to us or to broadcast,
	uint8_t		shortData3Count;			//  but are less than min valid packet size of 4 bytes.

	uint8_t		rcvdGoodPacket;			//  Set TRUE when good packet rcvd (for us w/ good checksum)
	uint8_t		rcvdGoodPacketCmd;		//  Command code from the last "good" packet.   (See Note 4)
	uint16_t		rcvdGoodPacket16Hz;		//  Reset to 0 when good packet rcvd. Clock incr's at 16 hz.

} ModbusStats;


//  NOTE 1: "Not For Me" Packets
//  The very first byte of a Modbus packet is the "slave address", 1..247, identifying which
//  slave device the packet is intended for.  In addition, a value of 0 in the first byte indicates
//  a "broadcast" packet, which should be received by all slave devices.
//
//  When the UART routine sees that the very first byte of a new packet is not intended for
//  this control, it increments the "not for me" count, then goes to a state that ignores the
//  packet by discarding all future rcvd characters until the "gap between packets" is found.
//
//  Since these "not for me" packets are completely ignored after the first byte is received,
//  they do not take part in any of the other packet counts: short packets, rcvd packets,
//  bad checksums, good checksums, etc.  Only packets addressed to this countrol or to the
//  broadcast address contribute to those counts.


//  NOTE 2: Min Packet Size
//  Valid modbus packets must be at least 4 bytes long: addr, cmd, crc-lo, crc-hi.  When a packet
//  is less than 4 bytes, it is rejected by UART and counted as a "short packet".  Short packets
//  are rejected at the UART level and do not contribute to the good/bad checksum counts, etc.


//  NOTE 3: Max Packet Size
//  We should have a packet buffer long enough to hold any reasonable packet intended for us.
//  If we receive a packet that exceeds our allocated packet size, we increment the
//  "long packets" count and we discard the packet.  It might be a valid packet, and perhaps
//  a packet designed for a later version of software that is prepared to handle it, but this
//  version of software can't handle it so the entire packet is discarded.  Long packets are
//  rejected at the UART level and do not contribute to good/bad checksum counts, etc.


//  NOTE 4: Rcvd Good Packet
//  This flag is set TRUE by the packet handler routine when we receive a packet, intended for us,
//  with a good checksum.  "Good" doesn't go any deeper than that -- does not imply valid command,
//  valid read/write values, etc.  It only indicates a legal packet, for us, with a good checksum.
//
//  This flag may be reset by any appropriate routine.  For example, an Info Mode routine may
//  want to beep each time a good packet is received.  It can watch this variable, and when a
//  TRUE value is observed the info routine can beep and reset the rcvdGoodPacket value to FALSE;




//  m o d b u s   d a t a   s t r u c t u r e
//  This data structure holds the send/receive sequencing state, as well as the actual packet data
//  that we are sending or receiving.
typedef struct
{
	uint8_t			state;			//  Protocol send/receive sequencing.  See #defines below.

	ModbusPacket	packet;			//  All Modbus send/receive actions uses this one packet

	uint16_t			txCount;			//  Used by UART-level routines while transmitting or
	uint16_t 		rxCount;			//  receiving the data.   (See Note 1)

	ModbusStats		stats;			//  Packet Counts: not for me, for me, good/bad chksums, etc

	int16_t			mainSlaveAddress;
	int16_t			altSlaveAddress;
} Modbus;


extern Modbus modbus;

//  NOTE 1:  The rxCount (rcv count) may be used even when we are *transmitting* a Modbus packet.
//  If the RS485 hardware lets us hear our own transmissions, we will be receiving characters
//  as we are transmitting the reply packet.  As the characters are received (somewhat delayed
//  compared to when they are sent) we use the rxCount to compare what was received to the
//  character from the packet that we sent out.




//  m o d b u s   s t a t e
//  State of the ModBus communications system.  Since ModBus is strictly a Master-Slave system,
//  there is really only one packet to deal with at a time.  We don't need "queues" to receive
//  or send multiple packets.
//
//  In general, we wait for a message packet (command) from the Master, then we construct a
//  reply to the Master using the same packet we received data into.
//
//  The modbus.state variable is *mostly* driven by low-level UART and timer interrupt routines.
//  The interrupt-driven UART routines receive a message packet one byte at a time, ignoring
//  messages that aren't addressed to this slave address.  When no additional characters come in
//  for a certain time, a timer interrupt is triggered and the end of the packet is recognized.
//
//  When the entire packet has been received, the state is advanced to the "PACKET RCVD" state.
//  At this point, the Modbus packet handler is called by the main loop to process the received
//  packet.  The packet handler may construct a reply packet.  If so, it sets the state to
//  "REPLY_READY".  At this point, the periodic timer interrupt routine sees the "reply ready"
//  status and initiates transmission of the reply packet.  If no reply packet is needed, the
//  packet handler routine sets the modbus state to the "NO REPLY" state.  The timer interrupt
//  sees the "no reply" status and transitions the state machine back to the Idle state.

#define mbs_OFF							0		//  ModBus communications system disabled
#define mbs_SYNCH							1		//  Just starting out -- look for inter-msg "gap"
#define mbs_IDLE							2		//  Waiting to rcv from Master (or another slave)
#define mbs_IGNORING						3		//  Packet not addr to us -- ignore rest of msg
#define mbs_RCVING						4		//  Packet addr to us is being received
#define mbs_PACKET_RCVD					5		//  Packet addr to us has been rcvd -- ready to process
#define mbs_PROCESSING					6		//  Packet handler routine is now processing rcvd msg
#define mbs_READY_TO_SEND				7		//  Reply packet ready to transmit
#define mbs_SENDING						8		//  Transmitting reply packet
#define mbs_WAIT_ALL_SENT				9		//  Wait for all xmit chars to be sent
#define mbs_ALL_SENT_WAIT_LAST_RCVD	10		//  If we hear our own TX, wait until last TX char rcvd
#define mbs_NO_REPLY						11		//  Packet Processed -- no reply to send back

//  NOTE: "No Reply" state occurs when received packet has bad checksum, or when received packet
//  is a "broadcast" packet (sent to all slaves at once).


//*************************************************************************************************
//
//												P U B L I C   R O U T I N E S
//
//*************************************************************************************************




// ------------------------------------------------------------------------------------------------
//  m b   M o d b u s   P o w e r   U p   I n i t ( )
// ------------------------------------------------------------------------------------------------
void mbModbusPowerUpInit( void );


// ------------------------------------------------------------------------------------------------
//  m b   R u n   M o d b u s   C o m m u n i c a t i o n s ( )
//
//  This routine is called each pass through the Legacy Main Loop.  It monitors the settings that
//  specify whether the modbus system should be running or not, and takes care of activating and
//  deactivating the UART and system as needed.
//
//  If the Modbus system is active and the low-level routines have received a packet intended
//  for this control, this routine takes care of calling the "process packet" routine.
//
// ------------------------------------------------------------------------------------------------
void mbRunModbusCommunications( uint16_t enabled, int16_t mainSlaveAddress, int16_t altSlaveAddress );


// ------------------------------------------------------------------------------------------------
//  m b   R e s e t   M o d b u s   S t a t s ( )
//
//  Resets the entire modbus packet stats data (chars sent, chars rcvd, etc.) to 0's.
//  Resets the entire rs485 communications stats data (chars sent, chars rcvd, etc.) to 0's.
// ------------------------------------------------------------------------------------------------
void mbResetModbusStats( void );


// ------------------------------------------------------------------------------------------------
//  m b M o d b u s I d l e L i n e T i m e o u t
//
//  This routine is called directly from the TIM7 timer interrupt routine.
// ------------------------------------------------------------------------------------------------

void mbModbusIdleLineTimeout( void );

//  INTERRUPT ROUTINES
//  IRQ handlers, and routines called from IRQ handlers

int16_t getTxCharFromModbus( void );
void 	giveRxCharToModbus( int16_t rcvdChar );
void 	notifyTxCompleteToModbus( void );


#endif   // MBMODBUSCOM_H

//  end of file
