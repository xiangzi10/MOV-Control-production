/* *********************************************************************** */
/*                                                                         */
/*                             A n a l o g . C                             */
/*                                                                         */
/*  This file supplies the analog-to-digital interface and conversion      */
/*  routines.                                                              */
/* *********************************************************************** */


#define FILE_Analog_C

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"    /* Sys settings, calibrations, etc */
#include "Stats.h"       /*  Max recorded temperatures, etc  */
#include "Misc.h"        /*  "y = mx + b" support, etc.  */
#include "DigInp.h"
#include "Prog.h"
#include "Analog.h"

#ifdef DEMO_SOFTWARE
#include "GPTimer3-300Hz.h"
#endif

#include "GainAmpMUX_public.h"
#include "SPI1_public.h"
#include "ADC_public.h"

uint8_t  ad_cpu_id; // 3 port pins on ARM will determine this value.

uint16_t  ad_left_tmp_a_to_d_bits;
uint16_t  ad_right_tmp_a_to_d_bits;

//  a d _ a n a l o g _ i n p s _ s c a n _ c n t
//  We read each channel approximately 16.7 times per second, by reading one
//  channel every 1/300th of a second, and then restarting the scan every 18/300ths.
//  This count is incremented each time we complete reading the last channel of the scan.
//  (Currently, this count is used and reset by the "force fast tmps" routine.
uint8_t    ad_analog_inps_scan_cnt;

//  A - t o - D   A b n o r m a l   T e s t s
//  At each 16hz scan of the a-to-d inputs, we also read one of the built-in reference channels in order
//  to perform a test of reasonable operation.  Channel 11 is the "half scale" input and should always
//  return a value of 2048.  We will allow a slight margin above and below that nominal value, but readings
//  which are clearly out of range will cause the "abnormal count" to be incremented.  When the count
//  exceeds a certain threshold, a "a-to-d abnormal" condition will be asserted.  The system error
//  code will subsequently signal an error condition to the user.  This can be caused by a faulty
//  a-to-d converter or connection, but more likely is the result of a failure of the 12-volt supply
//  which feeds the 5-volt analog supply (separate from the main 5-volt supply that powers the CPU).

#define AD_TEST_CH_MAX_4F  (2050<<4)    //  Returned value should be 2048 (12-bit left justified)
#define AD_TEST_CH_MIN_4F  (2046<<4)    //  We'll accept slight deviations (+/-2) from this value

uint8_t  ad_abnormal_cnt;           //  16 hz: Incr when test channel reading is out of range; else decr.
#define AD_ABN_CNT_MAX          (16)
#define AD_ABN_CNT_ASSERT_TRUE   (8)    //  Assert error within 1/2 second
#define AD_ABN_CNT_ASSERT_FALSE  (2)

uint8_t  ad_abnormal_yn;            //  YES ==> A-to-D not operating correctly (maybe 12v failure)
uint16_t	abnormalHalfScaleADCBits;		//  Test half scale bit reading from ADC.  Nominal value = 2048.


//  a d _ c h _ x _ i d _ t e x t 8 
//  These labels are used with the "Analog" display feature, which let's us view any of the
//  a-to-d channels in Info Mode, or Tech Mode, etc.
/*
const char ad_ch_x_id_text8[AD_MAX_CH+1][9] =
{  
	"CPU-TMP ", "LF-DIVDR", "RT-DIVDR",    //  0, 1*, 2*
	"LEFT-TMP", "RGHT-TMP", "IODETECT",    //  3, 4, 5
	"RT LVL-2", "LF LVL-1", "LF LVL-2",    //  6, 7, 8
	"RT LVL-1", "AD CH 10",                //  9, 10
	"1/2-SCAL", "NEG-VREF", "POS-VREF"    	//  11, 12, 13
};
*/


ad_ch_x_input_t ad_ch_x_input;

const char ad_ch_x_id_text8[AD_MAX_INDEX+1][9] =
{  
	"LEFT-TMP", "LF LVL-1", "LF LVL-2",    //  0, 1, 2
	"RGHT-TMP", "RT LVL-1", "RT LVL-2",    //  3, 4, 5
	"LEFT-FPS", "RGHT-FPS", "1/2-SCAL"    	//  6, 7, 8
};

// Use this table if amp sensors are added:
/*
const char ad_ch_x_id_text8[AD_MAX_INDEX+1][9] =
{  
	"LEFT-TMP", "LF LVL-1", "LF LVL-2",    //  0, 1, 2
	"RGHT-TMP", "RT LVL-1", "RT LVL-2",    //  3, 4, 5
	"LEFT-FPS", "RGHT-FPS", "1/2-SCAL",   	//  6, 7, 8
	"AMP-1   ", "AMP-2   ", "AMP-3   "		//  9,10,11
};
*/

const uint8_t MUXChannel[NUM_OF_MUX_CHANNELS] = 
{ 
	RTD_LEFT_TMP_MUX_CHANNEL, RTD_LEFT_LEVEL1_MUX_CHANNEL, RTD_LEFT_LEVEL2_MUX_CHANNEL,
	RTD_RIGHT_TMP_MUX_CHANNEL, RTD_RIGHT_LEVEL1_MUX_CHANNEL, RTD_RIGHT_LEVEL2_MUX_CHANNEL,
	RTD_LEFT_FPS_MUX_CHANNEL, RTD_RIGHT_FPS_MUX_CHANNEL
};


/*
// Currently no ARM adc channels (using ext a/d); however, if needed code would need a table
// like this:
const char ad_ARM_ch_x_id_text8[AD_ARM_MAX_CH+1][9] =
{
	"ARM CH-0", "ARM CH-1",	"ARM CH-2", "ARM CH-3",
	"ARM CH-4", "ARM CH-5",	"ARM CH-6", "ARM CH-7",
	...
};	
*/

/*  E X T E R N A L   V A R I A B L E S  */


/*  L O C A L   V A R I A B L E S   */

/*  These variables are used by the routine that reads the analog-to-digital converter chip  */

//static uint8_t SPI_a_to_d_command_byte;     /*  This is the pre-formed channel select  */
                                                /*  code, ready to send to a-to-d chip.    */

//static uint16_t SPI_a_to_d_result_4f;       /*  A-to-d returned value placed here  */




/*  P r o b e   S p e c i a l   H a n d l i n g
 *
 *  We will use the "delay" counter to avoid displaying and logging rtd probe values for a second or two
 *  just after the probe has been connected.  (This normally is an issue only in the case of a damaged probe 
 *  or bad connection, unless dealing with an unpluggable "meat probe".)
 *   
 *  Normally, we read a very high temperature when no probe is plugged in, but we detect this "open" condition 
 *  and simply avoid displaying and logging the probe temperature.  When a probe is then plugged in, our averaging
 *  values filter down from high temperatures down to the current temperature.  We see might see "-HI-",
 *  "580�F", "410�F", "302�F", ... etc., until the average gets down to the actual temperature "163�F".
 *
 *  In order to avoid this minor visual problem -- and in order to avoid logging these artificially high temperatures
 *  as record high's -- we will mark the probe temperature as "unavailable" for a brief time after the probe is
 *  plugged in.  When we go from an "open" condition to a "probe plugged in" condition, we will start a countdown
 *  variable that marks the reading as "unavailable" for a specific (fixed) number of readings.  This gives
 *  us time to average the reading down to near the true current value before we begin displaying it. 
 *  We avoid seeing "-HI-" and the 500�-300� values, etc.  We might still see the value filtering down, but only 
 *  at a value much closer to the final value.   */


/*  N O T E :  These xxx.unavail_cnt's are decremented at the rate we call the calc_rtd_and_cpu_tmps routine.  
 *  I.e. if we set xxx.unavail_cnt = 4, then the status will be set as "AINP_UNAVAIL" for the first 4 temperature
 *   conversions after the a-to-d reading returns to a non-error value.  */


/*  Avoid logging high tmps after E-6...  */

#define RTD_UNAVAIL_DELAY 8         //  2 seconds -- Decr at rate we "calc tmps"

#define CPU_TMP_UNAVAIL_DELAY 8         //  2 seconds -- Decr at rate we "calc tmps"

/*  R T D    A I N P   P a r a m e t e r s  */

/*  These values are used to establish the analog input status value for rtd  */
/*  inputs.  The a-to-d bit levels are given in 12-bit formats, corresponding */
/*  to the 12-bit a-to-d reading.  These constants will need to be shifted    */
/*  appropriately if compared against the "filtered" a-to-d values.           */

#define RTD_SHORT_AD_BITS  0x100
#define RTD_OPEN_AD_BITS   0xF00

#define RTD_LO_TMP_F  -50
#define RTD_HI_TMP_F  700

/*  Reasonable limits for calibration y = m*x + b" formulas  */
/*     m values are [12i:20f]/[12i:4f] = [16i:16f] format.   */
/*     b values are same as 'y' values: [12i:4f] format.     */
#define MIN_RTD_CALIB_M_VALUE  ((int32_t)(0.8*0x010000))  /* pad with 16 extra f bits */
#define MAX_RTD_CALIB_M_VALUE  ((int32_t)(1.2*0x010000))  /* pad with 16 extra f bits */

#define MIN_RTD_CALIB_B_VALUE  (-50*0x0010)  /* rtd b values are [12i:4f] */
#define MAX_RTD_CALIB_B_VALUE  ( 50*0x0010)  /* rtd b values are [12i:4f] */


//  a d _ b i t s  -- temporary working value for calculations
static uint16_t  ad_bits; 


uint8_t  ad_abnormal_yn;            //  YES ==> A-to-D not operating correctly (maybe 12v failure)


// Temperature readings:
analog_input_t    cpu_tmp;       //  ARM internal temperature
analog_input_t    rtd[NUM_RTDS];	//  6 RTD inputs on split vat: 2 for temperature, 4 for oil level



/*  Pot temp history array for trending analysis.  This array holds the last 8 oil_tmp.adj_value's,
*   one [12i:4f] value per second, from each of the last 8 seconds.  oil_tmp_history[7] is the newest
*   reading (ie '0' seconds ago), and oil_tmp_history[0] is the oldest reading (7 seconds ago).
*
*   The values stored here are taken directly from the oil_tmp analog input record except:
*         - values less than 0 are set to 0.00
*         - values > 500 are set to = 500.00
*
*   This clipping has no significant effect in normal operating conditions, but it is very important
*   in that it assures us that the calculated "averaged" temperature values will also be in the range
*   0..500, so they will fit into a [10i:6f] fixed-point integer.  A variable with "10i" signed integer 
*   bits can hold a value from about -512.00 to +511.98. 
*   (See further details below, and in the "ANALOG.C" file.  */
int16_t  right_oil_tmp_history_4f[8];         /*  [12i:4f],  [0] = oldest,  [7] = newest  */


//  NOTE: These Aux values are NOT clipped to 500�F.
int16_t  left_oil_tmp_history_4f[8];         /*  [12i:4f],  [0] = oldest,  [7] = newest  */


/*  "Averaged pot temp" history array for trending analysis.  This array holds the last 9 "averaged"
*   oil_tmp.adj_value's, one [10i:6f] averaged value calculated per second, from each of the last 9 seconds.
*   Note: we have 9 values in the history array so that we can compare the current averaged value
*   -- avgd_oil_tmp_history[8] -- to the value 8 seconds ago -- ie avgd_oil_tmp_history[0].
*   ([8] is the current value;  [7] is the value 1 second ago;  [6] is 2 seconds ago;  etc.)
*
*   The reason we use these "averaged" values is to smooth out the "degrees rise per second" calculation,
*   which otherwise is sensitive to even fractions of a degree of change.  Our a-to-d resolution causes
*   our temperature values to step up or down about 0.3 to 0.4 deg F at a time.  When our temperature is
*   almost flat, but periodically steps up or down another 0.3 - 0.4, we end up getting little spikes at
*   each step.  By using these averaged temperature values, we stretch out and flatten the spikes, resulting
*   in a smoother "deg_per_second" calculation.  A single step of 0.4�F in the pot temperature history would 
*   effectively be broken down into 8 smaller steps of 0.4/8�F in the averaged pot temperature history.
*
*   Each value stored here is the average of 8 normal [12i:4f] temperature values -- the contents of the
*   oil_tmp_history array.  Since the values in "oil_tmp_history[]" are clipped to the range 0..500,
*   we can be assured that the average calculated here will fit into a [10i:6f] variable.
*
*   This clipping has no significant effect in normal operating conditions, but it is very important
*   in that it assures us that the calculated "averaged" temperature values will also be in the range
*   0..500, so they will fit into a [10i:6f] fixed-point integer.  A variable with "10i" signed integer 
*   bits can hold a value from about -512.00 to +511.98.  We don't need room for a signed integer here
*   when we are only storing non-negative values 0..500, but the first step of the "deg per second"
*   calculation is to compare the current avgd tmp to the avgd tmp from 8 seconds ago.  By design, we know
*   this result will fit into the [10i:6f] format:  
*
*         if avgd[8] = 500 (max), and avgd[0] = 0 (min):
*              the result is 500 - 0 = 500 -- which fits into [10i:6f].
*
*         if avgd[8] = 0 (min), and avgd[0] = 500 (max):
*              the result is 0 - 500 = -500 -- which fits into [10i:6f].
*
*   Because of the averaging, these values tend to lag the true temperature readings by about 8 seconds or so.
*   This is not significant when the temperature is stable, but is very apparent when the temperature is
*   rising or dropping quickly.
*
*   (See further details below, and in the "ANALOG.C" file.  */

int16_t  avgd_right_oil_tmp_history_6f[9];    //  [10i:6f],  [0] = oldest,  [8] = newest

int16_t  avgd_left_oil_tmp_history_6f[9];     //  [10i:6f],  [0] = oldest,  [8] = newest


//  The signed integer deg-per-second variable is [8i:8f].
int16_t  right_oil_tmp_deg_f_per_sec_8f;   //  [8i:8f] 

int16_t  left_oil_tmp_deg_f_per_sec_8f;   //  [8i:8f] 

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
//  Shorter period Rate-of-rise calculations for filtering:
//  trying to detect when oil has drained below the probe, and
//  detect when oil has been pumped up above the probe.

int16_t  left_oil_tmp_1sec_prev_4f;            //  [12i:4f]  Tmp from 1 sec ago
int16_t  left_oil_tmp_fast_deg_f_per_sec_8f;   //  [8i:8f]  

int16_t  right_oil_tmp_1sec_prev_4f;           //  [12i:4f]  Tmp from 1 sec ago
int16_t  right_oil_tmp_fast_deg_f_per_sec_8f;  //  [8i:8f]  


//  L e v e l   P r o b e s   r a t e - o f - r i s e
//  Calculate fast rate-of-rise values for the level sensors.  We try to detect
//  oil returning to the level sensors by watching the rate-of-rise.

int16_t  left_level1_tmp_f_4f[3];       //  Temperature history, updated each second,
int16_t  left_level2_tmp_f_4f[3];       //  for each of the level sensor probes.
int16_t  right_level1_tmp_f_4f[3];      //  tmp[0] = most recent.  tmp[2] = 2 seconds ago
int16_t  right_level2_tmp_f_4f[3]; 

int16_t  left_level1_deg_per_sec_8f;      //  Calculated slopes (rate-of-rise) for
int16_t  left_level2_deg_per_sec_8f;      //  each of the level sensor probes.
int16_t  right_level1_deg_per_sec_8f;     //  deg-per-sec = (tmp[0] - tmp[2]) / 2;
int16_t  right_level2_deg_per_sec_8f;     //  Positive value = tmp higher now than 2 sec ago

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

//  a n a l o g _ u p d _ 4 h z _ c n t
//  We call the "update analog user values" at a fixed, 4 times per second rate.  This free-running variable
//  will be decremented every time we call that routine (ie decrement from 0 --> 0xFF).  The trending routines
//  can consult this variable to generate "divide by x" timebases.  
//
//  THE PREFERED METHOD IS TO DO A BIT MASK AND TEST FOR 0!.
//
//  For example, to get a 1 hz update rate for the basic trending and history information:
//   "if ( (analog_upd_4hz_cnt & 0x03) == 0 )  < go do 1 hz trending routine >"
//
//  Within the 1hz routine, we test for four-second periods as follows:
//   "if ( (analog_upd_4hz_cnt & 0x0F) == 0 )  < go do 4-second trending routine >"
//
//  THE CONSISTENCY OF CHECKING FOR 0'S IS CRITICAL in enabling lower order timebases to be generated within
//  the 1 hz routine.  If we used  "if ((cnt & 0x03) == 0x03)" to activate the 1 hz routine, for example,
//  then code within that routine that tried generate a 4-second timebase using "if ((cnt & 0x0F) == 0)"
//  would fail. (It would never hit, because we only enter 1hz routine when lowest 2 bits == 1's).

uint8_t  need_to_recalc_left_analogs;

uint8_t  need_to_recalc_right_analogs;

static uint8_t  analog_upd_4hz_cnt;	//  Decremented each call to "update_analog_user_values_4hz()"
                                       //  Continous decr 3, 2, 1, 0 --> 0xFF, 0xFE, etc. (does not stop at 0)

static uint8_t  i;         /*  General-use index  */







/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( Analog_Code )

// #pragma function=banked







/*------------------------------------------------------------------------------------------------------------
 *  f i l t e r _ a d _ r e s u l t _ 1 _ t o _ 3 _ m i x 
 * 
 *  This routine is used to mix the newest a-to-d reading into an existing a-to-d filter (averaged) value, 
 *  using 3-parts of the old value and 1-part of the new value ().
 *
 *  The new reading is taken directly from the "SPI_a_to_d_result_4f" variable, which is a left-justified 
 *  12-bit integer [12i:4f].  The filter value is also a [12i:4f] format.
 *
 *  * N O T E ! *    This routine is called from an interrupt handler!
 *                   This routine must follow normal interrupt precautions!
 *                   (ie don't use global temporary variables, etc)
 *------------------------------------------------------------------------------------------------------------- */
                    
static void filter_ad_result_1_to_3_mix( uint16_t * ad_fltr_value, uint16_t newValue )
{
	/* First of all, subtract 1/4 of the current filter value */
	*ad_fltr_value -= ( *ad_fltr_value >> 2 );
	
	/* Now add in 1/4 of the new a-to-d value */
	*ad_fltr_value += ( newValue >> 2 );
}


/*------------------------------------------------------------------------------------------------------------
 *  s e t _ a l l _ a s _ u n a v a i l a b l e
 * 
 *  This routines sets all analog input data structures to "unavailable", and initializes the unavailable
 *  delay countdown for each.  This routine may be called at pwr up, as well as when a-to-d is abnormal.
 *------------------------------------------------------------------------------------------------------------- */
                    
static void set_all_as_unavailable( void )
{
	uint8_t i;
	
	//  Set status of all inputs to "unavailable"
	//  Initialize the "unavailable delay timers" for each
	cpu_tmp.status = AINP_UNAVAIL;
	cpu_tmp.unavail_cnt = CPU_TMP_UNAVAIL_DELAY;
	
	for ( i = 0; i <= MAX_RTD; i++ )
	     {
	     rtd[i].status = AINP_UNAVAIL;
	     rtd[i].unavail_cnt = RTD_UNAVAIL_DELAY;
	     }
	
	//  Mark the oil level status as unavailable with 15 second delay timer
	//left_vat.oil_level_status = ols_UNAVAIL;
	//right_vat.oil_level_status = ols_UNAVAIL;
	//left_vat.oil_level_status_unavail_secs = 15;
	//right_vat.oil_level_status_unavail_secs = 15;
	//left_vat.oil_level_status_full_secs = 0;
	//right_vat.oil_level_status_full_secs = 0;
}     


//---------------------------------------------------------------------------------------
//  s c a n _ n e x t _ a n a l o g _ i n p _ 3 0 0 h z
//
//
//  The parameter passed here indicates whether or not to use the averaging function when
//  updating the a-to-d  bit values in the various analog inputs.  By requesting 
//  "want single reading", this routine will put single-reading a-to-d values into the
//  data structures.  This is generally used only to supply initial values at startup, so
//  that the values don't have to filter down to current values starting from whatever
//  value they had the last time we were powered up.  Otherwise, the normal averaging 
//  functions are applied.
//---------------------------------------------------------------------------------------

static uint8_t  analog_inps_scan_step;

void scan_next_analog_inp_300hz( void )
{
	uint16_t  adcResult_4f;

	//  We have a pre-defined sequence of a-to-d channels to read, both from the
	//  external A-to-D and from the internal HC11 a-to-d.
	//  Every 1/300th of a second we read one a-to-d channel while requesting the next.
	//  After reading the last channel of the scan sequence, we stop reading.
	//  Every 18/300ths, the scan is restarted with the first channel again.
	//  This results in each channel being read at a rate of 16.7 Hz.

	//  18 steps in the sequence -- regardless of number of channels -- then it repeats.
	//  18/300 = 60 ms.  300/18 = 16.667 Hz.
	analog_inps_scan_step++;
	if ( analog_inps_scan_step >= 18 ) 
	{
		analog_inps_scan_step = 0;
	}
		
	// The MUX chooses 1 of 10 input channels and applies a 10x gain.
	// The following probes are read from the MUX channel output (A/D channel 0 input):
	// left - oil temp, level 1, level 2, fps.
	// right - oil temp, level 1, level 2, fps.
	// NOTE:  MUX channels and gain are defined in GainAmpMUX_public.h.
	
	//  Get the results of the previous scan while requesting the next one.
	switch ( analog_inps_scan_step )
   {
		case 0:   
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_LEFT_TMP_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Process the Channel X data structure (read at step 10 of previous scan)
			//  We ALWAYS read the X channel as a non-filtered, single reading!
			ad_ch_x_input.a_to_d_bits_4f = adcResult_4f;     //  both [12i:4f]
			break;
          
		case 1:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_RIGHT_TMP_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Save Left Tmp bits raw for force_fast_tmp_updates(). 
			ad_left_tmp_a_to_d_bits = adcResult_4f;
			
			//  Update the filtered a_to_d_bits for the Left Tmp data structure
			filter_ad_result_1_to_3_mix( &rtd[LEFT_TMP].a_to_d_bits_4f, adcResult_4f );
			break;
		
		case 2:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_LEFT_LEVEL1_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Save Right Tmp bits raw for force_fast_tmp_updates(). 
			ad_right_tmp_a_to_d_bits = adcResult_4f;
			
			//  Update the filtered a_to_d_bits for the Right Tmp data structure
			filter_ad_result_1_to_3_mix( &rtd[RIGHT_TMP].a_to_d_bits_4f, adcResult_4f );
			break;
		
		case 3:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_LEFT_LEVEL2_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "left level1" data structure
			filter_ad_result_1_to_3_mix( &rtd[LEFT_LEVEL1].a_to_d_bits_4f, adcResult_4f );
			break;
		
		case 4:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_RIGHT_LEVEL1_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "left level2" data structure
			filter_ad_result_1_to_3_mix( &rtd[LEFT_LEVEL2].a_to_d_bits_4f, adcResult_4f );
			break;
		
		case 5:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_RIGHT_LEVEL2_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "right level1" data structure
			filter_ad_result_1_to_3_mix( &rtd[RIGHT_LEVEL1].a_to_d_bits_4f, adcResult_4f );
			break;

		// FPS PROBES
			
		case 6:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_LEFT_FPS_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "right level1" data structure
			filter_ad_result_1_to_3_mix( &rtd[RIGHT_LEVEL2].a_to_d_bits_4f, adcResult_4f );
			break;

		case 7:
			// Choose MUX channel input and gain applied.
			chooseMUXChannelAndGain(RTD_RIGHT_FPS_MUX_CHANNEL, DEFAULT_GAIN);
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "right level1" data structure
			filter_ad_result_1_to_3_mix( &rtd[LEFT_FPS].a_to_d_bits_4f, adcResult_4f );
			break;			
			
		// END OF FPS PROBES	

// >>> Additional ADC readings can be inserted here.
// >>> Just make sure not to exceed an index of 17 on case statement.
// >>> Only the mux ouput adc input requires choosing a mux channel and gain.
// >>> All other ADC channels only need the DoAToDSpiTransfer function with the 
// >>> appropriate channel command.
// >>> The following reading will retreive the result.
// >>> So 	case x:  Request channel A conversion; 
// >>>		case x+1:  Request channel B while retrieving channel A reading.			
// >>> Don't forget to increase case statement values as added.
			
		case 8:
			// Internal channel on A/D (no mux change necessary), half scale reading.
			// Start next ADC.
			DoAToDSpiTransfer( &adcResult_4f, AD_TEST_CH_AD_COMMAND );
			
			//  Update the filtered a_to_d_bits for the "left level2" data structure
			filter_ad_result_1_to_3_mix( &rtd[RIGHT_FPS].a_to_d_bits_4f, adcResult_4f );
			break;
		
		case 9:
			// >>> Will need to modify this code for stepping through channel x values.
			// >>> MUX input channel handling will need to be done here.


			if (ad_ch_x_input.ch_index < HALF_SCALE_INDEX)
			{
				// Choose MUX channel input and gain applied.
				chooseMUXChannelAndGain( MUXChannel[ad_ch_x_input.ch_index], DEFAULT_GAIN);
				// Start next ADC.
				DoAToDSpiTransfer( &adcResult_4f, MUX_AD_COMMAND );
			}
			else
			{
				// No mux change necessary on internal channel of ADC.	
				// Start next ADC.
				// DoAToDSpiTransfer( &adcResult_4f, AD_CH_X_AD_COMMAND );
				// Channel 11 is 1/2 scale channel.
				DoAToDSpiTransfer( &adcResult_4f, AD_TEST_CH_AD_COMMAND );

/*	Code for reading amp sensors if they are added.
				
				// >>>DEBUG:  
				if (ad_ch_x_input.ch_index == (HALF_SCALE_INDEX + 1))
				{
					DoAToDSpiTransfer( &adcResult_4f, CT1_AD_COMMAND );	
				}
				else if (ad_ch_x_input.ch_index == (HALF_SCALE_INDEX + 2))
				{
					DoAToDSpiTransfer( &adcResult_4f, CT2_AD_COMMAND );	
				}
				else if (ad_ch_x_input.ch_index == (HALF_SCALE_INDEX + 3))
				{
					DoAToDSpiTransfer( &adcResult_4f, CT3_AD_COMMAND );	
				}
				else
				{	
					DoAToDSpiTransfer( &adcResult_4f, AD_TEST_CH_AD_COMMAND );	
				}
*/
			}

// >>> DEBUG

//			adcResult_4f = 32801;  // Causes E-47 error.  Max Value = 2050 bits x 16 = 32,800.

// >>> DEBUG			
			
			//  (NOTE: The result of the main a-to-d "Channel X" conversion (above) won't
			//   be clocked in until we return to step 0 above and restart the sequence.)
			
			//  --- CHECK VALIDITY OF THE A-TO-D 1/2 SCALE REFERENCE ---
			//  Process "1/2 Scale Test Channel" that we read at end of previous scan (case 8 above).
			//  Is this test channel reading "normal" or "abnormal"?
			if ( (adcResult_4f > AD_TEST_CH_MAX_4F) 
			          || (adcResult_4f < AD_TEST_CH_MIN_4F) )  
			     {
			     //  Out of range -- incr abnormal count (but not above max)
				if ( ad_abnormal_cnt < AD_ABN_CNT_MAX ) 
				{	  
					ad_abnormal_cnt++;
				}
				abnormalHalfScaleADCBits = (adcResult_4f>>4);
			}
			else 
			{
			     //  In range -- decr abnormal count (but not below 0)
			     if ( ad_abnormal_cnt > 0 ) ad_abnormal_cnt--;
			     }
			
			//  What about the higher level?  Should we declare an "a-to-d abnormal" situation?
			if ( ad_abnormal_cnt >= AD_ABN_CNT_ASSERT_TRUE )
			     ad_abnormal_yn = YN_YES;
			else if ( ad_abnormal_cnt <= AD_ABN_CNT_ASSERT_FALSE )
			     ad_abnormal_yn = YN_NO;
			
			//  If "abnormal" make sure all analog inputs are marked as "unavailable".
			//  We'll keep reading them, but regulating code, control code, etc., will
			//  know that the readings are not reliable.
			if ( ad_abnormal_yn == YN_YES )  
			     set_all_as_unavailable();
			

			// >>>
			// BAND AID:  Init a few values here to get ARM board running.  >>> cjv.
			ad_cpu_id = CPU_VER_H;
			// >>>


			//  ====== LAST STEP ======
			//  Increment the count that shows we've scanned all channels again
			//  DSC test routines watch, and call for new tmp calc's
			ad_analog_inps_scan_cnt++;
			break;

		case 10: 
			// Read cpu temperature from internal ADC on ARM.
			getCpuTemperatureADCbits(&adcResult_4f);
			//  Update the filtered a_to_d_bits for the CPU tmp data structure
         filter_ad_result_1_to_3_mix( &cpu_tmp.a_to_d_bits_4f, adcResult_4f );
			break;

			
//		case xx: 
//			
//			break;


	}	// end of switch.
}





//-----------------------------------------------------------------------------------------------------------
//  i n i t _ a d _ c h _ x  _ s t u f f                                                                     
//
//  This routine assigns default values to the rtd calibration data structure and calls the routine to 
//  calculate the new 'm' and 'b' values.  This routine DOES NOT update anything other than the mx+b data
//  structure.  The caller will still need to set the corresponding calibration data flag,  calculate
//  a new sys1.checkvalue, etc.
//-----------------------------------------------------------------------------------------------------------

void init_ad_ch_x_stuff( void )
     {
     //  Each power-up:

     //  Validate the "channel x" channel number.
     if ( ad_ch_x_input.ch_index > AD_MAX_INDEX ) ad_ch_x_input.ch_index = 0;

     }


/*--------------------------------------------------------------------------------------------------------------
 *  p u _ i n i t _ a n a l o g _ s y s           "pu_init0_xxx" ==> Called before interrupts enabled
 *
 *  This routine takes care of power-up initialization of the analog data system and all related variables.
 *  Since the external a-to-d is accessed via the SPI system, all initialization of the a-to-d chip select
 *  output data direction and status is performed in the SPI initialization.
 *-------------------------------------------------------------------------------------------------------------- */

void pu_init0_analog_sys( void )
{
     //  Init HC11 a-to-d (only used to read Safety Circuit monitors)
//     BIT_SET( hc11_OPTION, bADPU );
//     BIT_CLEAR( hc11_OPTION, bCSEL );

	//  Set scan *step* to 99 to force first scan to reset and start on step 0
	ad_analog_inps_scan_cnt = 0;
	analog_inps_scan_step = 99;
	
	//  Reset the "a-to-d abnormal" variables
	ad_abnormal_cnt = 0;
	ad_abnormal_yn = YN_NO;
	abnormalHalfScaleADCBits = 2048;
	
	//  Force all analogs to indicate "unavailable" and load up the unavailable countdowns
	set_all_as_unavailable();
	
	//  Initialize all the "channel x" (run-time configurable) stuff
	init_ad_ch_x_stuff();
	
	//  Initialize the pot tmp history array 
	//  Note: upd_tmps code below will keep the history array filled with  
	//  current tmp values, and keep deg_per_sec = 0 while "OIL_TMP_UNVAIL"
	analog_upd_4hz_cnt = 0;
	left_oil_tmp_deg_f_per_sec_8f = 0;
	right_oil_tmp_deg_f_per_sec_8f = 0;
}




/*-----------------------------------------------------------------------------
*  b a d _ r t d _ c a l i b _ d a t a 
*
*  This routine examines the values in the rtd calibration "y = mx + b" 
*  formula, and returns a boolean value (TRUE or FALSE) indicating whether 
*  the data or values look bad.  Ie a return value of TRUE indicates that
*  this routine thinks the calibration data is trashed or no good.
*
*  Note: this routine DOES NOT alter any values -- it simply evaluates
*  whether or not the values are bad or not.
*-----------------------------------------------------------------------------*/

uint8_t bad_rtd_calib_data( int_mx_b_type *mx_b_ptr )
{
	/*  Check the slope (m) and offset (b) for a reasonable value  */
	if ( (mx_b_ptr->m < MIN_RTD_CALIB_M_VALUE) || (mx_b_ptr->m > MAX_RTD_CALIB_M_VALUE) || 
	     (mx_b_ptr->b < MIN_RTD_CALIB_B_VALUE) || (mx_b_ptr->b > MAX_RTD_CALIB_B_VALUE)  )
	     return( TRUE );     /*  found a "bad" value... */
	else return( FALSE );    /*  else looks okay...  */
}


/*-----------------------------------------------------------------------------
*  i n i t _ r t d _ c a l i b _ d a t a 
*
*  This routine assigns default values to the rtd calibration data structure
*  and calls the routine to calculate the new 'm' and 'b' values.  This routine
*  DOES NOT update anything other than the mx+b data structure.  The caller
*  will still need to set the corresponding calibration data flag,  calculate
*  a new sys1.checkvalue, etc.
*-----------------------------------------------------------------------------*/

void init_rtd_calib_data( int_mx_b_type *mx_b_ptr )
{
	/*  Initialize the input X and output Y values to "perfect" values.  */
	/*  Basically, this formula will have slope = 1, offset = 0,         */
	/*  and consequently will have no affect:  y = mx + b  ==>  y = x.   */
	mx_b_ptr->x1 = RTD_CALIB_REF1_TMP_F << 4;    /*  [12i:4f]  */
	mx_b_ptr->y1 = RTD_CALIB_REF1_TMP_F << 4;    /*  [12i:4f]  */
	
	mx_b_ptr->x2 = RTD_CALIB_REF2_TMP_F << 4;    /*  [12i:4f]  */
	mx_b_ptr->y2 = RTD_CALIB_REF2_TMP_F << 4;    /*  [12i:4f]  */
	
	/*  Calculate new "m" and "b" values  */
	calc_int_mx_b_parms( mx_b_ptr );
}


/*-----------------------------------------------------------------------------
*  c o n v _ r t d _ a d _ t o _ t m p _ f  (Convert A-to-D to Degrees F)  Subroutine
*
*  Subroutine to convert a temperature A-to-D value to Degrees F.
*  (If user wants Degrees C, conversion F --> C is done later.
*   Internal temperature values are maintained as Degrees F.)
*
*-----------------------------------------------------------------------------*/

typedef struct
{
	uint16_t  seg_limit;    /* lmt = unsigned [16i:0f] */
	uint16_t  m_value_16f;  /*  m = unsigned [0i:16f]  */
	int32_t  n_value_20f;  /*  n = signed [12i:20f]   */
} tmp_table_t;

#define FIXPT_16f(X)   ((uint16_t)( ( X*0x10000 ) + 0.5 ))
#define FIXPT_20f(X)   ((int32_t)( ( X*0x100000 ) + 0.5 ))


   /*  Tmp  =   m*ad_bits  +  n    */

const tmp_table_t  rtd_ad_to_degf_tbl[] = 
{
	/*  seg_limit              m                      n       */
   /*    word                word                   long     */
   /*  [16i:0f]            [0i:16f]              [12i:20f]   */
 	 { 1279,    FIXPT_16f( 0.35746 ),   FIXPT_20f( -438.79 ) },
	 { 1407,    FIXPT_16f( 0.36251 ),   FIXPT_20f( -445.26 )},
	 { 1535,    FIXPT_16f( 0.36771 ),   FIXPT_20f( -452.57 )},
	 { 1663,    FIXPT_16f( 0.37305 ),   FIXPT_20f( -460.78 )},

	 { 1791,    FIXPT_16f( 0.37854 ),   FIXPT_20f( -469.92 )},
	 { 1919,    FIXPT_16f( 0.38420 ),   FIXPT_20f( -480.06 )},
	 { 2047,    FIXPT_16f( 0.39003 ),   FIXPT_20f( -491.24 )},
	 { 2175,    FIXPT_16f( 0.39603 ),   FIXPT_20f( -503.54 )},

	 { 2303,    FIXPT_16f( 0.40222 ),   FIXPT_20f( -517.01 )},
	 { 2431,    FIXPT_16f( 0.40861 ),   FIXPT_20f( -531.73 )},
	 { 2559,    FIXPT_16f( 0.41520 ),   FIXPT_20f( -547.76 )},
    { 2687,    FIXPT_16f( 0.42201 ),   FIXPT_20f( -565.20 )},

    {2815,    FIXPT_16f( 0.42906 ),   FIXPT_20f( -584.13 )},
    {2943,    FIXPT_16f( 0.43634 ),   FIXPT_20f( -604.65 )},
    {3071,    FIXPT_16f( 0.44389 ),   FIXPT_20f( -626.86 )},
    {65535,   FIXPT_16f( 0.44389 ),   FIXPT_20f( -626.86 )},
};   /*  For a-d bits past 3071, use last line seg  */


static int16_t conv_rtd_ad_to_tmp_f( uint16_t ad_bits_4f )
{
	const tmp_table_t *tbl_ptr;
         int16_t     TempInt16;
      	int32_t     TempInt32;

	/*  The 12-bit A-to-D value is passed to this routine as a [12i:4f] word value.  */
	ad_bits = ad_bits_4f >> 4;
	tbl_ptr = &( rtd_ad_to_degf_tbl[0] ); 
	while ( ad_bits > (*tbl_ptr).seg_limit ) tbl_ptr++;

	/*  Calculate (ad_bits * "m") = [12i:20f] result.  Add [12i:20f] "n" constant (typ. n = neg number).  */ 
	TempInt32 = ( (int32_t)ad_bits_4f * (*tbl_ptr).m_value_16f ) + (*tbl_ptr).n_value_20f;
	/*  N O T E :  this could return a NEGATIVE temperature value!  */

	/*  Grab the integer portion (top two bytes) of the four-byte [16i:16f] value.  */
	TempInt16 = TempInt32>>16;

	/*  Round up if the top bit of the fractional part = 1  */
	if ( TempInt32 & b15 ) TempInt16++;

	return( TempInt16 );
}                




/*-----------------------------------------------------------------------------
*  u p d _ r t d _ t m p _ a n d _ s t a t u s
* 
*  This routine calculates a new "value" for the indicated rtd-based
*  analog_input record, based on the filtered a-to-d bits value in that record.
*  The "status" value is also updated.
*
*  LIMITS RANGE OF ALL VALUES TO -99 to +999!  
*  This helps avoid really high values when probe is unplugged or is
*  open-circuit, and avoids really low values when probe is shorted.
*-----------------------------------------------------------------------------*/

static void upd_rtd_tmp_and_status( uint8_t rtd_num )

     {
     static analog_input_t *rtd_ptr;

     rtd_ptr = &rtd[rtd_num];

     //  LIMIT RANGE OF ALL VALUES TO -99 to +999!  
     //  This helps avoid really high values when probe is unplugged or is open-circuit.
     //  Avoids really low values when probe is shorted.
     
     //  First, convert a-to-d bits to a raw temperature value ("raw_value") 
     //  We pass a [12i:4f] a-to-d value, and receive a [12i:4f] tmp value in return.
     (*rtd_ptr).raw_value = conv_rtd_ad_to_tmp_f( (*rtd_ptr).a_to_d_bits_4f );

     if ( (*rtd_ptr).raw_value > (999 << 4) )
          (*rtd_ptr).raw_value = (999 << 4);
     else if ( (*rtd_ptr).raw_value < (-99 << 4) )
          (*rtd_ptr).raw_value = (-99 << 4);

     //  Now apply the two-point gain/offset correction to get the "adjusted" value, 
     //  which is still in [12i:4f] format.  This is the temperature value at the sensor.
     (*rtd_ptr).sensor_value = int_mx_b_calc( (*rtd_ptr).raw_value, &sys1.rtd_calib_mx_b[rtd_num] ); 

     if ( (*rtd_ptr).sensor_value > (999 << 4) )
          (*rtd_ptr).sensor_value = (999 << 4);
     else if ( (*rtd_ptr).sensor_value < (-99 << 4) )
          (*rtd_ptr).sensor_value = (-99 << 4);

     //  "User Values" include the user offset.  Calculate the "detailed" user value first.
     (*rtd_ptr).user_value_4f = (*rtd_ptr).sensor_value + (sys1.rtd_user_offset[rtd_num] << 4);

     if ( (*rtd_ptr).user_value_4f > (999 << 4) )
          (*rtd_ptr).user_value_4f = (999 << 4);
     else if ( (*rtd_ptr).user_value_4f < (-99 << 4) )
          (*rtd_ptr).user_value_4f = (-99 << 4);
     
     //  Now round the detailed user-value [12i:4f] to an even integer value.
     //  (The "+0x08" rounds up before the shift.)
     (*rtd_ptr).user_value = ( (*rtd_ptr).user_value_4f + 0x08 ) >> 4;
          
     if ( (*rtd_ptr).user_value > 999 )
          (*rtd_ptr).user_value = 999;
     else if ( (*rtd_ptr).user_value < -99 )
          (*rtd_ptr).user_value = -99;


     //  Finally, set the status value, to indicate "hi", "lo", "failed", etc.
     if ( (*rtd_ptr).a_to_d_bits_4f < (RTD_SHORT_AD_BITS<<4) ) 
          (*rtd_ptr).status = AINP_SHORTED;

     else if ( (*rtd_ptr).a_to_d_bits_4f > (RTD_OPEN_AD_BITS<<4) ) 
          (*rtd_ptr).status = AINP_OPEN;

     else if ( (*rtd_ptr).user_value < RTD_LO_TMP_F )
          (*rtd_ptr).status = AINP_LO;

     else if ( (*rtd_ptr).user_value > RTD_HI_TMP_F ) 
          (*rtd_ptr).status = AINP_HI;

     else (*rtd_ptr).status = AINP_NORMAL;   

     //  " U n a v a i l a b l e "   o v e r r i d e ?        
     //  We need to keep probe reading "unavailable" for a second or two after an E-6 has occured and
     //  then vanished, to avoid seeing "-HI-", "532�F", "481�F", etc, as the average value filters down...
     if ( (*rtd_ptr).status >= AINP_FAILED )
          {
          //  If probe is *currently* open or shorted, keep the "unavail" count stuffed full, so when we 
          //  return to "good" status, we will indicate that the reading is unavailable for a brief time...
          (*rtd_ptr).unavail_cnt = RTD_UNAVAIL_DELAY;
          }
     else if ( (*rtd_ptr).unavail_cnt > 0 )
          {
          //  Probe not failed now, but "unavail" count not 0 yet -- override the status to show "unavailable".
          (*rtd_ptr).status = AINP_UNAVAIL;
          //  Decrement the "unavail" delay counter... 
          (*rtd_ptr).unavail_cnt--;
          }
        
     }




//-----------------------------------------------------------------------------------------------------------
//  u p d _ c p u _ t m p _ a n d _ s t a t u s
// 
//  This routine calculates a new "value" for the CPU temperature, which is monitored via an internal adc
//  channel 
//-----------------------------------------------------------------------------------------------------------

static void updateCPUTmpandStatus( void )
{
  uint16_t temp_word;

	//  cpu_tmp.a_to_d_bits is a fixed point [12i:4f] value.  
	//  We'll convert to an integer [16i:0f] ("+0x08" rounds up if top fract bit = 1)
	temp_word = ( cpu_tmp.a_to_d_bits_4f + 0x08 ) >> 4;
	
	// Convert to fahrenheit.
	cpu_tmp.raw_value = convertCPUBitsToF ( temp_word );
		
	//  At this point, we don't have any circuit calibration 
	cpu_tmp.sensor_value = cpu_tmp.raw_value;
	
	//  Now add calibration offset to get the actual working value
	cpu_tmp.user_value = cpu_tmp.sensor_value + sys1.cpu_tmp_user_offset;
	
	//  We don't really have any fractional bits, but we need to update the user_value_4f anyway...
	cpu_tmp.user_value_4f = cpu_tmp.user_value << 4;
	
	//  Finally, set the status value, to indicate "hi", "lo", "failed", etc. 
	
	//  >>> Note: No error status codes yet...   So if unavailable timer > 0 still (from pwr up),
	//  mark the status as "unavail", else simply indicate "normal".
	if ( cpu_tmp.unavail_cnt > 0 )
	     {
	     cpu_tmp.status = AINP_UNAVAIL;
	     cpu_tmp.unavail_cnt--;
	     }
	else cpu_tmp.status = AINP_NORMAL;
}


/*---------------------------------------------------------------------------------------
 *  u p d a t e _ l e f t _ o i l _ t m p _ t r e n d i n g _ 1 h z
 * 
 *  This routine updates the trending information (rate of rise) for the aux temp input.
 *  This routine should be called once per second, after the aux temperature value and
 *  status have been updated.
 *------------------------------------------------------------------------------------ */
static void upd_left_oil_tmp_trending_1hz( void )
     {
	  uint16_t temp_word;
     int16_t  TempInt16;

     //  If we have a good probe reading, track the pot tmp history and
     //  update the rate-of-rise.  If probe error, or unavailable, force
     //  history values and rate-of-rise to artificially safe values.
     if ( rtd[LEFT_TMP].status < AINP_UNAVAIL )
          {
          //  L e v e l   P r o b e s   R a t e - o f - r i s e
          //  Update the history arrays
          left_level1_tmp_f_4f[2] = left_level1_tmp_f_4f[1];
          left_level1_tmp_f_4f[1] = left_level1_tmp_f_4f[0];
          left_level1_tmp_f_4f[0] = rtd[LEFT_LEVEL1].user_value_4f;
          
          left_level2_tmp_f_4f[2] = left_level2_tmp_f_4f[1];
          left_level2_tmp_f_4f[1] = left_level2_tmp_f_4f[0];
          left_level2_tmp_f_4f[0] = rtd[LEFT_LEVEL2].user_value_4f;
          
          //  Calculate Deg-per-Sec, save as [8i:8f].  
          //  deg-per-sec = ( B - A ) / 2;   Then << 4 to convert 12i:4f to 8i:8f. 
          //  Div-by-2 followed by "<< 4" is equivalent to "<< 3".
          left_level1_deg_per_sec_8f = ( left_level1_tmp_f_4f[0] - left_level1_tmp_f_4f[2] ) << 3;

          left_level2_deg_per_sec_8f = ( left_level2_tmp_f_4f[0] - left_level2_tmp_f_4f[2] ) << 3;

        /* *****************************************************************************  
          >>> FIRST METHOD FOR "FAST" RATE-OF-RISE CALCULATION.  REMOVED IN P.71a
          //  "One second average" stuff and "faster" rate-of-rise calculation
          left_oil_1sec_avg_4f[2] = left_oil_1sec_avg_4f[1];
          left_oil_1sec_avg_4f[1] = left_oil_1sec_avg_4f[0];
          left_oil_1sec_avg_4f[0] = left_oil_1sec_avg_sum_4f / 4;

          left_oil_1sec_avg_sum_4f = 0;   //  reset for next accumulating period

          //  Calculate Deg-per-Sec, save as [8i:8f].  
          //  deg-per-sec = ( B - A ) / 2;   Then << 4 to convert 12i:4f to 8i:8f. 
          //  Div-by-2 followed by "<< 4" is equivalent to "<< 3".
          left_oil_tmp_fast_deg_f_per_sec_8f = 
                    (left_oil_1sec_avg_4f[0] - left_oil_1sec_avg_4f[2]) << 3;
         ***************************************************************************** */
                             
          //  O i l   T m p   R a t e - o f - r i s e

          //  Calculate "Fast" rate-of-rise for oil temp probe oil detection
          //  Want deg-per-sec = 7/8 old + 1/8 new = (7*old_deg_per_sec + new_difference) / 8.

          //  Calculate newest deg/sec reading: tmp_now - tmp_one_second_ago.  [Conv to 8i:8f]
          TempInt16 = ( rtd[LEFT_TMP].user_value_4f - left_oil_tmp_1sec_prev_4f ) << 4;
          //  Now add new_rdg + 7*old_deg_per_sec, and divide by 8.  ("+4" for rounding)
          left_oil_tmp_fast_deg_f_per_sec_8f = (7*left_oil_tmp_fast_deg_f_per_sec_8f + TempInt16) / 8;

          //  Finally, save current temperature for next time we come here          
          left_oil_tmp_1sec_prev_4f = rtd[LEFT_TMP].user_value_4f;


          //  We keep a history of [12i:4f] pot temperatures for the last 8 seconds -- 
          //  stored as UNSIGNED integers in an array.  (We'll convert neg. tmps to 0.)
          //  Slot[0] of the history array is the oldest value.  Slot[7] is always the
          //  most recent value.  We will use the "memmove()" function to first shift
          //  values [1] to [7] into slots [0] to [6], then we'll put the current temp
          //  value into slot[7].
          memmove( &left_oil_tmp_history_4f[0], &left_oil_tmp_history_4f[1], 
						(7*sizeof(left_oil_tmp_history_4f[0])) ); 
                                                   // move 7 unsigned integer values...

          //  Note:  We limit our "history" values to be between 0 and 500 -- well within
          //  normal working values -- so that we can count on our averaged values being 
          //  stored as signed [11i:5f] values (ie 0..1023).
          if ( rtd[LEFT_TMP].user_value_4f > (500<<4) )
               left_oil_tmp_history_4f[7] = (500<<4);  // No values > 500 in our history array...
          else if ( rtd[LEFT_TMP].user_value_4f < 0 )
               left_oil_tmp_history_4f[7] = 0;         // No neg. values in our history array...
          else left_oil_tmp_history_4f[7] = rtd[LEFT_TMP].user_value_4f;  
                                               // Else [12i:4f] value okay as is

          //  To smooth out our rate-of-rise formula and make it much less sensitive to 
          //  the a-to-d bit stairsteps (1 a-to-d bit change = approx 0.3 - 0.4�F change),
          //  we'll calculate an 8-second average temperature value once each second, and
          //  use these averaged temperatures as the basis for our rate of rise 
          //  calculation.  We'll keep a history of the last 9 averaged temps, in slots
          //  [0]..[8], and we'll store the averages in [10i:6f] format, in order to
          //  improve our precision.

          //  Slot[8] is always the most recent [10i:6f] averaged tmp value (clipped to
          //  range of 0 to 500.0).  We will use the "memmove()" function to shift values
          //  [1] to [8] into slots [0] to [7], then we'll put the newest averaged temp
          //   value into slot[8].
          memmove( &avgd_left_oil_tmp_history_6f[0], &avgd_left_oil_tmp_history_6f[1], 
						 (8*sizeof(avgd_left_oil_tmp_history_6f[0]))  );    
                                                  //  move 8 signed integer values...
  
          /*  Calculate the newest average pot tmp by summing last 8 [12i:4f] actual temperature values, dividing by 8,
          *   and converting to [10i:6f] format.  Since two of the "divide by 8" right shifts are canceled by
          *   the shift left 2 times format conversion, we'll only need to perform one right shift. 
          *   We'll sum into an UNSIGNED variable -- 8*500 could fill up all 12i bits -- then shift right once
          *   when storing into the history array, which holds [10i:6f] SIGNED numbers.  */
          temp_word = left_oil_tmp_history_4f[7] + left_oil_tmp_history_4f[6] 
                    + left_oil_tmp_history_4f[5] + left_oil_tmp_history_4f[4]
                    + left_oil_tmp_history_4f[3] + left_oil_tmp_history_4f[2] 
                    + left_oil_tmp_history_4f[1] + left_oil_tmp_history_4f[0];

          avgd_left_oil_tmp_history_6f[8] = ( (temp_word+0x0001) >> 1 );    /*  This should perform an UNSIGNED shift right!!!  */
          /*  The "+0x0001" will round up by adding 1 to the top fractional bit before the shift...  */

          /*  Resulting "averaged tmp" is now signed [10i:6f], but values should range from 0.0 to 500.0  */


          
          /* Now calculate the Rate-of-Rise value -- deg F per second rate that pot tmp is rising or falling.
          *  We use an "8-second delta tmp" as the basis for our rate-of-rise calculation.  We calculate the
          *  temperature difference over an 8-second span, and divide by 8 seconds, to get "degrees per second".  
          *
          *         deg_f_per_second = ( current_tmp - tmp_8_seconds_ago ) / 8 seconds.
          *
          *  We can perform the difference directly, since the max delta range is +500 to -500 and can fit into [10i:6f].
          *  To divide by 8 (to get rate "per second" from delta over 8 seconds), we shift right 3 times (signed shift).
          *  To convert from [10i:6f] to [8i:8f], we would shift left 2 times.  Two of the shifts cancel, so we only need 
          *  to shift right one time, and we'll have our "degrees per second" in [8i:8f] format.  */
          TempInt16 = avgd_left_oil_tmp_history_6f[8] - avgd_left_oil_tmp_history_6f[0]; /* [10i:6f] -- result ranges from -500.0 to +500.0 */
          left_oil_tmp_deg_f_per_sec_8f = TempInt16 >> 1;       /*  Divide by 8 (>>3) and adjust fixed pt format (<<2)  */
          /*  calculated "right_oil_tmp_deg_f_per_sec_8f" is now an [8i:8f] value.  */
          }

     else {
          //  Probe error or unavailable -- force safe values...
          //  Note: when probe leaves error condition and becomes "good" again, it will
          //  go through "unavailable" state for awhile, during which time the entire 
          //  history array will be filled with the most up-to-date tmp readings here --
          //  overwriting error values in array.
          
          //  Note:  We limit our "history" values to be between 0 and 500 -- well within
          //  normal working values -- so that we can count on our averaged values being 
          //  stored as signed [10i:6f] values (ie 0..511).
          if ( rtd[LEFT_TMP].user_value_4f > (500<<4) )
               TempInt16 = (500<<4);    // No values > 1000 in our history array...
          else if ( rtd[LEFT_TMP].user_value_4f < 0 )
               TempInt16 = 0;            // No neg. values in our history array...
          else TempInt16 = rtd[LEFT_TMP].user_value_4f;  
                                        // Else [12i:4f] value okay as is

          //  Fill the "pot tmp" history with [12i:4f] values
          for ( i = 0; i <= 7; i++ )
               left_oil_tmp_history_4f[i] = TempInt16;  
          left_oil_tmp_1sec_prev_4f = TempInt16;

          //  Fill the "averaged tmp" history with [10i:6f] values
          TempInt16 = ( TempInt16 << 2 );
          for ( i = 0; i <= 8; i++ )
               avgd_left_oil_tmp_history_6f[i] = TempInt16;
               
          //  Force "deg per second" value to 0 
          left_oil_tmp_deg_f_per_sec_8f = 0;
          left_oil_tmp_fast_deg_f_per_sec_8f = 0;

          //  Handle Level Sensors also
          left_level1_tmp_f_4f[0] = rtd[LEFT_LEVEL1].user_value_4f;
          left_level1_tmp_f_4f[1] = rtd[LEFT_LEVEL1].user_value_4f;
          left_level1_tmp_f_4f[2] = rtd[LEFT_LEVEL1].user_value_4f;

          left_level2_tmp_f_4f[0] = rtd[LEFT_LEVEL2].user_value_4f;
          left_level2_tmp_f_4f[1] = rtd[LEFT_LEVEL2].user_value_4f;
          left_level2_tmp_f_4f[2] = rtd[LEFT_LEVEL2].user_value_4f;

          left_level1_deg_per_sec_8f = 0;
          left_level2_deg_per_sec_8f = 0;
          }

     
     }



/*---------------------------------------------------------------------------------------------------------------------
*  u p d a t e _ r i g h t _ o i l _ t m p _ t r e n d i n g _ 1 h z
* 
*  This routine updates the trending information (rate of rise) for the pot temperature input.
*  This routine should be called once per second, after the pot temperature value and status has been updated.
*--------------------------------------------------------------------------------------------------------------------*/
static void upd_right_oil_tmp_trending_1hz( void )
     {
	  uint16_t temp_word;
     int16_t  TempInt16;

     /*  If we have a good probe reading, track the pot tmp history and   */
     /*  update the rate-of-rise.  If probe error, or unavailable, force  */
     /*  history values and rate-of-rise to artificially safe values.     */
     if ( rtd[RIGHT_TMP].status < AINP_UNAVAIL )
          {

          //  L e v e l   P r o b e s   R a t e - o f - r i s e
          //  Update the history arrays
          right_level1_tmp_f_4f[2] = right_level1_tmp_f_4f[1];
          right_level1_tmp_f_4f[1] = right_level1_tmp_f_4f[0];
          right_level1_tmp_f_4f[0] = rtd[RIGHT_LEVEL1].user_value_4f;
          
          right_level2_tmp_f_4f[2] = right_level2_tmp_f_4f[1];
          right_level2_tmp_f_4f[1] = right_level2_tmp_f_4f[0];
          right_level2_tmp_f_4f[0] = rtd[RIGHT_LEVEL2].user_value_4f;
          
          //  Calculate Deg-per-Sec, save as [8i:8f].  
          //  deg-per-sec = ( B - A ) / 2;   Then << 4 to convert 12i:4f to 8i:8f. 
          //  Div-by-2 followed by "<< 4" is equivalent to "<< 3".
          right_level1_deg_per_sec_8f = ( right_level1_tmp_f_4f[0] - right_level1_tmp_f_4f[2] ) << 3;

          right_level2_deg_per_sec_8f = ( right_level2_tmp_f_4f[0] - right_level2_tmp_f_4f[2] ) << 3;

        /* *****************************************************************************  
          >>> FIRST METHOD FOR "FAST" RATE-OF-RISE CALCULATION.  REMOVED IN P.71a
          //  "One second average" stuff and "faster" rate-of-rise calculation
          right_oil_1sec_avg_4f[2] = right_oil_1sec_avg_4f[1];
          right_oil_1sec_avg_4f[1] = right_oil_1sec_avg_4f[0];
          right_oil_1sec_avg_4f[0] = right_oil_1sec_avg_sum_4f / 4;

          right_oil_1sec_avg_sum_4f = 0;   //  reset for next accumulating period

          //  Calculate Deg-per-Sec, save as [8i:8f].  
          //  deg-per-sec = ( B - A ) / 2;   Then << 4 to convert 12i:4f to 8i:8f. 
          //  Div-by-2 followed by "<< 4" is equivalent to "<< 3".
          right_oil_tmp_fast_deg_f_per_sec_8f = 
                    (right_oil_1sec_avg_4f[0] - right_oil_1sec_avg_4f[2]) << 3;
         ***************************************************************************** */
                             
          //  Calculate "Fast" rate-of-rise for oil temp probe oil detection
          //  Want deg-per-sec = 7/8 old + 1/8 new = (7*old_deg_per_sec + new_difference) / 8.

          //  Calculate newest deg/sec reading: tmp_now - tmp_one_second_ago.  [Conv to 8i:8f]
          TempInt16 = ( rtd[RIGHT_TMP].user_value_4f - right_oil_tmp_1sec_prev_4f ) << 4;
          //  Now add new_rdg + 7*old_deg_per_sec, and divide by 8.  ("+4" for rounding)
          right_oil_tmp_fast_deg_f_per_sec_8f = (7*right_oil_tmp_fast_deg_f_per_sec_8f + TempInt16) / 8;

          //  Finally, save current temperature for next time we come here          
          right_oil_tmp_1sec_prev_4f = rtd[RIGHT_TMP].user_value_4f;


          /*  We keep a history of [12i:4f] pot temperatures for the last 8 seconds -- stored as 
          *   UNSIGNED integers in an array.  (We'll convert negative tmps to 0.)
          *   Slot[0] of the history array is the oldest value.  Slot[7] is always the most recent value.
          *   We will use the "memmove()" function to first shift values [1] to [7] into slots [0] to [6],
          *   then we'll put the current temp value into slot[7].  */
          memmove( &right_oil_tmp_history_4f[0], &right_oil_tmp_history_4f[1], 
						(7*sizeof(right_oil_tmp_history_4f[0]))  );    /*  move 7 unsigned integer values...  */

          /*  Note:  We limit our "history" values to be between 0 and 500 -- well within normal working values --
          *   so that we can count on our averaged values being stored as signed [10i:6f] values (ie 0..511).  */
          if ( rtd[RIGHT_TMP].user_value_4f > (500<<4) )
               right_oil_tmp_history_4f[7] = (500<<4);               /*  No values > 500 in our history array...  */
          else if ( rtd[RIGHT_TMP].user_value_4f < 0 )
               right_oil_tmp_history_4f[7] = 0;                      /*  No negative values in our history array...  */
          else right_oil_tmp_history_4f[7] = rtd[RIGHT_TMP].user_value_4f;      /*  Else [12i:4f] value okay as is  */

  
          /*  To smooth out our rate-of-rise formula and make it much less sensitive to the a-to-d bit
          *   stairsteps (1 a-to-d bit change = approx 0.3 - 0.4�F change), we'll calculate an 8-second average
          *   temperature value once each second, and use these averaged temperatures as the basis for our
          *   rate of rise calculation.  We'll keep a history of the last 9 averaged temps, in slots [8]..[16],
          *   and we'll store the averages in [10i:6f] format, in order to improve our precision.  */

          /*  Slot[8] is always the most recent [10i:6f] averaged tmp value (clipped to range of 0 to 500.0).
          *   We will use the "memmove()" function to shift values [1] to [8] into slots [0] to [7],
          *   then we'll put the newest averaged temp value into slot[8].  */
          memmove( &avgd_right_oil_tmp_history_6f[0], &avgd_right_oil_tmp_history_6f[1], 
						 (8*sizeof(avgd_right_oil_tmp_history_6f[0])) );    /*  move 8 signed integer values...  */
  
          /*  Calculate the newest average pot tmp by summing last 8 [12i:4f] actual temperature values, dividing by 8,
          *   and converting to [10i:6f] format.  Since two of the "divide by 8" right shifts are canceled by
          *   the shift left 2 times format conversion, we'll only need to perform one right shift. 
          *   We'll sum into an UNSIGNED variable -- 8*500 could fill up all 12i bits -- then shift right once
          *   when storing into the history array, which holds [10i:6f] SIGNED numbers.  */
          temp_word = right_oil_tmp_history_4f[7] + right_oil_tmp_history_4f[6] 
                    + right_oil_tmp_history_4f[5] + right_oil_tmp_history_4f[4]
                    + right_oil_tmp_history_4f[3] + right_oil_tmp_history_4f[2] 
                    + right_oil_tmp_history_4f[1] + right_oil_tmp_history_4f[0];

          avgd_right_oil_tmp_history_6f[8] = ( (temp_word+0x0001) >> 1 );    /*  This should perform an UNSIGNED shift right!!!  */
          /*  The "+0x0001" will round up by adding 1 to the top fractional bit before the shift...  */

          /*  Resulting "averaged tmp" is now signed [10i:6f], but values should range from 0.0 to 500.0  */
          
          /* Now calculate the Rate-of-Rise value -- deg F per second rate that pot tmp is rising or falling.
          *  We use an "8-second delta tmp" as the basis for our rate-of-rise calculation.  We calculate the
          *  temperature difference over an 8-second span, and divide by 8 seconds, to get "degrees per second".  
          *
          *         deg_f_per_second = ( current_tmp - tmp_8_seconds_ago ) / 8 seconds.
          *
          *  We can perform the difference directly, since the max delta range is +500 to -500 and can fit into [10i:6f].
          *  To divide by 8 (to get rate "per second" from delta over 8 seconds), we shift right 3 times (signed shift).
          *  To convert from [10i:6f] to [8i:8f], we would shift left 2 times.  Two of the shifts cancel, so we only need 
          *  to shift right one time, and we'll have our "degrees per second" in [8i:8f] format.  */
          TempInt16 = avgd_right_oil_tmp_history_6f[8] - avgd_right_oil_tmp_history_6f[0]; /* [10i:6f] -- result ranges from -500.0 to +500.0 */
          right_oil_tmp_deg_f_per_sec_8f = TempInt16 >> 1;       /*  Divide by 8 (>>3) and adjust fixed pt format (<<2)  */
          
          /*  calculated "right_oil_tmp_deg_f_per_sec_8f" is now an [8i:8f] value.  */

          }

     else {
          /*  Probe error or unavailable -- force safe values...  */
          /*  Note: when probe leaves error condition and becomes "good" again, it will go through    */
          /*  "unavailable" state for awhile, during which time the entire history array will be      */
          /*  filled with the most up-to-date tmp readings here -- overwriting error values in array. */
          
          /*  Note:  We limit our "history" values to be between 0 and 500 -- well within normal working values --
          *   so that we can count on our averaged values being stored as signed [10i:6f] values (ie 0..511).  */
          if ( rtd[RIGHT_TMP].user_value_4f > (500<<4) )
               TempInt16 = (500<<4);               /*  No values > 500 in our history array...  */
          else if ( rtd[RIGHT_TMP].user_value_4f < 0 )
               TempInt16 = 0;                      /*  No negative values in our history array...  */
          else TempInt16 = rtd[RIGHT_TMP].user_value_4f;   /*  Else [12i:4f] value okay as is  */

          /*  Fill the "pot tmp" history with [12i:4f] values  */
          for ( i = 0; i <= 7; i++ )
               right_oil_tmp_history_4f[i] = TempInt16;  
          right_oil_tmp_1sec_prev_4f = TempInt16;

          /*  Fill the "averaged tmp" history with [10i:6f] values  */
          TempInt16 = ( TempInt16 << 2 );
          for ( i = 0; i <= 8; i++ )
               avgd_right_oil_tmp_history_6f[i] = TempInt16;
               
          /*  Force "deg per second" value to 0  */
          right_oil_tmp_deg_f_per_sec_8f = 0;
          right_oil_tmp_fast_deg_f_per_sec_8f = 0;

          //  Handle Level Sensors also
          right_level1_tmp_f_4f[0] = rtd[RIGHT_LEVEL1].user_value_4f;
          right_level1_tmp_f_4f[1] = rtd[RIGHT_LEVEL1].user_value_4f;
          right_level1_tmp_f_4f[2] = rtd[RIGHT_LEVEL1].user_value_4f;

          right_level2_tmp_f_4f[0] = rtd[RIGHT_LEVEL2].user_value_4f;
          right_level2_tmp_f_4f[1] = rtd[RIGHT_LEVEL2].user_value_4f;
          right_level2_tmp_f_4f[2] = rtd[RIGHT_LEVEL2].user_value_4f;

          right_level1_deg_per_sec_8f = 0;
          right_level2_deg_per_sec_8f = 0;
          }

     
     }

//.......................................................................................
//  NOTE: For Demo (show unit) software, we fake all the temperature inputs
#ifdef DEMO_SOFTWARE

static void create_fake_left_vat_tmps( void )
     {
     uint8_t random;

     //  >>> DEMO: CREATE FAKE TEMPERATURES!
     if ( sys1.fryer_type & ft_SPLIT_VAT )
          {
          //  If more than 50�F under COOK setpt, jump to setpt-50�F
          if ( rtd[LEFT_TMP].raw_value < ((left_vat.cook_tmp_setpt_f-50) << 4) )
               rtd[LEFT_TMP].raw_value = (left_vat.cook_tmp_setpt_f-50) << 4;

          //  Else if more than 20�F over COOK setpt, jump to setpt+20�F
          else if ( rtd[LEFT_TMP].raw_value > ((left_vat.cook_tmp_setpt_f+20) << 4) )
               rtd[LEFT_TMP].raw_value = (left_vat.cook_tmp_setpt_f+20) << 4;

          //  Else if we are in IDLE mode, let the temperature drop
          //  the temperature should drop about X� per second, but only down to setpt-50
          else if ( left_vat.fryer_mode == fm_IDLE_MODE ) 
               {
               if ( rtd[LEFT_TMP].raw_value > ((left_vat.cook_tmp_setpt_f-50) << 4) )
                    rtd[LEFT_TMP].raw_value -= 0x0001;      // -1/16th of a degree every 1/4 sec
               }
          //  Else if we are in the first part of the cook cycle, or we are filtering,
          //  the temperature should drop about X� per second, but only down to setpt-20
          else if ( (left_vat.hc_load_anticip_heat_required)
                      && (rtd[LEFT_TMP].raw_value > ((left_vat.cook_tmp_setpt_f-20) << 4)) )
               {
               rtd[LEFT_TMP].raw_value -= 0x0006;      // -3/8th of a degree every 1/4 sec
               }
          //  Else if we are filtering,
          //  the temperature should drop about X� per second, but only down to setpt-20
          else if (left_vat.oil_mgmt_mode == AUTO_FILTER)
               {
               if ((left_vat.omm_state >= af_DRAINING)
                      && (rtd[LEFT_TMP].raw_value > ((left_vat.cook_tmp_setpt_f-20) << 4)) )
                 rtd[LEFT_TMP].raw_value -= 0x0002;      // -1/8th of a degree every 1/4 sec
               }
          //  Else if we are more than 3� below setpoint, head back toward setpoint
          else if ( rtd[LEFT_TMP].raw_value < ((left_vat.cook_tmp_setpt_f-3) << 4) )
               {
               rtd[LEFT_TMP].raw_value += 0x0004;      // -1/4th of a degree every 1/4 sec
               }
          //  Else if we are more than 3� above setpoint, head back toward setpoint
          else if ( rtd[LEFT_TMP].raw_value > ((left_vat.cook_tmp_setpt_f+3) << 4) )
               {
               rtd[LEFT_TMP].raw_value -= 0x0004;      // -1/4th of a degree every 1/4 sec
               }
          //  Else within the range setpt-3 to setpt+3, do some random up/down/no-change stuff
          else if ( rtd[LEFT_TMP].raw_value < ((left_vat.cook_tmp_setpt_f+0) << 4) )
               {
               random = TIM3UpCounter & 0x0F;    //  Low 4 bits of free-running timer
               if ( random <= 1 )
                    rtd[LEFT_TMP].raw_value -= 0x0004;      //  12%: move away from setpoint
               else if ( random <= 3 )
                    rtd[LEFT_TMP].raw_value += 0x0004;      //  12%: move toward setpoint
               }
          else {
               random = TIM3UpCounter & 0x0F;    //  Low 4 bits of free-running timer
               if ( random <= 1 )
                    rtd[LEFT_TMP].raw_value += 0x0004;      //  12%: move away from setpoint
               else if ( random <= 5 )
                    rtd[LEFT_TMP].raw_value -= 0x0004;      //  25%: move toward setpoint
               }

          //  Level probes should closely track the main probe
          rtd[LEFT_LEVEL1].raw_value = rtd[LEFT_TMP].raw_value;
          rtd[LEFT_LEVEL2].raw_value = rtd[LEFT_TMP].raw_value;


          //  Now update everything from the RAW values
          rtd[LEFT_TMP].sensor_value = rtd[LEFT_TMP].raw_value;
          rtd[LEFT_TMP].user_value_4f = rtd[LEFT_TMP].sensor_value;
          rtd[LEFT_TMP].user_value = ( rtd[LEFT_TMP].user_value_4f + 0x08 ) >> 4;
          
          rtd[LEFT_LEVEL1].sensor_value = rtd[LEFT_LEVEL1].raw_value;
          rtd[LEFT_LEVEL1].user_value_4f = rtd[LEFT_LEVEL1].sensor_value;
          rtd[LEFT_LEVEL1].user_value = ( rtd[LEFT_LEVEL1].user_value_4f + 0x08 ) >> 4;
          
          rtd[LEFT_LEVEL2].sensor_value = rtd[LEFT_LEVEL2].raw_value;
          rtd[LEFT_LEVEL2].user_value_4f = rtd[LEFT_LEVEL2].sensor_value;
          rtd[LEFT_LEVEL2].user_value = ( rtd[LEFT_LEVEL2].user_value_4f + 0x08 ) >> 4;
          

          //  All left probe readings are good...
          rtd[LEFT_TMP].status = AINP_NORMAL;
          rtd[LEFT_LEVEL1].status = AINP_NORMAL;
          rtd[LEFT_LEVEL2].status = AINP_NORMAL;
          rtd[LEFT_TMP].unavail_cnt = 0;
          rtd[LEFT_LEVEL1].unavail_cnt = 0;
          rtd[LEFT_LEVEL2].unavail_cnt = 0;
          }

     else {
          //  All left probe readings should be OPEN CIRCUIT (on a Full vat)
          rtd[LEFT_TMP].status = AINP_OPEN;
          rtd[LEFT_LEVEL1].status = AINP_OPEN;
          rtd[LEFT_LEVEL2].status = AINP_OPEN;
          rtd[LEFT_TMP].unavail_cnt = RTD_UNAVAIL_DELAY;
          rtd[LEFT_LEVEL1].unavail_cnt = RTD_UNAVAIL_DELAY;
          rtd[LEFT_LEVEL2].unavail_cnt = RTD_UNAVAIL_DELAY;
          }

// >>> Not needed for LOV/EE ARM hardware.
	  //  Make sure no circuit errors
//     ad_left_tmp_circuit_fault_cnt = 0;
//     left_vat.oil_tmp_circuit_fault_yn = YN_NO;

     }
     

static void create_fake_right_vat_tmps( void )
     {
     uint8_t random;
     
     //  >>> DEMO: CREATE FAKE TEMPERATURES!
     //  If more than 20�F under COOK setpt, jump to setpt-50�F
     if ( rtd[RIGHT_TMP].raw_value < ((right_vat.cook_tmp_setpt_f-50) << 4) )
          rtd[RIGHT_TMP].raw_value = (right_vat.cook_tmp_setpt_f-50) << 4;

     //  Else if more than 20�F over COOK setpt, jump to setpt+20�F
     else if ( rtd[RIGHT_TMP].raw_value > ((right_vat.cook_tmp_setpt_f+20) << 4) )
          rtd[RIGHT_TMP].raw_value = (right_vat.cook_tmp_setpt_f+20) << 4;

     //  Else if we are in IDLE mode, let the temperature drop
     //  the temperature should drop about X� per second, but only down to setpt-20
     else if ( (right_vat.fryer_mode == fm_IDLE_MODE) 
                    && (rtd[RIGHT_TMP].raw_value > ((right_vat.cook_tmp_setpt_f-50) << 4)) )
          {
          rtd[RIGHT_TMP].raw_value -= 0x0001;      // -1/16th of a degree every 1/4 sec
          }
     //  Else if we are in the first part of the cook cycle,
     //  the temperature should drop about X� per second, but only down to setpt-20
     else if ( (right_vat.hc_load_anticip_heat_required)
               && (rtd[RIGHT_TMP].raw_value > ((right_vat.cook_tmp_setpt_f-20) << 4)) )
          {
          rtd[RIGHT_TMP].raw_value -= 0x0006;      // -3/8th of a degree every 1/4 sec
          }
     //  Else if we are filtering,
     //  the temperature should drop about X� per second, but only down to setpt-20
     else if ( right_vat.oil_mgmt_mode == AUTO_FILTER )
          {
          if ((right_vat.omm_state >= af_DRAINING) &&
              ( rtd[RIGHT_TMP].raw_value > ((right_vat.cook_tmp_setpt_f-20) << 4) ) )
                rtd[RIGHT_TMP].raw_value -= 0x0002;      // -1/8th of a degree every 1/4 sec
          }
     //  Else if we are more than 3� below setpoint, head back toward setpoint
     else if ( rtd[RIGHT_TMP].raw_value < ((right_vat.cook_tmp_setpt_f-3) << 4) )
          {
          rtd[RIGHT_TMP].raw_value += 0x0004;      // -1/4th of a degree every 1/4 sec
          }
     //  Else if we are more than 3� above setpoint, head back toward setpoint
     else if ( rtd[RIGHT_TMP].raw_value > ((right_vat.cook_tmp_setpt_f+3) << 4) )
          {
          rtd[RIGHT_TMP].raw_value -= 0x0004;      // -1/4th of a degree every 1/4 sec
          }
     //  Else within the range setpt-3 to setpt+3, do some random up/down/no-change stuff
     else if ( rtd[RIGHT_TMP].raw_value <= ((right_vat.cook_tmp_setpt_f+0) << 4) )
          {
          random = TIM3UpCounter & 0x0F;    //  Low 4 bits of free-running timer
          if ( random <= 1 )
               rtd[RIGHT_TMP].raw_value -= 0x0004;      //  12%: move away from setpoint
          else if ( random <= 3 )
               rtd[RIGHT_TMP].raw_value += 0x0004;      //  12%: move toward setpoint
          }
     else {
          random = TIM3UpCounter & 0x0F;    //  Low 4 bits of free-running timer
          if ( random <= 1 )
               rtd[RIGHT_TMP].raw_value += 0x0004;      //  12%: move away from setpoint
          else if ( random <= 5 )
               rtd[RIGHT_TMP].raw_value -= 0x0004;      //  25%: move toward setpoint
          }

     //  Level probes should closely track the main probe
     rtd[RIGHT_LEVEL1].raw_value = rtd[RIGHT_TMP].raw_value;
     rtd[RIGHT_LEVEL2].raw_value = rtd[RIGHT_TMP].raw_value;


     //  Now update everything from the RAW values
     rtd[RIGHT_TMP].sensor_value = rtd[RIGHT_TMP].raw_value;
     rtd[RIGHT_TMP].user_value_4f = rtd[RIGHT_TMP].sensor_value;
     rtd[RIGHT_TMP].user_value = ( rtd[RIGHT_TMP].user_value_4f + 0x08 ) >> 4;
          
     rtd[RIGHT_LEVEL1].sensor_value = rtd[RIGHT_LEVEL1].raw_value;
     rtd[RIGHT_LEVEL1].user_value_4f = rtd[RIGHT_LEVEL1].sensor_value;
     rtd[RIGHT_LEVEL1].user_value = ( rtd[RIGHT_LEVEL1].user_value_4f + 0x08 ) >> 4;
          
     rtd[RIGHT_LEVEL2].sensor_value = rtd[RIGHT_LEVEL2].raw_value;
     rtd[RIGHT_LEVEL2].user_value_4f = rtd[RIGHT_LEVEL2].sensor_value;
     rtd[RIGHT_LEVEL2].user_value = ( rtd[RIGHT_LEVEL2].user_value_4f + 0x08 ) >> 4;
          
                 
     //  All right probe readings are good...
     rtd[RIGHT_TMP].status = AINP_NORMAL;
     rtd[RIGHT_LEVEL1].status = AINP_NORMAL;
     rtd[RIGHT_LEVEL2].status = AINP_NORMAL;
     rtd[RIGHT_TMP].unavail_cnt = 0;
     rtd[RIGHT_LEVEL1].unavail_cnt = 0;
     rtd[RIGHT_LEVEL2].unavail_cnt = 0;

// >>> Not needed for LOV/EE ARM hardware.
	  //  Make sure no circuit errors
//   ad_right_tmp_circuit_fault_cnt = 0;
//	  right_vat.oil_tmp_circuit_fault_yn = YN_NO;

     }

#endif
//.......................................................................................


/*-----------------------------------------------------------------------------------------------------------
 *  u p d _ l e f t _ a n a l o g _ u s e r _ v a l u e s _ 4 h z
 * 
 *  This routine calculates new "user values", etc.,  for the oil_tmp, cpu_tmp, and channel x analog inputs, 
 *  based on the current (filtered) a-to-d bit values for each.  This routine will also update the various
 *  trending (rate-of-rise) and history arrays as needed.
 *
 *  The analog inputs (a-to-d channels) are read and averaged 16 times per second, while the actual "user"
 *  values (temperature, volts, etc.) are generally recalculated only 4 times per second.
 *-----------------------------------------------------------------------------------------------------------*/

void upd_left_analog_user_values_4hz( void )
     
     {
     //  Decrement the update count (continous decrement -- no check for rollover) 
     //  This count is used to generate 1 hz timebase, etc., for trending and history routines.
     //  (Note: "bit mask and test for 0" is prefered means of generating sub-4hz timing)
     analog_upd_4hz_cnt--;

     //  ===============  L e f t   S i d e   R T D   i n p u t s  ===============
#ifdef DEMO_SOFTWARE
     create_fake_left_vat_tmps();
#else
	  upd_rtd_tmp_and_status( LEFT_TMP );
     upd_rtd_tmp_and_status( LEFT_LEVEL1 );
     upd_rtd_tmp_and_status( LEFT_LEVEL2 );
#endif
	  
   /* *******************************************************
     //  Update the "1-second average" sum
     TempInt16 = rtd[LEFT_TMP].user_value_4f;
     if ( TempInt16 > (500 << 4) )
          TempInt16 = (500 << 4);
     else if ( TempInt16 < 0 )
          TempInt16 = 0;
     left_oil_1sec_avg_sum_4f += TempInt16;
    ******************************************************* */

     //  1 HZ:  Update the pot temp trending data -- 1st derivatives, histories, etc.
     if ( (analog_upd_4hz_cnt & 0x03) == 0 )  
          {
          upd_left_oil_tmp_trending_1hz();
          }

     //  Left side oil temperature
     left_vat.oil_tmp_f = rtd[LEFT_TMP].user_value;
     left_vat.oil_tmp_f_4f = rtd[LEFT_TMP].user_value_4f;
     left_vat.oil_tmp_status = rtd[LEFT_TMP].status;
     left_vat.oil_tmp_deg_f_per_sec_8f = left_oil_tmp_deg_f_per_sec_8f;
     left_vat.oil_tmp_fast_deg_f_per_sec_8f = left_oil_tmp_fast_deg_f_per_sec_8f;
     

     //  ===== MONITOR RECORD HIGH TEMPERATURES =====
     //  Stats mode routines will watch the rt_highest_xxx values and will capture max.
     //  The "d_rt_highest..." value is "delayed" -- don't capture and log a new high
     //  value until we see if temperature input is going to an open circuit condition.
     if ( (rtd[LEFT_TMP].status >= AINP_UNAVAIL) || (prog_mode_active == MFG_MODE) )
          {
          //  Reset run-time highs for current AND PREVIOUS sample periods
          rt_highest_left_oil_tmp_f = 0;
          d_rt_highest_left_oil_tmp_f = 0;   // "delayed" rt_ values...
          }
     else if ( rtd[LEFT_TMP].user_value > rt_highest_left_oil_tmp_f )
          {
          //  Looks like we have a new high temperature...
          rt_highest_left_oil_tmp_f = rtd[LEFT_TMP].user_value;
          }
     }

/*-----------------------------------------------------------------------------------------------------------
 *  u p d _ r i g h t _ a n a l o g _ u s e r _ v a l u e s _ 4 h z       (plus update the CPU temp)
 * 
 *  This routine calculates new "user values", etc.,  for the oil_tmp, cpu_tmp, and channel x analog inputs, 
 *  based on the current (filtered) a-to-d bit values for each.  This routine will also update the various
 *  trending (rate-of-rise) and history arrays as needed.
 *
 *  The analog inputs (a-to-d channels) are read and averaged 16 times per second, while the actual "user"
 *  values (temperature, volts, etc.) are generally recalculated only 4 times per second.
 *-----------------------------------------------------------------------------------------------------------*/

void upd_right_analog_user_values_4hz( void )
     
     {
//     static uint8_t full_cnt;
//     static uint8_t i;

     //  ===============  R i g h t   S i d e   R T D   i n p u t s  ===============
#ifdef DEMO_SOFTWARE
     create_fake_right_vat_tmps();
#else
	  upd_rtd_tmp_and_status( RIGHT_TMP );
     upd_rtd_tmp_and_status( RIGHT_LEVEL1 );
     upd_rtd_tmp_and_status( RIGHT_LEVEL2 );
#endif
	  
   /* *******************************************************
     //  Update the "1-second average" sum
     TempInt16 = rtd[RIGHT_TMP].user_value_4f;
     if ( TempInt16 > (500 << 4) )
          TempInt16 = (500 << 4);
     else if ( TempInt16 < 0 )
          TempInt16 = 0;
     right_oil_1sec_avg_sum_4f += TempInt16;
    ******************************************************* */

     //  1HZ: Update the pot temp trending data -- 1st derivatives, histories, etc.
     if ( (analog_upd_4hz_cnt & 0x03) == 0 )  
          {
          upd_right_oil_tmp_trending_1hz();
          }

     right_vat.oil_tmp_f = rtd[RIGHT_TMP].user_value;
     right_vat.oil_tmp_f_4f = rtd[RIGHT_TMP].user_value_4f;
     right_vat.oil_tmp_status = rtd[RIGHT_TMP].status;
     right_vat.oil_tmp_deg_f_per_sec_8f = right_oil_tmp_deg_f_per_sec_8f;
     right_vat.oil_tmp_fast_deg_f_per_sec_8f = right_oil_tmp_fast_deg_f_per_sec_8f;


     //  ===== MONITOR RECORD HIGH TEMPERATURES =====
     //  Stats mode routines will watch the rt_highest_xxx values and will capture max.
     //  The "d_rt_highest..." value is "delayed" -- don't capture and log a new high
     //  value until we see if temperature input is going to an open circuit condition.
     if ( (rtd[RIGHT_TMP].status >= AINP_UNAVAIL) || (prog_mode_active == MFG_MODE) )
          {
          //  Reset run-time highs for current AND PREVIOUS sample periods
          rt_highest_right_oil_tmp_f = 0;
          d_rt_highest_right_oil_tmp_f = 0;   // "delayed" rt_ values...
          }
     else if ( rtd[RIGHT_TMP].user_value > rt_highest_right_oil_tmp_f )
          {
          //  Looks like we have a new high temperature...
          rt_highest_right_oil_tmp_f = rtd[RIGHT_TMP].user_value;
          }

     //  ===========  C P U   ( c o n t r o l l e r )   t e m p e r a t u r e  =============
     updateCPUTmpandStatus( );
     
     //  ===== MONITOR RECORD HIGH TEMPERATURES =====
     //  Stats mode routines will watch the rt_highest_xxx values and will capture max.
     //  The "d_rt_highest..." value is "delayed" -- don't capture and log a new high
     //  value until we see if temperature input is going to an open circuit condition.
     if ( cpu_tmp.status >= AINP_UNAVAIL)
          {
          rt_highest_cpu_tmp_f = 0;
          d_rt_highest_cpu_tmp_f = 0;
          }
     else if ( cpu_tmp.user_value > rt_highest_cpu_tmp_f )
          {
          rt_highest_cpu_tmp_f = cpu_tmp.user_value;
          }

     }




//---------------------------------------------------------------------------------------
//  f o r c e _ f a s t _ t m p _ u p d a t e s 
// 
//---------------------------------------------------------------------------------------

void force_fast_tmp_updates( void )
{
	//  For the DSC Safety Ciruit tests in Mfg mode, we want the two main temperature
	//  inputs to be updated as quickly as possible, so that we can grab accurate
	//  and fast readings as the user turns the pot.  The DSC test routine can call
	//  this function repeatedly to accomplish that.
	
	//  Since we call the "update rtd" routines directly here (rather than calling
	//  "upd_analog_user_values_4hz()"), this "force fast tmp" routine will have no
	//  affect on the history data, trend monitoring, etc., except that we will be
	//  operating the temperature inputs as unfiltered inputs.  One other difference
	//  is that the "unavailable" count will decrement 5 times as fast as normal, 
	//  so an unconnected probe will show a display value much more quickly after 
	//  it is plugged back in.
	
	//  Each time we complete another scan of the analog inputs, we will stuff the
	//  non-filtered a-to-d readings into the left tmp and right tmp data structures,
	//  then calculate new temperature values using the non-filtered a-to-d values.
	//  (We already read and hold unfiltered tmp a-to-d bit values in order to perform
	//  the temperature circuit validation testing -- compare to un-amped tmp inps.)

	if ( ad_analog_inps_scan_cnt > 0 )
	{
		//  Get the unfiltered a-to-d bits and force it into the
		//  left tmp probe data structure, then calc new temperature.
		rtd[LEFT_TMP].a_to_d_bits_4f = ad_left_tmp_a_to_d_bits;
		upd_rtd_tmp_and_status( LEFT_TMP );

		left_vat.oil_tmp_f = rtd[LEFT_TMP].user_value;
		left_vat.oil_tmp_f_4f = rtd[LEFT_TMP].user_value_4f;
		left_vat.oil_tmp_status = rtd[LEFT_TMP].status;

		//  Same thing for the right side
		rtd[RIGHT_TMP].a_to_d_bits_4f = ad_right_tmp_a_to_d_bits;
		upd_rtd_tmp_and_status( RIGHT_TMP );
		
		right_vat.oil_tmp_f = rtd[RIGHT_TMP].user_value;
		right_vat.oil_tmp_f_4f = rtd[RIGHT_TMP].user_value_4f;
		right_vat.oil_tmp_status = rtd[RIGHT_TMP].status;

		ad_analog_inps_scan_cnt = 0;
	}
}
     



/*  end of file  */


