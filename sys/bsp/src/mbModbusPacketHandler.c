#include <stdint.h>
#include "MyDefs.h"
#include "mbModbusCom.h"
#include "mbModbusPacketHandler.h"
#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"

uint8_t packetSize;		

//  Programming product record for prods received via modbus com
prod_type mb_prod;

//  McDonalds LonWorks Specific Defines

// Vat Type
//#define FULL_VAT_VALUE 0
//#define SPLIT_VAT_VALUE 1 

// Vat COUNT
#define FULL_VAT 1
#define SPLIT_VAT 2 

// Number of bytes sent per function
#define GET_VAT_RUNTIME_DATA_BYTE_COUNT 0x3B  //59
#define NUM_VAT_MENU_BYTES 0x29 //41
#define NUM_FRYER_SET_CONFIG_BYTES 0x14 //20
#define NUM_FRYER_GET_CONFIG_BYTES 0x14 //20
#define MAX_REG_VALUE 4


#pragma pack(1)	//  +++ Pack these structures -- don't let compiler pad w/blanks to align 16-bits
//  e v e n t _ p a c k e t _ t y p e
typedef struct
{
	uint8_t      code;     //  SEE Vat Event, below
	uint8_t      position; //  SEE Vat Position, below
	uint8_t      product;  //  Index to product triggering the event
	uint16_t     time_rem; //  Time remaining in product triggering the event
} event_packet_type;      
#pragma pack()

//  Bytes needed for Events
#define NUM_EVENTS 16
#define MAX_EVENT (NUM_EVENTS-1)

event_packet_type event_packet[NUM_EVENTS] __attribute__((section(".battBup_noinit")));
uint8_t num_events_queued __attribute__((section(".battBup_noinit"))); 

uint8_t mb_report_new_pwr_up_yn;

// FUNCTION PROTOTYPES:
void mbInitModbusPacketProcessing( void );
uint16_t crc16fast( uint8_t *msg_ptr, uint8_t data_len );

static void finishPacket ( uint8_t dataSize );


//-------------------------------------------------------------------------------------------------
//  m b   I n i t   M o d b u s   P a c k e t   P r o c e s s i n g
//
//  Initializes packet processing variables as needed.
//-------------------------------------------------------------------------------------------------
void mbInitModbusPacketProcessing( void )
{
	//  This routine gets called at each HARD power up.  Latch a flag so we can
   //  report this power up when the next "Get Runtime Data" packet arrives.
   mb_report_new_pwr_up_yn = YN_YES;

   num_events_queued = 0;  // start with 0 queued events
	
	//  Note: modbus.state (mbs_OFF) and "modbus.stats" values are reset by the mbModbusPowerUpInit() routine.
}


//---------------------------------------------------------------------------------------
//  _ q u e u e _ g a t e w a y _ e v e n t 
//
//  This routine is used to send special "event" codes to the gateway, using the
//  normal "vat event queue" that is used to report start/stop cook cycles,
//  alarm activations, etc.
//---------------------------------------------------------------------------------------

void _queue_gateway_event( uint8_t q_code, uint8_t prod_num )
{
    //  Examples: send "LonWorks Service Pin" code, send a code to indicate
    //  that one of the product records (vat menu item) has been changed,
    //  send a code to indicate that one of the vat config items has changed.

     uint8_t i;

     //  Add another event to the queue (16 slots total, 0..15).
     //  If queue already full, we keep overwriting new data into the last slot.
     if ( num_events_queued < NUM_EVENTS )
          num_events_queued += 1;
     else if ( num_events_queued > NUM_EVENTS )
   	  	 num_events_queued = 1;   //  Invalid? reset the queue and make this the only event.

     //  Calculate the slot in the queue for this event
     i = num_events_queued - 1;

     //  Caller passes a "code" and "prod_num" here
     event_packet[i].code = q_code;
     event_packet[i].product = prod_num;

     //  These fields aren't used
     event_packet[i].position = 0;
     event_packet[i].time_rem = 0;
}    


//---------------------------------------------------------------------------------------
//  _ r e a d _ m u l t i p l e _ r e g s 
//
//  This routine copies the identified registers into the message data area pointed to
//  by the msg ptr.  The operation is repeated for "num_regs" number of registers,
//  incrementing the register number by one each time.  If any register number is found
//  to be invalid, the entire message is marked as an Error reply.  Otherwise, the
//  reply message is constructed, the CRC calculated and reply is ready to go.
//  
//  NOTE: A "read" command received as a broadcast message makes no sense, as slaves
//  do no send replies for broadcast messages.  The caller should screen for this
//  invalid situation, and should not call this routine if addr = broadcast.
//---------------------------------------------------------------------------------------

static uint8_t _read_multiple_regs( void )
{
	//  P a c k e t   p r o c e s s i n g   v a r i a b l e s
	uint16_t _reg_id;		//  Register ID -- we handle it more like an Object ID (OID)
	uint8_t _num_regs;	//  Number of registers to read/write


	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- either 3 (read holding regs) or 4 (read input regs)
	//  packet.data[2],[3] = starting register ID (hi,lo order)
	//  packet.data[4],[5] = number of registers (hi,lo order);  Must be < 125 max
	//                     protocol capacity, & small enough to fit into our packet sz)
	//  packet.data[6],[7] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- same as received
	//  packet.data[2] = number of bytes of register data being returned (2*num_regs)
	//
	//  packet.data[3],[4] = first register's data
	//  packet.data[5],[6] = second register's data
	//     :         :          :        :
	//  packet.data[n],[n+1] = last register's data
	//
	//  packet.data[n+2],[n+3] = CRClo, CRChi

	//  ----- E r r o r   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command with msb = 1  (original cmd OR'd with $80)
	//  packet.data[2] = MODBUS exception code
	//  packet.data[3],[4] = CRClo, CRChi

	//  Register ID is sent as zero-based in packet.  We'll change it back to
	//  a one-based value, so values here match user io and documentation.
	
	_reg_id = (((uint16_t)modbus.packet.data[2]<<8) + modbus.packet.data[3]) + 1; // fetch dbl byte at data[2] & [3]
	
	//  Number of regs is in [4],[5], but it actually must be a small number.  
	//  data[4] (hi byte) should definitely be 0.  data[5] must be small enough that
	//  the requested number of registers can fit in our return packet.
	//  Save the initial number of registers into totalNumRegs.
	
	_num_regs = modbus.packet.data[5];    // fetch just the low byte of "number of regs"
     
	if ( (modbus.packet.data[4] > 0) || ((_num_regs*2) > (sizeof(modbus.packet.data)-5)) )
	// (Note: "-5" is for bytes used for addr, cmd, num_bytes, crclo, crchi)
	{         
		//  Send error packet, master requested more data than we can fit in a packet.
		modbus.stats.errorRepliesCount++;
		//  Our slave addr still in data[0]...  Set cmd MSB to indicate "Error"
		modbus.packet.data[1] |= 0x80;
		modbus.packet.data[2] = MB_ILLEGAL_DATA_VALUE;  // Error.
		packetSize = 3;
		return (mbs_READY_TO_SEND);
	}

	// Construct good packet:
	modbus.stats.goodRepliesCount++;
	modbus.packet.data[2] = _num_regs * 2;	// number of reg data bytes
	packetSize = getRegisterData(&modbus.packet.data[0], _reg_id, _num_regs); 
	return (mbs_READY_TO_SEND);
}


//---------------------------------------------------------------------------------------
//  _ w r i t e _ m u l t i p l e _ r e g s 
//
//  This routine sets the identified registers to the corresponding values in the msg
//  data area pointed to by the msg ptr. The operation is repeated for "num_regs" number
//  of registers, incrementing the register number by one each time.  If any register
//  number is found to be invalid, the entire message is marked as an Error reply.
//  Otherwise, the reply message is constructed, the CRC calculated and reply is ready 
//  to go.
//  
//  NOTE: A "write" command received as a broadcast message will be processed as normal,
//  but the response packet will not be sent.  Slaves do no send replies for broadcast
//  messages. 
//---------------------------------------------------------------------------------------
static uint8_t _write_multiple_regs( void )
{
	//  P a c k e t   p r o c e s s i n g   v a r i a b l e s
	uint16_t _reg_id;		//  Register ID -- we handle it more like an Object ID (OID)
	uint8_t _num_regs;	//  Number of registers to read/write
	uint8_t packetError;

	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- 16 (decimal) is "Write Multiple Registers"
	//  packet.data[2],[3] = starting register ID (hi,lo order)
	//  packet.data[4],[5] = number of registers (hi,lo order);  Must be < 125 max
	//                     protocol capacity, & small enough to fit into our packet sz)
	//
	//  packet.data[6] = number of bytes of register data being sent to us (2*num_regs)
	//
	//  packet.data[7],[8] = first register's data
	//  packet.data[9],[10] = second register's data
	//     :         :          :        :
	//  packet.data[n],[n+1] = last register's data
	//
	//  packet.data[n+2],[n+3] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- same as received
	//  packet.data[2],[3] = starting rgister ID (hi,lo order)
	//  packet.data[4],[5] = number of registers written (hi,lo order); 
	//  packet.data[6],[7] = CRClo, CRChi

	//  ----- E r r o r   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command with msb = 1  (original cmd OR'd with $80)
	//  packet.data[2] = MODBUS exception code
	//  packet.data[3],[4] = CRClo, CRChi
	
	//  Note: If we encounter an error in processing, the code at the bottom of this
	//  routine will convert the reply packet to an error reply packet.
	packetError = 0;

	//  Register ID is sent as zero-based in packet.  We'll change it back to
	//  a one-based value, so values here match user io and documentation.

	_reg_id = (((uint16_t)modbus.packet.data[2]<<8) + modbus.packet.data[3]) + 1;  // fetch dbl byte at data[2] & [3]
	
	//  Number of regs is in [4],[5], but it actually must be a small number.  
	//  Number of data bytes is in [6], and should be equal to 2*number_of_regs.
	//  Make sure data size is not too big for our packet...
	_num_regs = modbus.packet.data[5];    // fetch just the low byte of "number of regs"
	
	if ( (modbus.packet.data[4] > 0) || (modbus.packet.data[6] != 2*_num_regs)
			|| (modbus.packet.data[6] > (sizeof(modbus.packet.data)-9))  )
	{         
		//  Master sending more data than we can fit in a packet
		packetError = MB_ILLEGAL_DATA_VALUE;
	}
	// (Note: "-9" above is for bytes used for addr, cmd, reg id, reg qty, num_bytes, crc)
	
	else // packetError = 0 if success in setting (writing) registers. 
	{	
		packetError = setRegisters(&modbus.packet.data[0], _reg_id, _num_regs);
	}	

	//  If we succeeded, finish the reply packet.
	if ( packetError == 0 )
	{
		modbus.stats.goodRepliesCount++;
		//  Send back first 6 bytes just as we received them, add CRC.
		//  [0] = addr, [1] = cmd, [2,3] = reg id, [4,5] = qty, [6,7] = crc
		packetSize = 6;
	}
	//  Else if error: convert packet to Error Reply.
	else 
	{
		modbus.stats.errorRepliesCount++;
		//  Our slave addr still in data[0]...  Set cmd MSB to indicate "Error"
		modbus.packet.data[1] |= 0x80;
		modbus.packet.data[2] = packetError;
		packetSize = 3;
	}

	return (mbs_READY_TO_SEND);
}


//---------------------------------------------------------------------------------------
//  _ h p m _ s e n d _ t e s t _ p a c k e t
//
//  Returns the "test packet" reply, which basically is a hardcode message that says
//  something like "-- TEST MSG FROM DEV #015 --".
//
//  Normally, this packet is only used in association with the "send unsolicited test
//  packet" routine, which is generally invoked by a button press and causes the slave
//  (this control) to send out a packet even though no request has been received from
//  the master.
//
//  However, just to be complete here I have actually implemented a request handler
//  so that the master can actually SEND a cmd 72 to us to request us to send out the
//  test packet.
//---------------------------------------------------------------------------------------
static uint8_t _hpm_send_test_packet( void )
{
	//  " h p m "   ==>  Henny Penny Modbus function (not related to Logisync/LonWorks)

	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0]  = slave address (my address)
	//  packet.data[1]  = command -- 72 (user defined)
	//
	//  NOTE: Typically, no command has actually been received requesting this
	//  transmission.  This packet is normally sent due to a call to the
	//  "send_unsolicited_test_packet()" routine, which is typically invoked by
	//  a button press.  The "send unsolicited" routine will put a fake slave addr
	//  and command code into the packet before calling this reply routine.

	//  ----- T r a n s m i t t e d   P a c k e t -----
	//  packet.data[0]  = slave address (my address)
	//  packet.data[1]  = command -- we'll use 68, which is a user-defined cmd
	//  packet.data[2]  = total byte count in reply packet, including addr, cmd, crc, etc.
	//  packet.data[3]  = Text String
	//  packet.data[xx],[xx] = CRClo, CRChi

	//  First two bytes -- slave address & command code -- just as received

	//  Byte count of the entire packet
	// modbus.packet.data[2] = ??;  <<< set below...

	// Get the packet text and return text string size.  Add to it the size of packet data [0-2]. 
	packetSize = getTestPacketContent((char*)&modbus.packet.data[3]) + 3;	 
	modbus.packet.data[2] = packetSize + 2; // +2 for checksum size.
	return (mbs_READY_TO_SEND);
}

//---------------------------------------------------------------------------------------
//  m o d b u s _ s e n d _ u n s o l i c i t e d _ t e s t _ p a c k e t
//
//  This command forces the state machine to transmit an UNSOLICITED packet out on
//  the modbus network.  Otherwise, the slave controls only transmit when they receive
//  a valid command from the master, so if there is a problem with the master (polarity,
//  baud rate, etc.) the slaves would never transmit anything.
//
//  The intent of this function is simply to prove that the control is able to transmit
//  a packet.  This function would only be used for debugging purposes.
//
//  We force the transmission by faking the receipt of a packet with our device ID and
//  with the 72 command code.
//---------------------------------------------------------------------------------------
void modbus_send_unsolicited_test_packet( uint8_t * slaveAddressPtr )
{
uint8_t mb_state;

	//  Fill in the first two bytes -- slave address & command code -- just like
	//  they would be if we actually received a packet.

	//  First two bytes -- slave address & command code 
	modbus.packet.data[0] = *slaveAddressPtr;

	//  User defined command code
	modbus.packet.data[1] = 72;

	//  Now call the routine that creates and returns the test packet
	mb_state = _hpm_send_test_packet();

	finishPacket(packetSize);	
	//  Set the real modbus state.  As soon as we set "Ready to Send", the UART/interrupt routines take over
	//  and begin transmitting the reply packet.
	modbus.state = mb_state;
}
// ......................................................................................





//---------------------------------------------------------------------------------------
//  _ g e t _ v a t _ r u n t i m e _ d a t a  
//
//  This routine reports the runtime data for the vat specified in the Slave Address field
//  
//---------------------------------------------------------------------------------------
static uint8_t _get_vat_runtime_data( void )
{
	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 51 (hex) = get vat runtime data
	//  packet.data[2],[3] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- same as received
	//  packet.data[2] = byte count to be sent = GET_VAT_RUNTIME_DATA_BYTE_COUNT
	//  packet.data[3],[4] = Event Flags:b0 (0x0001) shows controller has powered on/restarted since last scan. 
	//  packet.data[5] = Event Count (number of Events presently in the Event Queue 0-16?)
	//  packet.data[6] = Split Vat (1 = TRUE, 0 = FALSE)
	//  packet.data[7] = Vat State Right (see enumerated vat_state_t)
	//  packet.data[8] = Vat State Left
	//  packet.data[9] = Alarm State Right (See Table 3 in B/L spec)
	//  packet.data[10] = Alarm Value Right 1
	//  packet.data[11] = Alarm Value Right 2
	//  packet.data[12] = Alarm Value Right 3
	//  packet.data[13] = Alarm Value Right 4
	//  packet.data[14] = Alarm State Left (See Table 3 in B/L spec)
	//  packet.data[15] = Alarm Value Left 1
	//  packet.data[16] = Alarm Value Left 2
	//  packet.data[17] = Alarm Value Left 3
	//  packet.data[18] = Alarm Value Left 4
	//  packet.data[19],[20] = Vat Temp Right (ex. 0x1770 = 6000 dec., 6000/16 = 375.0�F)
	//  packet.data[21],[22] = Vat Temp Left (0000 if full vat)
	//  packet.data[23] = Frying Product Right Position 1 (product index being cooked in Right 1) [range 0-39]
	//  packet.data[24] = Frying Product Right Position 2 (product index being cooked in Right 2) [range 0-39]
	//  packet.data[25] = Frying Product Left Position 1 (product index being cooked in Left 1) [range 0-39]
	//  packet.data[26] = Frying Product Left Position 2 (product index being cooked in Left 2) [range 0-39]
	//  NOTE:  40 products max (value of -1 indicates not cooking product)
	//  packet.data[27],[28] = Vat Time Remaining Right Pos. 1 (secs remaining in hex, i.e. 0x0125 = 293 secs)
	//  packet.data[29],[30] = Vat Time Remaining Right Position 2 
	//  packet.data[31],[32] = Vat Time Remaining Left Position 1  (0x0000 = not cooking, no timer running)
	//  packet.data[33],[34] = Vat Time Remaining Left Position 2
	//  packet.data[35],[36] = Cycle Count Right Vat
	//  packet.data[37],[38] = Cycle Count Left Vat 
	//  packet.data[39],[40] = Filter Count Right Vat
	//  packet.data[41],[42] = Filter Count Left Vat
	//  packet.data[43],[44] = Daily Cycle Count Right Vat
	//  packet.data[45],[46] = Daily Cycle Count Left Vat
	//  packet.data[47],[48] = Daily Filter Count Right Vat
	//  packet.data[49],[50] = Daily Filter Count Left Vat
	//  packet.data[51],[52] = Last Recovery Time Right Vat  (hex seconds...ex. 0x0069 = 105 seconds)
	//  packet.data[53],[54] = Last Recovery Time Left Vat
	//  packet.data[55],[56],[57],[58] = Accumulated Runtime Total 
	//  packet.data[59] = Oil Low Right (0 = normal, non-zero = Oil Low) 
	//  packet.data[60] = Oil Low Left (0 = normal, non-zero = Oil Low) 
	//  packet.data[61] = Oil Reserve Alarm State (0 = Not in alarm [Not Low], non-zero = In alarm [Low])
	//  packet.data[62],[63] = CRClo, CRChi

	// Put data into packet:

	// byte count
	modbus.packet.data[2] = GET_VAT_RUNTIME_DATA_BYTE_COUNT;	//0x003B = 59 (not counting the Slave Address, 
																				//					command, byte count and CRC)
	// Event Flags
	if ( mb_report_new_pwr_up_yn == YN_YES )
	{
		// Report to Lonworks that a power on or power up has occurred.
		modbus.packet.data[3] = 0;
		modbus.packet.data[4] = 1;
	}	
	else 
	{
		modbus.packet.data[3] = 0;
		modbus.packet.data[4] = 0;		
	}	
	mb_report_new_pwr_up_yn = YN_NO;
	
	// Event Count
	modbus.packet.data[5] = num_events_queued;
	
	getRunTimeParameters(&modbus.packet.data[0]);

	//  Send back first 2 bytes just as we received them, then add response.
	//  [0] = addr, [1] = cmd, [2,61] = response, [62,63] = crc
	modbus.stats.goodRepliesCount++;
	packetSize = 62;
	return (mbs_READY_TO_SEND);
	// NOTE:  CRC appended external to this routine.
}


//---------------------------------------------------------------------------------------
//  _ g e t _ f r y e r  _ c o n f i g u r a t i o n 
//
//  This routine reports the fryer configuration for the control specified in the Slave Address field
//  
//---------------------------------------------------------------------------------------
static uint8_t _get_fryer_configuration( void )
{
	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 52 (hex) = get fryer configuration
	//  packet.data[2],[3] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- same as received
	//  packet.data[2] = byte count = 19 bytes (up to Equipment type)
	//  packet.data[3] = Display Language (0-6)
	//  packet.data[4] = Display Units (0=UU_ENGLISH, 1=UU_METRIC)
	//  packet.data[5] = Audible Level 
	//  packet.data[6] = Button 1 Product Index (0-39, FF= Not assigned)
	//  packet.data[7] = Button 2 Product Index (0-39, FF= Not assigned)
	//  packet.data[8] = Button 3 Product Index (0-39, FF= Not assigned)
	//  packet.data[9] = Button 4 Product Index (0-39, FF= Not assigned)
	//  packet.data[10] = Button 5 Product Index (0-39, FF= Not assigned)
	//  packet.data[11] = Button 6 Product Index (0-39, FF= Not assigned)
	//  packet.data[12] = Button 7 Product Index (0-39, FF= Not assigned)
	//  packet.data[13] = Button 8 Product Index (0-39, FF= Not assigned)
	//  packet.data[14] = Button 9 Product Index (0-39, FF= Not assigned)
	//  packet.data[15] = Button 10 Product Index (0-39, FF= Not assigned)
	//  packet.data[16] = Dedicated Product Index Right 1(0-39, 0xFF = Not dedicated)
	//  packet.data[17] = Dedicated Product Index Right 2(0-39, 0xFF = Not dedicated)
	//  packet.data[18] = Dedicated Product Index Left 1(0-39, 0xFF = Not dedicated)
	//  packet.data[19] = Dedicated Product Index Left 2(0-39, 0xFF = Not dedicated)
	//  packet.data[20] = Split Vat (1= True(split), 0 = False(full))
	//  packet.data[21] = Equipment type (0= Gas, 1= Electric, 2 = Propane)
	//  packet.data[22] = Timer Updata Threshold (0 - 255 secs)
	//  packet.data[23] = Device Part Number Length [4]
	//  packet.data[24]...[27] = "LOV1"
	//  packet.data[28] = Device Serial Number Length [9]
	//  packet.data[29]...[37] = Device Serial Number (ex. "BH0710123")
	//  packet.data[38] = Control Firmware Version Length [6]
	//  packet.data[39]...[44] = Control Firmware Version String  (ex. "  P.51")
	//  packet.data[45] = AIF Firmware Version Length [6]
	//  packet.data[46]...[51] = AIF Firmware Version String  (ex. "  P.03")
	//  packet.data[52],[53] = CRClo, CRChi

	
	// Put data into packet

	// Byte count
	modbus.packet.data[2] = NUM_FRYER_GET_CONFIG_BYTES; 
	getFryerConfigParameters( &modbus.packet.data[0] );
	modbus.stats.goodRepliesCount++;

	//  Send back first 2 bytes just as we received them, then add response and CRC.
	//  [0] = addr, [1] = cmd, [2,51] = response, [52,53] = crc

	packetSize = 52;
	return (mbs_READY_TO_SEND);
	// NOTE:  CRC appended external to this routine.
}


//---------------------------------------------------------------------------------------
//  _ s e t _ v a t _ m e n u _ c o n f i g u r a t i o n 
//
//  This routine validates then sets the menu configuration for the product specified 
//   in the Product Index field.
//    
//  
//---------------------------------------------------------------------------------------
static uint8_t _set_vat_menu_configuration( void )
{
	uint8_t packetError;
	uint8_t prod_index;
	
	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 53 (hex) = set vat menu configuration
	//  packet.data[2] = Byte Count NUM_VAT_MENU_BYTES = 0x29 [41]
	//  packet.data[3] = Product Index (0-39)
	//  packet.data[4]...[11] = Display Name (fixed length string padded with zeroes)
	//  packet.data[12]..[15] = Abbreviated Name (fixed length string padded with zeroes)
	//  packet.data[16],[17] = Cook Time (seconds)
	//  packet.data[18],[19] = Vat Set Temperature
	//  packet.data[20],[21] = Duty 1 Time (seconds)
	//  packet.data[22],[23] = Duty 2 Time (seconds)
	//  packet.data[24],[25] = Duty 3 Time (seconds)
	//  packet.data[26],[27] = Duty 4 Time (seconds)
	//  packet.data[28],[29] = Quality Time (seconds)
	//  packet.data[30] = Auto-Acknowledge Audio1 (1=TRUE, 0=FALSE)
	//  packet.data[31] = Auto-Acknowledge Audio2 (1=TRUE, 0=FALSE)
	//  packet.data[32] = Auto-Acknowledge Audio3 (1=TRUE, 0=FALSE)
	//  packet.data[33] = Auto-Acknowledge Audio4 (1=TRUE, 0=FALSE)
	//  packet.data[34] = Stretch Time (Load Compensation) (0-20)
	//  packet.data[35] = Proportional Control Factor (0-50)
	//  packet.data[36] = Load Anticipation Time (0-90 seconds)
	//  packet.data[37,38] = Load Compensations Reference Temp
	//  packet.data[39] = AIF Enable (0- no auto filter, 1 - filter when count reached)
	//  packet.data[40],[41] = Filter Time  (seconds between cook cycles to allow filter prompt to be given 
	//  packet.data[42],[43] = Filter Cycles
	//  packet.data[44],[45] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 53 (hex) = set vat menu configuration
	//  packet.data[2] = Result (0= Success, non-zero = Error)
	//  packet.data[3],[4] = CRClo, CRChi

	
	//  Note: If we encounter an error in processing, the code at the bottom of this
	//  routine wil convert the reply packet to an error reply packet.
	packetError = 0;
	
	//read packet data

	//  Packets [0] and [1] already contain the slave address and function #
	
	// Validate the number of bytes being sent
	if (modbus.packet.data[2] != NUM_VAT_MENU_BYTES) 
	{
		packetError = 2;
	}
	// Validate the Product Index
	else if (modbus.packet.data[3] > MAX_PROD_INDEX)
	{
		packetError = 3;  // invalid product number, report error came from data[3] value and quit.
	}
	else //we have a valid product number, so lets start validating the rest of the data..
	{
		packetError = RangeCheckProductValues(&modbus.packet.data[0]);
	}
	
	//now we need to see if we found an error
	
	// if we DO have an error, send back a response with the packet error value as the error response
	if (packetError != 0)
	{                                                                                                
		modbus.packet.data[2] = packetError; 
		modbus.stats.errorRepliesCount++;
	}
	else // we have NO error, so now we need to put the data into the appropriate ram locations
	{
		prod_index = modbus.packet.data[3]; // Get current product index.
		
		// Fetch the current "prod_index" record from the ram array.
		// Most of this data will be overwritten by the packet data below.
		// However, any fields that are not handled will have the current data from the RAM area.
		// NOTE:  This statement could be improved by changing it to an init product record to defaults.  >>> cjv.
		// mb_prod = prod[prod_index];
		mb_prod = *(getProductAddress(prod_index));
		
		// Display Name first
		if ( (modbus.packet.data[4] & 0x7F) == 0) mb_prod.name[0] = ' ';
		else mb_prod.name[0] = modbus.packet.data[4] & 0x7F; 

		if ( (modbus.packet.data[5] & 0x7F) == 0) mb_prod.name[1] = ' ';
		else mb_prod.name[1] = modbus.packet.data[5] & 0x7F; 

		if ( (modbus.packet.data[6] & 0x7F) == 0) mb_prod.name[2] = ' ';
		else mb_prod.name[2] = modbus.packet.data[6] & 0x7F; 

		if ( (modbus.packet.data[7] & 0x7F) == 0) mb_prod.name[3] = ' ';
		else mb_prod.name[3] = modbus.packet.data[7] & 0x7F; 

		if ( (modbus.packet.data[8] & 0x7F) == 0) mb_prod.name[4] = ' ';
		else mb_prod.name[4] = modbus.packet.data[8] & 0x7F; 

		if ( (modbus.packet.data[9] & 0x7F) == 0) mb_prod.name[5] = ' ';
		else mb_prod.name[5] = modbus.packet.data[9] & 0x7F; 

		if ( (modbus.packet.data[10] & 0x7F) == 0) mb_prod.name[6] = ' ';
		else mb_prod.name[6] = modbus.packet.data[10] & 0x7F; 

		if ( (modbus.packet.data[11] & 0x7F) == 0) mb_prod.name[7] = ' ';
		else mb_prod.name[7] = modbus.packet.data[11] & 0x7F;     
		
		// Abbreviated Name
		if ( (modbus.packet.data[12] & 0x7F) == 0) mb_prod.abbrev[0] = ' '; 
		else mb_prod.abbrev[0] = modbus.packet.data[12] & 0x7F; 
		if ( (modbus.packet.data[13] & 0x7F) == 0) mb_prod.abbrev[1] = ' '; 
		else mb_prod.abbrev[1] = modbus.packet.data[13] & 0x7F; 
		if ( (modbus.packet.data[14] & 0x7F) == 0) mb_prod.abbrev[2] = ' '; 
		else mb_prod.abbrev[2] = modbus.packet.data[14] & 0x7F; 

		// do not use two NUL terminator, throw away packet[15]

#ifdef COOK_INTERVALS_SUPPORTED
		// Cook Time
		mb_prod.intvl[0].secs = (uint16_t)(((modbus.packet.data[16])<<8) + modbus.packet.data[17]);

		// Vat Set Temperature
		mb_prod.intvl[0].oil_tmp_setpt_f = ((uint16_t)((modbus.packet.data[18])<<8) + modbus.packet.data[19])/16;

#else
		// Cook Time 
		mb_prod.cook_secs = (uint16_t)(((modbus.packet.data[16])<<8) + modbus.packet.data[17]);
		
		// Vat Set Temperature
		mb_prod.oil_tmp_setpt_f = ((uint16_t)((modbus.packet.data[18])<<8) + modbus.packet.data[19])/16;
#endif
		
		// Duty Time 1 (seconds)
		mb_prod.alarm[0].secs = (uint16_t)((modbus.packet.data[20])<<8) + modbus.packet.data[21];
		
		// Duty Time 2 (seconds)
		mb_prod.alarm[1].secs = (uint16_t)((modbus.packet.data[22])<<8) + modbus.packet.data[23];
		
		// Duty Time 3 (seconds)
		//  >>> UNUSED: we only have 2 duty alarms
		// mb_prod.alarm[2].secs = (uint16_t)(modbus.packet.data[24])<<8 + modbus.packet.data[25];
		
		// Duty Time 4 (seconds)
		//  >>> UNUSED: we only have 2 duty alarms
		//  mb_prod.alarm[3].secs = (uint16_t)(modbus.packet.data[26])<<8 + modbus.packet.data[27];

		// Quality Time (seconds) 
		mb_prod.quality_secs = (uint16_t)((modbus.packet.data[28])<<8) + modbus.packet.data[29];
		
		// data[30,31,32,33]:  Ignore this data, this is the auto acknowledge data for the alarms which is 
		// no longer used by the program; but, still sent by the gateway.
		
		// Stretch Time (Load Compensation)
		mb_prod.load_comp = modbus.packet.data[34];     
		
		// Proportional Control Factor
		
		mb_prod.cooking_pc_factor = modbus.packet.data[35];
		
		// Load Anticipation Time
		
		mb_prod.load_anticip_secs = modbus.packet.data[36];
		
#ifdef COOK_INTERVALS_SUPPORTED
		// Load Compensation Ref Temp: SetPt 360, LCref 350  ==>  offset = -10   (350-360)
		mb_prod.load_comp_ofs_f = ( ((uint16_t)((modbus.packet.data[37])<<8) + modbus.packet.data[38]) / 16)
											- (int)(mb_prod.intvl[0].oil_tmp_setpt_f);
#else
		// Load Compensation Ref Temp: SetPt 360, LCref 350  ==>  offset = -10   (350-360)
		mb_prod.load_comp_ofs_f = ( ((uint16_t)((modbus.packet.data[37])<<8) + modbus.packet.data[38]) / 16)
											- (int)mb_prod.oil_tmp_setpt_f;
#endif
		
		// AIF Enable
		if (modbus.packet.data[39])
		{
			mb_prod.product_flags |= PRODUCT_FLAG_AIF_DISABLE;
		}
		else
		{
			mb_prod.product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
		}

		// Packet data[40,41] - global filter time.
		// Packet data[42,43] - global filter cycles
		setGlobalFilterValues(&modbus.packet.data[40]);
		
		modbus.stats.goodRepliesCount++;
		//  Send back first 2 bytes just as we received them, then add response and CRC.
		//  [0] = addr, [1] = cmd, [2,30] = response, [31,32] = crc

		modbus.packet.data[2] = 0;  // no ERROR reply
		
		//  Sort the alarms?  Don't bother.  We now check all alarms, so they will work
		//  correctly even if out of order.  If we swap, modbus check would look like
		//  our product record is different from what is stored on the gateway.
		
		// Copy new product record data (mb_prod) over to selected product record in RAM. 
		setProductRecord(&mb_prod, prod_index);
	} 
	
	// Good or bad packet data is 3 bytes long.  
	packetSize = 3;
	
	// NOTE:  CRC appended external to this routine.

	return (mbs_READY_TO_SEND);
}


//---------------------------------------------------------------------------------------
//  _ q u e u e _ e v e n t 
//
//  This routine will queue up to 16 events
//  The newest event will be lowest in the queue
//---------------------------------------------------------------------------------------

void _queue_event (uint8_t q_code, cook_tmr_type *c_tmr_ptr)
{
	uint8_t i;
	
	//  Add another event to the queue (16 slots total, 0..15).
	//  If queue already full, we keep overwriting new data into the last slot.
	if ( num_events_queued < NUM_EVENTS )
		 num_events_queued += 1;
	else if ( num_events_queued > NUM_EVENTS )
		 num_events_queued = 1;   //  Invalid? reset the queue and make this the only event.

	//  Calculate the slot in the queue for this event
	i = num_events_queued - 1;

	//  capture the event code 
	event_packet[i].code = q_code;

	//  which timer?
	event_packet[i].position = GetTimer(c_tmr_ptr);

	//  make sure we queue up what product this timer was working with...
	event_packet[i].product = (*c_tmr_ptr).prod_num;

	/* *****************************************************************************
	//  Removed per McDonalds.
	//  include the time remaining
	if ((q_code == VE_QUALITY_EVENT) || (q_code == VE_QUALITY_ACK))
	{
		 // if the event is a quality tmr event, use the quality tmr secs.
		 //  Qual Tmr is signed int, allowed to count neg (i.e. -5 = beeping for 5 seconds)
		 //  But we need to report so that negative numbers are sent as 0.
		 TempInt16 = (*c_tmr_ptr).quality_tmr_secs;
		 if ( TempInt16 < 0 ) TempInt16 = 0;
		 event_packet[i].time_rem = TempInt16;
	}
	else
	{
		 // else use the cook tmr secs.
		 event_packet[i].time_rem = (*c_tmr_ptr).cooking_tmr.secs;
	}
	******************************************************************************** */

	//  As of version 4.2 of the LonWorks McD Vat Functional Profile, the time_rem field
	//  is no longer needed and can be transmitted as 0.  However, since we're still
	//  transmitting *something* for that field we'll still send the time_rem for the
	//  "cook start" event.  For all other events (only other one is Cycle Complete?)
	//  we'll send 0 in the time remaining field.
	if ( q_code == VE_COOK_START )
		 event_packet[i].time_rem = (*c_tmr_ptr).cooking_tmr.secs;
	else event_packet[i].time_rem = 0;
}


//---------------------------------------------------------------------------------------
//  _ g e t _ e v e n t  _ q u e u e 
//
//  This routine send out any events stored in the event queue
//  
//---------------------------------------------------------------------------------------

static uint8_t _get_event_queue(void)
{
//	uint8_t num_queued_bytes;
	uint8_t i;
	uint8_t * dataPtr;

	//  Send out the event queue, oldest packets first
	//  The sent message is as follows:
	//                              mb_packet.data[0] = Slave Address;
	//                              mb_packet.data[1] = Function # (0x54 = 84)
	//                              mb_packet.data[2] = num_events_queued
	//                                              .
	//                                              .
	//                                         event_packages

	modbus.packet.data[2] = num_events_queued;

	if (num_events_queued == 0)
	{
		packetSize = 3;
	}    
	else // got events 
	{
		dataPtr = &modbus.packet.data[3];
		for (i=0; i<num_events_queued; i++)
		{
			*dataPtr++ = event_packet[i].code;   
			*dataPtr++ = event_packet[i].position;
			*dataPtr++ = event_packet[i].product;
			*dataPtr++ = HIGH_BYTE(event_packet[i].time_rem);
			*dataPtr++ = LOW_BYTE(event_packet[i].time_rem);
		}	

		packetSize = dataPtr - &modbus.packet.data[0];
		num_events_queued = 0;
/*
		// Copy ALL the events in the event queue into this packet and clear the events queued counter.
		num_queued_bytes = num_events_queued * sizeof(event_packet_type);
		memcpy( &modbus.packet.data[3],&event_packet[0], num_queued_bytes );
		packetSize = num_queued_bytes+3; 
		num_events_queued = 0;
*/
	}
	
	return (mbs_READY_TO_SEND);
	// NOTE:  CRC appended external to this routine.
}


//---------------------------------------------------------------------------------------
//  _ g e t _ v a t _ m e n u _ c o n f i g u r a t i o n 
//
//  This routine reports the menu configuration for the product specified in the Product
//   Index field. 
//  
//---------------------------------------------------------------------------------------
static uint8_t _get_vat_menu_configuration( void )
{
	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 55 (hex) = get vat menu configuration
	//  packet.data[2] = product index (0..39)
	//  packet.data[3],[4] = CRClo, CRChi

	//  ----- E r r o r   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 56 (hex) = set fryer configuration
	//  packet.data[2] = Error Result (0= Success, non-zero = 1st byte that had an error)
	//  packet.data[3],[4] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- same as received
	//  packet.data[2] = Byte Count NUM_VAT_MENU_BYTES = 0x29 [41]
	//  packet.data[3] = Product Index (0-39)
	//  packet.data[4]...[11] = Display Name (fixed length (8) string padded with blanks, NUL (0) terminated)
	//  packet.data[12]..[15] = Abbreviated Name (fixed length (4) string padded with blanks, NUL (0) terminated)
	//  packet.data[16],[17] = Cook Time (seconds)
	//  packet.data[18], [19] = Vat Set Temperature
	//  packet.data[20],[21] = Duty 1 Time (seconds)
	//  packet.data[22],[23] = Duty 2 Time (seconds)
	//  packet.data[24],[25] = Duty 3 Time (seconds)
	//  packet.data[26],[27] = Duty 4 Time (seconds)
	//  packet.data[28],[29] = Quality Time (seconds)
	//  packet.data[30] = Auto-Acknowledge Audio1 (1=TRUE, 0=FALSE)
	//  packet.data[31] = Auto-Acknowledge Audio2 (1=TRUE, 0=FALSE)
	//  packet.data[32] = Auto-Acknowledge Audio3 (1=TRUE, 0=FALSE)
	//  packet.data[33] = Auto-Acknowledge Audio4 (1=TRUE, 0=FALSE)
	//  packet.data[34] = Stretch Time (Load Compensation) (0-20)
	//  packet.data[35] = Proportional Control Factor (0-50)
	//  packet.data[36] = Load Anticipation Time (0-90 seconds)
	//  packet.data[37],[38] = Load Compensations Reference Temp
	//  packet.data[39] = AIF Enable (0- no auto filter, 1 - filter when count reached)
	//  packet.data[40],[41] = Filter Time -- GLOBAL VALUE! (not per-product)
	//  packet.data[42],[43] = Filter Cycles -- GLOBAL VALUE! (not per-product)
	//  packet.data[44],[45] = CRClo, CRChi
	
	uint8_t prod_index;
	
	
	// Put data into packet

	// Product Index
	prod_index = modbus.packet.data[2];
	
	//  If invalid product index, send error reply
	if (prod_index > MAX_PROD_INDEX)
	{
		modbus.packet.data[2] = 2;	// Error on data[2], invalid product number. 
		modbus.stats.errorRepliesCount++;
		packetSize = 3;
	}
	else //we have a valid product number, so lets start validating the rest of the data..
	{
		modbus.packet.data[2] = NUM_VAT_MENU_BYTES;				// Byte Count.
		modbus.packet.data[3] = prod_index;							// Product index
		getProductData(&modbus.packet.data[4], prod_index); 	// Product data copied into bytes [4-39]
		getGlobalFilterSettings(&modbus.packet.data[40]); 		// Filter settings copied into bytes [40-43].
		modbus.stats.goodRepliesCount++;

		// Send back first 2 bytes just as we received them, then add response.
		// [0] = addr, [1] = cmd, [2,43] = response, [44,45] = crc
		// NOTE:  CRC appended external to this routine.
		packetSize = 44;
	}
	return (mbs_READY_TO_SEND);
}


//---------------------------------------------------------------------------------------
//  _ s e t _ f r y e r  _ c o n f i g u r a t i o n 
//
//  This routine validates then sets the fryer configuration. 
//    
//  
//---------------------------------------------------------------------------------------
static uint8_t _set_fryer_configuration( void )
{
	uint8_t packetError;
	uint8_t * rightSideProdBtnPtr=NULL;
	uint8_t * leftSideProdBtnPtr=NULL;
	
	//  NOTE: Except for the CRC value, all double-byte data values in MODBUS packets
	//  are sent and received in High-byte, Low-byte (big endian) order.  This is 
	//  convenient for Motorola processors, as no hi/lo swapping is necessary.

	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 56 (hex) = set fryer configuration
	//  packet.data[2] = Byte Count NUM_VAT_MENU_BYTES = 0x13 (19)
	//  packet.data[3] = Display Language (0-6)
	//  packet.data[4] = Display Units 
	//  packet.data[5] = Audible Level
	//  packet.data[6] = Button 1 Product Index (0-39, FF = Unassigned)
	//  packet.data[7] = Button 2 Product Index (0-39, FF = Unassigned)
	//  packet.data[8] = Button 3 Product Index (0-39, FF = Unassigned)
	//  packet.data[9] = Button 4 Product Index (0-39, FF = Unassigned)
	//  packet.data[10] = Button 5 Product Index (0-39, FF = Unassigned)
	//  packet.data[11] = Button 6 Product Index (0-39, FF = Unassigned)
	//  packet.data[12] = Button 7 Product Index (0-39, FF = Unassigned)
	//  packet.data[13] = Button 8 Product Index (0-39, FF = Unassigned)
	//  packet.data[14] = Button 9 Product Index (0-39, FF = Unassigned)
	//  packet.data[15] = Button 10 Product Index (0-39, FF = Unassigned)
	//  packet.data[16] = Dedicated Product Index Right side (0-39, 0XFF - Not Dedicated)
	//  packet.data[17] = unused (was dedicated index right side tmr 2)
	//  packet.data[18] = Dedicated Product Index Left side (0-39, 0XFF - Not Dedicated)
	//  packet.data[19] = unused (was dedicated index left side tmr 2)
	//  packet.data[20] = Split Vat (1=True - Split Vat, 0=False - Full)
	//  packet.data[21] = Equipment Type (0-Gas, 1- Electric, 2- Propane)
	//  packet.data[22] = Timer Update Threshold (seconds)
	//  packet.data[23],[24] = CRClo, CRChi

	//  ----- G o o d   R e p l y   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = function 56 (hex) = set fryer configuration
	//  packet.data[2] = Result (0= Success, non-zero = Error)
	//  packet.data[3],[4] = CRClo, CRChi

	
	
	//  Note: If we encounter an error in processing, the code at the bottom of this
	//  routine wil convert the reply packet to an error reply packet.
	packetError = 0;
	
	//read packet data

	//  Packets [0] and [1] already contain the slave address and function #
	
	// Validate the number of bytes being sent
	
	if (modbus.packet.data[2] != NUM_FRYER_SET_CONFIG_BYTES) packetError = 2;
	
	// Validate the Product Index

	if (modbus.packet.data[3] > LA_MAX_VALUE) packetError = 3;
	if (modbus.packet.data[4] > UU_METRIC) packetError = 4;
	if (modbus.packet.data[5] > AL_HIGH) packetError = 5;

	// Button/Product Assignment

	if ((modbus.packet.data[6] > MAX_PROD_INDEX) && (modbus.packet.data[6] != 0xFF)) packetError = 6;
	if ((modbus.packet.data[7] > MAX_PROD_INDEX) && (modbus.packet.data[7] != 0xFF)) packetError = 7;
	if ((modbus.packet.data[8] > MAX_PROD_INDEX) && (modbus.packet.data[8] != 0xFF)) packetError = 8;
	if ((modbus.packet.data[9] > MAX_PROD_INDEX) && (modbus.packet.data[9] != 0xFF)) packetError = 9;
	if ((modbus.packet.data[10] > MAX_PROD_INDEX) && (modbus.packet.data[10] != 0xFF)) packetError = 10;
	if ((modbus.packet.data[11] > MAX_PROD_INDEX) && (modbus.packet.data[11] != 0xFF)) packetError = 11;
	if ((modbus.packet.data[12] > MAX_PROD_INDEX) && (modbus.packet.data[12] != 0xFF)) packetError = 12;
	if ((modbus.packet.data[13] > MAX_PROD_INDEX) && (modbus.packet.data[13] != 0xFF)) packetError = 13;
	if ((modbus.packet.data[14] > MAX_PROD_INDEX) && (modbus.packet.data[14] != 0xFF)) packetError = 14;
	if ((modbus.packet.data[15] > MAX_PROD_INDEX) && (modbus.packet.data[15] != 0xFF)) packetError = 15;
	
	//  Dedicated Product Indexes.  Originally, this packet was set up to accomodate
	//  individual dedications for each tmr btn.  But control only dedicates tmrs as
	//  pairs, so we only need TWO dedication prod numbers, not four.

	//  Right side tmr pair (originally Right side Tmr 1)
	if ((modbus.packet.data[16] > MAX_PROD_INDEX) && (modbus.packet.data[16] != 0xFF)) packetError = 16;

	//  If dedicated mode, the prod num MUST be one of the prods in the btn assignment array.
	//  If no match, memchr returns a null pointer.
	if ( modbus.packet.data[16] != 0xFF )
	{
		rightSideProdBtnPtr = memchr(&modbus.packet.data[6], modbus.packet.data[16], 10);
		if ( rightSideProdBtnPtr == 0 )   packetError = 16;	// null pointer found.
	}
	
	//  data[17] not used -- was right side Tmr 2
	//  if ((modbus.packet.data[17] > MAX_PROD_INDEX) && (modbus.packet.data[17] != 0xFF)) packetError = 17;
	
	//  Left side tmr pair (originally Left side Tmr 1)
	if ((modbus.packet.data[18] > MAX_PROD_INDEX) && (modbus.packet.data[18] != 0xFF)) packetError = 18;

	//  If dedicated mode, the prod num MUST be one of the prods in the btn assignment array
	//  If no match, memchr returns a null pointer.
	if ( modbus.packet.data[18] != 0xFF )
	{
		leftSideProdBtnPtr = memchr(&modbus.packet.data[6], modbus.packet.data[18], 10); 
		if ( leftSideProdBtnPtr == 0 )   packetError = 18;	// null pointer found.
	}
	
	//  data[19] not used -- was left side Tmr 2
	//  if ((modbus.packet.data[19] > MAX_PROD_INDEX) && (modbus.packet.data[19] != 0xFF)) packetError = 19;
	
	if ((modbus.packet.data[20] != TRUE) && (modbus.packet.data[20] != FALSE)) packetError = 20;
	
	if ( (modbus.packet.data[21] != ET_GAS) && (modbus.packet.data[21] != ET_ELECTRIC)
			&& (modbus.packet.data[21] != ET_PROPANE) ) packetError = 21;

	//now we need to see if we found an error
	
	// if we DO have an error, send back a response with the packet error value as the error response
	if (packetError != 0)
	{                                                                                                
		modbus.packet.data[2] = packetError; 
		// NOTE:  Return packet size set below.  Size the same for good or error message packet.
		modbus.stats.errorRepliesCount++;
	}
	else // we have NO error, so now we need to put the data into the appropriate ram locations
	{
		setFryerCfg(&modbus.packet.data[0], rightSideProdBtnPtr, leftSideProdBtnPtr);

/*		
		setLanguage(&modbus.packet.data[3]);
		// Display Units
		setDegCPreference(&modbus.packet.data[4]);
		setSpeakerVolume(&modbus.packet.data[5]);

		// Button/Product Assignment.  Function sets 10 values from packet data[6]-data[15]. 
		setProductButtonAssignments(&modbus.packet.data[6]);
		
		//  NOTE: Timer PAIRS are either both dedicated mode or both multi-prod mode.
		//  This comm packet was originally set up to have individual dedication for
		//  each button, so we will use the Tmr1 info for each side and ignore Tmr2.

		//  NOTE: Gateway sends us PROD NUM, but we dedicate to BTN NUM!
		//  Validation code above already assured that prod_num is in btn assign.
		
		// setLRSideTimerPair:
		// First parameter:  timer mode/product number.
		// Second parameter:  button number (that product is assigned to). 
		// The application needs a button index value (0-9) passed as the second parameter.
		// Products (0-39) are assigned to buttons (0-9).  Since the gateway sends us a product number,
		// the code must search through the product button assignment array and find the location of that 
		// product number in the product button assignment array.  
		
		setRightSideTimerPair (&modbus.packet.data[16], rightSideProdBtnPtr - &modbus.packet.data[6]); 
		//  modbus.packet.data[17] not used -- was right-side tmr2 dedicated prod num
		setLeftSideTimerPair (&modbus.packet.data[18], leftSideProdBtnPtr - &modbus.packet.data[6]); 
		//  modbus.packet.data[19] not used -- was left-side tmr2 dedicated prod num
		
		// Split/Full Vat
		setVatType(&modbus.packet.data[20]);		

		// Equipment Type (gas or electric fryer).
		setFryerType(&modbus.packet.data[21]);
		
		// Timer Update Threshold
		setTmrUpdateThreshold(&modbus.packet.data[22]);
		
		//  Send back first 2 bytes just as we received them, then add response and CRC.
		//  [0] = addr, [1] = cmd, [2] = response, [3,4] = crc
		//  NOTE:  CRC appended external to this function.
		
		modbus.packet.data[2] = 0;  // no ERROR reply
		// NOTE:  Return packet size set below.  Size the same for good or error message packet.
		
// >>> Now handled in application.
		//  Calculate the new checkvalue.
//		finish_sys1_edit_and_save(0);  // save immediately
//		finish_sys2_edit_and_save(0);  // save immediately
//		finish_sys3_edit_and_save(0);  // save immediately
*/

		//  Send back first 2 bytes just as we received them, then add response and CRC.
		//  [0] = addr, [1] = cmd, [2] = response, [3,4] = crc
		//  NOTE:  CRC appended external to this function.

		modbus.packet.data[2] = 0;  // no ERROR reply
		// NOTE:  Return packet size set below.  Size the same for good or error message packet.		

		modbus.stats.goodRepliesCount++;
	} 
	
	// Good or bad packet data is 3 bytes long.  
	packetSize = 3;
	
	// NOTE:  CRC appended external to this routine.
	
	//  Else as soon as we set "Ready to Send", the UART/interrupt routines take over
	//  and begin transmitting the reply packet.
	return (mbs_READY_TO_SEND);

}



//---------------------------------------------------------------------------------------
//  _ w i n k    
//
//  This routine displays "LONWORKS   WINK" in the display for 15 seconds as a response
//  to a request to wink.  This is merely a diagnostic tool to see if the spoken to 
//  controller is physically attached to the network properly
//---------------------------------------------------------------------------------------
static uint8_t _wink( void )
{
	setupWinkDisplay(); // Application call back function.
	
	// Build a response (no error response available)
	// The response is just a mimic of the sent packets

	modbus.packet.data[2] = 0;  // show no error
	packetSize = 3;
	return (mbs_READY_TO_SEND);
}    

//-------------------------------------------------------------------------------------------------
// finishPacket
//-------------------------------------------------------------------------------------------------

// Pass to this routine the size of the data packet not including the checksum bytes.
static void finishPacket ( uint8_t dataSize )
{
	uint16_t CRC;

	// Byte count of the entire packet (data size + CRC bytes).
	modbus.packet.dataCount = dataSize + 2; 

	//  Calculate and install CRC.
	CRC = crc16fast( &(modbus.packet.data[0]), dataSize );
	modbus.packet.data[dataSize] = LOW_BYTE(CRC); // Low byte of checksum.
	modbus.packet.data[dataSize+1] = HIGH_BYTE(CRC); // High byte of checksum.	  
}

//-------------------------------------------------------------------------------------------------
// processModbusCommand
//
// Return - state of the modbus.
//-------------------------------------------------------------------------------------------------

void processModbusCommand ( void )
{
	uint8_t mb_state;

// Debug variables, capture i commands.	
//static uint8_t command[80];
//static uint8_t i=0;
	
	//  packet.data[0] is the slave address (either my addr, or '0' for broadcast)
	//  packet.data[1] is the Modbus Command: generally a "Read" or "Write" of some kind

	//  NOTE: Broadcast packets do not get a response.  Use of Broadcast packets is 
	//  pretty rare, and should only be used for "write" commands anyway.

/* Debug	- uncomment to record commands into a buffer.
	if (i<80) 
	{
		command[i] = modbus.packet.data[1];
		i++;
	}
*/
	
	switch ( modbus.packet.data[1] )
	{
		case 3:   //  0x03 = Read Holding Registers  \  These are identical
		case 4:   //  0x04 = Read Input Registers    /  in our implementation
			//  Should never receive a "read" command as a broadcast message.
			//  Slaves should process, but never reply to, broadcast messages.
			//  (Makes no sense to receive a "read" command we don't reply to)
			if ( modbus.packet.data[0] == MODBUS_BROADCAST_ADDR )
			{
				mb_state = mbs_NO_REPLY;  //  No message to send back.
			}
			else 
			{
				mb_state = _read_multiple_regs();
			}
			break;

//    case 6:   // 0x06: Write Single Register
//    	mb_state = _write_single_reg();
//       break;

		case 16:  // 0x10: Write Multiple Registers
			mb_state = _write_multiple_regs();
			break;

		// ..........................................................................
		//  H P M :   H e n n y   P e n n y   M o d b u s
		//  These commands are used by the generic Modbus external comm interface.
		//  They are NOT part of the Logisync LonWorks Gateway implementation.


// >>> Customized packets.  cjv.
			
	case 72:  // 0x48:  Send test packet
			mb_state = _hpm_send_test_packet();
			break;
			
		// ..........................................................................

		case 81:  // 0x51:  Get Vat Runtime Data
			mb_state = _get_vat_runtime_data();
			break;
			
		case 82:  // 0x52:  Get Fryer Configuration
			mb_state = _get_fryer_configuration();
			break;
			
		case 83:  // 0x53:  Set Vat Menu Configuration
			mb_state = _set_vat_menu_configuration();
			break;
			
		case 84:  // 0x54:  Get Event Queue
			mb_state = _get_event_queue();
			break;
			
		case 85:  // 0x55:  Get Vat Menu Configuration
			mb_state = _get_vat_menu_configuration();
			break;               

		case 86:  // 0x56:  Set Fryer Configuration
			mb_state = _set_fryer_configuration();
			break;
			
		case 87:  // 0x57:  Wink
			mb_state = _wink();
			break;
			

		default:
			//  Unsupported command received.  If received as broadcast, ignore.
			//  Else send back an "Illegal Command" Error Reply packet.
			if ( modbus.packet.data[0] == MODBUS_BROADCAST_ADDR )
			{
				mb_state = mbs_NO_REPLY;  //  No message to send back.
			}
			else 
			{
				//  Our slave addr still in data[0]... 
				//  Set cmd MSB to indicate "Error"
				modbus.packet.data[1] |= 0x80;
				modbus.packet.data[2] = MB_ILLEGAL_FUNCTION;
				packetSize = 3;
				mb_state = mbs_READY_TO_SEND;

				modbus.stats.errorRepliesCount++;
			}
			break;
	}	

	// Finish CRC calculation on packet.
	if (mb_state != mbs_NO_REPLY) finishPacket(packetSize);	
	//  Set the real modbus state.  As soon as we set "Ready to Send", the UART/interrupt routines take over
	//  and begin transmitting the reply packet.
	modbus.state = mb_state;
}

// =======================  C R C 1 6 --  M o d B u s   C R C  =========================
//  The following tables and code are taken directly from the "MODBUS Over Serial Line
//  Specification and Implementation Guide V1.0", downloaded from the www.modbus.org 
//  website.  (The tables/text were copied from the actual pdf file and pasted here.)
//  Variable names and data types were then changed to match up to our coding style.
//
//  This version of the CRC calculation is much faster than the "XOR and Shift 8 times
//  for each byte" algorithm, but the tradeoff is that it uses 512 bytes of ROM just
//  for the tables below.  If this mb_ModBusIo_Code module is in banked memory,
//  then the linker file must be set up to assure that these tables are located in
//  the same bank as the code.

// #pragma memory=constseg(mb_ModBusIo_Const)  // MUST BE IN SAME BANK AS mb_ModBusIo_Code!

//  Table of CRC values for high�order byte
const unsigned char crc_hi_tbl[] = {
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81,
0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01,
0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81,
0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01,
0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81,
0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01,
0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81,
0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01,
0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81,
0x40
} ;

//  Table of CRC values for low�order byte
const char crc_lo_tbl[] = {
0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06, 0x07, 0xC7, 0x05, 0xC5, 0xC4,
0x04, 0xCC, 0x0C, 0x0D, 0xCD, 0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09,
0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9, 0x1B, 0xDB, 0xDA, 0x1A, 0x1E, 0xDE, 0xDF, 0x1F, 0xDD,
0x1D, 0x1C, 0xDC, 0x14, 0xD4, 0xD5, 0x15, 0xD7, 0x17, 0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3,
0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3, 0xF2, 0x32, 0x36, 0xF6, 0xF7,
0x37, 0xF5, 0x35, 0x34, 0xF4, 0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29, 0xEB, 0x2B, 0x2A, 0xEA, 0xEE,
0x2E, 0x2F, 0xEF, 0x2D, 0xED, 0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26,
0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21, 0x20, 0xE0, 0xA0, 0x60, 0x61, 0xA1, 0x63, 0xA3, 0xA2,
0x62, 0x66, 0xA6, 0xA7, 0x67, 0xA5, 0x65, 0x64, 0xA4, 0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F,
0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68, 0x78, 0xB8, 0xB9, 0x79, 0xBB,
0x7B, 0x7A, 0xBA, 0xBE, 0x7E, 0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71, 0x70, 0xB0, 0x50, 0x90, 0x91,
0x51, 0x93, 0x53, 0x52, 0x92, 0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C,
0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E, 0x5A, 0x9A, 0x9B, 0x5B, 0x99, 0x59, 0x58, 0x98, 0x88,
0x48, 0x49, 0x89, 0x4B, 0x8B, 0x8A, 0x4A, 0x4E, 0x8E, 0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C,
0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42, 0x43, 0x83, 0x41, 0x81, 0x80,
0x40
};
// #pragma memory=default

//  H e r e   i s   a   F a s t - b u t - B i g   V e r s i o n 
//  Pass a pointer to the start of the message, and the number of bytes to include
//  in the CRC calculation.  (Typically don't include last 2 bytes of the modbus packet,
//  since that is where the messages crc is transmitted.)
uint16_t crc16fast( uint8_t *msg_ptr, uint8_t data_len )
{
	uint8_t crc_hi = 0xFF ;     //  high byte of CRC initialized
	uint8_t crc_lo = 0xFF ;     //  low byte of CRC initialized

	uint8_t index;              //  will index into CRC lookup table

	while ( data_len-- )     // pass through message buffer
	{
		index = crc_lo ^ *msg_ptr++;  // calculate the CRC
		crc_lo = crc_hi ^ crc_hi_tbl[index];
		crc_hi = crc_lo_tbl[index];
	}
	// For Motorola style "big endian" processors
	// return ( (crc_lo << 8) + crc_hi );

	// For Atmel/Intel/Arm style "little endian" processors.  
	return ( (crc_hi << 8) + crc_lo );
}
