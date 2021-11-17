/* *********************************************************************** */
/*                                                                         */
/*                           A n a l o g . H                               */
/*                                                                         */
/* This file supplies the analog-to-digital variables and data structures. */
/* *********************************************************************** */

#ifndef ANALOG_H
#define ANALOG_H

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
//  C P U   I D
//  As significant hardware changes are made to the CPU board, we will modify the values
//  of 3 port pins for a combination of 8 possible boards.  Software can then modify execution
//  to fit to the various board types.


// >>> Need code, variable for tracking board version (0-7).
// >>> ad_cpu_id is currently hard coded in analog.c as CPU_VER_H.
// >>> There currently is no init of ad_cpu_id at power up.  Should there be??? cjv.

extern uint8_t  ad_cpu_id;
#define CPU_ID_UNKNOWN  0	//  Reset to this only at pwr up, until real reading available
#define CPU_VER_H			1	//  First version of the ARM board.


// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
//   * * *   E x t e r n a l   A - t o - D   * * *

/*  Max Channel for the TLC2543 12-bit A-to-D converter.  */
/*  Channels 0..10 are variable analog inputs (range from 0 to 0x3FF bits). */
/*  Channel 11 is the midpoint voltage reference (should be 0x200 bits).    */
/*  Channel 12 is the Vref- voltage reference (should be 0x000 bits).       */
/*  Channel 13 is the Vref+ voltage reference (should be 0x3FF bits).       */
/*  (Channel 14 is the power-down code -- avoid using...)                   */

// #define AD_MAX_CH  13

// Index:					MUX:									ADC:
// 0- LEFT_TMP 			RTD_LEFT_TMP_MUX_CHANNEL		MUX_OUTPUT_AD_CHANNEL
// 1- LEFT_LEVEL1			RTD_LEFT_LEVEL1_MUX_CHANNEL	MUX_OUTPUT_AD_CHANNEL
// 2- LEFT_LEVEL2			RTD_LEFT_LEVEL2_MUX_CHANNEL	MUX_OUTPUT_AD_CHANNEL
// 3- RIGHT_TMP			RTD_RIGHT_TMP_MUX_CHANNEL		MUX_OUTPUT_AD_CHANNEL
// 4- RIGHT_LEVEL1		RTD_RIGHT_LEVEL1_MUX_CHANNEL	MUX_OUTPUT_AD_CHANNEL
// 5- RIGHT_LEVEL2		RTD_RIGHT_LEVEL2_MUX_CHANNEL	MUX_OUTPUT_AD_CHANNEL
// 6- LEFT FPS				RTD_LEFT_FPS_MUX_CHANNEL		MUX_OUTPUT_AD_CHANNEL
// 7- RIGHT FPS			RTD_RIGHT_FPS_MUX_CHANNEL		MUX_OUTPUT_AD_CHANNEL
// 8- 1/2-SCALE Reading	Don't care							AD_TEST_CH_AD_COMMAND

// LOV Design:
#define HALF_SCALE_INDEX	8
#define AD_MAX_INDEX 8

// Crank index up to 11 if amp sensors are added.
// 9-	AMP1					Don't care							CT1_AD_COMMAND
// 10- AMP2					Don't care							CT2_AD_COMMAND
// 11- AMP3					Don't care							CT3_AD_COMMAND

// #define AD_MAX_INDEX 		11


//  A - t o - D   C h a r a c t e r i s t i c s
//  These values define the TLC2543 converter chip as implemented on our board.
#define AD_MIN_BITS  0
#define AD_MAX_BITS  4095     /*  12-bit a-to-d converter  */

#define AD_VREF_NEG_MV  0000  /*  0000mv = grounded Vref-    */
#define AD_VREF_POS_MV  5000  /*  5000mV = 5.000 volt Vref+  */


//  A n a l o g   I n p u t   C h a n n e l s
//  Most inputs ( Pot tmp, etc.) are constant assignments and are always read from the same
//  adc channel.
//
//  In addition, however, a special "run-time configurable" input channel is also read by the
//  "scan_analog_inputs_16hz" routine.  The channel number is determined by the current value
//  in the "ad_ch_x_input.ch_index" variable, which may be set to any value from 0 to 14.
//  This channel lets test software or "FYI" features read a specific analog input as required,
//  without the overhead of always reading all inputs that might occasionally be of interest.

/*  These values indicate the a-to-d channel assignments  */

// Arm design.
// Several inputs coming from a MUX with gain are read into channel 0 of the A/D.

// External A/D inputs:
#define MUX_OUTPUT_AD_CHANNEL		0	// MUX output.  Channel 0 input of ext. A/D.
// No connect on channel 1.

// >>> These channels are currently NOT used.
//----------------------------------------------
#define AN5_XFRMR_AD_CHANNEL		2	// CFA transformer voltage monitoring.
#define AN6_AD_CHANNEL				3	// * NOTE
#define AN7_AD_CHANNEL				4	// * NOTE
#define AN8_AD_CHANNEL				5	//	* NOTE
#define AN10_AD_CHANNEL				6	// * NOTE
#define AN9_AD_CHANNEL				7	// * NOTE
#define CT3_AD_CHANNEL				8	// CFA, current transformer monitoring.
#define CT2_AD_CHANNEL				9	// CFA, current transformer monitoring.
#define CT1_AD_CHANNEL				10	// CFA, current transformer monitoring.
//----------------------------------------------

//  Test channel
#define AD_TEST_CHANNEL           11    //  Half-scale reference input -- should return 2048

// * NOTE:  Notice that AN6, AN7, AN8, AN9, AN10 are NOT tied to channels 6,7,8,9,10.
// These are labels off a connector on the old HC11 board design.

// >>> HC11 design.  Was this every used???
// #define IO_BD_DETECT_CHANNEL       5    //  Resistor divider to detect what type of I/O board



//  a d _ c h _ x _ i d _ t e x t 8
//  These labels are used with the "Analog" display feature, which let's us view any of the
//  a-to-d channels in Info Mode, or Tech Mode, etc.
extern const char ad_ch_x_id_text8[AD_MAX_INDEX+1][9];

// extern const char ad_ARM_ch_x_id_text8[AD_ARM_MAX_CH+1][9]




//  These values indicate the command codes that must be sent to the a-to-d to read the
//  corresponding input.  For the TI TLC2543 converter, the command code has the channel
//  number in the top 4 bits, and the remaining bits select data length, msb or lsb first
//  mode, and unipolar or bipolar mode.
//
//    b7    b6    b5    b4    b3    b2    b1    b0
//   |---channel number---|   L1    L0    LSBF  BIP
//     x     x     x     x     1     1     0     0
//
//   L1 L0 :  01 = 8-bit data, x0 = 12-bit, 11 = 16-bit
//    LSBF :  0 = MSB first, 1 = LSB first
//    BIP  :  0 = unipolar (binary),  1 = bipolar(2's compl)
//
//  For our normal operation, we will require 16-bit data, MSB first, unipolar format,
//  so the low half of each command byte is 0x0C.

// ADC commands:
#define  MUX_AD_COMMAND  ((MUX_OUTPUT_AD_CHANNEL<<4) | 0x0C)

// >>> These commands not implimented yet.  cjv.
//----------------------------------------------
#define  AN5_XFRMR_AD_COMMAND  ((AN5_XFRMR_AD_CHANNEL<<4) | 0x0C)
#define  AN6_AD_COMMAND  ((AN6_AD_CHANNEL<<4) | 0x0C)
#define  AN7_AD_COMMAND  ((AN7_AD_CHANNEL<<4) | 0x0C)
#define  AN8_AD_COMMAND  ((AN8_AD_CHANNEL<<4) | 0x0C)
#define  AN10_AD_COMMAND  ((AN10_AD_CHANNEL<<4) | 0x0C)
#define  AN9_AD_COMMAND  ((AN9_AD_CHANNEL<<4) | 0x0C)
#define  CT3_AD_COMMAND  ((CT3_AD_CHANNEL<<4) | 0x0C)
#define  CT2_AD_COMMAND  ((CT2_AD_CHANNEL<<4) | 0x0C)
#define  CT1_AD_COMMAND  ((CT1_AD_CHANNEL<<4) | 0x0C)
//----------------------------------------------

#define  AD_TEST_CH_AD_COMMAND  ((AD_TEST_CHANNEL<<4) | 0x0C)




// >>> HC11 design.  Was this every used???
//#define  IO_BD_DETECT_AD_COMMAND  ((IO_BD_DETECT_CHANNEL<<4) | 0x0C)


//  C h a n n e l   " X "   S u p p o r t
//  Note: this command value is not a simple constant -- the "shift and OR" operations will be
//  performed at run-time, using the current value of the ad_ch_x_input.ch_index variable.
#define  AD_CH_X_AD_COMMAND  ((ad_ch_x_input.ch_index<<4) | 0x0C)


/*   A n a l o g   I n p u t s
 *
 *  The "analog_input_type" described here may be used for a wide range of analog inputs, include RTD
 *  temperature inputs, thermistor inputs for CPU temperature measurement, current (ampere) inputs, etc.
 *
 *  The data structure includes a "status" flag, which indicates whether the input is currently failed or not,
 *  is in a displayable range, is valid but above or below the failed range, etc.  This status flag can be used
 *  by display routines, application-level routines, etc, to ascertain whether or not the input is reliable,
 *  displayable, failed, etc.
 *
 *  For example, a single temperature display routine could service both RTD inputs and Thermistor input.
 *  The display routine would simply examine the sensor_x.status flag to determine whether to display
 *  "High", "low", or a temperature value, without having to know anything specific about the input.
 *  That is, the RTD inputs might be displayable to 700�F before showing "High", while the thermistor
 *  might top out at 180�.  These limitations would only need to be known to the analog input routines,
 *  however, so it can set the status flag appropriately.  The display routine will simply check the status
 *  flag, without having to worry about the actual high and low limit values.  */


#define  AINP_NORMAL  0
#define  AINP_LO      1
#define  AINP_HI      2
#define  AINP_UNAVAIL 3
#define  AINP_FAILED  4
#define  AINP_OPEN    5
#define  AINP_SHORTED 6


/*  Analog Input Status values:
 *
 *    AINP_NORMAL:   input is valid and in displayable range
 *
 *    AINP_LO:       input is valid but too low to display
 *
 *    AINP_HI:       input is valid but too high to display
 *
 *    AINP_UNAVAIL:  input is unavailable, but not necessarily failed.
 *                   ex1: probe just plugged in, not yet filtered down to reliable value.
 *                   ex2: just powered up, input device not warmed up yet, etc.
 *
 *    AINP_FAIL:     non-specific failure code
 *
 *    AINP_OPEN:     failed, open-circuit
 *
 *    AINP_SHORT:    failed, short-circuit
 *
 *
 *  Note: all specific failure codes will be > AINP_FAIL, so a routine
 *  may test for a failed input by testing for any status code >= AINP_FAIL:
 *
 *         if ( xyz_inp.Status >= AINP_FAIL )
 *              signal_analog_input_failure();
 *  */

typedef struct
{
	//  The "user_value" and the "status" are the variables typically accessed by application level routines.

	int16_t  user_value;    //  Current, "user" value, in real-word units: DegreesF or milliamps, etc.
	                    		//  This value includes "user offsets", etc -- ie add 10 deg to probe reading, etc.

	int16_t  user_value_4f; //  Current, "user" value, in real-word units: DegreesF or milliamps, etc.
	                    		//  This value includes "user offsets", etc -- ie add 10 deg to probe reading, etc.

	uint8_t status;        	//  Input status -- hi, lo, failed, etc -- see AINP_ defines above


	//  The following variables are typically "low-level" variables --

	uint8_t unavail_cnt;   	//  This count -- decremented at 4hz rate that "upd_analog_user_values" is called --
	                    		//  is used to time the "unavailable" delay period at startup, or when input
	                    		//  is in transition from a "bad" reading (unplugged?) to a good reading.

	uint16_t a_to_d_bits_4f;   //  Current averaged a-to-d bit value [12i:4f]

	int16_t  raw_value;     //  A-to-d value converted to real-world units, (possibly with extra fraction bits...)
	                    		//  but before any calibrations adjustments, etc., have been applied

	int16_t  sensor_value;  //  Raw value adjusted or corrected by whatever circuit calibration information we have.
	                    		//  This variable is our best representation of the true value that the sensor is directly
	                    		//  sensing, but DOES NOT include fixed offsets, etc.  (see notes below)
} analog_input_t;


/*  Notes concerning the "raw_value", "sensor_value", and "user_value" variables:
 *
 *  The "raw_value" is simply the a-to-d bits converted to sensor units, without any board-to-board
 *  calibration adjustments applied yet.
 *
 *  The "sensor_value" is a "corrected" version of the raw_value (if possible), based on some characterization
 *  of the specific control board and circuits (ie a 2-pt calibration in mfg mode).  Generally, known calibration
 *  references are applied to the sensor inputs, and the control analyzes how the actual reading compares to the
 *  expected value, and produces and stores an appropriate compensation function.
 *
 *  The "sensor_value" should represent our best estimate of what the parameter value really is AT THE SENSOR
 *  LOCATION.  If measuring temperature with an RTD, for example, this "sensor_value" indicates our best
 *  determination of the actual temperature at the RTD location.  This value WILL NOT, however, include
 *  fixed offsets or similar "user offset" adjustments.  For example, if we detemine that a the temperature
 *  in the middle of a holding cabinet is typically 10�F higher than the temperature at the RTD, then the
 *  "user_value" variable would have this permanent 10� offset applied, but not the "sensor_value".
 *
 *  Example:
 *     read in 2095 from a-to-d:                             ad_bits = 2095
 *     raw_value = conv_ad_to_degf( ad_bits );               raw_value = 328�F
 *     sensor_value = gain_ofs_compensation( raw_value );    sensor_value = 325�F
 *     user_value = adj_value + user_offset;                 user_value = 335�F
 *
 *  In this example, we have determined that the RTD temperature is 325�F.  However, a "user offset" of 10�F is
 *  applied, so the "user value" is then 335� (325+10).  The fryer would display the oil temp as "335�F", and
 *  would regulate based on the "user_value".  For example, if the setpoint was 330� the heat would be OFF,
 *  even though the probe is actually measuring 325�F.  */




/*  Power-Up Init values for A-to-D filter values:
 *  We will initialize the a-to-d filter values to known good values at each startup, to prevent
 *  a "faded" a-to-d value from signalling an error condition or artificially high value in the first
 *  few seconds after startup, as it averages down to a good value.  These transient errors are generally
 *  not visible to the user, as they disappear before the power-up display sequence is completed, but
 *  they may show up in error logs or in record high temperature logs.  */

// >>> Could find no references.

//#define OIL_TMP_AD_BITS_INIT  0x500     /*  *Very Roughly*: 0x500 bits (of 4095) = somewhere around 25� F  */

//#define CPU_TMP_AD_BITS_INIT  0x100     /*  *Very Roughly*: 0x100 bits (of 4095) = about 21�F  */


/*  C a l i b r a t i o n   V a l u e s   a n d   L i m i t s  */

/*  Reference values for the two-point calibration   */
#define RTD_CALIB_REF1_TMP_F  100
#define RTD_CALIB_REF2_TMP_F  500

/*  Acceptance limits for the two-point calibration  */
#define MIN_RTD_CALIB_RDG1_TMP_F  (RTD_CALIB_REF1_TMP_F-50)
#define MAX_RTD_CALIB_RDG1_TMP_F  (RTD_CALIB_REF1_TMP_F+50)

#define MIN_RTD_CALIB_RDG2_TMP_F  (RTD_CALIB_REF2_TMP_F-50)
#define MAX_RTD_CALIB_RDG2_TMP_F  (RTD_CALIB_REF2_TMP_F+50)


/*  U s e r   O f f s e t s   */

/*  In this application, all the "offsets" default to 0.  The working  */
/*  temperature is the same as the (calibrated) sensor temperature.    */
#define CPU_TMP_USER_OFFSET_INIT  0
#define OIL_TMP_USER_OFFSET_INIT  0



#define MAX_POS_RTD_USER_OFFSET_F 15
#define MAX_NEG_RTD_USER_OFFSET_F -15

#define MAX_POS_CPU_USER_OFFSET_F 15
#define MAX_NEG_CPU_USER_OFFSET_F -15



/*   V A R I A B L E   D E C L A R A T I O N S    */

extern uint8_t  ad_abnormal_yn;           //  YES ==> A-to-D not operating correctly (maybe 12v failure)
extern uint16_t abnormalHalfScaleADCBits;	//  Test half scale bit reading from ADC.  Nominal value = 2048.


//  In general, the a-to-d inputs are read in and filtered (averaged) 16 times per second, while the
//  corresponding real-world values (temperature, milliamps, etc) are only recalculated 4 times per second.
//  The "need_to_recalc_analogs" flag is set "TRUE" by a timer interrupt routine 4 times per second.  The
//  main loop will monitor this flag, and call the appropriate temperature and current update routines when
//  it sees it set TRUE, then will clear the "need_to_recalc_analogs" flag.

extern uint8_t  need_to_recalc_left_analogs;

extern uint8_t  need_to_recalc_right_analogs;


// These are the analog input data structures

extern analog_input_t    cpu_tmp;       //  Controller (thermistor) temperature

#define NUM_RTDS   8
// WARNING:  THE SYS RECORD USES NUM_RTDS TO ALLOCATE PROBE VARIABLES.
// THIS VALUE CAN ONLY BE CHANGED ON NEW PROJECTS.
// A REVISION OF CODE MUST ADD ADDITIONAL PROBES AT THE BOTTOM OF THE SYS RECORD.
// OTHERWISE, THE EXISTING SYS RECORD ON THE "OLD" CONTROL IN THE FIELD WOULD BE REARRANGED.
// THIS IN TURN COULD LEAD TO UNEXPECTED CONDITIONS.

#define MAX_RTD    (NUM_RTDS-1)
extern analog_input_t    rtd[NUM_RTDS];  //  6 RTD inputs on split vat: 2 for temperature, 4 for oil level

#define LEFT_TMP   	0         //  Main temperature reference on left split vat
#define RIGHT_TMP    1         //  Main temperature on right split vat, or on full vat

#define LEFT_LEVEL1  2         //  "Oil Level" reference rtd's -- left side
#define LEFT_LEVEL2  3

#define RIGHT_LEVEL1 4         //  "Oil Level" reference rtd's -- right side or full vat
#define RIGHT_LEVEL2 5

#define LEFT_FPS		6
#define RIGHT_FPS		7

//  E x t r a   A n a l o g   I n p u t
//  This data structure is used to monitor a run-time selectable a-to-d channel,
//  primarily for testing and diagnostic purposes.

typedef struct
{
	uint16_t 	a_to_d_bits_4f;  	//  Current averaged a-to-d bit value [12i:4f]
	uint8_t		ch_index;    		//  Which a-to-d channel to monitor...
} ad_ch_x_input_t;


extern ad_ch_x_input_t ad_ch_x_input;

// >>> If needed we could develop ARM support for it's internal A/D channels.  cjv.
// >>> Application code would need to be written in HPInfoMode.c, show_ad_ch_x_inp_info.
// >>> prog_substep could be used in this function to switch between external ADC(1) and
// >>> internal ARM ADC(2).
/*
extern ad_ch_x_input_t ad_ARM_ch_x_input;

Would need this declared in Analog.c as well.

*/


/*   F U N C T I O N   P R O T O T Y P E S   */

void pu_init0_analog_sys( void );
void scan_next_analog_inp_300hz( void );
void upd_left_analog_user_values_4hz( void );
void upd_right_analog_user_values_4hz( void );
void force_fast_tmp_updates( void );
uint8_t bad_rtd_calib_data( int_mx_b_type *mx_b_ptr );
void init_rtd_calib_data( int_mx_b_type *mx_b_ptr );

#endif // ANALOG_H

/*  end of file  */


