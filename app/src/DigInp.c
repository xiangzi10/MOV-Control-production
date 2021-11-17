/* *********************************************************************** */
/*                                                                         */
/*                           D i g I n p . C                               */
/*                                                                         */
/*  This file supplies the digital input (interlocks) monitoring routines. */
/* *********************************************************************** */


#define file_DigInp_c

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"    /*  Auto-detect / set fryer type  */
#include "Misc.h"        /*  "ones_count" routine...  */
#include "Analog.h"
#include "DigInp.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"
#include "bbBitBangUart.h"

#ifdef DEMO_SOFTWARE
#include "OutpCtrl.h"
#include "SysParms.h"
#endif

#include "SPI1_public.h"

/*  E X T E R N A L   V A R I A B L E S  */

//  s h i f t _ r e g [ ]   a r r a y

// >>> Update these comments.  cjv.
//  Shift register inputs -- read in by the do_ddrvr1_and_sh_reg_SPI_xfer_300hz routine while
//  shifting data out to ddrvr1...  "Shift regs abnormal" monitoring also performed by ddrvr routine.

uint8_t  shift_reg[3];		// 2 registers of digital inputs plus 1 input from AIF read 8x's = 3 shift regs of data.

uint8_t  shift_regs_abnormal_cnt;        //  300 hz: Incr only when all sh_reg bits = 0's; else decr.
#define SH_REGS_ABN_CNT_MAX        (30)
#define SH_REGS_ABN_ASSERT_TRUE     (4)      //  0-->4: Assert very quickly -- within about 14-15 ms
#define SH_REGS_ABN_ASSERT_FALSE    (0)      //  30-->0: Rescind slowly -- allow time for good readings to
                                             //           be debounced again before error disappears

uint8_t  shift_regs_abnormal_yn;    //  YES ==> sh_reg inputs not operating correctly (maybe MISO failure)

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
 
uint16_t dig_inputs;      //  Contains the most recent DEBOUNCED i/o board digital input status values

uint16_t dig_inputs_halfwave;  // bit = 1 ==> that input is only on halfwave (opto failed in one direction)
                                        //  NOTE: can get a momentary half wave for signals in transition

//  "Global" inputs -- common to both sides


//  Interlock/Monitor inputs for each side >>> Moved to include file.
//#define  DINP_LEFT_HIGH_LIMIT_OK       b7
//#define  DINP_LEFT_DRAIN_SW_IS_CLOSED  b6    //  Drain switch input or jumper wire
//#define  DINP_LEFT_ELEMENTS_ARE_DOWN   b5
//#define  DINP_LEFT_FAN_SW_CLOSED       b5    //  (fan pressure switch for gas same input as element tilt for elec)
//#define  DINP_LEFT_IGN_MV_INP          b4 
//                                      
//#define  DINP_RIGHT_HIGH_LIMIT_OK      b3
//#define  DINP_RIGHT_DRAIN_SW_IS_CLOSED b2    //  Drain switch input or jumper wire
//#define  DINP_RIGHT_ELEMENTS_ARE_DOWN  b1
//#define  DINP_RIGHT_FAN_SW_CLOSED      b1    //  (fan pressure switch for gas same input as element tilt for elec)
//#define  DINP_RIGHT_IGN_MV_INP         b0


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

uint16_t  pwr_fail_warning_cnt __attribute__((section(".battBup_noinit")));		//  Sample counter -- 300 hz -- counts "missing" 24 VAC signal

uint8_t  pwr_fail_warning __attribute__((section(".battBup_noinit")));          //  TRUE ==> Pwr failure may be imminent

//  We will copy information from the general shift register bytes into our own local copy for processing.
uint16_t io_bd_inputs;



/*   static V A R I A B L E   D E C L A R A T I O N S    */

//  M i d d l e   L e v e l   I n p u t   S t a t u s   M o n i t o r i n g

/*  These signal counts help avoid signalling an error immediately when the mech high limit
 *  or drain inputs show fault conditions, since these signals may be lost due to other conditions
 *  (pwr switch just turned off, fuse blown, some other interlock ahead of this one opening up...)
 *
 *  The primary purpose of these counters are to avoid the spurious "MECH HIGH LIMIT" errors we get 
 *  when the power switch is turned off and the controller keeps running for a few more seconds after 
 *  the 24VAC drops out.  If the high limit or drain switch DOES open up, the *hardware* interlock circuits
 *  will immediately turn all heating circuits off, while the counts here will be incremented (every 50 ms)
 *  up to some maximum value.  As soon as the count reaches a certain threshold value (probably < 1 second),
 *  the software will recognize the signal change and will update the status flag appropriately.
 *
 *  NOTE: The low level digital input bits are updated 300 times per second (every 3.33ms), while the
 *  higher level flag variables ("drain_is_open", "mech_high_limit_is_open", etc.) are updated 20 times
 *  per second (every 50 ms).
 *
 *  By using counters rather than simply on/off flags, we can implement  hysteresis for the input signal,
 *  greatly reducing the chances that the status value could continuously alternate between two states when 
 *  we have a noisy input signal, or on a momentary signal disconnect, etc.
 *
 *  The counters also let us individually control the response speed the closed-to-open transition and 
 *  the open-to-closed transitions.  For example, we might design a very quick response to the drain 
 *  going from closed to open, while designing a slower, more assured response for an open drain 
 *  going to the closed position.
 *  
 *  Note that the status counts will only be incremented or decremented when we can actually read
 *  the current status of that monitor input.  When we cannot read the status of a given input (because
 *  an interlock ahead of it is open), it's count value will remain frozen, and consequently its status
 *  flag will also remain frozen, in its last know state.  */
 
// static  uint8_t  fuse_24vac_is_open_cnt; >>> could find no use in code other than setting to initial value in DigInp.c.  cjv.


static  uint8_t  left_high_limit_is_open_cnt;      

static  uint8_t  left_drain_sw_is_open_cnt;

static  uint8_t  left_elements_up_or_no_draft_cnt; //  Element tilt switch and draft vacuum switch
                                                       //  share the same input.  "Open" ==> bad

static  uint8_t  left_ign_mv_cnt;        //  Debouncing for MV input -- gas fryers



static  uint8_t  right_high_limit_is_open_cnt;      

static  uint8_t  right_drain_sw_is_open_cnt;

static  uint8_t  right_elements_up_or_no_draft_cnt;

static  uint8_t  right_ign_mv_cnt;





//  L o w e s t   L e v e l  --  3 0 0   H z   I n p u t   " H i t "   C o u n t e r s
//  Because most of the inputs we monitor are actually pulsed signals from optocoupler chips, we need
//  special handling in order to decide whether each signal is present or not.  In addition, we are hoping
//  to still function correctly with optocouplers that fail in one direction while still working in the
//  other direction.
//
//  The shift registers are read 300 times per second by the 300 Hz interrupt routine, at the same time
//  the ddrvr1 display driver is updated.  Since the optocouplers are working with AC inputs, we have to
//  expect loss of signal if we happen to read the shift registers while the AC input is at zero-crossing.
//  Based on notes from Lab Notebook 151, page 24, this zero-crossing dropout period may be about 1.05mS wide.
//  (not based on a big study -- just a typical value)
//
//  Typical Full Wave Performance  (300 Hz Sampling)
//   60 Hz:  0 1 1 1 1 0 1 1 1 1 0 1 1 1 1 0      Can catch zero crossings every 5th reading (1 crossing per wave)
//   50 Hz:  0 1 1 0 1 1 0 1 1 0 1 1 0 1 1 0      Can catch zero crossings every 3rd reading (both crossings/wave)
//  ==> Can only get a single '0' at a time -- can't get two 0's in a row
//  ==> Can expect four 1's in a row at 60 Hz, only two 1's in a row at 50 Hz
//
//  Typical Half Wave Performance  (300 Hz Sampling)
//   60 Hz:  0 1 1 0 0 0 1 1 0 0 0 1 1 0 0 0      Can catch zero crossings every 5th reading
//   50 Hz:  0 1 1 0 0 0 0 1 1 0 0 0 0 1 1 0      Can catch zero crossings every 3rd reading
//  ==> Can get three 0's in a row at 60 Hz, or four 0's in a row at 50 Hz
//  ==> Can only expect two 1's in a row at either 60 Hz or 50 Hz
//
//  (Note: I believe the above illustrations represent worst case scenarios.  
//   If the 300 Hz sampling does not happen to coincide with the zero-crossings, 
//   it is possible on full-wave to read continuous streams of 1's, with no 0's at all.)
//
//  Our processing of the inputs will be based on the following premise: if we do have AC present at the
//  opto, we can expect at both 50 hz and at 60 hz to have at least two consecutive '1' bits in a sample
//  of 7 or 8 300 hz readings -- even if the opto has failed in one direction.
//
//  The method to "debounce" the low level input data into high level status values is as follows:
//  - Debouncing will be performed using sample periods of seven or eight 300hz readings.
//  - If we see two consecutive '1' bits in the 7 or 8 readings, the debounced status will be set to 1.
//  - If *all* 7 or 8 readings in the sample are 0's, then the debounced status will be set to 0.
//  - If we see one or more '1' bits in the sample but not two in a row, we will retain the previous
//    status value (hysteresis: if input was "on" before, it will remain on; if "off", remains off).  
//
//  Note that if input is "off", a single 1 glitch will not toggle it on.  If the input is "on" 
//  (even half wave), a single 0 glitch cannot toggle it off.
//
//  We previously implemented a half-wave tolerant sampling method that had individual hit counters for
//  each individual input.  At the end of the sample period the debounced status of an input was set to
//  1 if the hit counter had registered 2 or more hits (not necessarily consecutive hits).  If the hit
//  counter didn't register any hits in the sample period, the debounced status was set to 0.  If exactly
//  one hit was counted, the debounced status was left unchanged.
//
//  The benefit of the "two consecutive 1's" method as outlined above is mainly reduced code size, reduced
//  RAM requirements, and faster execution time.  Since the monitoring is implemented as a series of
//  AND and OR operations, we can essentially debounce 8 or 16 inputs at the same time, compared to the
//  "hit count" method where each individual input had its own counter, its own block of code to monitor
//  and update, etc.  With the byte-wide AND and OR functions of the "two consecutive 1's" method, we can 
//  debounce 8 inputs with the same resources it takes to debounce 1.  We can debounce 16 inputs with the 
//  same resources it takes to debounce 9.  With the "hit count" method, each additional input requires 
//  additional code, RAM, and execution time.


//  d i g _ i n p _ r d g
//  This variables holds a single, non-debounced reading of the digital inputs port (shift registers),
//  with all inputs arranged in *logical* order (not hardware order), and converted to Positive True Logic 
//  by exclusive-or'ing the port reading with the IO_x_INP_NTL_MASK.  For any bit in "dig_inp_rdg",
//  a "1" indicates the condition is "true", and a "0" indicates it is false. 
uint16_t  dig_inp_rdg;           //  The CURRENT (most recent) reading  (PTL) 

uint16_t  prev_dig_inp_rdg;      //  The reading from 1/300th second ago


//  s a m p l e   a c c u m u l a t o r s
//  These bit flags are reset at the start of each 7- or 8-reading sample period.
//  These variables use the same bit definitions as the "dig_inputs" variable (DINP_DRAIN_IS_CLOSED, etc).
//
//  NOTE: the "consecutive 1's" and "consecutive 0's" variables are updated every 300 hz based on the
//  current dig_inp_rdg and the prev_dig_inp_rdg from 1/300th second earlier.  For the very first reading
//  in the sample period, this function is actually tied to the last reading from the previous period.

uint16_t  consec_1s_this_sample;      //  1 bit here only if 1's were read in two consecutive 300hz readings
     
uint16_t  any_1s_this_sample;         //  1 bit here if *any* 1 bit was read during the current sample period

uint16_t  consec_0s_this_sample;      //  1 bit here only if 0's were read in two consecutive 300hz readings
                                        //  (two consec 0's in an "on" input is a sign of a half-wave failure)

//  H a l f - w a v e   D e t e c t i o n 
//  The current digital inputs processing routines are able to correctly tolerate the half-wave AC inputs
//  that occur when an opto-coupler fails in one direction.  As long as at least one direction of the
//  opto continues to work, the routines will be able to accurately detect the presence of the AC signal.
//  For diagnostic purposes, however, we would like to track which inputs are suspected of being failed
//  in one direction.  We do this by looking for inputs which are considered "on" but which exibit
//  consecutive 0 bits when sampled at 300 hz.  A full-wave AC input, 50 or 60 hz, should never exhibit
//  two consecutive 0 readings in a row.  See the upd_digital_inps_300hz routine below for details.
uint16_t  halfwave_this_sample;
uint16_t  halfwave_prev_sample;


static uint8_t  dig_inputs_upd_cnt;       //  Used to track sample periods, trigger history updates every 50 ms 


//  A u t o - D e t e c t   V a r i a b l e s 
//  Code in this module automatically detects whether we are running in a Gas or Electric fryer,
//  and whether or not we are running with a Hard Power Switch or Soft Power Switch system.
//  These variables assist in those autodetection functions.
    

/* *******************************************************     
//  a u t o d e t e c t _ o f e _ c n t
//  This count is used for a single Gas or Electric autodetection period at power up.  Since the signature
//  for an Electric fryer involves hardwiring the Fan Sensor and MV inputs, we can only perform the Gas/Electric
//  autodetection at startup, before the fan and ignition module are in use.
//  
//  The cnt below is started at a "neutral" value at each power up, and the dig_inp_fryer_type_detect variable
//  is initialized to "Unknown".  Until a determination is made, the count below is updated each time we 
//  complete a new "sample" period with the 24 VAC opto-coupled digital inputs (every 7th or 8th 300 Hz 
//  interrupt) -- provided the signature can be tested (i.e. 24V fuse is good, high limit good, drain is
//  closed, and power switch interlock is good).  
//
//  The count is incremented (up to a maximum value) when a signature for an OFE (Electric fryer) is detected,
//  and is decremented when that signature is not detected.  If the cnt reaches an "assert OFE" threshold, then
//  the dig_inp_fryer_type_detect variable is changed from "unknown" to "ofe" and the fryer type autodetection
//  activity is discontinued.  If the cnt drops to an "assert ofg" level, then the dig_inp_fryer_type_detect
//  variable is set to "ofg" and detection is discontinued.
//
//  Code in the main loop will monitor dig_inp_fryer_type_detect, and will update the value of sys.fryer_type
//  if the detection result is different than the values already stored in sys.fryer_type.
//
//  Note that this autodetection can only proceed if all interlocks leading up to the fan sensor are good.
//  Consequently, the autodetection determination can be postponed indefinitely, waiting on the interlocks
//  to be satisfied.  The rest of the fryer code operates based on the sys.fryer_type setting, however,
//  and nothing really happens anyway if the drain or high limit is open.

static uint8_t  autodetect_ofe_cnt;    //  One-time detection each power up

//  Cnt is updated every 7th or 8th 300hz interrupt.  40 updates per second.
//  We'll start at 30, and will assert OFE if we increment to 60, or OFG if we decrement to 0.
//  Determination should only take about 3/4 second once interlocks are satisfied.
#define OFE_CNT_ASSERT_OFE    (60)
#define OFE_CNT_NEUTRAL_START (30)
#define OFE_CNT_ASSERT_OFG    (0)
********************************************************** */


//  These definitions are set up for a 20hz sampling rate.  In a perfect, noiseless system, the number of
//  counts from 0 to "assert true" is how many samples it takes to go from "good" to "bad" condition.
//  The number of counts from "max" down to "assert false" is how long it takes to go from "bad" to "good" again.
//  The *absolute minimum* hysteresis is the number of counts between "assert true" and "assert false", while
//  the normal hysteresis is as described above: (0 to true) in one direction, and (max to false) in the other.
//  The "assert yes" count should always be greater than (or equal to) the "assert no" count.

// >>> Not used by DigInp.c other than setting initial value of fuse_24vac_is_open_cnt.  cjv.
//#define FUSE_24VAC_IS_OPEN_CNT_MAX      (60)
//#define FUSE_24VAC_IS_OPEN_ASSERT_TRUE  (40)      /*  0..40 = wait 2 seconds to assert "fuse is blown"  */
//#define FUSE_24VAC_IS_OPEN_ASSERT_FALSE (20)      /*  60..20 = 2 seconds to rescind  */
//#define FUSE_24VAC_IS_OPEN_NEUTRAL_START (30)     //  Start out asserting neither one


//  The High Limit, Drain, and Pwr Sw Interlock are in series (in that order) after the fuse
#define HIGH_LIMIT_IS_OPEN_CNT_MAX       (30)
#define HIGH_LIMIT_IS_OPEN_ASSERT_TRUE   (20) /*  0..20 =  1 second to assert "high limit is open"  */
#define HIGH_LIMIT_IS_OPEN_ASSERT_FALSE  (10) /*  30..10 = 1 second to return to "high limit ok"  */
#define HIGH_LIMIT_IS_OPEN_NEUTRAL_START (15) //  Start out asserting neither one

#define DRAIN_SW_IS_OPEN_CNT_MAX           (30)
#define DRAIN_SW_IS_OPEN_ASSERT_TRUE       (20)      /*  0..20 = 1 second to assert "drain is open"  */
#define DRAIN_SW_IS_OPEN_ASSERT_FALSE      (10)      /*  30..10 = 1 second to return to "drain closed" */
#define DRAIN_SW_IS_OPEN_NEUTRAL_START     (15)      //  Start out asserting neither one

#define ELEMENTS_UP_OR_NO_DRAFT_MAX     (30)
#define ELEMENTS_UP_OR_NO_DRAFT_ASSERT_TRUE   (20) //  0..20 = 1 sec to assert "elements up" / "no draft"
#define ELEMENTS_UP_OR_NO_DRAFT_ASSERT_FALSE  (10) //  30..10 = 1 sec to assert "elements down" / "draft good"
#define ELEMENTS_UP_OR_NO_DRAFT_NEUTRAL_START (15) //  Start out asserting neither one


//  Ignition Module is essentially wired in series with interlocks (at end of the
//  interlock chain) but if any interlock opens up we KNOW we lose power to the 
//  ignition module so in this case we DO want to continue updating MV status -- 
//  so we see MV lost -- not freeze it like we do with other downstream interlock
//  inputs when an upstream interlock opens up.

// Original values on HC11 design:

// #define IGN_MV_CNT_MAX                  (15)
// #define IGN_MV_ASSERT_TRUE              (10)       //  0..10 = 1/2 second to assert MV input detected
// #define IGN_MV_ASSERT_FALSE             (5)        //  15..5 = 1/2 second to assert MV input lost
// # define IGN_MV_NEUTRAL_START            (7)        //  Start out asserting neither one

// Extend max value so that FAN loss is detected before MV loss.

#define IGN_MV_CNT_MAX                  (30)
#define IGN_MV_ASSERT_TRUE              (10)       //  0..10 = 1/2 second to assert MV input detected
#define IGN_MV_ASSERT_FALSE             (5)        //  15..5 = 1/2 second to assert MV input lost
#define IGN_MV_NEUTRAL_START            (7)        //  Start out asserting neither one



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( DigInp_Code )

// #pragma function=banked


/*---------------------------------------------------------------------------------------
*  p u _ i n i t _ d i g i t a l _ i n p _ s y s   (called BEFORE interrupts are enabled)
*
*  This routine takes care of initializing the digital inputs system and all 
*  related variables.  The Main Block initialization should have already set
*  the data directions for the digital inputs.
*--------------------------------------------------------------------------------------*/

void pu_init0_digital_inp_sys( void )

     {
     //  Start out assuming the shift register inputs are okay
     shift_regs_abnormal_cnt = 0;
     shift_regs_abnormal_yn = YN_NO;

     /*  Start out with all inputs logic 0  */
     dig_inputs = 0;
     dig_inputs_halfwave = 0;

     /*  Start out with debounced inputs = 0 also...  */
     dig_inputs_upd_cnt = 0;
     dig_inp_rdg = 0;
     prev_dig_inp_rdg = 0;

     //  Reset all the 300hz sample accumuators
     consec_1s_this_sample  = 0;
     consec_0s_this_sample  = 0;
     any_1s_this_sample     = 0;

     halfwave_this_sample   = 0;
     halfwave_prev_sample   = 0;     
     
     /*  Reset the power fail monitor flags  */
     pwr_fail_warning_cnt = 0;
     pwr_fail_warning = FALSE;

     //  Start the low-level input status tracking variables at values in the middle of their hysterisis
     //  bands, so that initially the counts do not assert TRUE or FALSE -- they retain the previous status
     //  value from the capacitor backed-up RAM (if we actually lost power) or from the values we had
     //  just seconds ago in the -OFF- state just before the power switch was turned to ON.

	  // >>> Not used by code anywhere else in project.  cjv.
	  //     fuse_24vac_is_open_cnt = FUSE_24VAC_IS_OPEN_NEUTRAL_START;

     left_high_limit_is_open_cnt = HIGH_LIMIT_IS_OPEN_NEUTRAL_START;
     left_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_NEUTRAL_START;
     left_elements_up_or_no_draft_cnt = ELEMENTS_UP_OR_NO_DRAFT_NEUTRAL_START;
     left_ign_mv_cnt = IGN_MV_NEUTRAL_START;

     right_high_limit_is_open_cnt = HIGH_LIMIT_IS_OPEN_NEUTRAL_START;
     right_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_NEUTRAL_START;
     right_elements_up_or_no_draft_cnt = ELEMENTS_UP_OR_NO_DRAFT_NEUTRAL_START;
     right_ign_mv_cnt = IGN_MV_NEUTRAL_START;


     //  DON'T reset the high-level input status flags -- retain value from battery backed RAM.
     //  If we do a soft pwr up, we maintain "continuity" on these inputs rather than momentarily
     //  resetting them to "off" and then returning to "on" states.  Regardless, we should
     //  quickly settle to real, present values, especially since we start at neutral count values.
     // >>> input_status_flags = 0;

     }


//---------------------------------------------------------------------------------------
//  m a n u a l l y _ a s s e r t _ d r a i n _ i s _ o p e n 
//  m a n u a l l y _ a s s e r t _ d r a i n _ i s _ c l o s e d
//
//  When the High Limit input is tripped, we can no longer read the drain switch input.
//  The drain status essentially remains stuck at its last known value.
//
//  This poses a problem when the user is filtering, because the control would otherwise
//  be stuck indefinitely on a "close drain" or "open drain" prompt.
//
//  When we know we cannot read the drain switch input, we will allow the user io to
//  confirm whether the drain is currently open or closed, and this routine will then
//  set the drain status appropriately.  Since we are in a situation where we cannot
//  read the drain switch input, the manually asserted status will remain until we 
//  manually assert the other status, or until we are able to read the input again
//  (i.e. after the high limit is reset).
//
//---------------------------------------------------------------------------------------

void manually_assert_drain_is_open( vat_data_type *this_vat )
     {
     //  Assert that the drain is open at all levels, lowest to highest
     if ( this_vat == &left_vat )
          {
          left_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_ASSERT_TRUE;
          BIT_SET( left_vat.input_status, fm_DRAIN_SW_IS_OPEN );
          }

     else {
          right_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_ASSERT_TRUE;
          BIT_SET( right_vat.input_status, fm_DRAIN_SW_IS_OPEN );
          }     
     }


void manually_assert_drain_is_closed( vat_data_type *this_vat )
     {
     //  Assert that the drain is open at all levels, lowest to highest
     if ( this_vat == &left_vat )
          {
          left_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_ASSERT_FALSE;
          BIT_CLEAR( left_vat.input_status, fm_DRAIN_SW_IS_OPEN );
          }

     else {
          right_drain_sw_is_open_cnt = DRAIN_SW_IS_OPEN_ASSERT_FALSE;
          BIT_CLEAR( right_vat.input_status, fm_DRAIN_SW_IS_OPEN );
          }     
     }


//-----------------------------------------------------------------------------------------------------------
//  u p d _ i n p _ s t a t u s _ f l a g s _ 2 0 h z
//
//  This routine examines the current status of the interlock chain inputs and updates the status flags
//  appropriately.
//
//  Since the interlocks are chained in series, we cannot reliably read the status of any interlock further
//  down the line from any "open" interlock.  If the high limit has opened up, for example, we cannot 
//  determine whether the drain is currently open or closed, or whether the power switch is on or off.
//
//  In interrogating the current status of the interlock inputs, we will simply leave the status of "unreadable"
//  inputs in their last known position.  If the drain was closed when the high limit opened up, for example,
//  we will simply assume that the drain is still in the closed position -- we can't tell for sure until the
//  high limit is closed again so we can resume reading the true status of the drain switch.
//-----------------------------------------------------------------------------------------------------------

static void upd_inp_status_flags_20hz( void )
     {
     //  NOTE: If the "shift_regs_abnormal_yn" is YES, we don't even call this routine because the
     //  current readings from the shift register are presumed to be shorted to ground.  In this case,
     //  the high level status variables will remain frozen in their last known state, even though we
     //  continue to read and update the low level digital inputs.  The shift regs abnormal situation
     //  will generate a system error, however, so we don't have to worry about the unreadable inputs
     //  causing and operational problems.
     

     //  I n t e r l o c k   C h a i n   M o n i t o r   I n p u t s
     //  These 24 volt ac interlock monitor circuits are connected in series.  If one of the interlocks
     //  opens up, then we cannot ascertain the status of any interlock further down the line.
     //
     //  Note: we need to use a counter to trigger each of the 24 vac monitor status flags in order to
     //  delay error activation a bit rather than triggering off the debounced digital input directly.  
     //  The 24 VAC gets turned off immediately when the power switch is turned off, but the controller 
     //  usually runs for another 1 or 2 seconds -- until the DC power supply bleeds down.  Without this
     //  special handling, we might report and log an error every time the power is turned off. 
     //  However, since the high limit and drain error counts can only increment when the 24VAC input
     //  is good, we don't need to worry about them incrementing to error levels during the power
     //  off transition (since the 24VAC disappears).  Consequently, we can use lower trigger thresholds
     //  -- which result in faster response -- for high limit and drain errors.


     //  ==========================  L o w   L e v e l   D e b o u n c e  ==========================

     //  ----- 2 4   V A C ? ----- 
     //  Check the 24 VAC at the start of the interlock chain.  If we don't see 24 VAC at the start of
     //  the chain, we won't be able to read any of the interlocks further down the line.  No 24 VAC 
     //  probably means the fuse is blown.  If it was a transformer failure, or the transformer wasn't
     //  plugged in, then our DC supply would be down, and the controller would not be running. 
     //
     //  NOTE:  Missing 24 VAC may indicate we just now lost power -- ie AC not coming in on the line cord
     //  anymore, and we're still running (for a short time, anyway) just on the 5v pwr supply reserve.
     //  (Losing 24 VAC may be a very 'normal' condition -- not necessarily a blown fuse.)


     //  ****************************  L E F T   S I D E  ****************************


     //  ----- M E C H   H L ? -----
     //  Since 24 VAC is good, we can check the next one down the line: Mech High Limit 
     if ( dig_inputs & DINP_LEFT_HIGH_LIMIT_OK )
          {
          //  MECH HIGH LIMIT INPUT GOOD -- decrement the "open" counter
          if ( left_high_limit_is_open_cnt > 0 ) 
               left_high_limit_is_open_cnt--;

          //  ----- D R A I N ? -----
          //  Since the Mech High Limit is good, we can check the DRAIN switch input
          if ( dig_inputs & DINP_LEFT_DRAIN_SW_IS_CLOSED )
               {  
               //  DRAIN INPUT GOOD -- decrement "open" counter
               if ( left_drain_sw_is_open_cnt > 0 ) 
                    left_drain_sw_is_open_cnt--;

               //  ----- E L E M E N T S / V A C   S W ? -----
               //  Since the Drain was good, we can check the "elements down" interlock
               //  (same as the vacuum switch input on gas fryers...)
               if ( dig_inputs & DINP_LEFT_ELEMENTS_ARE_DOWN )
                    {  
                    if ( left_elements_up_or_no_draft_cnt > 0 ) 
                         left_elements_up_or_no_draft_cnt--;
                    }
               else {  
                    if ( left_elements_up_or_no_draft_cnt < ELEMENTS_UP_OR_NO_DRAFT_MAX ) 
                         left_elements_up_or_no_draft_cnt++;
                    }
               }
          else {  
               //  DRAIN INPUT BAD -- increment the "open" counter
               if ( left_drain_sw_is_open_cnt < DRAIN_SW_IS_OPEN_CNT_MAX ) 
                    left_drain_sw_is_open_cnt++;
               //  (If drain open, we can't read status of Elements Down / Vac Sw input)
               }
          }
     else {  
          //  MECH HIGH LIMIT INPUT BAD -- increment the "open" counter
          if ( left_high_limit_is_open_cnt < HIGH_LIMIT_IS_OPEN_CNT_MAX ) 
               left_high_limit_is_open_cnt++;
          //  (If mech high limit input bad, we can't read the drain switch or the pwr switch)
          }

     //  Ignition module MV input
     if ( dig_inputs & DINP_LEFT_IGN_MV_INP )
          {  
          if ( left_ign_mv_cnt < IGN_MV_CNT_MAX ) 
               left_ign_mv_cnt++;
          }
     else {  
          if ( left_ign_mv_cnt > 0 ) 
               left_ign_mv_cnt--;
          }

     


     //  ****************************  R I G H T   S I D E  ****************************


     //  ----- M E C H   H L ? -----
     //  Since 24 VAC is good, we can check the next one down the line: Mech High Limit 
     if ( dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK )
          {
          //  MECH HIGH LIMIT INPUT GOOD -- decrement the "open" counter
          if ( right_high_limit_is_open_cnt > 0 ) 
               right_high_limit_is_open_cnt--;

          //  ----- D R A I N ? -----
          //  Since the Mech High Limit is good, we can check the DRAIN switch input
          if ( dig_inputs & DINP_RIGHT_DRAIN_SW_IS_CLOSED )
               {  
               //  DRAIN INPUT GOOD -- decrement "open" counter
               if ( right_drain_sw_is_open_cnt > 0 ) 
                    right_drain_sw_is_open_cnt--;

               //  ----- E L E M E N T S / V A C   S W ? -----
               //  Since the Drain was good, we can check the "elements down" interlock
               //  (same as the vacuum switch input on gas fryers...)
               if ( dig_inputs & DINP_RIGHT_ELEMENTS_ARE_DOWN )
                    {  
                    if ( right_elements_up_or_no_draft_cnt > 0 ) 
                         right_elements_up_or_no_draft_cnt--;
                    }
               else {  
                    if ( right_elements_up_or_no_draft_cnt < ELEMENTS_UP_OR_NO_DRAFT_MAX ) 
                         right_elements_up_or_no_draft_cnt++;
                    }
               }
          else {  
               //  DRAIN INPUT BAD -- increment the "open" counter
               if ( right_drain_sw_is_open_cnt < DRAIN_SW_IS_OPEN_CNT_MAX ) 
                    right_drain_sw_is_open_cnt++;
               }
          }
     else {  
          //  MECH HIGH LIMIT INPUT BAD -- increment the "open" counter
          if ( right_high_limit_is_open_cnt < HIGH_LIMIT_IS_OPEN_CNT_MAX ) 
               right_high_limit_is_open_cnt++;
          //  (If mech high limit input bad, we can't read the drain switch or the pwr switch)
          }

     //  Ignition module MV input
     if ( dig_inputs & DINP_RIGHT_IGN_MV_INP )
          {  
          if ( right_ign_mv_cnt < IGN_MV_CNT_MAX ) 
               right_ign_mv_cnt++;
          }
     else {  
          if ( right_ign_mv_cnt > 0 ) 
               right_ign_mv_cnt--;
          }


     //  ============================  H i g h   L e v e l   S t a t u s  ============================

     //  I n p u t   S t a t u s   F l a g s
     //  Note: the error monitoring code above recognizes the series connection of the interlocks and won't
     //  alter the error count of a interlock "i" when it sees interlock "i-1" ahead of it is open.
     //  However, if interlock "i" went to error condition before "i-1" opened up, then that error status
     //  will be retained -- as is -- until interlock "i-1" is good again, so that interlock "i" can be
     //  evaluated.  Consequently, it is possible to have status flags set for multiple interlocks in the 
     //  chain, provided the conditions activate from last to first order.

     //  NOTE: If a particular feature is not available on this I/O board, the code above
     //        will hold the corresponding count in the "normal" or "good" condition.

     //  L e f t   S i d e
     //  High Limit status...
     if ( left_high_limit_is_open_cnt >= HIGH_LIMIT_IS_OPEN_ASSERT_TRUE )
          BIT_SET( left_vat.input_status, fm_HIGH_LIMIT_IS_OPEN );
     else if ( left_high_limit_is_open_cnt <= HIGH_LIMIT_IS_OPEN_ASSERT_FALSE )
          BIT_CLEAR( left_vat.input_status, fm_HIGH_LIMIT_IS_OPEN );

     //  "Drain is Open" status... (Actual drain jumper or switch input)
     if ( left_drain_sw_is_open_cnt >= DRAIN_SW_IS_OPEN_ASSERT_TRUE )
          BIT_SET( left_vat.input_status, fm_DRAIN_SW_IS_OPEN );
     else if ( left_drain_sw_is_open_cnt <= DRAIN_SW_IS_OPEN_ASSERT_FALSE )
          BIT_CLEAR( left_vat.input_status, fm_DRAIN_SW_IS_OPEN );

     //  "Elements are Up" status... (Electric Fryers) or "No Draft" (Gas Fryers)
     if ( left_elements_up_or_no_draft_cnt >= ELEMENTS_UP_OR_NO_DRAFT_ASSERT_TRUE )
          BIT_SET( left_vat.input_status, fm_ELEMENTS_UP_OR_NO_DRAFT );
     else if ( left_elements_up_or_no_draft_cnt <= ELEMENTS_UP_OR_NO_DRAFT_ASSERT_FALSE )
          BIT_CLEAR( left_vat.input_status, fm_ELEMENTS_UP_OR_NO_DRAFT );

     //  Ignition MV input (pilot flame detect)
     if ( left_ign_mv_cnt >= IGN_MV_ASSERT_TRUE )
          BIT_SET( left_vat.input_status, fm_GAS_IGN_MV_INP );
     else if ( left_ign_mv_cnt <= IGN_MV_ASSERT_FALSE )
          BIT_CLEAR( left_vat.input_status, fm_GAS_IGN_MV_INP );


     //  R i g h t   S i d e
     //  High Limit status...
     if ( right_high_limit_is_open_cnt >= HIGH_LIMIT_IS_OPEN_ASSERT_TRUE )
          BIT_SET( right_vat.input_status, fm_HIGH_LIMIT_IS_OPEN );
     else if ( right_high_limit_is_open_cnt <= HIGH_LIMIT_IS_OPEN_ASSERT_FALSE )
          BIT_CLEAR( right_vat.input_status, fm_HIGH_LIMIT_IS_OPEN );

     //  "Drain is Open" status...
     if ( right_drain_sw_is_open_cnt >= DRAIN_SW_IS_OPEN_ASSERT_TRUE )
          BIT_SET( right_vat.input_status, fm_DRAIN_SW_IS_OPEN );
     else if ( right_drain_sw_is_open_cnt <= DRAIN_SW_IS_OPEN_ASSERT_FALSE )
          BIT_CLEAR( right_vat.input_status, fm_DRAIN_SW_IS_OPEN );

     //  "Elements are Up" status... (Electric Fryers)
     if ( right_elements_up_or_no_draft_cnt >= ELEMENTS_UP_OR_NO_DRAFT_ASSERT_TRUE )
          BIT_SET( right_vat.input_status, fm_ELEMENTS_UP_OR_NO_DRAFT );
     else if ( right_elements_up_or_no_draft_cnt <= ELEMENTS_UP_OR_NO_DRAFT_ASSERT_FALSE )
          BIT_CLEAR( right_vat.input_status, fm_ELEMENTS_UP_OR_NO_DRAFT );

     //  Ignition MV input (pilot flame detect)
     if ( right_ign_mv_cnt >= IGN_MV_ASSERT_TRUE )
          BIT_SET( right_vat.input_status, fm_GAS_IGN_MV_INP );
     else if ( right_ign_mv_cnt <= IGN_MV_ASSERT_FALSE )
          BIT_CLEAR( right_vat.input_status, fm_GAS_IGN_MV_INP );


     }


//-----------------------------------------------------------------------------------------------------------
//  u p d _ p w r _ f a i l _ s t a t u s _ f l a g s _ 3 0 0 h z
//
//  This routine examines the current status of the 24 VAC monitor input and updates the "power fail warning"
//  variables appropriately.
// 
//  The "power fail warning" is an unusual input in that it starts FALSE, transitions to TRUE at a certain
//  number of counts, then transitions back to FALSE if the counts continue to increase.  This is because
//  if we are still running when the counts hit the second threshold, it indicates that the loss of 24 VAC
//  signal was actually due to a blown fuse rather than the power switch being turned off.  If we were
//  experiencing a true power loss, the 5 volt supply would have died and stopped the controller before
//  the count had a chance to get to the second threshold.
// 
//  Note: if we get all the way through the "TRUE band" and count up far enough to assert FALSE again,
//  and then the 24 VAC signal re-appears, we will pass through the TRUE band again on the way back
//  to 0.  This will result in a second pwr fail warning as the signal reappears, but this shouldn't
//  hurt anything.
//----------------------------------------------------------------------------------------------------------- */

//  These definitions are set up for a 300 hz sampling rate.  In a perfect, noiseless system, the number of
//  counts from 0 to "assert true" is how many samples it takes to go from "normal" to "exception" condition.

#define PWR_FAIL_CNT_MAX           (1000)
#define PWR_FAIL_ASSERT_TRUE_LO_LMT    (10)      //  0..10 = 10/300 second (33 mS) to assert "pwr fail warning"
#define PWR_FAIL_ASSERT_TRUE_HI_LMT    (750)     //  10..750 = after 2.5 seconds, assume NOT pwr fail...

static void upd_pwr_fail_status_flags_300hz( void )
     {
     //  First of all, increment or decrement the sample counter, as appropriate.
     if ( dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK )
          {  
          //  24 VAC input signal present -- decrement the "pwr lost" counter
          if ( pwr_fail_warning_cnt > 0 ) 
               pwr_fail_warning_cnt--;
          }
     else {  
          //  24 VAC input signal NOT present -- increment the "pwr lost" counter
          if ( pwr_fail_warning_cnt < PWR_FAIL_CNT_MAX )
               pwr_fail_warning_cnt++;
          }

     //  The power fail warning flag is TRUE within a certain band of count values -- and otherwise
     //  is held FALSE at the low end and the high end.  See notes above for details.
     if ( (pwr_fail_warning_cnt >= PWR_FAIL_ASSERT_TRUE_LO_LMT) 
               && (pwr_fail_warning_cnt <= PWR_FAIL_ASSERT_TRUE_HI_LMT) )
          pwr_fail_warning = TRUE;
     else pwr_fail_warning = FALSE;
     }


/* *******************************************************************

//-----------------------------------------------------------------------------------------------------------
//  p e r f o r m _ a u t o d e t e c t _ f u n c t i o n s
//
//  This function should be called each time we update the "dig_inputs" variable (approx 40 times per sec).
//
//  This routine analyzes the digital inputs and looks for certain signatures which indicate whether we
//  are operating in a Gas (OFG) or Electric (OFE) fryer.  Results are communicated to the main loop via
//  the "dig_inp_fryer_type_detect" and "dig_inp_PWR_SW_detect" variables.  This routine does not
//  update any sys parameters directly.
//
//  Since the signature for an Electric fryer involves hardwiring the Fan Sensor and MV inputs, we can perform
//  the Gas/Electric autodetection ONLY at startup -- before the fan and ignition module are in use.  Note that
//  this autodetection can only proceed if all interlocks leading up to the fan sensor are good.  Consequently,
//  the autodetection determination can be postponed indefinitely, waiting on the interlocks to be satisfied.
//  The rest of the fryer code operates based on the sys.fryer_type setting, however, and nothing really 
//  happens anyway if the drain or high limit is open.
//
//  The Hard/Soft Power Switch status is continuously re-evaluated.  This assures that if some mistake occurs
//  and the wrong value is assumed (as if we have a bad connection to the I/O board), that the mistake will
//  automatically be corrected in a short time.  If we only detected at power up and for some reason we detected
//  a Hard Power Switch system when we actually had a Soft Power Switch, we would actually have to pull the plug
//  on the fryer to get it to re-evaluate, since the soft power switch is just a logic input to the controller 
//  and is essentially ignored by the controller when it is operating in Hard Power Switch mode.
//
//  Note: this routine is called from an interrupt routine.
//-----------------------------------------------------------------------------------------------------------

static void perform_autodetect_functions( void )
     {
     //  ------------------------- F r y e r   T y p e   A u t o d e t e c t -------------------------------
     //  Still doing auto-detect?  (Normally, just the first second or so after power-up.)
     //
     //  We need good signals on 24 VAC fuse, High Limit, and Drain Switch, & Pwr Sw Interlock inputs before
     //  we can perform the OFE/OFG autodetection.  If the user powers up with the drain open, or powers up 
     //  with high limit or 24 VAC fuse problems, then this autodetection process will just linger until 
     //  those inputs are satisfied -- and the dig_inp_fryer_type_detect will continue to indicate 
     //  "DIG_INP_FRYER_UNKNOWN".  In the meantime, the fryer will operate in its last known configuration,
     //  although it really won't be trying to do anything if the drain is open, or if the 24 VAC fuse is 
     //  blown or the high limit is overheated.
     //
     //  Once the autodetection code has been able to read a sufficient number of samples (which could be
     //  minutes or hours after power-up), it will decide what type of fryer the controller and io board 
     //  are installed in.  If the autodetected fryer type does not match the stored setting for fryer type
     //  (sys.fryer_type), the code in the main loop will call the appropriate routine to *CHANGE* the 
     //  sys.fryer_type setting to the newly discovered fryer type.
     if ( dig_inp_fryer_type_detect > DIG_INP_FRYER_MAX_VALUE )
          {
          //  If invalid, re-detect??? 
          dig_inp_fryer_type_detect = DIG_INP_FRYER_UNKNOWN;
          autodetect_ofe_cnt = OFE_CNT_NEUTRAL_START;
          }

     //  S t i l l   d o i n g   a u t o d e t e c t ?
     //  We start out as "unknown".  Autodetection function stops once we make a determination.
     if ( dig_inp_fryer_type_detect == DIG_INP_FRYER_UNKNOWN )
          {
          //  Need all interlocks ahead of the Fan sensor to be good.
          //  NOTE: we can't just check the Psw Interlock input by itself because on old boards that
          //  input is really just a hardwired connection to ground at the shift register.
          if ( (dig_inputs & DINP_DRAIN_IS_CLOSED) && (dig_inputs & DINP_PWR_SW_INTERLOCK) )
               {          
               //  Check for "ELECTRIC" board signature, increment count if we have another hit...
               //
               //  If this is an Induced Draft Gas fryer, we won't see FAN input until after fan is
               //  turned on, won't see MV input until ignition module is turned on and pilot flame 
               //  is ignited and sensed.  If we see FAN and MV, we should definitely see PV also.
               //
               //  However, Electric fryers will have the FAN input jumpered by a wire in the connector,
               //  and the MV input connected directly to 24VAC (sourced from drain interlock?).  
               //  If we see FAN and MV immediately at power up -- before we've turned the fan or 
               //  ignition module on -- and we see no PV, then we can conclude that this controller
               //  and io board are installed in an electric fryer.
               if ( (dig_inputs & DINP_DRAFT_FAN) && (dig_inputs & DINP_IGN_MOD_MV)
                          && !(dig_inputs & DINP_IGN_MOD_PV) )
                    autodetect_ofe_cnt++;
               else autodetect_ofe_cnt--;
                              
               //  A u t o d e t e c t   C o m p l e t e d ?
               //  See if we've reached either assertion threshold yet.  If so, we're done.
               //
               //  Note: Main Loop will monitor our autodetected value, and will update the system
               //  settings if needed (ie if we detect OFE, and the sys setting indicates OFG...)
               if ( autodetect_ofe_cnt >= OFE_CNT_ASSERT_OFE )  {
                    //  Looks like an ELECTRIC fryer
                    dig_inp_fryer_type_detect = DIG_INP_FRYER_OFE320;
                    }
               else if ( autodetect_ofe_cnt <= OFE_CNT_ASSERT_OFG )  {
                    //  Looks like a GAS fryer
                    dig_inp_fryer_type_detect = DIG_INP_FRYER_OFG320;
                    }
               }
          }

     }
******************************************************************* */


/*-----------------------------------------------------------------------------
 *  u p d _ d i g i t a l _ i n p s _ 3 0 0 h z
 *
 *
 *  Note: this routine is called from an interrupt routine.
 *-----------------------------------------------------------------------------*/

void upd_digital_inps_300hz( void )
{
	//  Get the digital input bits from the 4th and 5th shift register bytes.
	//  The shift registers are read in during ddrvr1 update, just before this routine is called.

	dig_inputs_upd_cnt++;

	// ------------------------ N o r m a l   I n p u t   M o n i t o r i n g --------------------------
	//  Fortunately, the INPUTS for OFG and OFE fryers are the same.  We can perform input monitoring
	//  even if the autodetection routines have not yet come up with a determination.

	//  Now "construct" a logic-order digital inputs reading from this data by assembling PTL-adjusted
	//  io board inputs into the logical order defined for the "dig_inputs" data words.
	prev_dig_inp_rdg = dig_inp_rdg;
	dig_inp_rdg = 0;

	// Read in 3 bytes of data from the I/O board shift registers (2 shift registers plus 1 extra input read 8xs)
	// into shift_reg[0-2].  Bytes are read in the order shift_reg[0],[1],[2].
	// Update the shift register abnormal status with the return value from SPI1Read...
	shift_regs_abnormal_yn = SPI1ReadDigitalInputs( &shift_reg[0] );
	
	//  Ring   C o m m u n i c a t i o n s   D a t a
	//  The Ring CLK signal is connected to the serial input of the second shift register.
	//  This AIF board CLK signal is read 8x's into shift_reg[2].
	bb_ring_comm_inps = 0;

	if ( (shift_reg[1] & IO_AIF_COMM_DATA_SR1) == 0 )  	//  Data In signal is already in shift reg
	{
		BIT_SET( bb_ring_comm_inps, AIF_COMM_DATA_BIT );    //  Save as Pos True Logic
	}

	if ( shift_reg[2] == 0 )   									//  Signal from optocoupler is Neg True Logic
	{
		BIT_SET( bb_ring_comm_inps, AIF_COMM_CLK_BIT );		//  Save as Pos True Logic
	}
// end rlh



	//  Split Vat I/O Board does not have "24v fuse" or "pwr sw interlock" input monitors.
	io_bd_inputs = (((uint16_t)shift_reg[0]<<8) + shift_reg[1]) ^ IO_INP_NTL_MASK;      //  Convert to Positive True Logic

	if ( io_bd_inputs & IO_LEFT_HIGH_LIMIT_INP )        BIT_SET( dig_inp_rdg, DINP_LEFT_HIGH_LIMIT_OK );
	if ( io_bd_inputs & IO_LEFT_DRAIN_INP )             BIT_SET( dig_inp_rdg, DINP_LEFT_DRAIN_SW_IS_CLOSED );
	//  Note: "Elements Down" input is "Fan Pressure" input for Gas fryers...
	if ( io_bd_inputs & IO_LEFT_ELEMENTS_DOWN_INP )     BIT_SET( dig_inp_rdg, DINP_LEFT_ELEMENTS_ARE_DOWN );
	if ( io_bd_inputs & IO_LEFT_IGN_MV_INP )            BIT_SET( dig_inp_rdg, DINP_LEFT_IGN_MV_INP );

	if ( io_bd_inputs & IO_RIGHT_HIGH_LIMIT_INP )       BIT_SET( dig_inp_rdg, DINP_RIGHT_HIGH_LIMIT_OK );
	if ( io_bd_inputs & IO_RIGHT_DRAIN_INP )            BIT_SET( dig_inp_rdg, DINP_RIGHT_DRAIN_SW_IS_CLOSED );
	//  Note: "Elements Down" input is "Fan Pressure" input for Gas fryers...
	if ( io_bd_inputs & IO_RIGHT_ELEMENTS_DOWN_INP )    BIT_SET( dig_inp_rdg, DINP_RIGHT_ELEMENTS_ARE_DOWN );
	if ( io_bd_inputs & IO_RIGHT_IGN_MV_INP )           BIT_SET( dig_inp_rdg, DINP_RIGHT_IGN_MV_INP );
     
	// ..................................................................................................
	// For DEMO, we need to fake the gas inputs
#ifdef DEMO_SOFTWARE
	if ( sys1.fryer_type & ft_GAS)
	{
		// >>> DEMO: For gas fryers, we will FAKE THE PRESSURE SWITCH INPUT in case the fan is unplugged
		//  If the fan output has been on for X seconds, then we force the "pressure switch" input on
		//  (But we can only see the pressure switch if the drain is closed...)
		if ( oc_draft_fan_on_clk_10hz > 100 )   // Input ON after 10.0 seconds
		{
			if ( dig_inp_rdg & DINP_LEFT_DRAIN_SW_IS_CLOSED )
			{
				BIT_SET( dig_inp_rdg, DINP_LEFT_ELEMENTS_ARE_DOWN );   // Tilt switch inp same as pressure switch
			}
			if ( dig_inp_rdg & DINP_RIGHT_DRAIN_SW_IS_CLOSED )
			{	
				BIT_SET( dig_inp_rdg, DINP_RIGHT_ELEMENTS_ARE_DOWN );  // Tilt switch inp same as pressure switch
			}	
		}        
		else 
		{
			BIT_CLEAR( dig_inp_rdg, DINP_LEFT_ELEMENTS_ARE_DOWN );      //  Show fan sensors "open" 
			BIT_CLEAR( dig_inp_rdg, DINP_RIGHT_ELEMENTS_ARE_DOWN );
		}        

		// >>> DEMO: For gas fryers, we will FAKE THE IGN MOD MV INPUT
		//  If the ign output is on, then we force the "MV" input on
		//  (But we can only see the MV input if the pressure switch is closed...)
		if ( (left_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON) && (dig_inp_rdg & DINP_LEFT_ELEMENTS_ARE_DOWN) )
		{
			BIT_SET( dig_inp_rdg, DINP_LEFT_IGN_MV_INP ); 
		}
		else BIT_CLEAR( dig_inp_rdg, DINP_LEFT_IGN_MV_INP ); 

		if ( (right_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON) && (dig_inp_rdg & DINP_RIGHT_ELEMENTS_ARE_DOWN) )
		{
			BIT_SET( dig_inp_rdg, DINP_RIGHT_IGN_MV_INP ); 
		}	
		else BIT_CLEAR( dig_inp_rdg, DINP_RIGHT_IGN_MV_INP ); 
	}
#endif
	// ..................................................................................................	


	//  "Debounce" the AC monitor inputs.  The inputs read in from the i/o board are actually opto-coupled,
	//  full-rectified AC signals.  The inputs are normally pulled high when no AC is present.
	//  When AC *IS* present, the output of the optocoupler conducts to ground -- except as the AC signal
	//  makes a zero-crossing.  We already converted to Positive True Logic above, so we have 0's
	//  when the signal is not present, 1's when the signal is present.
	//
	//  For each input (each bit in the dig_inputs variable) track the following: 
	//        - Did we see any 1's on this input during this sample?  
	//        - Did we ever see two consecutive 1's on this input?
	//        - Did we ever see two consecutive 0's on this input?

	//  "OR" in the 1-bits we see in the current reading
	any_1s_this_sample = any_1s_this_sample | dig_inp_rdg; 

	//  "OR" in wherever we see 1-bits in *both* the current reading and the previous reading
	consec_1s_this_sample = consec_1s_this_sample | (dig_inp_rdg & prev_dig_inp_rdg);    

	//  We also track suspected "half wave" conditions by looking for consecutive 0 bits.
	//  For both 50 Hz and 60 Hz FULL wave operation, we should only be able to get a single 0 bit in
	//  a row, with 1 bits before and after the 0 bit (i.e. a sample at zero-crossing).  If we see two
	//  or more consecutive 0's, it is an indication that either the AC signal is currently OFF, or that
	//  the opto is failed in one direction.  (See further details below)
	consec_0s_this_sample = consec_0s_this_sample | ~(dig_inp_rdg | prev_dig_inp_rdg);    


	//  Update debounced status every 7 or 8 readings (upd_cnt counts to 15 for 50mS updates below)
	if ( (dig_inputs_upd_cnt == 8) || (dig_inputs_upd_cnt == 15) )  
	{
		//  For any 50 Hz or 60 Hz Full Wave or Half Wave input we can expect to see two consecutive 1 bits
		//  at least once in any seven- or eight-reading sample.  If we see two consecutive 1's in the current
		//  sample, we will set the debounced status for that input to 1 (i.e. "signal is present").
		//
		//  However, if we read only 0's in all seven or eight of the readings in the sample, we will set
		//  the debounced status for that input to 0.
		//
		//  If we see at least one 1 bit in the sample but never see two consecutive 1's, we will leave
		//  the current debounced status just as it is: if the input was "on" previously, it will remain on;
		//  if the input was "off" previously, it will remain off.
		//
		//  We *will* count half-wave opto inputs as being "on", but we will also keep track of which
		//  opto's we suspect as being half-wave -- just for diagnostic purposes. 

		dig_inputs = ( dig_inputs & any_1s_this_sample )  //  Any input that was all 0's gets AND'd to 0.
							| consec_1s_this_sample;         //  Any input w/ two consec 1's gets OR'd to 1.

		//  H a l f   W a v e   F a i l u r e s
		//  For each 7 or 8 reading sample period, we will note whether or not two consecutive zeroes
		//  were observed.  At the end of the sample period, if we consider the signal to be present 
		//  *AND* we saw two consecutive 0's somewhere in the sample, then we will consider that input
		//  to be "half wave".  The only snag here is that the AC signal may have just come on or just
		//  turned off during that sample period -- on/off transitions can generate a "half wave" appearance.
		//
		//  To overcome the false triggers from on/off transitions, we will only set the high-level
		//  half-wave bits if we see the half-wave criteria in two consecutive sample periods.
		halfwave_prev_sample = halfwave_this_sample;
		halfwave_this_sample = dig_inputs & consec_0s_this_sample;
		dig_inputs_halfwave = halfwave_this_sample & halfwave_prev_sample;

		//  Reset the accumulators for the next sampling period
		any_1s_this_sample     = 0;
		consec_1s_this_sample  = 0;
		consec_0s_this_sample  = 0;

		/* ******************************************************
		//  A u t o - d e t e c t i o n :  Gas/Electric, and Hard/Soft power switch
		//  We automatically detect Gas or Electric fryer via jumpers in the i/o board connectors for 
		//  Electric fryers.  We also automatically detect whether we are operating a "Soft" power switch
		//  or a "Hard" power switch system.  Call detect routine each time we update dig_inputs.
		if ( shift_regs_abnormal_yn == YN_NO )
			perform_autodetect_functions();
		********************************************************* */
	}

	//  Update the "pwr fail" status...  Warns when we lose 24VAC -- power down may be imminent.
	if ( shift_regs_abnormal_yn == YN_NO )
		upd_pwr_fail_status_flags_300hz();


	//  I n t e r l o c k   a n d   M o n i t o r   I n p u t s
	//  The interlocks and gas module monitor inputs are connected in series, in a predefined order.
	//  The 24VAC supply going to the gas modules must first pass through the high limit, then the
	//  drain switch, then through the fan vacuum switch, through a power switch interlock on newer boards,
	//  then to the "ign module on" relay that the controller uses to power up the ignition module when desired.
	//      
	//  The "monitor" inputs are basically opto-coupler circuits that check for the presence of 24 VAC 
	//  at various points in this interlock chain.  In general, we can make a judgement on the status of a
	//  particular interlock or monitor signal ONLY if all interlocks connected ahead of it are properly closed.   
	//  For example, if the drain switch is open, we can make no assessment as to whether the fan vacuum switch
	//  is open or closed.  The open drain switch interrupts the 24VAC at that point in the chain, so even if
	//  the vacuum switch IS closed, there is no 24VAC going to it to drive the opto-coupler on the return side.
	//
	//  Due to variations in the activation voltages of individual opto-couplers, and perhaps also due to
	//  contact bounce in relays and switches, we cannot always count on the monitor inputs indicating the
	//  proper order of circuits opening or closing.  For example, if the fan vacuum sensor opens up, the
	//  modules immediately lose 24VAC power, and the module PV and MV outputs immediately turn off.
	//  Since we sample the full-wave-rectified inputs 300 times per second (above), and can react very
	//  quickly to changes, we sometimes see the MV & PV dropout first, before the fan dropout is evident
	//  in the digital inputs.  Accordingly, we might improperly indicate the trouble as a "module dropout",
	//  when in fact it was a "fan dropout" first that caused the modules to dropout.  Even worse, each
	//  time the power switch is turned off, we lose 24VAC immediately, but the controller runs another second
	//  or so as the DC supply bleeds down, so we tend to count fan and module dropouts when neither should apply.
	//
	//  To accomodate all these problems, and for the convenience of the gas control routines, we will supply
	//  a history of "monitor input values" to the gas control routine so that it can construct a special
	//  "gas_ign_inputs" variable.  The status bits in this variable will be designed so as to artificially 
	//  delay the individual inputs in such a manner that the physical connection order will be reflected.  
	//  For example, if the fan sensor opens up and in turn drops power to the modules, it logically should
	//  NOT be possible for us to see the module inputs drop out an instant before the fan input drops out.
	//  By using "newer" data for the fan input than the module inputs, we expect changes in the fan status
	//  to lead changes in the module status.  It might still be possible to see the modules and the fan 
	//  drop out in the same reading, but we should NOT see the modules drop out BEFORE the fan drops out.
 

	//  U p d a t e   H i s t o r y   &   S t a t u s   v a l u e s   e v e r y   5 0 m s  ( 2 0 H z )
	//  This "upd_digital_inputs()" routine is called 300 times per second from a timer interrupt handler.
	//  If we update the input history variables every 15th call, we'll get an update rate every 15/300s = 50 ms.
	if ( dig_inputs_upd_cnt >= 15 )   
	{
		//  Reset the update counter...
		dig_inputs_upd_cnt = 0;

		/* ******************************************************
		//  Shift the history data values, and add the newest input reading.
		dig_inputs_100ms_ago = dig_inputs_50ms_ago;
		dig_inputs_50ms_ago = dig_inputs_0ms_ago;
		dig_inputs_0ms_ago = dig_inputs;
		********************************************************* */

		//  I n p u t   S t a t u s   V a l u e s
		//  Also, update the high level (debounced) status values for the interlock inputs.
		//  (24 VAC fuse, High Limit, Drain, Pwr Switch, etc.). 
		if ( shift_regs_abnormal_yn == YN_NO )
			upd_inp_status_flags_20hz();
	} 
}


/*  end of file  */


