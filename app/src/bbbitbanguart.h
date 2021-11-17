// **************************************************************************************
//
//                            b b B i t B a n g U a r t . H
//
//  This file defines the routines and variables that provide UART-style communication
//  using normal I/O pins and a 300 Hz interrupt to sample the inputs and set the
//  outputs.  Each "bit" is 3 interrupt periods long -- i.e. 1/300th of a second.
//  The transmission of each byte resembles a normal RS-232 or RS-485 serial output,
//  having a Start Bit, 8 Data Bits, and one Stop Bit.  The effective communication
//  rate is 100 BAUD, allowing transmission of 10 characters per second.
// **************************************************************************************
#ifndef FILE_bbBitBangUart_H
#define FILE_bbBitBangUart_H


//  BIT BANGED COMMUNICATIONS  --  SOFTWARE UART
//  This module provides only the facilities to send and receive bytes via the
//  optocoupled inputs and outputs on the LOV I/O board that are normally used to
//  communicate with the AIF board.  MOV fryers do not have an AIF board, and instead
//  use these inputs and outputs to communicate from one control to the next.
//
//  Like a hardware UART, these routines monitor the incoming line, synchronize on
//  the falling edge of the Start Bit, receive a byte of data, then put that received
//  character into a "received data register".
//
//  Similarly, if the outgoing line is idle and there is a character waiting to be
//  transmitted, these routines remove the character from the Transmit Data Register
//  and place it into an outgoing "shift register" variable for transmission to the
//  other control.
//
//  These routines provide only the byte receive and byte transmit capabilities,
//  as well as status bits to indicate framing errors, idle line (for X bit), etc.
//  All packet-level routines (rcv packet, verify checksum, xmit packet, etc.) are
//  provided elsewhere.
//
//
//  DATA TRANSMISSION
//  The MOV fryer controls already have a 300 Hz interrupt structure for updating inputs
//  and outputs, so the bit-banged, asynchronous communications scheme will be based
//  on 300 Hz timing.  Since each control runs on its own oscillator, and control
//  execution is not synchronized in any way, we will drive each bit on the comm line
//  for 3 interrupt periods -- i.e. 3/300ths of a second.  This gives us enough margin
//  to accomodate slight jitter in output updates and input sampling, etc., since the 
//  bits are being driven and sampled by software routines inside an interrupt.
//
//  The byte transmission sequence resembles normal, asynchronous communcation, as with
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
//  the character is received but a framing error is signalled.  >>> <<< ??? NOT SURE ABOUT THIS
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



//#pragma  memory=dataseg(bbBitBangUart_Ram)


// **************************************************************************************
// **************  H I G H   L E V E L   A C C E S S   V A R I A B L E S  ***************
// **************************************************************************************

//  NOTE: In order for the "transmit data register" and "receive data register" features
//  to work correctly, the application must *always* use the "bbWriteXmitDataReg()"
//  and "bbReadRcvDataReg()" routines to get data to and from this software UART.
//  This assures that the various status flags automatically get set or cleared
//  as appropriate.
//
//  Also, some other routine must take care of updating the PortStatus.RXD bit based
//  on the status of the physical input pin associated with the software uart, and
//  must examine the PortStatus.TXD bit and update the physical output pin accordingly.
//  It would be best to update the RXD received data bit just before calling the state
//  machine, and updating the TXD transmit data just after calling the state machine.
//
//  The normal sequence would be as follows:
//
//     //  300 Hz ISR
//     if ( PhysicalPortInput.RXD_Bit == 1 )
//       bbUart1.PortStatus.RXD = 1;
//     else
//       bbUart1.PortStatus.RXD = 0;
//
//     RunBitBangUartStateMachine300Hz( &bbUart1 );
//
//     if ( bbUart1.PortStatus.TXD == 1 )
//       PhysicalPortOutput.TXD_Bit = 1;
//     else
//       PhysicalPortOutput.TXD_Bit = 0;
//
//  NOTE: Actual implementation depends on Positive True or Negative True logic.
//  For example, we probably want an *unconnected* input to generate an idle line
//  condition.  With our oupto-coupled interface, an output driver output = "on"
//  will turn the opto LED on, and we'll consider this a "0" bit for RXD.  If the
//  opto LED is off, or if the cable is disconnected, we'll consider this a "1" bit,
//  which is the line idle condition.
//
//  NOTE: No facilities are provided for changing the BAUD rate, number of Data Bits,
//  number of Stop Bits, etc.  These features are defined and hardcoded by the routines
//  themselves and are not parametric.


typedef struct
{
  //  Software Interface
  uint8_t     XmitDataReg;      //  Holds the next character waiting to be transmitted

  uint8_t     RcvDataReg;       //  Holds the most recently received character 
              
  uint8_t     Status;
  
  //  us_ = "Uart Status"
  #define us_XMIT_DATA_REG_EMPTY  0x80   //  XmitDataReg empty -- okay to xmit another char

  #define us_XMIT_COMPLETE        0x40   //  Transmitter has reached an idle state - nothing to send

  #define us_RCV_DATA_REG_FULL    0x20   //  A character was received and is waiting in Rcv Data Reg

  #define us_IDLE_LINE_DETECT     0x10   //  The incoming line is currently idle (not rcving char)

  #define us_OVERRUN_ERROR        0x08   //  A second char was recvd while a previously rcvd char
                                         //  was still waiting in the Rcv Data Reg (2nd char lost)

  #define us_NOISE_FLAG           0x04   //  Multiple samples of same incoming bit did not agree
                                  
  #define us_FRAMING_ERROR        0x02   //  Character was received, but Stop Bit was not = 1
  

  //  Hardware Interface -- caller must handle hardware updates to/from these bits
  uint8_t     TxdRxdStatus;     //  These bits mirror the status of the actual physical TX, RX pins

  //  trs_ = Txd Rxd Status
  #define trs_TXD  0x80         //  Some other rtn must update the physical TX output based on TXD,
  #define trs_RXD  0x40         //  and must update the RXD bit here based on physical RX input.


  //  Internal State Machines
  uint8_t     XmitState;        //  State machine for the transmit output -- states listed below
  uint8_t     XmitSubState;
  uint8_t     XmitOutpByte;     //  The byte we are currenting transmitting / shifting out.
  uint8_t     XmitBitMask;      //  0x01 --> 0x02 --> ... --> 0x80; doubles as bit count also.
  uint8_t     XCnt;             //  misc counter for transmit operations

  uint8_t     RcvState;         //  State machine for the receive input -- states listed below
  uint8_t     RcvSubState;
  uint8_t     RcvInpByte;       //  The byte we are currently receiving / shifting in.
  uint8_t     RcvBitMask;       //  0x01 --> 0x02 --> ... --> 0x80; doubles as bit count also.
  uint8_t     RCnt;             //  misc counter for rcv operations

  //  Utility Features -- can be reset to 0 as needed by application routines
  uint16_t    XmitLineIdleBitCnt;  //  Consecutive number of bit periods with outgoing line = Idle
                                   //  (nothing to send). 65535 max bit periods = 10+ minutes.
                                   //  Can be used to enforce "gap between packets".

  uint16_t    RcvLineIdleBitCnt;   //  Consecutive number of bit periods with incoming line = Idle
                                   //  (waiting on Start Bit).  65535 max bit periods = 10+ minutes.
                                   //  Can be used to detect "gap between packets".

  uint16_t    XmitByteCnt;      //  Number of bytes transmitted

  uint16_t    RcvByteCnt;       //  Number of bytes received


}  bbUart_t;



extern bbUart_t    bbUart1		__attribute__((section(".battBup_noinit")));

//extern bbUart_t    bbUart2		__attribute__((section(".battBup_noinit")));



//  X m i t   ( T r a n s m i t )   S t a t e   M a c h i n e

//  xs_ = "Xmit State"
#define  xs_XMIT_INIT                0
#define  xs_XMIT_FORCE_IDLE_SYNCH    1     //  At pwr up, force 30 consec 1's  (*)
#define  xs_XMIT_IDLE                2     //  Hold RXD = 1, wait for something to send
#define  xs_XMIT_START_BIT           3     //  Start Bit (always 0)
#define  xs_XMIT_DATA_BITS           4     //  8 Data Bits
#define  xs_XMIT_STOP_BIT            5     //  Stop Bit (always 1) ==> back to Idle

#define  XMIT_FORCE_IDLE_BIT_CNT  30


//  R e c e i v e   S t a t e   M a c h i n e

//  rs_ = "Rcv State"
#define  rs_RCV_INIT                 0
#define  rs_RCV_WAIT_IDLE_SYNCH      1     //  At pwr up, wait for 9 consec 1's (*)
#define  rs_RCV_WAIT_START_BIT       2     //  RXD still = 1, watch for transition to 0
#define  rs_RCV_START_BIT            3     //  Start Bit (always 0)
#define  rs_RCV_DATA_BITS            4     //  8 Data Bits
#define  rs_RCV_STOP_BIT             5     //  Stop Bit (always 1) ==> back to Wait Start Bit

#define  RCV_IDLE_SYNCH_BIT_CNT  9


// * Wait/Force Idle Synch:
//  The most consec 1's we can have within a character is 9: 8 data bits plus the 1 stop bit.
//  If a receiver sees (9) 1's in a row, it can be assured that the line is now
//  "in between characters", and that the next transition to 0 it sees is the falling
//  edge of the start bit of a new character.
//
//  At power up, if we look and see a 1 on the receive line, we can't tell if the line
//  is truly idle, or if we have just powered up in the middle of the transmission of a
//  character that just happens to be transmitting a 1 at the moment.  If we simply
//  watched for the next transition from 1 to 0 to signal the start of a character,
//  we *could* be wrongly triggering on a 0 bit from the middle of a character that was
//  already being transmitted when we powered up.
//
//  To assure that we get a good "in between characters" synch at power up, a receiver
//  will always wait to see at least 9 consecutive 1 bits on the RXD line.  At that point
//  it can safely transition to a "wait for start bit" state.
//
//  Knowing that receivers are watching for 9 or more consecutive 1's at power up,
//  transmitters should always *transmit* a generous number of 1's at power up before
//  they begin transmitting any real data.  We'll transmit 30 1 bits at power up (3 sec)
//  just to be safe.
//  



// **************************************************************************************
// ***********************  L O W   L E V E L   V A R I A B L E S  **********************
// **************************************************************************************


//  a i f _ c o m m _ i n p s
//  These bits are set directly by the shift register input routines.  We read the 
//  shift register inputs 300 times per second -- each time we clock data out to the
//  #1 display driver.  The low-level update routines will update the current status
//  of the communications inputs from the AIF board, in positive true logic.

extern uint8_t bb_ring_comm_inps;
#define AIF_COMM_CLK_BIT   b7
#define AIF_COMM_DATA_BIT  b6

//  o c _ a i f _ c o m _ o u t p _ b i t
//
//  Communication to the AIF board is performed via a bit on the normal I/O board
//  output drivers, which are updated 300 timer per second.  The AIF com routine,
//  which is called 300 times per second, just *before* the outputs drivers update,
//  will place here the next bit to be sent to the AIF board.
//  NOTE: This particular outp data is NOT subject to direct io control of any kind.

//  >>> Now used for MOV comm.  No longer sends data to AIF board.

extern uint8_t  bb_ring_comm_outp_data;

#define OUTP_DATA_TO_AIF   0x80



//#pragma memory = default




//#pragma function=banked



//---------------------------------------------------------------------------------------
//  b b P w r U p I n i t 0 B i t B a n g U a r t s   (call before timer interrupts enabled)
//
//  This function performs pwr-up initialization of the bit-bang communications system.
//  
//---------------------------------------------------------------------------------------

void bbPwrUpInit0BitBangUarts( void );



//---------------------------------------------------------------------------------------
//  b b W r i t e X m i t D a t a R e g
//
//  Write the indicated byte to the indicated "bit bang" software UART transmit data
//  register.  Writing a byte here puts the indicated byte into the "XmitDataReg", but
//  also clears the bit that indicates the register is empty (it no longer is) and
//  clears the Xmit Complete status bit, etc.  The caller should first verify that the
//  register is empty by checking the "Xmit Data Register Empty" status bit.
//---------------------------------------------------------------------------------------

//  NOTE: "monitor" routine disables interrupts on entry, re-enables on exit
void bbWriteXmitDataReg( bbUart_t *Uart, uint8_t ByteToSend );


//---------------------------------------------------------------------------------------
//  b b R e a d R c v D a t a R e g
//
//  Read the byte from the indicated "bit bang" software UART receive data register.
//  Reading retrieves the byte from the "RcvDataReg" and clears the associated status
//  bit that indicates the register is full (it no longer is).  The caller should first
//  verify that there is indeed a byte waiting in the Rcv Data Register by checking
//  for "Receive Data Register Full" status bit.
//---------------------------------------------------------------------------------------

//  NOTE: "monitor" routine disables interrupts on entry, re-enables on exit
uint8_t bbReadRcvDataReg( bbUart_t *Uart );


//---------------------------------------------------------------------------------------
//  b b R u n B i t B a n g U a r t S t a t e M a c h i n e 3 0 0 H z _ i s r
//
//  This function is called at a 300 Hz rate from an interrupt routine.  Before calling
//  this state machine the caller should update the Uart.TxdRxdStatus.RXD bit based on 
//  the current status of the RXD physical input pin.  After returning from this routine
//  the caller should examine Uart.TxdRxdStatus.TXD bit and set the physical output pin
//  accordingly.
//---------------------------------------------------------------------------------------

void bbRunBitBangUartStateMachine300Hz_isr( bbUart_t *Uart );




//#pragma function=default



#endif
/*  end of file  */


