// **************************************************************************************
//
//                              m v c M o v C o m. C
//
//  This file defines the routines and variables that provide the MOV Comm network
//  communications capabilities.  This feature provides communications capabilities
//  between the front-panel controls in an MOV fryer.
// **************************************************************************************

#include "MyDefs.H"

#include "ActivityLog.h"
#include "bbBitBangUart.H"
#include "Display.H"
#include "Filter.H"
#include "FryrMode.H"
#include "KeyInp.H"
#include "Misc.H"
#include "mvcMovCom.H"
#include "om_OilMgmt.H"
#include "OutpCtrl.H"
#include "Put.H"
#include "SpkrCtrl.H"
#include "SysParms.H"


// Variables:

mvcPacket_t mvcMasterControlPacket __attribute__((section(".battBup_noinit")));

uint8_t mvcFilterUserVatId;

uint8_t mvcPacketRcvdFlag __attribute__((section(".battBup_noinit")));

mvcPacket_t mvcRcvdPacket __attribute__((section(".battBup_noinit")));

uint8_t mvcPacketQueuedFlag __attribute__((section(".battBup_noinit")));

mvcPacket_t mvcQueuedPacket __attribute__((section(".battBup_noinit")));

//  Packet Statistics
uint16_t mvcPacketOverrunCnt;        //  New packet rcvd before prev packet retrieved
uint16_t mvcPacketBadSigOrLengthCnt; //  data[0] not 1010xxxx, or length < 4, or length mismatch
uint16_t mvcPacketTooBigCnt;         //  packet longer than we have room to store
uint16_t mvcPacketGoodCnt;           //  looked good -- passed on to higher level
uint16_t mvcPacketBadChksumCnt;      //  bad checksum

mvcPacket_t mvcIncomingPacket __attribute__((section(".battBup_noinit")));

uint8_t mvcIncomingPacketStatus	__attribute__((section(".battBup_noinit")));
uint8_t mvcIncomingPacketByteCnt __attribute__((section(".battBup_noinit")));

mvcPacket_t mvcOutgoingPacket __attribute__((section(".battBup_noinit")));

uint8_t mvcOutgoingPacketStatus __attribute__((section(".battBup_noinit")));
uint8_t mvcOutgoingBytesSent __attribute__((section(".battBup_noinit")));

// Timers for tracking length of time since a control received a packet.
uint16_t mvcReceivedPacketClk16Hz;		// Rcvd a packet for processing.
uint16_t mvcReceivedValidPacketClk16Hz;	// Processed a valid packet.
uint16_t mvcPacketRestartClk16Hz;		// No valid packet for a while, need to regenerate one.
uint16_t mvcRingTravelTime16ths;		// Snapshot of packet-to-packet time.

uint8_t mvcCommFailed __attribute__((section(".battBup_noinit")));
uint8_t mvcCommFailedCnt __attribute__((section(".battBup_noinit")));

uint8_t	mvcPacketSentInfoFlag;		// True when packet is sent.  Info display resets to False.
uint8_t	mvcPacketRcvdInfoFlag;		// True when packet is rcvd.  Info display resets to False.
uint8_t	mvcPacketProcessedInfoFlag;

// Without special handling, when we change our control position from X to Y, the last status value
// we put into the packet for position X will live on until the next hard power down of the fryer.
// For example, if we were set for Posn = 5, and we were sending out info that there is a split
// vat fryer in Posn 5, then we run setup mode and change to Posn = 2, the info in Posn 5 would
// continue to circulate forever (until a power down).
//
// This variable is used to keep track of our last reported control position, so we can automatically
// detect when our position has been changed, and we can automatically clear our "old" status byte
// in the packet the next time we send a packet with our new control position.
int16_t myPrevControlPosn = -1;				// -1 ==> have not used this yet.


//---------------------------------------------------------------------------------------
// mvcResetMovComStats()
//
// Resets the stats (packet counts, etc.) for the MOV board-to-board ring communications.
//
//---------------------------------------------------------------------------------------
void mvcResetMovComStats( void )
{
  //  Reset the packet statistics
  mvcPacketOverrunCnt = 0;
  mvcPacketBadSigOrLengthCnt = 0;
  mvcPacketTooBigCnt = 0;
  mvcPacketBadChksumCnt = 0;
  mvcPacketGoodCnt = 0;

  mvcPacketSentInfoFlag = 0;
  mvcPacketRcvdInfoFlag = 0;
  mvcPacketProcessedInfoFlag = 0;
}


//---------------------------------------------------------------------------------------
//  m v c P w r U p I n i t 0 M o v C o m   (call before timer interrupts enabled)
//
//  This function performs pwr-up initialization of the Mov Com communications system.
//  
//---------------------------------------------------------------------------------------
void mvcPwrUpInit0MovCom( void )
{
  mvcOutgoingPacketStatus = ops_INIT;
  mvcQueuedPacket.NumBytes = 0;
  mvcPacketQueuedFlag = FALSE;

  mvcIncomingPacketStatus = ips_INIT;
  mvcRcvdPacket.NumBytes = 0;
  mvcPacketRcvdFlag = FALSE;
  
  //  Reset the packet statistics
  mvcResetMovComStats();

  // Clear timer that tracks how long packet takes to travel complete comm. ring.
  mvcReceivedPacketClk16Hz = 0;
  // Snapshot value for HPInfo mode.
  mvcRingTravelTime16ths = 0;
  // Clear timer that tracks how long since last good packet.
  mvcReceivedValidPacketClk16Hz = 0;
  // This timer user to regenerate a new packet if haven't received one for a long time.
  mvcPacketRestartClk16Hz = 0;
  
  // Reset error tracking variables.
  mvcCommFailed = FALSE;
  mvcCommFailedCnt = 0;
}


//---------------------------------------------------------------------------------------
//  m v c R u n M o v C o m S t a t e M a c h i n e 3 0 0 H z _ i s r
//
//  This routine handles the low level MOV Communications packet transmission and
//  reception.  The communications functions are full duplex, so we can be transmitting
//  a packet at the same time we are receiving a packet.*
//  
//  When a packet is received and passes basic validation tests, it is copied into a
//  dedicated "received packet" buffer and a flag is set to indicate to a higher level
//  routine that a new packet is available for processing.  Since the packet is copied
//  to a dedicated buffer, the actual packet reception buffer is freed up to immediately
//  begin receiving another packet.
//
//  When the higher level code has a packet to send, it copies it into the dedicated
//  "mvcQueuedPacket" buffer, then sets the "mvcPacketQueuedFlag" to TRUE.  This state
//  machine monitors the Queued flag.  When it sees Queued flag = TRUE, and we've
//  satisfied the inter-packet gap period, this routine copies the Queued Packet to the
//  outgoing packet buffer, clears the Queued flag, and begins transmitting the packet.
//
//  *NOTE: In the MOV communications scheme, we normally have only one packet total
//  in the entire network, so the same control would never be sending and receiving
//  at the same time.  However, this design goal is managed by higher level code.
//  These low-level routines are capable of sending and receiving at the same time.
//
//  This packet send/receive state machine routine is called at 300 Hz by an interrupt
//  service routine.  It would be reasonable to call it just after calling the 300 Hz
//  "bit banged uart" routine, but it is not absolutely necessary.  The bit bang uart
//  routine can receive a new *character* about every 1/10th of a second (every 30th
//  300 Hz isr), so this routine could be called at a slower rate as long as it can
//  keep up with the rate new characters are received.
//---------------------------------------------------------------------------------------
void mvcRunMovComStateMachine300Hz_isr( void )
{
  uint8_t  RcvdChar;
  

  // ---------------------  U A R T 1   R E C E I V E R   -----------------------

  //  I n i t ?
  if ( mvcIncomingPacketStatus == ips_INIT )
  {
    mvcIncomingPacketStatus = ips_WAIT_GAP;
  }
   
  //  P r o c e s s   t h e   c u r r e n t   R e c e i v e r   s t a t e 
  switch ( mvcIncomingPacketStatus )
  {
    case ips_WAIT_GAP:
      //  If rcvd char waiting in UART, retrieve it and discard it.
      //  Receiving a character causes the "line idle count" to reset to 0.
      if ( bbUart1.Status & us_RCV_DATA_REG_FULL )
        RcvdChar = bbReadRcvDataReg( &bbUart1 );
          
      //  We leave this state only if we see the required "gap between packets".
      //  This assures that we synch to *start* of a packet at power up and at
      //  every new packet transmission.  (could pwr up in middle of a packet)
      if ( bbUart1.RcvLineIdleBitCnt >= mvc_END_OF_PACKET_GAP_BITS )
      {
        mvcIncomingPacketStatus = ips_IDLE_READY;
      }
      break;
  
    case ips_IDLE_READY:
      //  If we are here, the "inter-packet gap" has already be satisfied.
      //  The incoming line might still be idle for a long time, but
      //  the next character we receive is the start of a new packet.
      
      //  If rcvd char waiting in UART, retrieve it and move on to "Receiving" mode
      if ( bbUart1.Status & us_RCV_DATA_REG_FULL )
      {
        //  Retrieve the char (this clears the Rcv Data Reg Full flag)
        RcvdChar = bbReadRcvDataReg( &bbUart1 );
        mvcIncomingPacketByteCnt = 1;

        //  Store first character into the buffer
        mvcIncomingPacket.Data[0] = RcvdChar;
        mvcIncomingPacket.NumBytes = 1;

        //  Advance to the "Receiving" state
        mvcIncomingPacketStatus = ips_RECEIVING;
      }

      break;

    case ips_RECEIVING:
      //  Keep receiving characters for this packet until we see a pause in the
      //  transmission.  When we see 10 consec Idle Line bits ==> end of packet.
      
      //  If rcvd char waiting in UART, retrieve it
      if ( bbUart1.Status & us_RCV_DATA_REG_FULL )
      {
        //  Retrieve the char (this clears the Rcv Data Reg Full flag)
        RcvdChar = bbReadRcvDataReg( &bbUart1 );
        mvcIncomingPacketByteCnt++;

        //  If it fits in the buffer, store it.
        if ( mvcIncomingPacket.NumBytes < mvc_MAX_PACKET_SIZE )
        {
          mvcIncomingPacket.Data[mvcIncomingPacket.NumBytes] = RcvdChar;
          mvcIncomingPacket.NumBytes++;
        }
      }

      //  Else if line is idle for X bit periods ==> end of packet
      else if ( bbUart1.RcvLineIdleBitCnt >= mvc_END_OF_PACKET_GAP_BITS )
      {
        //  If *previous* packet not picked up yet, new packet gets dropped...
        if ( mvcPacketRcvdFlag == TRUE )
        {
          mvcPacketOverrunCnt++;
        }
        //  Else save a copy of what we received.  Check sig validity, length, etc.,
        //  and if everything looks good set the "Rcvd" flag and send up to next level.
        //  (Checksum calc and validation performed by higher level.)
        else
        {
          //  For debug & display, always copy packet to RcvdPacket -- even if we
          //  end up rejecting it below due to bad sig, bad checksum, bad length, etc.
          //  We'll set the "Rcvd" *flag* ONLY if valid sign and valid length, etc!
          mvcRcvdPacket = mvcIncomingPacket;

          //  Valid signature (1010) in top half of the first byte?
          //  Valid Length?  All packets at least 4 bytes (Type,Length,From,Chksum).
          //  Also, see if "length" in data[1] matches number of bytes received.
          if ( ((mvcRcvdPacket.Data[mvc_PTYPE] & 0xF0) != 0xA0)  //  All packets 1010 in top half
            || (mvcIncomingPacketByteCnt < 4)
            || (mvcIncomingPacket.Data[mvc_PLENGTH] != mvcIncomingPacketByteCnt) )
          {
            //  Invalid packet length, or packet signature, etc -- reject it.
            mvcPacketBadSigOrLengthCnt++;
          }
          //  Else if packet to big for us to handle, reject it.  Could be a valid packet
          //  from a later version of software, but too big for us to process.
          else if ( mvcIncomingPacketByteCnt > mvc_MAX_PACKET_SIZE )
          {
            //  Rcvd packet is longer than our packet variables can hold: reject it.
            mvcPacketTooBigCnt++;
          }
          //  Else looks okay so far!  Set rcvd flag and send packet on up to higher level.
          else
          {
            mvcPacketRcvdFlag = TRUE;
            mvcPacketRcvdInfoFlag = TRUE;	// Packet not *totally* sent yet, but almost.
          }
        }
        
        //  Regardless of valid or rejected, we return to the Idle/Ready state,
        //  waiting on start of next packet.  Inter-packet gap already satisfied.
        mvcIncomingPacketStatus = ips_IDLE_READY;
      }      
      break;
  
    default:
      //  Invalid?
      mvcIncomingPacketStatus = ips_INIT;
  }


  //  ------------------  U A R T 1   T R A N S M I T T E R  ------------------

  //  I n i t ?
  if ( mvcOutgoingPacketStatus == ops_INIT )
  {
    mvcOutgoingPacketStatus = ops_SENDING_GAP;
  }
   
  //  P r o c e s s   t h e   c u r r e n t   T r a n s m i t t e r   s t a t e 
  switch ( mvcOutgoingPacketStatus )
  {
    case ops_SENDING_GAP:
      //  We only leave this state after having kept the TXD output line idle
      //  (i.e. not transmitting any chars) for the required "gap between packets".
      //  This assures that our receiver synchs to start of a packet at power up
      //  and in between every packet sent.
      if ( bbUart1.XmitLineIdleBitCnt >= mvc_XMIT_PACKET_GAP_BITS )
      {
        mvcOutgoingPacketStatus = ops_IDLE_READY;
      }
      break;
  
    case ops_IDLE_READY:
      //  If we are here, the "inter-packet gap" has already be satisfied.
      //  As soon as caller asks us to send a packet, we can begin immediately.
      if ( mvcPacketQueuedFlag == TRUE )
      {
        //  Copy the packet into the "outgoing" packet variable
        mvcOutgoingPacket = mvcQueuedPacket;
        mvcOutgoingBytesSent = 0;

        //  Reset the "queued" flag -- "mvcSendPacket" is available again
        mvcPacketQueuedFlag = FALSE;

        //  Go to the "sending" state (provided we have something to send)
        if ( mvcOutgoingPacket.NumBytes > 0 )
          mvcOutgoingPacketStatus = ops_SENDING;
      }

      break;

    case ops_SENDING:
      //  Keep sending characters for this packet until all chars sent.

      //  If UART xmit reg is empty, write another char to the UART xmit reg.
      if ( bbUart1.Status & us_XMIT_DATA_REG_EMPTY )
      {
        bbWriteXmitDataReg( &bbUart1, mvcOutgoingPacket.Data[mvcOutgoingBytesSent] );
        mvcOutgoingBytesSent++;
      }

      //  Have we sent the entire packet?  If so, done with this packet...
      if ( mvcOutgoingBytesSent >= mvcOutgoingPacket.NumBytes )
      {
        //  We have to wait in between packets until required "gap" time is met
        mvcOutgoingPacketStatus = ops_SENDING_GAP;
        //  (Note: last char of packet is stilled queued at this point,
        //         and second-to-last char is probably being sent right now.)

        mvcPacketSentInfoFlag = TRUE;	// Packet not *totally* sent yet, but almost.
      }

      break;
  
    default:
      //  Invalid?
      mvcOutgoingPacketStatus = ops_INIT;
  }
}


//---------------------------------------------------------------------------------------
//  m v c C a l c d P a c k e t C h k s u m B y t e
//
//  The caller passes a pointer to a packet which is complete except for the VALUE of
//  the checksum byte, which is always the last byte in the packet.  The PLENGTH byte
//  in Data[1] must already be set to indicate the final, overall packet length
//  *including* the checksum byte.  The existing value of the checksum byte doesn't
//  matter.  This routine will calculate and return the proper checksum value.
//
//  For example, if Packet.NumBytes = 10, it indicates that we are sending or
//  receiving 10 bytes total, including the final checksum byte -- which should be
//  sent in Packet.Data[9].  This routine calculates a checksum of Data[0] through
//  Data[8] and returns that value to the caller.
//---------------------------------------------------------------------------------------
static uint8_t mvcCalcdPacketChksumByte( mvcPacket_t *Packet )
{
  uint16_t  Sum0;
  uint16_t  Sum1;
  uint8_t   i;
  
  Sum0 = 0xAA;
  Sum1 = 0x55;

  //  Add each byte (but not Chksum byte) to the checksum accumulators.
  //  i.e. for 10-byte packet: Sum Data[0]..[8].  Data[9] = chksum byte.
  for ( i = 0; i <= ((*Packet).NumBytes - 2); i++ )
  {
    Sum0 += (*Packet).Data[i];
    Sum1 += Sum0;
  }

  //  Finally, calculate and return the final chksum calculation
  return (Sum1 & 0x00FF);
}


/*------------------------------------------------------------------------------------------------------
 * indexOfStatusByte(posn)
 *
 * Returns the packet index of the Status byte for the indicated control.  ALL controls -- even those
 * with invalid control position numbers -- receive a legitimate, assigned slot for a status index.
 *
 * Controls 1..4 have normal status slots CTRL1..CTRL4.  Any other control position number is
 * considered invalid but explicitly is assigned slot 5 -- i.e. the "Device X" position in the packet.
 *
 * A single control with an invalid control position number can still operate correctly.
 * Multiple controls with invalid control position numbers will probably not operate correctly.
 * Multiple controls using the same valid position number will probably not operate correctly.
 *----------------------------------------------------------------------------------------------------*/
uint8_t indexOfStatusByte(uint8_t controlPosn)
{
	if ( (controlPosn < MVC_FIRST_CTRL_POSN) || (controlPosn > MVC_LAST_CTRL_POSN) )
	{
		controlPosn = MVC_LAST_CTRL_POSN;
	}

	return mcp_CTRL1_STATUS + (controlPosn - MVC_FIRST_CTRL_POSN);
}


/*------------------------------------------------------------------------------------------------------
 * calculateMyMcpStatus(void)
 *
 * Constructs the Status byte for this control.  Zeroes out the status byte to start with, then adds
 * in Left vat and Right vat "exist" bits -- based on Split Vat or Full Vat -- and adds Left vat and
 * Right vat "hasFilterSysCtrl" bits, based on current vat.HasFilterSysCtrl flags.  If split vat
 * and somehow *both* vats are claiming "hasFilterSysCtrl" (invalid situation), only the one of the
 * vats will be indicated as having control in the packet.
 *----------------------------------------------------------------------------------------------------*/
static uint8_t calculateMyMcpStatus(void)
{
	uint8_t status;

	if (sys1.fryer_type & ft_SPLIT_VAT)
	{
		// Split vat: left and right vats exist.
		status = MVC_STATUS_LVAT_EXISTS | MVC_STATUS_RVAT_EXISTS;

		// Is either vat claiming control of the filter system?
		if (left_vat.hasFilterSysCtrl)
		{
			status |= MVC_STATUS_LVAT_HAS_CTRL;
		}
		else if (right_vat.hasFilterSysCtrl)
		{
			status |= MVC_STATUS_RVAT_HAS_CTRL;
		}
	}
	else
	{
		// Full vat: only the right vat exists.
		status = MVC_STATUS_RVAT_EXISTS;

		// Are we claiming control of the filter system?
		if (right_vat.hasFilterSysCtrl)
		{
			status |= MVC_STATUS_RVAT_HAS_CTRL;
		}
	}

	return status;
}


/*------------------------------------------------------------------------------------------------------
 * leftVatId(controlPosn)
 *
 * Returns the vat ID (1..10) for the left vat of the indicated control position.
 * Any invalid control position number is treated as a fifth control position (Device 'X').
 * Left Vat ID's for positions 1..5 = 1, 3, 5, 7, 9.
 *----------------------------------------------------------------------------------------------------*/
static uint8_t leftVatId(uint8_t controlPosn)
{
	if ( (controlPosn < MVC_FIRST_CTRL_POSN) || (controlPosn > MVC_LAST_CTRL_POSN) )
	{
		controlPosn = MVC_LAST_CTRL_POSN;
	}

	return (2*controlPosn) - 1;		// leftVatId(ctrlPosn 1) = 1;  leftVatId(ctrlPosn 2) = 3; etc.
}


/*------------------------------------------------------------------------------------------------------
 * rightVatId(controlPosn)
 *
 * Returns the vat ID (1..10) for the right vat of the indicated control position.
 * Any invalid control position number is treated as a fifth control position (Device 'X').
 * Right Vat ID's for positions 1..5 = 2, 4, 6, 8, 10.
 *----------------------------------------------------------------------------------------------------*/
static uint8_t rightVatId(uint8_t controlPosn)
{
	if ( (controlPosn < MVC_FIRST_CTRL_POSN) || (controlPosn > MVC_LAST_CTRL_POSN) )
	{
		controlPosn = MVC_LAST_CTRL_POSN;
	}

	return (2*controlPosn);				// rightVatId(ctrlPosn 1) = 2;  rightVatId(ctrlPosn 2) = 4; etc.
}


/*------------------------------------------------------------------------------------------------------
 * determineFilterUserVatId(mcpPacket)
 *
 * Examines the status bytes in the indicated Master Control Packet and determines if any vats are
 * currently claiming control of the filter system.  Returns vat id 1..10 if a user is found, else
 * returns 0 if no user.
 *
 * The "Device 'X'" status byte (slot #5) is treated the same as the four fryer status bytes (CTRL1..4).
 *
 * Stops on the first filter user found.  There is no check here, and no indication returned, as to
 * whether multiple users are currently (and mistakenly) claiming control of the filter system.
 *----------------------------------------------------------------------------------------------------*/
static uint8_t determineFilterUserVatId(mvcPacket_t* mcpPacket)
{
	uint8_t filterUserVatId;
	uint8_t statusByte;

	filterUserVatId = 0;

   // Check all status bytes, including "Device 'X'" in slot 5, to see if filter is in use.
   // Break on the first vat we find that is using the filter system.
   for ( int posn = MVC_FIRST_CTRL_POSN; posn <= MVC_LAST_CTRL_POSN; posn++ )
   {
     statusByte = mcpPacket->Data[indexOfStatusByte(posn)];

     if ( (statusByte & MVC_STATUS_LVAT_EXISTS) && (statusByte & MVC_STATUS_LVAT_HAS_CTRL) )
     {
   	  filterUserVatId = leftVatId(posn);			// Left vat of control at "posn".
   	  break;
     }
     else if ( (statusByte & MVC_STATUS_RVAT_EXISTS) && (statusByte & MVC_STATUS_RVAT_HAS_CTRL) )
     {
   	  filterUserVatId = rightVatId(posn);			// Right vat of control at "posn".
        break;
     }
   }

   return filterUserVatId;
}


#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
/*------------------------------------------------------------------------------------------------------
 * manageMcpPurgeValveInfo(mcpPacket)
 *
 * Updates the local variables that control the "open purge valve" prompt based on data in the
 * mvcMasterControlPacket, and updates the outgoing packet purge valve info if appropriate.
 *
 * The purge info in the packet indicates which control (1, 2, 3, 4) is currently responsible for
 * asking the user to open the purge valve when filtering is done.
 *
 * The purge valve must be *closed* at the start of filtering so that pumped oil does NOT go into the
 * filter pan, but once the filtering is done the purge valve should be *opened* again so that oil can
 * drain out of the plumbing and back into the filter pan before it solidifies in the plumbing.
 *
 * Normally, the vat that asked the user to close the valve at the start of filtering would be
 * responsible for asking the user to open the valve after filtering is complete.  However, the
 * "open the valve" prompt is delayed for 45 seconds after filtering is completed.  If another vat
 * starts a filter before that 45 second time delay expires, then the second vat can skip the
 * "close purge valve" prompt at the start of its filter because the valve is still closed, and
 * the second vat then takes responsibility for following up with the "open purge valve" prompt
 * after its filtering is done.  The first vat is then off the hook from having to display an
 * "open purge valve" prompt -- that is now the second vat's responsibility.
 *----------------------------------------------------------------------------------------------------*/
static uint8_t manageMcpPurgeValveInfo(mvcPacket_t* mcpPacket)
{
	//GJS  PURGE VALVE data
	//Check if purge valve ID matches either the left or right vat IDs of this control.
	if (mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] == rightVatId(sys2.my_ctrl_posn_id))  // Check right vat.
	{ //
		if (right_vat.filter_open_purge_valve_msg_status == PURGE_MSG_USER_ACKNOWLEDGED)
		{// Once we know the user has opened the purge valve, clear the vat ID in the Master Packet and reset the msg_status flag.
			right_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
			mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = 0;
		}
	}
	else if (mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] == leftVatId(sys2.my_ctrl_posn_id))  // Check left vat.
	{
		if (left_vat.filter_open_purge_valve_msg_status == PURGE_MSG_USER_ACKNOWLEDGED)
		{// Once we know the user has opened the purge valve, clear the vat ID in the Master Packet and reset the msg_status flag.
			left_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
			mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = 0;
		}
	}
	else  // Packet data does not match our ID.
	{
		if (right_vat.filter_open_purge_valve_msg_status == PURGE_MSG_REQUESTED)
		{
			mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = rightVatId(sys2.my_ctrl_posn_id);
			right_vat.filter_open_purge_valve_msg_status = PURGE_MSG_MOVCOM_ACKNOWLEDGED;
		}
		else if (left_vat.filter_open_purge_valve_msg_status == PURGE_MSG_REQUESTED)
		{
			mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = leftVatId(sys2.my_ctrl_posn_id);
			left_vat.filter_open_purge_valve_msg_status = PURGE_MSG_MOVCOM_ACKNOWLEDGED;
		}
		else  // None of this control's vats are taking ownership of being the last vat to close the purge valve.
		{
			/*
			// If vat ID is = 0, then don't clear anything but the timer because no other vat had requested the "open purge valve"
			//  timer be started.  If it !=0, then another control has requested the message and we need to let that control handle
			//  showing the message.  So clear out the flags that would queue the message on this control.
			if (mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] != 0)
			 */
			if (mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] == 0)
			{
				// No control has requested the purge valve to be closed.
				left_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
				right_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
			}
			else
			{
				// Another control has requested the purge valve to be closed.
				left_vat.filter_open_purge_valve_msg_status = PURGE_MSG_OWNED_BY_ANOTHER_CTRL;
				right_vat.filter_open_purge_valve_msg_status = PURGE_MSG_OWNED_BY_ANOTHER_CTRL;

				// Check if we're already displaying the "Open Purge Valve" message.  If so, cancel it
				//  because another control has requested the valve to be closed.
				if (left_vat.filter_prompt_code == fpc_ASK_OPEN_PURGE_VALVE)
				{
					left_vat.filter_prompt_code = fpc_INACTIVE;
				}
				else if (right_vat.filter_prompt_code == fpc_ASK_OPEN_PURGE_VALVE)
				{
					right_vat.filter_prompt_code = fpc_INACTIVE;
				}
			}

			fl_open_purge_valve_delay_time_1hz = 0;
		}
	}
}
#endif // End of disable.

/*------------------------------------------------------------------------------------------------------
 * processMasterControlPacket()
 *
 * Processes the master control packet in "mvcMasterControlPacket".
 *----------------------------------------------------------------------------------------------------*/
static void processMasterControlPacket(void)
{
	uint8_t	myMcpIndex;						// Packet data[] index of this control's status byte.
	uint8_t  myMcpStatus;					// This control's status byte.
	uint8_t	iHadFilterSysCtrlOnEntry;	// Did we already have filter sys control?

	// Did we already have filter system control upon entering here?  (See Note 1 below.)
	iHadFilterSysCtrlOnEntry = left_vat.hasFilterSysCtrl || right_vat.hasFilterSysCtrl;

	// DONE WITH FILTER SYSTEM CONTROL?
	// Cancel "HasCtrl" flags if we no longer want it -- i.e. just now finished filtering.
	// (Note: "WantCtrl" flags are evaluated and updated in Filter.c.)
	if ( (left_vat.wantFilterSysCtrl == FALSE) || ((sys1.fryer_type & ft_SPLIT_VAT) == 0) )
	{
		left_vat.hasFilterSysCtrl = FALSE;
	}

	if (right_vat.wantFilterSysCtrl == FALSE)
	{
		right_vat.hasFilterSysCtrl = FALSE;
	}

	// HAVE WE JUST CHANGED CONTROL POSITIONS?
	// If we previously reported as position 'X', and now are using position 'Y', we need to wipe out
	// our "old" status byte in the packet.  Else our old status info will continue to circulate there
	// forever (until hard power off), pretending like a split/full fryer still exists in that position.
	if ( (sys2.my_ctrl_posn_id != myPrevControlPosn) && (myPrevControlPosn != -1) )
	{
		mvcMasterControlPacket.Data[indexOfStatusByte(myPrevControlPosn)] = 0;
	}

	myPrevControlPosn = sys2.my_ctrl_posn_id;		// Keep track of most recent position we reported in.


	// UPDATE MY STATUS.
	// Where is my status byte within the packet?  Invalid ctrl_posn_id's get "last" (5th) slot.
	myMcpIndex = indexOfStatusByte(sys2.my_ctrl_posn_id);

	// Update my status: Do Left, right vats exist?  Is either one controlling the filter system?
	myMcpStatus = calculateMyMcpStatus();

	// Update my status byte within the received packet.
	mvcMasterControlPacket.Data[myMcpIndex] = myMcpStatus;

	// Determine the current filter user, if any.
	mvcFilterUserVatId = determineFilterUserVatId(&mvcMasterControlPacket);

	// If nobody is using the filter system right now, and we want to use it, take control.
	// Except: If we had control on entry, and just gave it up, and our "other" vat wants control,
	// then we do NOT immediately re-take control here.  Give other controls a chance first. (Note 1)
	if ( (mvcFilterUserVatId == 0) && (iHadFilterSysCtrlOnEntry == FALSE) )
	{
		// Here's our chance to take control of the system if we need it.
		if ( (sys1.fryer_type & ft_SPLIT_VAT) && (left_vat.wantFilterSysCtrl) )
		{
			// Left vat is just now taking control.  Update our Status byte.
			left_vat.hasFilterSysCtrl = TRUE;
			myMcpStatus |= MVC_STATUS_LVAT_HAS_CTRL;
			mvcMasterControlPacket.Data[myMcpIndex] = myMcpStatus;
			mvcFilterUserVatId = leftVatId(sys2.my_ctrl_posn_id);
		}
		else if (right_vat.wantFilterSysCtrl)
		{
			// Right vat is just now taking control.  Update our Status byte.
			right_vat.hasFilterSysCtrl = TRUE;
			myMcpStatus |= MVC_STATUS_RVAT_HAS_CTRL;
			mvcMasterControlPacket.Data[myMcpIndex] = myMcpStatus;
			mvcFilterUserVatId = rightVatId(sys2.my_ctrl_posn_id);
		}
	}

#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
	// Update and distribute info about which vat is responsible for "open purge valve" prompt.
	manageMcpPurgeValveInfo();
#else
	mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = 0;
#endif

   // AUX DATA?
   // If *I* previously put data in the optional "aux data" area of packet, clear it out now: my data
   // has made it one full trip around the ring.  (If it's somebody else's AuxData, leave it in the
   // packet & send it on)
   if ( (mvcMasterControlPacket.Data[mcp_AUXDATA_CODE] != 0)
       && (mvcMasterControlPacket.Data[mcp_AUXDATA_ORIGINATOR] == sys2.my_ctrl_posn_id) )
   {
     mvcMasterControlPacket.Data[mcp_AUXDATA_CODE] = 0;
     // Update the packet length -- no Aux Data included
     mvcMasterControlPacket.Data[mvc_PLENGTH] = mcp_NORMAL_PACKET_LENGTH;
   }

   // PREPARE TO SEND THE PACKET
   // Keep top 4 bits as they are (shows who created first master packet)
   // Put our device address in the low 4 bits.
   mvcMasterControlPacket.Data[mvc_PFROM] =
                 ( mvcMasterControlPacket.Data[mvc_PFROM] & 0xF0 )
               + ( sys2.my_ctrl_posn_id & 0x0F );

   //  Set tot num bytes for this packet
   mvcMasterControlPacket.NumBytes = mvcMasterControlPacket.Data[mvc_PLENGTH];

   // Calculate the checksum and store into the last byte
   mvcMasterControlPacket.Data[mvcMasterControlPacket.NumBytes-1] =
                       mvcCalcdPacketChksumByte( &mvcMasterControlPacket );

   // On exit, Master Control Packet is ready to send.
}

// NOTE 1: Assume a split vat fryer.  If we had control of the filter system upon entry to this
// function, and just finished filtering and gave up control, then saw that our other vat wants to
// take control, then this control could control the filter system indefinitely -- continually
// toggling between left vat and right vat, with no other controls getting access.  (Unlikely, but
// possible.)
//
// Therefore, if we had control of the filter system upon entering this function, and that vat
// finished and gives up control, we specifically will not let our other vat take control in the
// same call where the first vat gave it up.  Instead, we will pass the packet to the next control
// with no filter user in place.  If the packet comes back around with nobody having taken control,
// then we can take control at that time.  On a 4-well fryer this amounts to about a 5 second delay
// from the end of one filter to the start of the next filter on the same control.


/*------------------------------------------------------------------------------------------------------
 * mvcPacketTimeOutSeconds(controlPosn)
 *
 * If we go this long without receiving a valid packet, we will presume that the one circulating
 * packet has been lost, and we will generate a new one.
 *
 * This timeout should happen at every hard power up, and this is how the first packet is created
 * for circulation.
 *
 * The timeout period varies by controller position, because we don't want all the controllers to
 * time out at the same time and have them all create a packet.  Then we could have up to 4
 * Master Control Packets circulating around, instead of just one.  So the timeouts are staggered
 * from left to right.
 *
 * Control posn 1 should timeout first and generate a packet after 'X' seconds.  However, perhaps
 * control #1 is disconnected or malfunctioning, and therefore the packet will not be created.
 * A few seconds after control #1 should have created a packet, if control #2 still hasn't received
 * a packet then control #2 will step up and create one.  Etc.
 *----------------------------------------------------------------------------------------------------*/
static uint16_t mvcPacketTimeOutSeconds(uint8_t controlPosn)
{
	if ( (controlPosn < MVC_FIRST_CTRL_POSN) || (controlPosn > MVC_LAST_CTRL_POSN) )
	{
		controlPosn = MVC_LAST_CTRL_POSN;
	}

	return MVC_LOST_PACKET_SECONDS
					+ (controlPosn - MVC_FIRST_CTRL_POSN) * MVC_LOST_PACKET_STAGGER_SECONDS;
}


/*------------------------------------------------------------------------------------------------------
 * createNewMasterControlPacket()
 *
 * Creates a brand new Master Control Packet ready for transmission, in the mvcMasterControlPacket
 * data structure.  Status info for other controls is reset to 0.  Status info for this control is
 * updated with latest info about which of our vats exists and whether either vat has control of the
 * filter system.
 *
 * If either of our vats already had control of the filter system, and we still want control, we
 * retain it.  Else if neither of our vats already had control of the filter system but either one
 * wants it now, we take control of the filter system right away -- right from the start with this
 * new packet.
 *----------------------------------------------------------------------------------------------------*/
static void createNewMasterControlPacket(void)
{
	uint8_t	myMcpIndex;						// Packet data[] index of this control's Status byte.
	uint8_t  myMcpStatus;					// This control's Status byte.

	// CREATE A NEW, EMPTY MASTER CONTROL PACKET
	mvcMasterControlPacket.Data[mvc_PTYPE] = mcp_MASTER_CONTROL_PACKET_TYPE;
	mvcMasterControlPacket.Data[mvc_PLENGTH] = mcp_NORMAL_PACKET_LENGTH;

	// PFROM: Creator ID in top 4 bits, Sender ID in bottom 4 bits.
	mvcMasterControlPacket.Data[mvc_PFROM] = (sys2.my_ctrl_posn_id << 4) + sys2.my_ctrl_posn_id;

	// STATUS BYTES: Start each control position's status byte at 0 (including the "Device X" status).
	// Then we'll update *our* status byte below.
	for (int posn = MVC_FIRST_CTRL_POSN; posn <= MVC_LAST_CTRL_POSN; posn++)
	{
		mvcMasterControlPacket.Data[indexOfStatusByte(posn)] = 0;
	}

	// SURRENDER FILTER SYSTEM CONTROL IF WE NO LONGER WANT IT
	// If we previously had control, but no longer want control, reset "hasCtrl" back to FALSE.
	if ( (left_vat.wantFilterSysCtrl == FALSE) || ((sys1.fryer_type & ft_SPLIT_VAT) == 0) )
	{
		left_vat.hasFilterSysCtrl = FALSE;
	}

	if (right_vat.wantFilterSysCtrl == FALSE)
	{
		right_vat.hasFilterSysCtrl = FALSE;
	}

	// TAKE CONTROL IF EITHER OF OUR VATS WANTS IT
	// We are creating a brand new packet.  If we already had filterSysControl, keep it.
	// Else if we didn't have control but we want it, go ahead and take it.
	if ( (left_vat.hasFilterSysCtrl == FALSE) && (right_vat.hasFilterSysCtrl == FALSE) )
	{
		// Here's our chance to take control of the system if we need it.
		if ( (sys1.fryer_type & ft_SPLIT_VAT) && (left_vat.wantFilterSysCtrl) )
		{
			left_vat.hasFilterSysCtrl = TRUE;
		}
		else if (right_vat.wantFilterSysCtrl)
		{
			right_vat.hasFilterSysCtrl = TRUE;
		}
	}

	// UPDATE MY STATUS
	// Update my status byte: which vats exist? does either vat have control?.  Update also in packet.
	myMcpStatus = calculateMyMcpStatus();
	myMcpIndex = indexOfStatusByte(sys2.my_ctrl_posn_id);
	mvcMasterControlPacket.Data[myMcpIndex] = myMcpStatus;
	myPrevControlPosn = sys2.my_ctrl_posn_id;		// Keep track of most recent position we reported in.

	// Determine the current filter user, if any.  This is for our own local info.
	// (At this point, filter user will be either us, or it's nobody.)
	mvcFilterUserVatId = determineFilterUserVatId(&mvcMasterControlPacket);

#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
	// PURGE VALVE MANAGEMENT
	// Reset Purge Valve Message request ID to this control's vat IDs or clear it out if this control
	// didn't request a closed purge valve.
	if ( (sys1.fryer_type & ft_SPLIT_VAT)
			&& (left_vat.filter_open_purge_valve_msg_status >= PURGE_MSG_REQUESTED) )
	{
		mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = leftVatId(sys2.my_ctrl_posn_id);
	}
	else if (right_vat.filter_open_purge_valve_msg_status >= PURGE_MSG_REQUESTED)
	{
		mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = rightVatId(sys2.my_ctrl_posn_id);
	}
	else
	{
		mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = 0;
	}
#else
	mvcMasterControlPacket.Data[mcp_LAST_VAT_ID_TO_CLOSE_PURGE_VALVE] = 0;
#endif

	// GLOBAL STATUS and AUXILLIARY DATA
	mvcMasterControlPacket.Data[mcp_GLOBAL_STATUS] = 0;
	mvcMasterControlPacket.Data[mcp_AUXDATA_CODE] = 0;

   // PREPARE TO SEND THE PACKET
   // Set total number of bytes for this packet.
   mvcMasterControlPacket.NumBytes = mvcMasterControlPacket.Data[mvc_PLENGTH];

   // Calculate the checksum and store into the last byte.
   mvcMasterControlPacket.Data[mvcMasterControlPacket.NumBytes-1] =
                       mvcCalcdPacketChksumByte( &mvcMasterControlPacket );

   // On exit, the Master Control Packet is ready to send.
}


//---------------------------------------------------------------------------------------
//  m v c R u n M o v C o m S y s t e m
//
//  This is the higher level component of the Mov Com communications system.
//  This code is responsible for validating and analyzing received packet, updating
//  this control's info in the received packet, and forwarding the packet on to the
//  next control in the ring.
//---------------------------------------------------------------------------------------
void mvcRunMovComSystem( void )
{
	// This routine is called each pass through Main Loop

	// HAVE WE RECEIVED A NEW PACKET?
	if ( mvcPacketRcvdFlag == TRUE )
	{
		// Capture ring travel time.
		mvcRingTravelTime16ths = mvcReceivedPacketClk16Hz;
		// Clear timer that tracks how long packet takes to travel complete comm. ring.
		mvcReceivedPacketClk16Hz = 0;

		// New packet in the "Rcvd Packet" buffer.  Validate checksum, etc.
		// (Already validated for valid length, valid signature, etc.)
		if ( mvcCalcdPacketChksumByte( &mvcRcvdPacket )
				!= mvcRcvdPacket.Data[mvcRcvdPacket.NumBytes-1] )
		{
			//  Invalid checksum: reject this packet
			mvcPacketBadChksumCnt++;
			//  Clear the "Rcvd" flag -- ignore this packet
			mvcPacketRcvdFlag = FALSE;
			// Inform Info display functions
			mvcPacketProcessedInfoFlag = MVC_INFO_BAD_PACKET_PROCESSED;
			// Log it.  Do we get many of these?
			alog_add_to_activity_log(0, log_MOV_COM_BAD_PACKET,
												mvcRcvdPacket.Data[mvc_PTYPE], mvcRcvdPacket.Data[mvc_PLENGTH]);
		}
		else // Good packet:
		{
			// Clear comm failure counter & flag, used to trigger E-61 error when
			// control sees three bad messages or time outs (no message) in a row.
			mvcCommFailedCnt = 0;
			mvcCommFailed = FALSE;

			// Clear timers that track how long since last good packet.
			mvcReceivedValidPacketClk16Hz = 0;
			mvcPacketRestartClk16Hz = 0;
			mvcPacketGoodCnt++;

			// Inform Info display functions
			mvcPacketProcessedInfoFlag = MVC_INFO_GOOD_PACKET_PROCESSED;

			// MASTER CONTROL PACKET?
			if ( mvcRcvdPacket.Data[mvc_PTYPE] == mcp_MASTER_CONTROL_PACKET_TYPE )
			{
				//  This is the Master Control Packet that is circulated around the ring
				//  to coordinate filtering activity, etc.
				mvcMasterControlPacket = mvcRcvdPacket;
				//  Clear the "Rcvd" flag once we've copied the packet to our buffer
				mvcPacketRcvdFlag = FALSE;

				// Process the packet, update as needed, get it ready to send out again.
				processMasterControlPacket();

				// Send the Master Control Packet on to the next control.
				// Make sure the "Queued" flag = FALSE while we copy into "xmit" packet
				mvcPacketQueuedFlag = FALSE;
				mvcQueuedPacket = mvcMasterControlPacket;
				mvcPacketQueuedFlag = TRUE;
			}

			// UNKNOWN PACKET TYPE? (or future types).
			else
			{
				// Clear the "Rcvd" flag so the receive packet is again available.
				mvcPacketRcvdFlag = FALSE;
			}
		}
	}
	else if ( (mvcPacketRestartClk16Hz/16) >= mvcPacketTimeOutSeconds(sys2.my_ctrl_posn_id) )
	{
		// We haven't received a valid packet in a long time.
		// We need to generate a new one and start circulation again.

		// If communication fails 3x in a row then signal error.
		if (++mvcCommFailedCnt >= 3)
		{
			mvcCommFailed = TRUE;			// This triggers an E-61 error.
		}

		// Create a brand new Master Control Packet, with empty Status values for all controls,
		// then fill in our Status.  If we already had filter sys control, keep it.  Otherwise, if we
		// *want* filter sys control, go ahead and take control right from the start with this packet.
		createNewMasterControlPacket();

		// Send the Master Control Packet on to the next control.
		// Make sure the "Queued" flag = FALSE while we copy into "xmit" packet
		mvcPacketQueuedFlag = FALSE;
		mvcQueuedPacket = mvcMasterControlPacket;
		mvcPacketQueuedFlag = TRUE;

		// Restarting now -- give ourselves time to receive the packet we are just about to send.
		mvcPacketRestartClk16Hz = 0;
	}
}


/*  end of file  */
