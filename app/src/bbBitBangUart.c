// **************************************************************************************
//
//                            b b B i t B a n g U a r t . C
//
//  This file defines the routines and variables that provide UART-style communication
//  using normal I/O pins and a 300 Hz interrupt to sample the inputs and set the
//  outputs.  Each "bit" is 3 interrupt periods long -- i.e. 1/300th of a second.
//  The transmission of each byte resembles a normal RS-232 or RS-485 serial output,
//  having a Start Bit, 8 Data Bits, and one Stop Bit.  The effective communication
//  rate is 100 BAUD, allowing transmission of 10 characters per second.
// **************************************************************************************


#define FILE_bbBitBangUart_C



#include "MyDefs.H"

//#include "Hc11Io.H"      /*  Port and Register definitions for the HC-11  */
//#include "PsdIo.H"       /*  Port ant Register definitions for PSD4xx chip  */

//#include "IoAssign.H"    /*  Definitions for transmitter or interface enables, etc  */

#include "Misc.H"

#define  extern   /* disable externs in Ext-Com.H file */
#include "bbBitBangUart.H"
#undef	extern



// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++   C o d e S e g   +++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

//#pragma function=banked


//#pragma codeseg( bbBitBangUart_Code )


//---------------------------------------------------------------------------------------
//  b b P w r U p I n i t 0 B i t B a n g C o m   (call before timer interrupts enabled)
//
//  This function performs pwr-up initialization of the bit-bang communications system.
//  
//---------------------------------------------------------------------------------------

void bbPwrUpInit0BitBangUarts( void )
{
  //  We have two "software UARTs" to initialize

  //  Reset the first software UART
  bbUart1.XmitDataReg = 0;
  bbUart1.RcvDataReg = 0;

  //  No data in the receive register, no transmit in progress or pending
  bbUart1.Status = us_XMIT_DATA_REG_EMPTY + us_XMIT_COMPLETE;

  //  Set the TXD output to 1
  bbUart1.TxdRxdStatus = trs_TXD; 

  //  Initialize the state machines
  bbUart1.XmitState = xs_XMIT_INIT;  
  bbUart1.RcvState = rs_RCV_INIT;  

  //  Reset the stats info
  bbUart1.XmitByteCnt = 0;
  bbUart1.XmitLineIdleBitCnt = 0;
  bbUart1.RcvByteCnt = 0;
  bbUart1.RcvLineIdleBitCnt = 0;


  //  Same thing for the second software UART
  //bbUart2.XmitDataReg = 0;
  //bbUart2.RcvDataReg = 0;
  //bbUart2.Status = us_XMIT_DATA_REG_EMPTY + us_XMIT_COMPLETE;
  //bbUart2.TxdRxdStatus = trs_TXD;
  //bbUart2.XmitState = xs_XMIT_INIT;
  //bbUart2.RcvState = rs_RCV_INIT;

  //bbUart2.XmitByteCnt = 0;
  //bbUart2.XmitLineIdleBitCnt = 0;
  //bbUart2.RcvByteCnt = 0;
  //bbUart2.RcvLineIdleBitCnt = 0;

}


//---------------------------------------------------------------------------------------
//  b b W r i t e X m i t D a t a R e g
//
//  Write the indicated byte to the indicated "bit bang" software UART transmit data
//  register.  Writing a byte here puts the indicated byte into the "XmitDataReg", but
//  also clears the bit that indicates the register is empty (it no longer is) and
//  clears the Xmit Complete status bit, etc.  The caller should first verify that the
//  register is empty by checking the "Xmit Data Register Empty" status bit.
//---------------------------------------------------------------------------------------

void bbWriteXmitDataReg( bbUart_t *Uart, uint8_t ByteToSend )
{
  //  NOTE: "monitor" routine disables interrupts on entry, re-enables on exit

  (*Uart).XmitDataReg = ByteToSend;

  BIT_CLEAR( (*Uart).Status, us_XMIT_DATA_REG_EMPTY + us_XMIT_COMPLETE );
}


//---------------------------------------------------------------------------------------
//  b b R e a d R c v D a t a R e g
//
//  Read the byte from the indicated "bit bang" software UART receive data register.
//  Reading retrieves the byte from the "RcvDataReg" and clears the associated status
//  bit that indicates the register is full (it no longer is).  The caller should first
//  verify that there is indeed a byte waiting in the Rcv Data Register by checking
//  for "Receive Data Register Full" status bit.
//---------------------------------------------------------------------------------------

uint8_t bbReadRcvDataReg( bbUart_t *Uart )
{
  //  NOTE: "monitor" routine disables interrupts on entry, re-enables on exit

  BIT_CLEAR( (*Uart).Status, us_RCV_DATA_REG_FULL );

  return (*Uart).RcvDataReg;
}


//---------------------------------------------------------------------------------------
//  b b R u n B i t B a n g U a r t S t a t e M a c h i n e 3 0 0 H z _ i s r
//
//  This function is called at a 300 Hz rate from an interrupt routine.  Before calling
//  this state machine the caller should update the Uart.TxdRxdStatus.RXD bit based on 
//  the current status of the RXD physical input pin.  After returning from this routine
//  the caller should examine Uart.TxdRxdStatus.TXD bit and set the physical output pin
//  accordingly.
//---------------------------------------------------------------------------------------

void bbRunBitBangUartStateMachine300Hz_isr( bbUart_t *Uart )
{
  //  ................  X M I T   S T A T E   M A C H I N E  ................

  //  Each interrupt call here executes only one xmit item (state)!
  //  If we transition to a new state and set substate = 0, we won't process
  //  that new state until we return here at the next interrupt.

  switch ( (*Uart).XmitState )
  {
    case xs_XMIT_INIT:
      //  Init: nothing being transmitted, nothing queued up to transmit yet
      (*Uart).XmitDataReg = 0;
      BIT_SET( (*Uart).Status, us_XMIT_DATA_REG_EMPTY + us_XMIT_COMPLETE );
      //  Transmit line should be set high (idle)
      BIT_SET( (*Uart).TxdRxdStatus, trs_TXD );
      (*Uart).XmitByteCnt = 0;
      (*Uart).XmitLineIdleBitCnt = 0;

      //  Force a generous amount of Idle time to assure that any receiver
      //  out there will re-synch to our output stream.
      (*Uart).XmitState = xs_XMIT_FORCE_IDLE_SYNCH;
      (*Uart).XmitSubState = 0;
      break;
  
    case xs_XMIT_FORCE_IDLE_SYNCH:
      //  Init?  
      if ( (*Uart).XmitSubState == 0 )
      {
        (*Uart).XCnt = 0;
        (*Uart).XmitSubState = 1;
      }
      
      //  At start-up, force a long string of 1's to cause the receiver to re-synch.
      BIT_SET( (*Uart).TxdRxdStatus, trs_TXD );
      (*Uart).XCnt++;

      //  Each 300 Hz call is actually 1/3rd of a bit.  After we've forced TXD to
      //  idle level for 30 bits (90 calls), move on to the actual Idle state
      if ( (*Uart).XCnt >= (3*XMIT_FORCE_IDLE_BIT_CNT) )
      {
        //  Next time back we'll be in Transmit Idle mode
        (*Uart).XmitState = xs_XMIT_IDLE;
        (*Uart).XmitSubState = 0;
      }
      break;
      
    case xs_XMIT_IDLE:
      //  Init?  
      if ( (*Uart).XmitSubState == 0 )
      {
        (*Uart).XCnt = 0;
        (*Uart).XmitSubState = 1;
      }

      //  TXD should always be 1 while idling
      BIT_SET( (*Uart).TxdRxdStatus, trs_TXD );
      (*Uart).XCnt++;
                
      //  Count the number of consecutive "idle" bits we are transmitting.
      //  Every 3 interrupt calls here == 1 "bit" of Idle time.
      if ( (*Uart).XCnt >= 3 )
      {                      //  Tally another "TXD output == 1" *bit*
        if ( (*Uart).XmitLineIdleBitCnt < 65535 )
          (*Uart).XmitLineIdleBitCnt++;
        (*Uart).XCnt = 0;
      }

      //  If we suddenly have something to transmit, go do it
      if ( ((*Uart).Status & us_XMIT_DATA_REG_EMPTY) == 0 )   // 0 ==> "not empty"
      {
        //  Next time back we'll be in "Start Bit" state
        (*Uart).XmitState = xs_XMIT_START_BIT;
        (*Uart).XmitSubState = 0;
      }
      //  Else nothing to transmit -- staying here, keep idling
      else
      {
        //  Nothing being sent: Make sure the "Transmit Complete" bit is set
        BIT_SET( (*Uart).Status, us_XMIT_COMPLETE );
      }
      break;
        
    case xs_XMIT_START_BIT:
      //  Init?  
      if ( (*Uart).XmitSubState == 0 )
      {
        //  Grab the byte we are supposed to send and set "xmit data reg empty" again.
        //  Xmit Data Reg is immediately available for the *next* byte to be queued.
        //  Xmit Complete bit should have already been cleared by WriteXmitDataReg().
        (*Uart).XmitOutpByte = (*Uart).XmitDataReg;
        BIT_SET( (*Uart).Status, us_XMIT_DATA_REG_EMPTY );

        (*Uart).XCnt = 0;     //  Use XCnt to count 3 calls for Start Bit

        (*Uart).XmitSubState = 1;
      }

      //  Output line is NOT Idle... we're sending a char right now
      (*Uart).XmitLineIdleBitCnt = 0;

      //  Start bit is always a 0
      BIT_CLEAR( (*Uart).TxdRxdStatus, trs_TXD );
      (*Uart).XCnt++;

      //  TXD should be low for exactly 1 bit period (i.e. 3 ISR periods).
      if ( (*Uart).XCnt >= 3 )
      {
        //  Next time back we'll start transmitting data bits
        (*Uart).XmitState = xs_XMIT_DATA_BITS;
        (*Uart).XmitSubState = 0;
      }
      break;  
      
    case xs_XMIT_DATA_BITS:
      //  Init?  
      if ( (*Uart).XmitSubState == 0 )
      {
        (*Uart).XmitBitMask = 0x01;   //  We transmit LSB first
        (*Uart).XCnt = 0;             //  Use XCnt to count 3 calls for each bit
        (*Uart).XmitSubState = 1;
      }

      //  Output line is NOT Idle... we're sending a char right now
      (*Uart).XmitLineIdleBitCnt = 0;

      //  Use the bit mask to see what bit we should be driving on TXD output
      if ( (*Uart).XmitOutpByte & (*Uart).XmitBitMask )
        BIT_SET( (*Uart).TxdRxdStatus, trs_TXD );
      else
        BIT_CLEAR( (*Uart).TxdRxdStatus, trs_TXD );

      (*Uart).XCnt++;

      //  Each call to this 300 Hz routine is 1/3rd of a bit, so each bit we put out
      //  will sit there for XCnt = 1, 2, 3.  Once we hit 3, we shift the mask and
      //  and either repeat 1, 2, 3, for the next outgoing bit, or we move on to the
      //  Stop Bit if the mask shows we're done with data bits.
      if ( (*Uart).XCnt >= 3 )
      {
        //  Shift the byte-sized bit mask left.  We started at LSB.
        (*Uart).XmitBitMask = (*Uart).XmitBitMask << 1;
        //  When mask bit has shifted out of the top end, we're done.
        if ( (*Uart).XmitBitMask == 0 )
        {
          //  Done! 0x00 <-- 0x80 <-- 0x40 <-- ... <-- 0x02 <-- 0x01
          //  Next time back we'll be doing the Stop Bit
          (*Uart).XmitState = xs_XMIT_STOP_BIT;
          (*Uart).XmitSubState = 0;
        }
        else
          (*Uart).XCnt = 0;   //  Else stay here: cnt 1, 2, 3 for next data bit
      }

      break;
      
    case xs_XMIT_STOP_BIT:
      //  Init?  
      if ( (*Uart).XmitSubState == 0 )
      {
        (*Uart).XCnt = 0;     //  Use XCnt to count 3 calls for Stop Bit
        (*Uart).XmitSubState = 1;
      }

      //  Output line is NOT Idle... we're sending a char right now
      (*Uart).XmitLineIdleBitCnt = 0;

      //  Stop Bit is always a 1
      BIT_SET( (*Uart).TxdRxdStatus, trs_TXD );
      (*Uart).XCnt++;

      //  TXD should be high for exactly 1 bit period (i.e. 3 ISR periods).
      if ( (*Uart).XCnt >= 3  )
      {
        //  This byte done!
        (*Uart).XmitByteCnt++;    //  Tally another byte sent (no check for rollover)

        //  If another byte already queued up, go directly to Start Bit state
        //  next time back and immediately begin transmitting the next byte.
        if ( ((*Uart).Status & us_XMIT_DATA_REG_EMPTY) == 0 )   // 0 ==> "not empty"
          (*Uart).XmitState = xs_XMIT_START_BIT;
        //  Else nothing waiting to be sent: next time, we'll be in Idle
        else
          (*Uart).XmitState = xs_XMIT_IDLE;

        (*Uart).XmitSubState = 0;
      }

      //  NOTE: "Xmit Complete" bit will be set when we return to Idle if we don't
      //  have anything else queued up to send.  We don't set Xmit Complete at 
      //  the end of each character -- only after the final character has been sent.
      break;  
      
    default:
      //  Invalid?
      (*Uart).XmitState = xs_XMIT_INIT;
      (*Uart).XmitSubState = 0;
  }


  //  ................  R E C E I V E   S T A T E   M A C H I N E  ................

  //  Each interrupt call here executes only one rcv item (state)!
  //  If we transition to a new state and set substate = 0, we won't process
  //  that new state until we return here at the next interrupt.

  switch ( (*Uart).RcvState )
  {
    case rs_RCV_INIT:
      //  Init: nothing being already received or in progress, no errors
      (*Uart).RcvDataReg = 0;
      BIT_CLEAR( (*Uart).Status, us_RCV_DATA_REG_FULL + us_IDLE_LINE_DETECT
                                  + us_OVERRUN_ERROR + us_NOISE_FLAG + us_FRAMING_ERROR );
      (*Uart).RcvByteCnt = 0;
      (*Uart).RcvLineIdleBitCnt = 0;

      //  Next, wait until we see enough consecutive Idle bits that we *know* that
      //  the next low sample is the start bit of a new byte transmission.
      //  We could be starting out in the middle of a transmission right now.
      (*Uart).RcvState = rs_RCV_WAIT_IDLE_SYNCH;
      (*Uart).RcvSubState = 0;
      break;
  
    case rs_RCV_WAIT_IDLE_SYNCH:
      //  Init?  
      if ( (*Uart).RcvSubState == 0 )
      {
        (*Uart).RCnt = 0;     //  We'll use this to count "idle" samples
        (*Uart).RcvSubState = 1;
      }
      
      BIT_CLEAR( (*Uart).Status, us_IDLE_LINE_DETECT );
      (*Uart).RcvLineIdleBitCnt = 0;

      //  We'll use RCnt to count the required "Idle" (1) bits we want to see.
      //  We want to see 9 idle bits, which means 3*9 or 27 interrupt calls here.
      if ( (*Uart).TxdRxdStatus & trs_RXD )
        (*Uart).RCnt++;       //  Tally another "RXD input == 1" sample
      else 
        (*Uart).RCnt = 0;     //  Else RXD input == 0: reset back to 0 counts

      //  Each 300 Hz call is actually 1/3rd of a bit.  After we've seen an
      //  idle level input for 9 consec *bits*, move on to the actual Idle state
      if ( (*Uart).RCnt >= (3*RCV_IDLE_SYNCH_BIT_CNT) )
      {
        (*Uart).RcvState = rs_RCV_WAIT_START_BIT;
        (*Uart).RcvSubState = 0;
      }
      break;
      
    case rs_RCV_WAIT_START_BIT:
      //  Init?  
      if ( (*Uart).RcvSubState == 0 )
      {
        (*Uart).RCnt = 0;     //  We'll use this to count "idle" samples
        (*Uart).RcvSubState = 1;
      }

      //  Line should be high (1) when idle.  Watch for it to transition
      //  to 0 to indicate the start bit of a new byte transmission.
      if ( ((*Uart).TxdRxdStatus & trs_RXD) == 0 )
      {
        //  0: Here's our Start Bit!  Start receiving the new byte.
        //  Next time back we'll be in Start Bit state in the 2nd of 3 periods.
        (*Uart).RcvState = rs_RCV_START_BIT;
        (*Uart).RcvSubState = 0;
        BIT_CLEAR( (*Uart).Status, us_IDLE_LINE_DETECT );
      }
      else                           
      {
        //  1: Line is Idle.  Every 3 interrupt calls here == 1 "bit" of Idle time.
        (*Uart).RCnt++;      //  Tally another "RXD input == 1" sample
        if ( (*Uart).RCnt >= 3 )
        {                      //  Tally another "RXD input == 1" *bit*
          if ( (*Uart).RcvLineIdleBitCnt < 65535 )
            (*Uart).RcvLineIdleBitCnt++;
          (*Uart).RCnt = 0;
        }
        BIT_SET( (*Uart).Status, us_IDLE_LINE_DETECT );
      }
      break;
        
    case rs_RCV_START_BIT:
      //  Init?  
      if ( (*Uart).RcvSubState == 0 )
      {
        //  NOTE: We start RCnt at *1* because we already saw the first "RXD = 0"
        //  sample period when we were in the "Wait Start Bit" state.
        (*Uart).RCnt = 1; 
        (*Uart).RcvSubState = 1;
      }

      BIT_CLEAR( (*Uart).Status, us_IDLE_LINE_DETECT );
      (*Uart).RcvLineIdleBitCnt = 0;

      //  Each incoming bit spans 3 interrupt calls.  Due to sender & receiver
      //  timing mismatches, all of our bit samples will be made during the "middle"
      //  of the three interrupt periods for each bit.  We counted period 1 already
      //  when we saw RXD = 0 in the Wait Start Bit state.  We count 2 and 3 here.
      (*Uart).RCnt++;

      //  Start bit should always be 0.  We saw 1st 0 in "Wait Start Bit" state.
      //  We'll demand to see 0 during the middle sample period here (#2), but not
      //  during the third because the sender could be slightly ahead of us and
      //  could just then be setting it high for the beginning of the first data bit.
      if ( ((*Uart).RCnt == 2) && (((*Uart).TxdRxdStatus & trs_RXD) != 0) )
      {
        //  Should definitely be reading a 0 here!
        //  >>> FOR NOW, WE'LL SET THE NOISE FLAG BUT WE'LL KEEP RECEIVING
        BIT_SET( (*Uart).Status, us_NOISE_FLAG );
      }

      //  After 3rd of 3 periods for start bit, move on to data bits for next time
      if ( (*Uart).RCnt >= 3 )
      {
        (*Uart).RcvState = rs_RCV_DATA_BITS;
        (*Uart).RcvSubState = 0;
      }

      break;  
      
    case rs_RCV_DATA_BITS:
      //  Init?  
      if ( (*Uart).RcvSubState == 0 )
      {
        (*Uart).RcvInpByte = 0;       //  Start with all 0 bits in rcv byte
        (*Uart).RcvBitMask = 0x01;    //  We receive LSB first
        (*Uart).RCnt = 0;
        (*Uart).RcvSubState = 1;
      }

      BIT_CLEAR( (*Uart).Status, us_IDLE_LINE_DETECT );
      (*Uart).RcvLineIdleBitCnt = 0;

      //  Each incoming bit spans 3 interrupt calls.  Due to sender & receiver
      //  timing mismatches, all of our bit samples will be made during the "middle"
      //  of the three interrupt periods for each bit.  The sender could be
      //  transitioning the data line during the 1st or 3rd calls.
      (*Uart).RCnt++;

      //  #1: Nothing to do...

      //  #2: Grab the current incoming RXD signal and save it into next bit of rcv byte
      if ( (*Uart).RCnt == 2 )
      {
        //  If RXD == 1, put a 1 into next bit (else bit already set = 0)
        if ( (*Uart).TxdRxdStatus & trs_RXD )
          BIT_SET( (*Uart).RcvInpByte, (*Uart).RcvBitMask );
      }
      //  #3: This bit done -- time to move on (next Data Bit, or go to Stop Bit)
      else if ( (*Uart).RCnt == 3 )
      {
        //  Shift the byte-sized bit mask left.  Started at LSB.
        (*Uart).RcvBitMask = (*Uart).RcvBitMask << 1;
        //  When mask bit has shifted out of the top end, we're done.
        if ( (*Uart).RcvBitMask == 0 )
        {
          //  Done! 0x00 <-- 0x80 <-- 0x40 <-- ... <-- 0x02 <-- 0x01
          //  Next time we'll start receiving the Stop Bit
          (*Uart).RcvState = rs_RCV_STOP_BIT;
          (*Uart).RcvSubState = 0;
        }
        else
        {
          //  Else back to 1, 2, 3 for next data bit in this byte
          (*Uart).RCnt = 0;
        }
      }
      break;
      
    case rs_RCV_STOP_BIT:
      //  Init?  
      if ( (*Uart).RcvSubState == 0 )
      {
        (*Uart).RCnt = 0;     //  We'll use this to count "stop bit" periods
        (*Uart).RcvSubState = 1;
      }

      BIT_CLEAR( (*Uart).Status, us_IDLE_LINE_DETECT );
      (*Uart).RcvLineIdleBitCnt = 0;

      //  Stop Bit should always be 1 and should span 3 interrupt calls.
      //  As with Data Bits, we'll only sample during the "middle" period.
      //  However, we'll only wait on 2 of the 3 periods for the Stop Bit.
      //  If sender is a little faster / ahead of us, this gives us a
      //  better chance to resynch with the next Start Bit.
      (*Uart).RCnt++;

      //  #1: Nothing to do...

      //  #2: Check the current incoming RXD signal and confirm it is a 1.
      //  If it's a 0, mark a "Framing Error" (but keep the rcvd byte).
      if ( (*Uart).RCnt == 2 )
      {
        //  Stop bit should *always* be a 1.  If we see 0, note the problem.
        if ( ((*Uart).TxdRxdStatus & trs_RXD) == 0 )
          BIT_SET( (*Uart).Status, us_FRAMING_ERROR );

        //  Skip out after just the first 2/3rds of the Stop Bit (see comments above)

        //  This byte done!   Tally another byte rcvd (no check for rollover)
        (*Uart).RcvByteCnt++;   

        //  If PREVIOUS char still sitting in Rcv Data Reg, discard this new one
        //  and set the "overrun" error flag.
        if ( (*Uart).Status & us_RCV_DATA_REG_FULL )
        {
          BIT_SET( (*Uart).Status, us_OVERRUN_ERROR );
        }
        //  Else copy the newly rcvd character into rcv register & set "rcvd" flag
        else 
        {
          (*Uart).RcvDataReg = (*Uart).RcvInpByte;
          BIT_SET( (*Uart).Status, us_RCV_DATA_REG_FULL );
        }

        //  Next time back, we'll be looking for next Start Bit.
        (*Uart).RcvState = rs_RCV_WAIT_START_BIT;
        (*Uart).RcvSubState = 0;
      }
      
      break;  
      
    default:
      //  Invalid?
      (*Uart).RcvState = rs_RCV_INIT;
      (*Uart).RcvSubState = 0;
  }
}




