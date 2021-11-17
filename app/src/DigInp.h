/* *********************************************************************** */
/*                                                                         */
/*                           D i g I n p . H                               */
/*                                                                         */
/*  This file supplies the digital input (interlocks) monitoring routines. */
/* *********************************************************************** */

#ifndef DIGINP_H
#define DIGINP_H




//   V A R I A B L E   D E C L A R A T I O N S

extern uint8_t shift_reg[3];		// 2 registers of digital inputs plus 1 input from AIF read 8x's = 3 shift regs of data.

extern uint8_t  shift_regs_abnormal_yn;    //  YES ==> sh_reg inputs not operating correctly (maybe MISO failure).

// ----------------------------------------------------------------------------------------------------------
//  d i g _ i n p u t s       (lower level access)
//
//  Note: high level control algorithms should generally consult the "input_status_flags" above.
//
//  These bit flags indicate the current debounced status of the various inputs.  As such, they are not
//  necessarily reliable indicators of the current state of the actual fryer devices, since the interlock
//  inputs are wired in series.  For example, the lack of signal on the drain switch input reflected here
//  should not be interpretted as an indication that the drain is open, since it is possible that the
//  drain is closed and that an interlock upstream has actually opened the circuit.
//
//  This LOGICAL ORDER word holds the current, debounced ready-to-use PTL status of the digital inputs.
//  The bits here are NOT in hardware connection order!  This is data that has already been processed 
//  from original NTL full-waved (pulsed) input samples to PTL logic status bits.  For example, a '1' bit 
//  in the "drain is closed" bit indicates that the drain is currently closed.  The values here may be
//  referenced directly, without any special check for which type of io board we have.
 
extern uint16_t dig_inputs;      //  Contains the most recent DEBOUNCED i/o board digital input status values

extern uint16_t dig_inputs_halfwave;  // bit = 1 ==> that input is only on halfwave (opto failed in one direction)
                                        //  NOTE: can get a momentary half wave for signals in transition

//  "Global" inputs -- common to both sides


//  Interlock/Monitor inputs for each side
#define  DINP_LEFT_HIGH_LIMIT_OK       b7
#define  DINP_LEFT_DRAIN_SW_IS_CLOSED  b6    //  Drain switch input or jumper wire
#define  DINP_LEFT_ELEMENTS_ARE_DOWN   b5
#define  DINP_LEFT_FAN_SW_CLOSED       b5    //  (fan pressure switch for gas same input as element tilt for elec)
#define  DINP_LEFT_IGN_MV_INP          b4 
                                      
#define  DINP_RIGHT_HIGH_LIMIT_OK      b3
#define  DINP_RIGHT_DRAIN_SW_IS_CLOSED b2    //  Drain switch input or jumper wire
#define  DINP_RIGHT_ELEMENTS_ARE_DOWN  b1
#define  DINP_RIGHT_FAN_SW_CLOSED      b1    //  (fan pressure switch for gas same input as element tilt for elec)
#define  DINP_RIGHT_IGN_MV_INP         b0


//  p w r _ f a i l _ w a r n i n g 
//  This flag indicates that a power loss *may* be imminent.  When the power switch is turned off, we lose
//  all 24 VAC monitor inputs immediately.  The 5 volt supply, however, continues to keep the controller 
//  powered and running for a second or so longer.  This should give us time to recognize the loss of the
//  24 VAC supply, so we can prepare for power down, as necessary, and avoid performing operations which
//  cannot tolerate interruption.  For example, we would not want to begin writing to the eeprom or 
//  updating the statistics record unless we have a reasonable expectation that such operations can 
//  be executed to completion.  
//
//  One trick here, however, is that we *could* lose power due to a blown 24 VAC fuse -- if the drain
//  switch were to short to chassis ground, for example.  In this case, the controller will presumeably
//  stay powered for quite some time after the 24 VAC monitor signal has vanished, since the loss in
//  this case is a blown fuse -- not the actual loss of the 24 VAC supply.  In this case, we would want
//  to resume eeprom writes and stats updates, etc. 
//
//  Our plan, then, is at the first sign of losing 24 VAC, we will presume a power loss is imminent.
//  However, if the controller is still running several seconds later, then we will change our 
//  assessment and interpret the loss of 24 VAC as an indication that the fuse is blown.  ("If I'm
//  still running this long after 24 VAC vanished, then it must have been a blown fuse.  If the 24 VAC
//  vanished because the power switch was turned off, the 5v supply would have died by now...")

extern uint8_t pwr_fail_warning __attribute__((section(".battBup_noinit")));          //  TRUE ==> Pwr failure may be imminent




//  i n p u t _ s t a t u s   f l a g s      (top level access)
//
//  These status flags indicate the current status of the interlock signals.
//
//  These high level flags may be considered very confident indicators of the conditions they describe.
//  Before asserting one of these flags, the low level routines will carefully analyze all of the inputs
//  in great detail, and will only indicate "drain_is_open" if it really is open -- having already
//  eliminated the possibility that the missing 24VAC from the drain circuit could be due to an 
//  open interlock earlier in the connection chain.
//
//  Each "high level" status signal has a corresponding sample counter that monitors and responds to
//  the lower level digital input status values.  This allows the high level status signals to incorporate
//  hysteresis, if necessary, and to accomodate a certain amount of noise or bounce in the inputs.
//
//  The code that maintains these status flags must consider the actual connection order of each signal
//  in the interlock chain: any "open" interlock signal prevents any assessment of interlocks further 
//  down the line.
//
//  Note that the lower level sample counts will only be incremented or decremented when we can actually
//  read the current status of that monitor input.  When we cannot read the status of a given input (because
//  an interlock ahead of it is open), it's count value will remain frozen, and consequently its status
//  flag will also remain frozen, in its last known state. 

//  Note: these flags are generally named as the "exceptions" to normal operation --
//  is "drain is open" is the exception -- "drain is closed" would be the normal condition.









/* *************************************************************
//  d i g _ i n p u t s   ( d e b o u n c e d )   h i s t o r i c a l   d a t a
//  These variables contain copies of the "dig_inputs" variable from 0ms, 50ms, and 100ms ago.
//  They may be used for any appropriate purpose, but their primary use is to construct logically sequenced
//  status values for the gas ignition inputs.  The gas ignition inputs are "series'd" in a specific interlock
//  order, but due to the fact that these inputs are optocoupled full-wave AC inputs, we need special
//  handling to preserve that logical order.  If interlock A feeds interlock B, then when we lose interlock
//  A we will also lose B.  However, due to the way the inputs are sampled, and due to slight variations
//  in the optocouplers, etc., we can actually end up seeing B go away before A -- and consequently would
//  falsely attribute the dropout to interlock B instead of A.  To avoid this, we will use the data
//  below to constuct a status byte of the gas inputs which uses artificial delays to improve the chances
//  that interlock signals come and go in the defined interlock order.
extern uint16_t  dig_inputs_0ms_ago;
extern uint16_t  dig_inputs_50ms_ago;
extern uint16_t  dig_inputs_100ms_ago;
**************************************************************** */


// ----------------------------------------------------------------------------------------------------------









// ----------------------------------------------------------------------------------------------------------






//  I o   B o a r d   S h i f t   R e g i s t e r   I n p u t s
//  We actually have just one shift register on the i/o board, but since we have 8 parallel inputs plus
//  the serial input to work with, we will read two bytes of information and pretend it is actually
//  two shift registers.  In reality, the 9th bit shifted in will be replicated in all 8 bits of
//  the second byte -- unless the signal applied to the serial input pin happens to be changing at
//  the moment we are actually clocking the data in.
// 
//                H   G   F   E   D   C   B   A                 H   G   F   E   D   C   B   A
//                |   |   |   |   |   |   |   |                 |   |   |   |   |   |   |   |
//            +-----------------------------------+   SER   +-----------------------------------+   SER 
//      <---  |       74LS165  shift register     |  <---   |       74LS165  shift register     |  <---
//            +-----------------------------------+         +-----------------------------------+
//              [ b15 b14 b13 b12 b11 b10 b9 b8 ]              [ b7 b6 b5 b4 b3 b2 b1 b0 ]
//
//
//                                      
//                      LOV Vat I/O Bd 
//                     ----------------   
//        b15  H       
//        b14  G       
//        b13  F       
//        b12  E       
//        b11  D       
//        b10  C       
//         b9  B       
//         b8  A       
//
//         b7  H       
//         b6  G
//         b5  F
//         b4  E
//         b3  D       Data from AIF Board*
//         b2  C
//         b1  B
//         b0  A
//
//        SER IN       Clk from AIF Board*

//  *The Clk signal from the AIF Board is read in as a "17th bit" on the Serial Input pin
//  of the second shift register.  As we read the shift registers in, we'll copy the 
//  AIF Data and Clk signals into a dedicated variable.  This lets us retain just a 
//  16-bit variable for the inputs from the shift registers on the I/O board.
//  (We can read the final "17th bit" directly from the port pin, after clocking in the
//  other shift registers while clocking data out to the display drivers.)


//  Data read from the shift registers is Negative True Logic: when no AC is present on the optocouplers,
//  we read continuous 1's from them;  when AC *is* present, we read low pulses on the shift registers,
//  with high pulses at AC zero-crossings where the opto's momentarily cease conducting.
//
//  We generally convert the data to Positive True Logic as soon as possible after reading the shift registers.
//  Once converted to PTL, we see continuous 0's where no signal is present, and pulses of 1's where a signal
//  is present.  The J3 jumper input on the Std I/O Board, for example, is permanently grounded, which results
//  in continuous 1's when converted to PTL.  On the "stay live" boards, this input is open (probably will not
//  even have an optocoupler installed) and will be read as continuous 0's (PTL).
//
//
//  LOV I/O BD 

#define  IO_P8_SPARE_INP           0x8000    //  H
#define  IO_LEFT_HIGH_LIMIT_INP    0x4000    //  G
#define  IO_LEFT_DRAIN_INP         0x2000    //  F
// #define  IO_LEFT_PWR_SW_INP     0x1000    //  E
#define  IO_LEFT_IGN_MV_INP        0x0800    //  D  Monitoring GV from spark ignition module
#define  IO_LEFT_IGN_PV_INP        0x0400    //  C
#define  IO_LEFT_ELEMENTS_DOWN_INP 0x0200    //  B  This is same input as VAC SW interlock
// #define  IO_LEFT_VAC_SW         0x0200    //  B  This is same input as ELEMENTS DOWN interlock
// #define  IO_LEFT_PUMP_SW_INP    0x0100    //  A

#define  IO_AIF_COMM_DATA          0x0080    //  H * Comm Data received from AIF Filter Control Board
#define  IO_RIGHT_HIGH_LIMIT_INP   0x0040    //  G
#define  IO_RIGHT_DRAIN_INP        0x0020    //  F
// #define  IO_RIGHT_PWR_SW_INP    0x0010    //  E
#define  IO_RIGHT_IGN_MV_INP       0x0008    //  D
#define  IO_RIGHT_IGN_PV_INP       0x0004    //  C
#define  IO_RIGHT_ELEMENTS_DOWN_INP 0x0002   //  B  This is same input as VAC SW interlock
// #define  IO_RIGHT_VAC_SW        0x0002    //  B  This is same input as ELEMENTS DOWN interlock
// #define  IO_RIGHT_PUMP_SW_INP   0x0001    //  A

// Note: IO_AIF_COMM_CLK is connected to Serial Input of the second shift register on I/O board

//  AIF BOARD COMMUNICATIONS
//  The AIF-Clk and AIF-DataOut signals (data *in* to us) are read via the shift registers
//  on the I/O board.  The "do_aif_comm_300hz()" routine will sample the clock and data
//  inputs every 1/300th of a second, by examining the data in the aif_comm_inps variable,
//  which is updated by the routines that read the shift registers every 1/300th of a second.
#define  IO_AIF_COMM_DATA_SR1      0x80      //  Here is where shift reg rtns find data bit

     

//  N E G A T I V E   T R U E   L O G I C 
//  This constant identifies which outputs are hardware NTL.  All of the inputs we are dealing with
//  here are 50/60 Hz full-wave rectified signals which run through an optocoupler and are then
//  read by a shift register.  When no AC is present, the input to the shift register is pulled high
//  (steady high).  When AC *is* present, the optocoupler conducts to ground -- except for about 1ms
//  of "off" time at each zero crossing.  Consequently, all of these inputs are NTL (neg true logic)
//  since the presence of 0's indicates the presence of the signal.  However, these inputs require
//  additional special handling to accomodate the pulsed nature of the rectified ac signals.

#define  IO_INP_NTL_MASK   (0xFFFF)  



//  F U N C T I O N   P R O T O T Y P E S 

// #pragma function=banked

void pu_init0_digital_inp_sys( void );

void manually_assert_drain_is_open( vat_data_type *this_vat );
void manually_assert_drain_is_closed( vat_data_type *this_vat );

void upd_digital_inps_300hz( void );

// #pragma function=default


#endif // DIGINP_H

/*  end of file  */

