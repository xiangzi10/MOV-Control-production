// **************************************************************************************
//
//                              m v c M o v C o m. H
//
//  This file defines the routines and variables that provide the MOV Comm network
//  communications capabilities.  This feature provides communications capabilities
//  between the front-panel controls in an MOV fryer.
// **************************************************************************************

#ifndef FILE_mvcMovCom_H
#define FILE_mvcMovCom_H



//  M o v C o m    --    B i t - b a n g e d   C o m m u n i c a t i o n s
//  This module implements the control-to-control, bit-banged communications
//  system for the MOV open fryers.  On an LOV fryer, all controls communicate
//  with the central AIF board, which oversees all filtering activity and assures
//  that only one control at a time can ask "Filter Now?", and only one control
//  at a time can make use of the shared filtering resources (drain pan, filter
//  pump, etc.)
//
//  Since the HC11 has only one, physical UART for communications, and since that
//  UART must be reserved for communications with the LonWorks gateway, we had to
//  come up with another scheme to let the controls communicate with each other
//  to coordinate filtering activities.  We decided to take the existing, opto-coupled
//  data in and data out lines that normally communicate with the AIF board, and use
//  them for communication with other controls.  All the controls in the fryer will
//  be linked in a ring fashion, where the data out of the first control goes to
//  the data in of the second control, and the data out of the second control goes
//  to the data in of the third control.  The data out of the last control goes to
//  the data in of the first control.
//
//  A single packet will be circulated from one control to the next in a ring fashion.
//  As each control receives the packet, it updates its own status fields within that
//  packet then sends the packet on to the next control.  At any time there should only
//  be a single packet in the entire network.  In fact, the reliability of the entire
//  network is dependent on this fact: there must be only a single packet so that there
//  is no possibility of two different controls each having a packet at the same time,
//  seeing the filter system idle in that packet, and then both seizing control of
//  the filter system at the same time.
//
//
//  The basic data flow / communication flow is as follows:
//
//      [Control #1]  ====>  [Control #2]         [Control #3]         [Control #4]
//
//
//      [Control #1]         [Control #2]  ====>  [Control #3]         [Control #4]
//
//
//      [Control #1]         [Control #2]         [Control #3]  ====>  [Control #4]
//      
//
//  ===>[Control #1]         [Control #2]         [Control #3]         [Control #4]===>
//
//
//      [Control #1]  ====>  [Control #2]         [Control #3]         [Control #4]
//
//
//      [Control #1]         [Control #2]  ====>  [Control #3]         [Control #4]
//
//
//      [Control #1]         [Control #2]         [Control #3]  ====>  [Control #4]
//
//
//  ===>[Control #1]         [Control #2]         [Control #3]         [Control #4]===>
//
//
//
//  In a two-well fryer, the output of control #2 is connected to the input of control #1.
//  In a three-well fryer, the output of control #3 is connected to the input of control #1.
//  In a four-well fryer, the output of control #4 is connected to the input of control #1.
//  ( >>> UNDECIDED: WILL A SINGLE WELL FRYER CONNECT DIRECTLY BACK TO ITSELF?) 
//
//
//  DATA TRANSMISSION
//  The MOV fryer controls already have a 300 Hz interrupt structure for updating inputs
//  and outputs, so the bit-banged, asynchronous communications scheme will be based
//  on 300 Hz timing.  Since each control runs on its own oscillator, and control
//  execution is not synchronized in any way, we will drive each bit on the comm line
//  for 3 interrupt periods -- i.e. 3/300ths of a second.  This gives us enough margin
//  to accommodate slight jitter in output updates and input sampling, etc., since the
//  bits are being driven and sampled by software routines inside an interrupt.
//
//  The byte transmission sequence resembles normal, asynchronous communication, as with
//  standard RS-485 or RS-232 protocols.  A logic 1 is transmitted by keeping the
//  driver output OFF -- no current.  A logic 0 is transmitted by turning the driver
//  output ON -- lighting the receive LED and the receive opto on the receiver's 
//  I/O Board.  In the receive circuits, the shift register "Data In" pin is normally 
//  pulled high and is read in as a logic 1.  Sending current into the receiver opto
//  turns it on (conducting mode) and drives the Data In shift register input pin to
//  ground, which is read as a logic 0.
//
//  Each byte transmitted has a Start Bit, 8 data bits (LSB first), and a Stop Bit.
//  Each of these bits is 3/300ths of a second long.  The Start Bit is always 0, and
//  the Stop Bit is always 1.  Data bits are transmitted LSB first, in keeping with
//  the way that normal serial UART data is transmitted (RS-232, RS-485, etc.).
//  The communication rate is 100 BAUD, resulting in transmission of 10 bytes per
//  second.
//
//  Since each character consists of three interrupt periods, we break each bit into
//  "a", "b", and "c" pieces.  Our goal is to sample the incoming bit during the "b"
//  middle part of each bit.
//
//  The receiving code will monitor the incoming data line every 1/300th of a second.
//  When it sees the line change from Idle to logic 0, it interprets this as the "a"
//  part of the Start Bit of a new character.  During the next interrupt, the receiver
//  code will again sample the incoming data line and will confirm the line is still
//  0 -- verifying the Start Bit.  (If the line is not 0, the character reception is
//  abandoned with a framing error.)  Assuming the Start Bit is correctly verified,
//  the receiver code samples the input data during the "b" middle interrupt of each
//  of the next 8 incoming bits.  Finally, the receiver code samples the input during
//  the "b" period of the Stop Bit.  If a 1 is observed the character is received and
//  passed upstream to the higher level code.  If a 0 is observed for the Stop Bit
//  the character is received but a framing error is signaled.  >>> <<< ??? NOT SURE ABOUT THIS
//
//  If the Stop Bit is verified, the receiver code immediately returns to the 
//  "wait for Start Bit" state after the "b" period of the Stop Bit.  The receiver
//  does NOT wait for the "c" period.  If the sender is just a little faster than
//  the receiver, it might be starting to transmit the next Start Bit before the
//  entire Stop Bit period elapses.  The sender will always transmit a full
//  3/300ths long Stop Bit, but by demanding only 2/3rds of a Stop Bit on the
//  receiving side, we improve the synchronization of each received character.
//
//
//  PACKET TRANSMISSION
//  The end of a packet is always marked by at least two byte-periods of idle time.
//  Any control needing to resynchronize to the start of a new message should
//  discard received data until 20 consecutive bit periods of logic 1 data are
//  received.  The first low-going transition observed after that idle time should
//  be interpreted as the start bit of the first byte of a new packet.
//
//  Since the sender should have all bytes of the entire packet ready to go before
//  it begins transmission, there shouldn't be any "gaps" between characters within
//  the packet transmission itself.  However, the receiver code will always resync
//  to the Start Bit of each character, so the receiver will be able to tolerate
//  up to 10 extra bit periods of Idle time in between characters.  If the sender
//  allowed 11 bit periods of Idle time, and that happened to follow transmission
//  of a legitimate 0xFF character, the result would be 20 consecutive bit periods
//  of logic 1 data, which would be misinterpreted as the inter-packet transmission
//  gap -- ie the end of the packet.  (The 0xFF byte results in nine consecutive
//  1 bits: the 1111 1111 data bits, followed by another 1 for the Stop Bit.)
//
//  In reality, however, there probably won't be any bit-periods of Idle time 
//  in between characters within the packet because the entire packet will be
//  ready to go by the time transmission begins, and will then be transmitted one 
//  bit after another until its done.  Likewise, since this is a single-packet
//  ring protocol, the gap between messages will likely be *seconds* in duration
//  rather than just a couple of bytes.  When control[i] receives a message from
//  control[i-1], it modifies the message and sends it on to control[i+i], which
//  in turn modifies the message and sends it on to control[i+2], etc.  If we
//  have a 10-byte packet, it takes 1 second to transmit that packet.  If we
//  have 3 controls total in the fryer, then any given control will be receiving
//  a message for 1 out of every 3 seconds -- i.e. a 2-second gap between 
//  messages.
//
//
//  PACKET CONTENTS
//  The purpose of this MOV communications link is to coordinate use of shared 
//  resources in the fryer so that only one vat at a time will ask to filter 
//  ("Filter Now?") and only one vat at a time will actually perform a filter
//  (including Express Filter, Daily Filter, Dispose, Drain to Pan, etc.).
//
//  This need will be met by implementing a communication system where at any
//  moment in time only a single packet exists in the entire system.  This packet
//  discloses the status of each vat -- specifically disclosing the Filtering
//  status of each vat.  This single packet is passed from one control to the next,
//  in order, all the way around the ring, over and over.
//
//  When Control[i] receives the packet, if it wants to filter and no other
//  vats are filtering, then Control[i] simply updates its status byte in the
//  packet to indicate it is now filtering.  Each time the packet comes around,
//  if Control[i] is still filtering it keeps its status byte set to indicate
//  so.  Any other control that wants to filter can see that Control[i] is already
//  filtering, so they know that they cannot filter (or even ask to filter).
//  Eventually Control[i] will be done filtering, and the next time the packet 
//  comes around Control[i] will update its status byte to indicate it is now
//  no longer filtering.  At that point, the next control in the ring that wants
//  to filter will be able to seize control of the filter system and filter.
//
//  NOTE: For this discussion, wanting to ask the "Filter Now? Yes No" question
//  gets lumped in with actually filtering.  Asking "Filter Now?", doing an
//  Express Filter, a Daily Filter, Dispose, Drain to Pan, Fill from Pan, Fill
//  from Bulk, etc., are all considered "filtering" and must be performed by only
//  one control at a time.
//
//
//  SERVICING "NEED TO FILTER" REQUESTS
//  When a vat needs to filter, it waits until it receives a packet that indicates
//  no other vats are filtering, then it seizes control of the filter system by
//  setting its own status to one of the filtering modes.  If Control[i] is done
//  filtering and changes its status to "not filtering", Control[i+1] will be the
//  first control to see that packet and see that no other vats are filtering.
//  If Control[i+1] needs to filter, then it will be the next one to filter.
//  If Control[i+1] does not need to filter, it passes the packet on to [i+2],
//  which is the next control to have the opportunity to seize control of the
//  filter system.
//
//  It can clearly be seen that controls always get the opportunity to take 
//  control of the filter system in the same order they are connected on the 
//  communications ring.  Filter requests are consequently activated in connection 
//  order, left to right, rather than in the order the filter counts were exhausted.
//
//  However, this single-packet ring network likewise assures that all controls
//  have the opportunity to take control of the filter system -- none can be
//  "starved" from the resource by repeated requests from other vats.  To assure
//  this, however, a split vat control must make sure to never "release" the
//  filter access from one of its vats and grant it to the other vat in the same
//  message.  If it did this, it would be very, very remotely possible for one
//  control to always have control of the filter system -- first one vat, then
//  the other, then the first one again, etc. -- and never make the system 
//  available to any other vat.  (I seriously doubt this could happen in the
//  real world, however, unless the time it takes to exhaust the filter counts
//  was less than the time it takes to filter...)
//
//
//  PACKET LAYOUT -- MASTER CONTROL PACKET
//  The main purpose of this communication system is to coordinate filtering
//  activities.  Each control has an assigned status byte, in which it reports
//  the status of each vat it controls.  Since each control supports one or two
//  fryer vats, we have 4 bits for each vat.  This should be enough for the
//  immediate need of coordinating filtering activities so that we never have
//  two vats filtering or asking to filter at the same time.
//
//  The Master Control Packet will consist of the following fields:
//
//  [PacketType] [Length] [FromAndID]     <== ALL PACKETS HAVE THESE
//  [C1Status] [C2Status] [C3Status] [C4Status] [XStatus] [GlobalStatus] 
//  [AuxDataCode]  Optional: AuxDataOriginator, AuxData[0]..AuxData[i]
//  [CheckSum]                            <== LAST BYTE OF ALL PACKETS
//
//  PacketType:  
//       Top half of this byte hard coded to signature value hex "A" (1010xxxx).
//       Up to 15 different packet types to be specified in the low 4 bits.
//       Initially there will be only one packet type, but we want to make sure
//       we allow a means of expanding the MovCom protocol in the future.
//
//  Length:
//       This is the overall length of the packet, in bytes, including *all*
//       the bytes that make up the packet (PacketType, Length, ... CheckSum)
//
//  FromAndID:
//       The top four bits of this byte identify the address of the control that 
//       created the master packet.
//
//       The bottom four bits identify the address of the control that sent
//       this message: 1, 2, 3, or 4 for the controls on a 4-well fryer.
//       In this initial packet type we are reserving space for some additional
//       device to also join the communications ring.  The "Cx" device will
//       use 5 for an address.  This could be a fifth control -- though we
//       don't expect to build a five-vat fryer -- or it could be some other
//       device that serves some function like an AIF board, bulk supply
//       system, etc.
//       A control that does not have a proper device number reports 0 here.
//       
//  C1Status, C2Status, etc:
//       Each control has a status byte that it updates each time it receives
//       and forwards the packet.  The status byte is split into two halves:
//       the top four bits for the left vat, and the bottom four bits for the 
//       right vat.  Full vat fryers use only the right vat (low four bits)
//       and should always report 0's in the top four bits.
//
//       Bits = 0xxx 1xxx ==> Full Vat fryer   (left vat doesn't exist)
//       Bits = 1xxx 1xxx ==> Split Vat fryer  (both vats exist)
//
//       Entire status = 0000 0000 ==> Control Status Unknown!
//           Control doesn't exist, or isn't communicating, or hasn't had 
//           a chance to insert its status into the message yet (just after
//           power up).  Otherwise, at least the right vat should exist.
//
//       Vat Status Bits:
//
//           0xxx  Vat doesn't exist
//           1xxx  Vat DOES exist
//
//           x0xx  Vat not using filter system
//           x1xx  Vat IS using filter system (incl asking "Filter Now?")
//
//  XStatus:    
//       We are reserving room in the protocol for some other device to be part
//       of the communication ring, but at this point we have no idea what that
//       device might be.  However, we will specify right now that the top bit
//       of the CxStatus byte indicates that this extra device is doing something
//       that amounts to a "filter operation" and requires the same exclusivity
//       that the MSB of the normal vat status bits imply.
//
//       0xxx xxxx   --  Extra device does not exist or is not connected
//       1xxx xxxx   --  Extra device DOES exist and is connected
//
//       x0xx xxxx   --  Extra device is not doing anything filter related
//       x1xx xxxx   --  Extra device *IS* doing something filter related
//
//  GlobalStatus:
//       This variable holds information that might be jointly owned by multiple
//       devices in the communication ring.  For example, one bit indicates the
//       "Oil In Pan" status:  any vat can set that bit when they have drained
//       oil into the pan, and any vat can clear that bit if they have just pumped
//       the oil out of the pan (i.e. back into their vat, or bulk dispose, etc.).
//
//       There could be bits here that are set or cleared only by one specific
//       device but are made publicly available to all devices.  For example,
//       if only control #1 was able to monitor whether or not the drain pan
//       was in place, it could publish the drain pan status in this byte.
//
//  AuxDataCode:
//       This is a "future use" mechanism designed to allow additional data to
//       be sent in each packet.  For example, we could have a provision where
//       the #1 control periodically sends out its time-of-day and date values
//       so that the other controls can automatically synch their clocks to the
//       #1 control.  The #1 control would do this using these extra bytes when
//       needed, assuming no other control was already using them.
//
//       0 ==> No additional data follows
//       1 ==> Data of type 1 follows
//       2 ==> Data of type 2 follows
//       etc.
//
//  (Optional) AuxDataOriginator, AuxData[0]..AuxData[i]
//       If some device is including extra data in the packet, it sets the 
//       AuxDataType above to indicate what kind of data is being sent, it sets
//       the AuxDataOriginator to its own device number, and then includes the 
//       actual aux data bytes.  The number of extra bytes can be calculated by
//       examining the total packet Length field and subtracting XX (the number
//       of bytes defined in this packet outside of these bytes).
//  
//  CheckSum:
//       Single-byte checksum, probably a short version of a Fletcher's checksum
//       type of calculation.  Always the last byte in the packet.
//
//
//  POWER UP INITIALIZATION OF THE PACKET AND NETWORK
//  In normal operation, Control #1 will always create the initial packet and start
//  the communications ring.  In the event the #1 control is not functioning, and 
//  after a reasonably long time-out delay without receiving a packet, the #2 control
//  would initiate the packet, etc.
//
//  At power up, Control #1 should wait some reasonable time to assure that the other
//  controls have come out of reset and are prepared to communicate, then it should
//  create a brand new packet with its status in the C1Status byte and 0's (unknown)
//  for the status bytes of the other controls.  If the "global" status info (oil in 
//  pan, etc.) has been retained in memory from the previous time the network was
//  running, the #1 control can initialize the packet with that info.  The newly
//  created packet is then transmitted to Control #2.
//
//  Control #2 should then fill in its status and pass the message on to Control #3.
//  Control #3 fills in its status and sends the packet along, etc.  By the time the
//  packet circulates around the ring and returns to Control #1, the status of all
//  existing controls should be filled in.  Controls which still have "0" in their
//  status bytes do not exist.  For example, in a three-well fryer the Control #4
//  status byte will start out at 0 and will remain at 0, because as the message
//  circulates through the ring there is no Control #4 on the network to update it.
//
// 
//  BAD CHECKSUM, BAD MESSAGE -- PACKET RECOVERY
//  If a control[i] receives a message from control[i-1] and the message has a
//  bad checksum or has an improper number of bytes, etc., control[i] should take
//  the saved copy of the last "good" message it has (basically, the previous message
//  it sent out), update its own status, and forward the message on.  That way,
//  if some vat was known to be filtering previously, the message will be routed
//  around still asserting that same claim on who controls the filter system. 
//  However, the info in this message *could* be wrong because the filter user
//  could have just changed in the last go around of the packet.
//
//  As each control receives and processes a packet, it should always de-assert its
//  claim on the filter system if it is no longer using it.  By the time the packet 
//  makes it all the way around the ring again, the status fields should all be
//  fixed.  There is a remote chance of two different controls both claiming control
//  of the filter system in this case, but I think that chance is somewhat remote.
//
//  Note: If the dual data inputs scheme described below in "FAULT TOLERANCE -
//  TWO DATA INPUTS" is used, then in the case of control[i] receiving a bad
//  message from control[i+1], control[i] should use the message received from
//  control[i-2] as the basis for packet recovery, assuming that message had
//  a good checksum.
//
//  
//  FAULT TOLERANCE
//  The communications system must be designed so that the system retains some
//  basic functionality even if one or more of the controls is not functioning.
//  Excluding power up situations, if no message is received from the control[i-1]
//  control for a specified time, the control[i] control times out and transmits
//  a message to control[i+1], under the assumption that control[i-1] is no longer
//  functional or that the communication link between [i-1] and [i] is broken or
//  has been disconnected.  In this case there is a break in the ring.  Control[i]
//  will NOT be able to know what any other controls are doing.  Other controls
//  downstream from [i] will know what [i] is doing, but messages and status
//  updates will not circulate to all controls as needed.
//
//  For example, assume the #2 control fails in 4-well fryer.  Control #3 will
//  not know what any other controls are doing, but Control #3 will transmit
//  to Control #4 after some timeout delay.  Control #4 will not know what
//  Control #1 and #2 are doing, but will know what Control #3 is doing.  Control #1
//  will not know what Control #2 is doing, but will know what Control #3 and
//  Control #4 are doing.
//
//  When a control times out on receiving a message, and decides to proceed with
//  transmitting a new message to its neighbor, it must specifically zero out the
//  entire status byte of all status bytes other than its own.  This will make it
//  clear to controls downstream that the message does NOT contain any legitimate
//  status information from those controls.
//  
//  Continuing the example above, if Control #2 (C2) is bad, then after an
//  appropriate delay the C3 control creates a new message and zeroes out all
//  the status bytes other than its own.  When it sends the message to C4,
//  C4 will see the status of C3 but will be able to tell (from the 0 values)
//  that no information is available for C1 or C2.  Note that C1 is functioning,
//  but the status info it sent to C2 has never made its way to C3, so C3 is
//  blind to what C1 is doing.
//
//  When C3 passes its message on to C1, Then C1 will know what C3 and C4 are
//  doing, but will be aware that no info is available for C2.
//
//
//  FAULT TOLERANCE -- TWO DATA INPUTS
//  We actually have two "Data In" inputs on each control's I/O board, and one
//  "Data Out" output.  We know we want the Data Out from Control[i-1] to go to
//  the Data In input of Control[i].  However, we could also connect that same
//  Control[i-1] Data Out signal to the Data In input of Control[i+1] (in parallel).
//  If Control[i] fails, or fails to properly communicate, Control[i+1] is receiving
//  a copy of the message sent from Control[i-1] to Control[i].  If Control[i] does
//  not forward the message on to [i+1] after a reasonable time, then Control[i+1]
//  could take the  message transmitted by Control[i-1] to Control[i], update the
//  status fields as needed (and marking status[i] as not communicating), and forward
//  that message to the next control in the ring.
//
//  This design would allow continued operation with failed or non-communicating
//  controls as long as we didn't have two consecutive failures -- i.e. the simultaneous
//  failure of two controls that are adjacent in the communications ring.
//
//  An improvement on this design would be to have the two outbound communication
//  links go in opposite directions.  This would implement a clockwise ring and a
//  counterclockwise ring, and at any time there would be two packets being passed
//  around -- one in each direction.  If there was a single break in the ring,
//  all the controls would eventually know where the break was, and the remaining
//  controls would be aware of each other's status.  However, this would get very
//  complicated, and for a four-node fryer control network is probably not worth
//  the development time to figure out.
//
//
//
//  NORMAL CONTROLLER FILTER PERMISSION SCHEME
//  Each control follows the following basic flow:
//
//  Filtering Routines:
//  -------------------
//  if ( I want to filter )
//    vat.WantToFilter = TRUE;
//  else
//    vat.WantToFilter = FALSE;
//
//  if ( (vat.WantToFilter == TRUE) and (vat.OkToFilter == TRUE) )
//    ActivateFilterActivity(vat);
//
//
//  MovCom Routines:
//  ----------------
//  RcvPacket();
//
//  if ( left_vat.filtering )
//     update Packet.MyStatus.TopBits = filtering;   //  Already had permission
//  else
//     update Packet.MyStatus.TopBits = Off, Melt, Cook, etc.
//
//  if ( right_vat.filtering )
//     update Packet.MyStatus.BottomBits = filtering;   //  Already had permission
//  else
//     update Packet.MyStatus.BottomBits = Off, Melt, Cook, etc.
//  
//  < Check All C1Status, C2Status, ... and MSB of CxStatus >
//  < If any vat (including us) already filtering, we're done>
//  < Else nobody filtering: if either of my vats wants to filter, change vat status to filtering>
//
//  SendPacket();
//
//  //  Update my Permissions
//  < Examine Packet.MyStatus.TopBits >
//  if ( MSB = 1 ) 
//     LeftVat.OkToFilter = TRUE;
//  else  
//     LeftVat.OkToFilter = FALSE;
//
//  < Examine Packet.MyStatus.BottomBits >
//  if ( MSB = 1 ) 
//     RightVat.OkToFilter = TRUE;
//  else  
//     RighVat.OkToFilter = FALSE;
//
//






//#pragma  memory=dataseg(mvcMovCom_Ram)
                             
#define  mvc_MAX_PACKET_SIZE  20

typedef struct
{
  uint8_t   NumBytes;
  uint8_t   Data[mvc_MAX_PACKET_SIZE];

} mvcPacket_t;


//  Receiving: if we see RXD line idle for 10 bit periods ==> end of packet
#define mvc_END_OF_PACKET_GAP_BITS 10

//  Transmitting: after end of packet, hold TXD idle for at least 20 bit periods
//  before we will be allowed to transmit another packet.
#define mvc_XMIT_PACKET_GAP_BITS 20


//  P a c k e t   T y p e ,   L e n g t h ,   F r o m
//  *ALL* packets specify a "type" in byte[0], "length" in byte[1], "from" in byte[2].

#define mvc_PTYPE             0       //  Data[0]
#define mvc_PLENGTH           1       //  Data[1]
#define mvc_PFROM             2       //  Data[2]
#define mvc_CONTENT           3       //  Data[3] = start of packet content


//  C i r c u l a t i n g   " M a s t e r "   P a c k e t 
//  This is our most up-to-date copy of the master control packet that should be
//  circulating around the ring.  If we get a packet from our neighbor to the
//  left, we update our info and then pass the Master packet on to the right.
//  If we don't get a packet from the left, then after some timeout period we
//  Update (or create) a new Master packet and send it on.
//
//  A received packet is copied here ONLY after we have validated the checksum
//  and performed any other validity checks we might have available.  If an MCP
//  packet with a bad checksum is received, we still have a copy of the previous
//  MCP packet (i.e. the last "good" mcp packet).
//
extern mvcPacket_t  mvcMasterControlPacket	__attribute__((section(".battBup_noinit")));

#define  mcp_MASTER_CONTROL_PACKET_TYPE 0xA1  //  Signature "1010" in top half, Type = '0001'

//  PType, PLength, PFrom, C1, C2, C3, C4, X, Global, Purge, AuxDataCode, Chksum


//  Master Control Packet Content:
enum eMASTER_CONTROL_PACKET_CONTENT
{
  mcp_CTRL1_STATUS = mvc_CONTENT,   	//    3  	We have five "Status" bytes: four fryer controls
  mcp_CTRL2_STATUS,                 	//    4  	plus a fifth "future" device (bulk oil control?).
  mcp_CTRL3_STATUS,                 	//    5		If any fryer control has an invalid control posn id,
  mcp_CTRL4_STATUS,                 	//    6		it is assigned the fifth Status slot, so a fryer
  mcp_X_STATUS,                     	//    7		with one invalid ctrl posn still works normally.

  mcp_GLOBAL_STATUS,                	//    8		Could hold global status info (future use).
  
  mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE, // 	9		Manages purge valve prompting (no longer used).
  
  mcp_AUXDATA_CODE,                 	//    10		0 ==> no aux data included
  mcp_AUXDATA_ORIGINATOR,              //		11    This byte present only if AuxData Code != 0.
  													//          [Aux data bytes would be inserted here.]

  mcp_NORMAL_PACKET_LENGTH					//  Length of a Master Ctrl Packet if no AuxData included.
};


// We have five status bytes in the packet: CTRL1_STATUS .. CTRL4_STATUS, plus X_STATUS.
// We treat these as an array of 5 status bytes, for control position = 1 to position = 5.
#define MVC_FIRST_CTRL_POSN (1)
#define MVC_LAST_CTRL_POSN (5)

// Bits within the Status bytes.
#define MVC_STATUS_LVAT_EXISTS	(0X80)
#define MVC_STATUS_LVAT_HAS_CTRL	(0X40)
#define MVC_STATUS_RVAT_EXISTS	(0X08)
#define MVC_STATUS_RVAT_HAS_CTRL	(0X04)


//  F i l t e r   U s e r 
//  0 ==> Nobody using filter system. 
//  1 ==> Ctrl #1 Left Vat.  2 ==> Ctrl #1 Right vat.
//  3 ==> Ctrl #2 Left Vat.  4 ==> Ctrl #2 Right vat.
//  5 ==> Ctrl #3 Left Vat.  6 ==> Ctrl #3 Right vat.
//  7 ==> Ctrl #4 Left Vat.  8 ==> Ctrl #4 Right vat.
//  9 ==> Extra Device
extern uint8_t  mvcFilterUserVatId;


//  H i g h   L e v e l   A c c e s s   t o   P a c k e t   S e n d / R c v
//  These are the variables that interface with the higher level code.  

//  Receiving packets: the high level code should monitor this "Packet Received" flag,
//  and when the flag goes TRUE the high level code should copy the mvcRcvdPacket into
//  its own packet variable and clear the flag.

extern uint8_t      mvcPacketRcvdFlag	__attribute__((section(".battBup_noinit")));   //  TRUE ==> newly received packet available in mvcRcvd

extern mvcPacket_t  mvcRcvdPacket	   __attribute__((section(".battBup_noinit")));	    //  Copy of the packet just received.


//  Sending packets: the high level code should copy its packet into the "Send"
//  packet variable and set the Queued flag TRUE (copy packet first, then set flag).
//  The packet-send state machine will monitor the Queued flag and will copy the
//  "send" packet into the outgoing packet, clear the Queued flag, and begin sending
//  the packet.
//
//  If the high level code wants to cancel a queued packet, it can simply clear the 
//  "Queued" flag -- no need to clear the Send Packet itself.  To replace a queued
//  packet with another, the high level code should immediately clear the queued flag,
//  then copy the new packet into the "send" packet, then set the queued flag again.

extern uint8_t      mvcPacketQueuedFlag	__attribute__((section(".battBup_noinit")));   //  TRUE ==> packet in "send packet" waiting for xmit

extern mvcPacket_t  mvcQueuedPacket			__attribute__((section(".battBup_noinit")));    //  Copy of the packet queued to be sent


//  L o w   L e v e l   V a r i a b l e s ,   B u f f e r s
//  These are the low-level transmit and receive packets and state machines

//  Packet Statistics
extern uint16_t   mvcPacketOverrunCnt;			//__attribute__((section(".battBup_noinit")));   //  New packet rcvd before prev packet retrieved
extern uint16_t   mvcPacketBadSigOrLengthCnt;//__attribute__((section(".battBup_noinit")));   //  data[0] not 1010xxxx, or length < 4, or length mismatch
extern uint16_t   mvcPacketTooBigCnt;			//__attribute__((section(".battBup_noinit")));   //  packet longer than we have room to store
extern uint16_t   mvcPacketBadChksumCnt;		//__attribute__((section(".battBup_noinit")));   //  bad checksum
extern uint16_t   mvcPacketGoodCnt;				//__attribute__((section(".battBup_noinit")));   //  looked good -- passed on to higher level


//  These are the working buffers that we receive directly into or transmit from

extern mvcPacket_t  mvcIncomingPacket	__attribute__((section(".battBup_noinit")));

extern uint8_t      mvcIncomingPacketStatus	__attribute__((section(".battBup_noinit")));
#define ips_INIT        0
#define ips_WAIT_GAP    1     //  Startup: Need to wait for gap between packets (packet synch)
#define ips_IDLE_READY  2     //  Packet gap complete. Rcv packet buffer is empty and idle.
#define ips_RECEIVING   3     //  Currently receiving a packet

extern uint8_t    mvcIncomingPacketByteCnt	__attribute__((section(".battBup_noinit")));




extern mvcPacket_t  mvcOutgoingPacket        __attribute__((section(".battBup_noinit")));

extern uint8_t      mvcOutgoingPacketStatus	__attribute__((section(".battBup_noinit")));
#define ops_INIT        0
#define ops_SENDING_GAP 1     //  Need to force idle gap between packets (packet synch)
#define ops_IDLE_READY  2     //  Packet gap complete -- ready for a packet to send
#define ops_SENDING     3     //  Packet is currently being transmitted

extern uint8_t      mvcOutgoingBytesSent		__attribute__((section(".battBup_noinit")));

// Timers for tracking length of time since a control received a packet.
extern uint16_t	mvcReceivedPacketClk16Hz;			// Rcvd a packet for processing.
extern uint16_t	mvcReceivedValidPacketClk16Hz;	// Processed a valid packet.
extern uint16_t	mvcPacketRestartClk16Hz;			// No valid packet for a while, need to regenerate one.
extern uint16_t	mvcRingTravelTime16ths;				// Snapshot of packet-to-packet time.


// LOST PACKET TIMEOUT
// We stagger the timeouts so all controls don't generate a new packet at the same time.
#define MVC_LOST_PACKET_SECONDS 				10 	// Control #1 times out in 10 seconds.
#define MVC_LOST_PACKET_STAGGER_SECONDS  	3		// Control #2 in 13, #3 in 16, #4 in 19.

extern uint8_t      mvcCommFailed					__attribute__((section(".battBup_noinit")));
extern uint8_t      mvcCommFailedCnt				__attribute__((section(".battBup_noinit")));


// INFO FLAGS
// These variables are for info displays.  They are set by the low-level MOV Com functions,
// and can be cleared by user-io functions once they have been displayed.
extern uint8_t		mvcPacketSentInfoFlag;		// True when packet is sent.  Info display resets to False.
extern uint8_t		mvcPacketRcvdInfoFlag;		// True when packet is rcvd.  Info display resets to False.

extern uint8_t		mvcPacketProcessedInfoFlag;
#define MVC_INFO_GOOD_PACKET_PROCESSED 	1
#define MVC_INFO_BAD_PACKET_PROCESSED 		2



//---------------------------------------------------------------------------------------
// mvcResetMovComStats()
//
// Resets the stats (packet counts, etc.) for the MOV board-to-board ring communications.
//
//---------------------------------------------------------------------------------------
void mvcResetMovComStats( void );


//---------------------------------------------------------------------------------------
//  m v c P w r U p I n i t 0 M o v C o m   (call before timer interrupts enabled)
//
//  This function performs pwr-up initialization of the Mov Com communications system.
//  
//---------------------------------------------------------------------------------------

void mvcPwrUpInit0MovCom( void );


//---------------------------------------------------------------------------------------
//  m v c R u n M o v C o m S t a t e M a c h i n e 3 0 0 H z _ i s r
//
//  This routine handles the MOV Communications packet transmission and reception.
//  The communications functions are full duplex, so we can be transmitting a packet
//  at the same time we are receiving a packet.*
//  
//  When a packet is received and passes basic validation tests, it is copied into a
//  dedicated receive buffer and a flag is set to indicate to a higher level routine
//  that a new packet is available for processing.  Since the packet is copied to
//  a dedicated buffer, the actual packet reception buffer is freed up to immediately
//  begin receiving another packet.
//
//  When the higher level code has a packet to send, it calls the "mvcSendPacket()"
//  routine, which copies the packet data from the specified pointer to a dedicated
//  transmit buffer then begins transmission of that packet.
//
//  *NOTE: In the MOV communications scheme, we normally have only one packet total
//  in the entire network, so the same control would never be sending and receiving
//  at the same time.  However, this is managed by higher level code.  These low-level
//  routines are capable of sending and receiving at the same time.
//
//  This packet send/receive state machine routine is called at 300 Hz by an interrupt
//  service routine.  It would be reasonable to call it just after calling the 300 Hz
//  "bit banged uart" routine, but it is not absolutely necessary.  The bit bang uart
//  routine can receive a new character about every 1/10th of a second (every 30th 
//  300 Hz isr), so this routine could be called at a slower rate as long as it can
//  keep up with the rate new characters are received.
//---------------------------------------------------------------------------------------

void mvcRunMovComStateMachine300Hz_isr( void );



//---------------------------------------------------------------------------------------
//  m v c R u n M o v C o m S y s t e m
//
//  This is the higher level component of the Mov Com communications system.
//  This code is responsible for validating and analyzing received packet, updating
//  this control's info in the received packet, and forwarding the packet on to the
//  next control in the ring.
//
//---------------------------------------------------------------------------------------

void mvcRunMovComSystem( void );




#endif
/*  end of file  */


