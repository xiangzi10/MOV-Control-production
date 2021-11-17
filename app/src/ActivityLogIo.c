// ***********************************************************************
//
//                         A c t i v i t y L o g I o . C
//
//  This file provides Statistics viewing mode.
// ***********************************************************************

#define  FILE_ActivityLogIo_C

#include "Display_public.h"

#include "MyDefs.h"

//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "ActivityLog.h"
#include "Display.h"
#include "Errors.h"
#include "KeyInp.h"
#include "Misc.h"        /*  "Press and hold to Exit" routines...  */
#include "Msgs.h"
#include "Products.h"
#include "Prog.h"        /*  prog_mode_active code and definitions; prog_step vars, etc.  */
#include "Put.h"
#include "SpkrCtrl.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"


// Variables:

int16_t  aio_log_x_code;
int16_t  aio_log_x_subcode1;
int16_t  aio_log_x_subcode2;

uint8_t  aio_log_x_deg_symbol;      //  Can't use CHAR_DEG for external outputs

//  The A-LOG display format has room for 8 chars in each sequence of the display.
//  NOTE: These arrays ARE NOT used as NUL-terminated strings!!! 
//        But an "empty" (unused) string WILL have a NUL character in byte[0].
char  aio_log_x_msg1[8];
char  aio_log_x_msg2[8];     //  NOTE: These are NOT null-terminated strings!
char  aio_log_x_msg3[8];



//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)

extern const char stats_activity_log_msg[];

// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)


// #pragma memory=default

 
//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)

// From SysParms.C
// extern const char fryer_type_text7[ft_MAX_VALUE+1][8];

// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================
 
 



/* ---------------- V A R I A B L E   D E C L A R A T I O N S --------------- */


/*  p r o g _ t r a v e l _ c o d e :
 *  When the current step is done, handler assigns a value to "travel_code" to indicate where we need to go next  
 *  (fwd, backward, etc.).  The "dispatcher" code can then analyze the travel code and set the new "prog_step"
 *  value appropriately.  Note that "stepping forward", for example, doesn't necessarily mean simply increment the
 *  prog_step variable from i to i+1:  if doing multiple interval product programming, we might be stepping from the
 *  last parameter on the current interval to the first parameter of the next interval, which could mean changing
 *  prog_step from 7 back to 4, while incrementing the interval number.
 *
 *  For example, if the user has programmed the time setting, and then presses the BACK button, the step handler will
 *  set prog_substep = THIS_STEP_DONE, and will set travel_code = STEP_BACK.  The dispatcher code at the bottom of the
 *  do_prog_user_io routine will then decide what the "previous" step is and set the prog_step appropriately:
 *  if we are on a single-interval product, then the step before "time" is probably the "enter product name" step.  
 *  However, if we are on the "time" setting of intvl #2 (mult. intvl prod), then the previous step is probably to 
 *  circle back around to the LAST step of intvl #1.  */

/* ................  d e f i n e d   i n   p r o g . h  ................
     uint8_t  prog_travel_code;   

     #define  STEP_FWD        1         / *  Advance to the "next" step  * /
     #define  STEP_BACK       2         / *  Backup to the "previous" step * /
   ................................................................... */




/*  " L o c a l "   V a r i a b l e s  */
/* These variablesa are declared "static" to hide them from other   */
/* routines, and to let us use simple names without fear of conflict */
/* from other routines.                                              */

#define STATS_SAVE_DELAY_16THS  16

// static  uint8_t data_for_ext_com; never referenced cjv.



//  These variables are used to read Activity Log records from the eeprom
// static alog_ee_rec_type  ee_rec; never referenced cjv.
// static uint16_t alog_ee_index;  never referenced cjv.



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++   C o d e S e g   +++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma function=banked

// #pragma codeseg( ActivityLogIo_Code )


// --------------------------------------------------------------------------------------
//  s e t _ m s g 2 _ t o _ s h o w _ t m r _ a n d _ b t n _ n u m 
//
//  This routine examines the current value of "aio_log_x_subcode1" and constructs the 
//  appropriate "timer number" and "button number" display in aio_log_x_msg2.  
// --------------------------------------------------------------------------------------
static void set_msg2_to_show_tmr_and_btn_num( void )
{
	uint8_t  temp_byte;

	//  N O T E :  This routine works with the global aio_log_x_ variables.
	//  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
	//  Results (text outputs) are placed in the aio_log_x_msg[] vars.

	//  We'll display 'L'/'R' "TMR" '1'/'2' 'Bx', where x is the button number.
	//  Examples: LTMR1 B3 ==> Left side Timer 1, using product button '3'
	put_ptr = &aio_log_x_msg2[0];
	put_text( "LTmr1 B" );

	//  Left side or Right side timer?  (Note: L/R *side*, not L/R vat...)
	if ( aio_log_x_subcode1 & bTMR_SIDE ) aio_log_x_msg2[0] = 'R';

	//  Timer 1 or Timer 2?
	if ( aio_log_x_subcode1 & bTMR_INDEX ) aio_log_x_msg2[4] = '2';    //  Change Timer 'T1' to Timer 'T2'

	//  Which product button? (1,2,3,4,5,6,7,8,9,0)
	//  Subcode1 should hold product index (0..9).  Show as B1 to B0.
	temp_byte = (aio_log_x_subcode1 & 0x0F) + 1;      //  index 0..9 ==> button 1..10
	if ( temp_byte == 10 ) temp_byte = 0;             //  button 10: show as button 0
	aio_log_x_msg2[7] = '0' + temp_byte;
}


// -----------------------------------------------------------------------------------------------------
//  put_text_prog_mode()
//
//  Puts an 8-char description of the indicated program mode at the put_ptr location & advances ptr.
// -----------------------------------------------------------------------------------------------------
void put_text_prog_mode(uint8_t prog_mode)
{
	switch ( prog_mode )
	{
	case LEVEL_X_ACTIVATION:           put_text( "Tmp+Info" );  break;

	// ------ LEVEL1 ------
	case LEVEL_1_PROG_MENU:            put_text( "Level-1" );   break;

	case PROD_PROG_MODE:               put_text( "Prod Prg" );  break;
	case AIF_CLK_PROG_MODE:            put_text( "AIF-Clk" );   break;
	case CLEAN_OUT_ACTIVATION_MODE:    put_text( "Dp Clean" );  break;
	case SETUP_MODE:                   put_text( "Setup Md" );  break;

	// ------ LEVEL2 ------
	case LEVEL_2_PROG_MENU:            put_text( "Level-2" );   break;

	case PROD_COMP_PROG_MODE:          put_text( "Comp Prg" );  break;
	case E_LOG_INFO_MODE:              put_text( "ELog Inf" );  break;
	case PASSWORD_PROG_MODE:           put_text( "Pwd Prog" );  break;
	case ALERT_TONE_PROG_MODE:         put_text( "Tone Prg" );  break;

	// ------ LEVEL3 ------
	case LEVEL_3_PROG_MENU:            put_text( "Level-3" );   break;

	case TECH_RESETS_MODE:             put_text( "T-Resets" );   break;
	case SPECIAL_PROG_MODE:            put_text( "SP-Prog" );   break;
	case CLOCK_SET_MODE:               put_text( "CS-Prog" );   break;
	case DATA_COM_PROG_MODE:           put_text( "DC-Prog" );   break;
	case HEAT_CTRL_PROG_MODE:          put_text( "HC-Prog" );   break;
	case TECH_MODE:                    put_text( "Tech Md" );   break;
	case STATS_MODE:                   put_text( "Stats Md" );  break;
	case FLASH_SOFTWARE_MODE:			  put_text( "Flash Md" );  break;

	// ------ INFO MENU ------
	case INFO_MODE_MENU:               put_text( "Info Mnu" );  break;

	case FILTER_INFO_MODE:             put_text( "Fltr Inf" );  break;
	case USAGE_INFO_MODE:              put_text( "Usge Inf" );  break;
	case LAST_LOAD_LEFT_INFO_MODE:     put_text( "LLdL Inf" );  break;
	case LAST_LOAD_RIGHT_INFO_MODE:    put_text( "LLdR Inf" );  break;
	case LAST_LOAD_OVERALL_INFO_MODE:  put_text( "LLdA Inf" );  break;


	// ------ OTHER ------
	case TWO_BTN_INFO_MODE:            put_text( "HP Info" );   break;
	case MFG_MODE:                     put_text( "Mfg Mode" );  break;

	default:  put_text( "Prg-" );  put_3dig( aio_log_x_subcode1, ZBLANK_NO );
	}
}


// ----------------------------------------------------------------------------------------------------------
//  s e t _ m s g 2 _ t o _ s h o w _ p r o g _ m o d e
//
//  This routine examines the current value of "aio_log_x_subcode1" and identifies the appropriate programming
//  mode in the aio_log_x_msg2 character array.
//  This routine is used by the Activate and Exit prog mode events and the Reject Password event.
// ----------------------------------------------------------------------------------------------------------
static void set_msg2_to_show_prog_mode( void )
{
	//  N O T E :  This routine works with the global aio_log_x_ variables.
	//  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
	//  Results (text outputs) are placed in the aio_log_x_msg[] vars.
	put_ptr = &aio_log_x_msg2[0];
	put_text_prog_mode(aio_log_x_subcode1);
}


// ----------------------------------------------------------------------------------------------------------
//  s e t _ m s g 3 _ t o _ s h o w _ t i m e _ r e m
//
//  This routine examines the current value of "aio_log_x_subcode2" and constructs the appropriate
//  time remaining display in aio_log_x_msg3.
//
//  Older versions of this were more complicated, as we only had 8-bit subcode values, and we stored
//  10 bit time remaining values by using all of subcode2 plus a couple bits of subcode1.
// ----------------------------------------------------------------------------------------------------------
static void set_msg3_to_show_time_rem( void )
{
	//  N O T E :  This routine works with the global aio_log_x_ variables.
	//  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
	//  Results (text outputs) are placed in the aio_log_x_msg[] vars.

	put_ptr = &aio_log_x_msg3[0];
	put_time_xx_xx( aio_log_x_subcode2 );
}


// --------------------------------------------------------------------------------------
//  s e t _ m s g 2 _ v a l v e _ o p e n _ c l o s e d
//
// --------------------------------------------------------------------------------------
/* never referenced cjv.
static void set_msg2_valve_open_closed( void )
     {
     //  N O T E :  This routine works with the global aio_log_x_ variables.
     //  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
     //  Results (text outputs) are placed in the aio_log_x_msg[] vars.

     put_ptr = &aio_log_x_msg2[0];

     if ( aio_log_x_subcode1 & b0 )  
          put_text( "*OPENED*" );
     else put_text( "-CLOSED-" );
     
     }
*/

// --------------------------------------------------------------------------------------
//  a i o _ g e t _ l o g _ x _ e r r _ c o d e _ m s g s _ 1 _ t o _ 3
//
//  This routine examines the current value of "aio_log_x_code", "aio_log_x_subcode1",
//  and "aio_log_x_subcode1", and constructs the appropriate Error Log display messages
//  in the aio_log_x_msg1, msg2, and msg3 text arrays. 
// --------------------------------------------------------------------------------------
void aio_get_log_x_err_code_msgs_1_to_3( void )
{
	//  N O T E :  This routine works with the global aio_log_x_ variables.
	//  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
	//  Results (text outputs) are placed in the aio_log_x_msg[] vars.

	//  NOTE: aio_log_x_msg1, aio_log_x_msg2, and aio_log_x_msg3 are each 8 characters
	//  long but are NOT null-terminated strings.  Display and print routines
	//  will copy all 8 characters to the display or to the print buffer.

	//  Set messages to all blanks
	memset( &aio_log_x_msg1[0], ' ', sizeof(aio_log_x_msg1) );
	memset( &aio_log_x_msg2[0], ' ', sizeof(aio_log_x_msg2) );
	memset( &aio_log_x_msg3[0], ' ', sizeof(aio_log_x_msg3) );

	//  Now set first byte of 2nd & 3rd messages to 0, to show "empty".
	//  If we put anything in these messages, the 0 gets overwritten.
	aio_log_x_msg2[0] = 0;
	aio_log_x_msg3[0] = 0;

	//  Set the "put ptr" to the start of the first message...
	put_ptr = &aio_log_x_msg1[0];

	//  E - C o d e  =  0 ?
	//  We log a code = 0 when we have had an error (or prompt) and then it disappears.
	//  In this case, the sub-code shows what error (or prompt) we previously had.
	if ( aio_log_x_code == 0 )
	{
		//  Previous error code stored in subcode1
		put_text( "-OK-" );
		aio_log_x_msg2[0] = 'E';
		aio_log_x_msg2[1] = '-';
		put_ptr = &aio_log_x_msg2[2];
		if ( aio_log_x_subcode1 <= 9 )
			*put_ptr++ = '0' + aio_log_x_subcode1;
		else put_2dig( aio_log_x_subcode1, ZBLANK_NO );
	}

	//  E l s e   E - 1   t h r o u g h   E - 9 9
	//  code = "sys_err_code"
	//  subcode1 = "sys_err_letter"
	//  subcode2 = "sys_err_data"  (maybe a tmp or pressure reading, etc)
	else {
		//  E r r o r   C o d e   &   L e t t e r
		//  "E-6 A",  "E-20 B", etc
		aio_log_x_msg1[0] = 'E';
		aio_log_x_msg1[1] = '-';
		put_ptr = &aio_log_x_msg1[2];
		if ( aio_log_x_code <= 9 )
			*put_ptr++ = '0' + aio_log_x_code;
		else put_2dig( aio_log_x_code, ZBLANK_NO );

		// Put the letter for all errors except the E-47 error which took over
		// the letter subcode so that a 16 bit ADC value could be sampled in subcodes 1&2.
		if (aio_log_x_code != E47_A_TO_D_FAILURE)
		{
			//  Skip a space for readability, then put the "letter" (could be blank)
			put_ptr++;
			*put_ptr = aio_log_x_subcode1;    //  'A'; 'B'; etc. (or ' ' blank)
		}

		//  A d d i t i o n a l   D a t a :
		//  Some errors store a Pot Tmp or CPU Tmp in subcode2.
		if ( (aio_log_x_code == E4_CPU_TOO_HOT) || (aio_log_x_code == E5_OIL_TMP_TOO_HOT)
				|| (aio_log_x_code == E10_MECH_HIGH_LIMIT)  )
		{
			put_ptr = &aio_log_x_msg2[0];
			put_signed_5dig( aio_log_x_subcode2, ZBLANK_YES );
			aio_log_x_msg2[5] = aio_log_x_deg_symbol;
			aio_log_x_msg2[6] = 'F';
		}

		else if ( aio_log_x_code == E47_A_TO_D_FAILURE )
		{
			// Display the bad half scale adc bit reading.  subcode2 = bad adc reading.
			put_ptr = &aio_log_x_msg2[0];
			put_4dig( *((uint16_t*)&aio_log_x_subcode2), ZBLANK_YES );
		}

		//  T e x t   D e s c r i p t i o n
		//  Add a brief "text" error msg into msg2 or msg3
		if ( aio_log_x_msg2[0] == 0 )
			put_ptr = &aio_log_x_msg2[0];
		else put_ptr = &aio_log_x_msg3[0];
		put_text( err_code_text8( aio_log_x_code ) );
	}

}



// --------------------------------------------------------------------------------------
//  a i o _ g e t _ l o g _ x _ a c t i v i t y _ c o d e _ m s g s _ 1 _ t o _ 3
//
//  This routine examines the current value of "aio_log_x_code", "aio_log_x_subcode1",
//  and "aio_log_x_subcode2", and constructs the appropriate Error Log display messages
//  in the aio_log_x_msg1, msg2, and msg3 text arrays. 
// --------------------------------------------------------------------------------------
void aio_get_log_x_activity_code_msgs_1_to_3( void )
{
	//  N O T E :  This routine works with the global aio_log_x_ variables.
	//  Caller puts inputs into the aio_log_x_code, aio_log_x_subcode1, aio_log_x_subcode2 vars.
	//  Results (text outputs) are placed in the aio_log_x_msg[] vars.

	//  NOTE: aio_log_x_msg1, aio_log_x_msg2, and aio_log_x_msg3 are each 8 characters
	//  long but are NOT null-terminated strings.  Display and print routines
	//  will copy all 8 characters to the display or to the print buffer.
   uint8_t  temp_byte;
   uint16_t  temp_word;

	//  Set messages to all blanks
	memset( &aio_log_x_msg1[0], ' ', sizeof(aio_log_x_msg1) );
	memset( &aio_log_x_msg2[0], ' ', sizeof(aio_log_x_msg2) );
	memset( &aio_log_x_msg3[0], ' ', sizeof(aio_log_x_msg3) );

	//  Now set first byte of 2nd & 3rd messages to 0, to show "empty".
	//  If we put anything in these messages, the 0 gets overwritten.
	aio_log_x_msg2[0] = 0;
	aio_log_x_msg3[0] = 0;

	//  Set the "put ptr" to the start of the first message...
	put_ptr = &aio_log_x_msg1[0];

	switch( aio_log_x_code )  
	{
		//  Pwr On or Off
	case log_HARD_PWR_ON:
		put_text( "POWER" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "RESUME" );
		put_ptr = &aio_log_x_msg3[0];
		put_hex( aio_log_x_subcode2 );
		break;
	case log_HARD_PWR_OFF:
		put_text( "POWER" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "LOST" );
		break;
	case log_SOFT_PWR_ON:
		put_text( " --> VAT" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "*ON*" );
		break;
	case log_SOFT_PWR_OFF:
		put_text( " --> VAT" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "-OFF-" );
		break;

		//  Start/Stop Cook Cycles
	case log_START_CK:
		put_text( "BEG COOK" );
		//  Show Left/Right, Timer T1 or T2, and Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		//  Copy the product name into the msg3 message.
		//  NOTE: This assignment could have changed since data was originally logged!
		temp_byte = sys3.prod_btn_assign[aio_log_x_subcode1 & 0x0F];  // conv btn to prod num
		if ( temp_byte <= MAX_PROD_INDEX )
			memcpy( &aio_log_x_msg3[0], &prod[temp_byte].name[0], PROD_NAME_NUM_CHARS );
		break;

		//  Stop Cook Cycles
	case log_STOP_CK_A:
		put_text( "STOP /A" );
		//  Show Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		set_msg3_to_show_time_rem();
		break;
	case log_STOP_CK_B:
		put_text( "STOP /B" );
		//  Show Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		set_msg3_to_show_time_rem();
		break;
	case log_STOP_CK_C:
		put_text( "STOP /C" );
		//  Show Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		set_msg3_to_show_time_rem();
		break;
	case log_STOP_CK_D:
		put_text( "STOP /D" );
		//  Show Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		//  Show how long beeping done in msg3
		temp_word = aio_log_x_subcode2;
		if ( temp_word > 999 )
			temp_word = 999;
		put_ptr = &aio_log_x_msg3[0];
		put_text( "DONE+" );
		put_xdig( temp_word );
		break;

		//  Changed to a new product while cooking
	case log_PROD_CHANGED_COOKING:
		put_text( "CHNG PRD" );
		//  Show Tmr and Btn Num in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		set_msg3_to_show_time_rem();
		break;
		
		//  Quality Timer
	case log_QTMR_EXPIRED:
		put_text( "QT END" );
		//  Show Product Number in 2nd half of display seq
		set_msg2_to_show_tmr_and_btn_num();
		break;


		//  Vat related Input/Output changes
	case log_VAT_IO:
		//  First, see what changed.  (Normally only one bit changes at a time)
		temp_byte = aio_log_x_subcode1 ^ aio_log_x_subcode2;
		
		if ( temp_byte & vio_HIGH_LIMIT_GOOD )
		{
			put_text( "H/L " );
			put_text( (aio_log_x_subcode1 & vio_HIGH_LIMIT_GOOD) ? "-OK-" : "OPEN" );
		}
		else if ( temp_byte & vio_GAS_FAN_OUTP_ON )
		{
			put_text( "FAN " );
			put_text( (aio_log_x_subcode1 & vio_GAS_FAN_OUTP_ON) ? "ON" : "OFF" );
		}
		else if ( temp_byte & vio_FAN_OR_ELEMENT_SW_CLOSED )
		{
			if ( sys1.fryer_type & ft_GAS )
			{
				put_text( "FAN " );
				put_text( (aio_log_x_subcode1 & vio_FAN_OR_ELEMENT_SW_CLOSED) ? "GOOD" : "LOST" );
			}
			else
			{
				put_text( "ELEMT " );
				put_text( (aio_log_x_subcode1 & vio_FAN_OR_ELEMENT_SW_CLOSED) ? "DN" : "UP" );
			}
		}
		else if ( temp_byte & vio_GAS_IGN_MV_INP )
		{
			put_text( "MV " );
			put_text( (aio_log_x_subcode1 & vio_GAS_IGN_MV_INP) ? "+++" : "---" );
		}
		else if ( temp_byte & vio_DRAIN_VALVE_CLOSED )
		{
			put_text( "DRN " );
			put_text( (aio_log_x_subcode1 & vio_DRAIN_VALVE_CLOSED) ? "CLSD" : "OPEN" );
		}
		else
		{
			put_text( "VAT IO  " );
		}
		
		break;

	// MOV Communications:
	case log_MOV_COM_BAD_PACKET:		// Board-to-Board Communications.  Received bad checksum.
		put_text( "BAD PKT");

		put_ptr = &aio_log_x_msg2[0];
		put_text( "TYPE" );
		put_4dig(aio_log_x_subcode1, ZBLANK_YES);

		put_ptr = &aio_log_x_msg3[0];
		put_text( "LEN" );
		put_4dig(aio_log_x_subcode2, ZBLANK_YES);
		break;
		

	//  Fryer Mode
	case log_FRYER_MODE:
		switch ( aio_log_x_subcode1 )
		{
		case fm_MELT_MODE:            put_text( "> MELT" );      break;
		case fm_COOK_MODE:            put_text( "> COOK" );      break;
		case fm_IDLE_MODE:            put_text( "> IDLE" );      break;
		case fm_CLEAN_OUT_MODE:       put_text( "> CLEAN" );     break;
		default: put_text( "FM-" );   put_3dig( aio_log_x_subcode1, ZBLANK_YES );
		}
		put_ptr = &aio_log_x_msg2[0];
		put_text( "MODE" );
		break;

		//  Manual exit from Melt Mode
	case log_EXIT_MELT_MAN:
		put_text( "MANUAL" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "EXIT" );
		break;
		
		//  Prog Mode Activation
	case log_PROG_MODE:
		put_text( ">>ENTER" );
		//  Show Programming Mode (ie PR-PROG, SP-PROG, etc.) in 2nd half of display seq
		set_msg2_to_show_prog_mode();
		break;
		
		//  Prog Mode Exit
	case log_PROG_EXIT:
		put_text( "<<EXIT" );
		//  Show Programming Mode (ie PR-PROG, SP-PROG, etc.) in 2nd half of display seq
		set_msg2_to_show_prog_mode();
		break;
		
		//  Programming Mode -- Password Rejected
	case log_PWD_REJECT:
		put_text( "PWD REJ" );
		//  Show Programming Mode (ie PR-PROG, SP-PROG, etc.) in 2nd half of display seq
		set_msg2_to_show_prog_mode();
		break;


		//  Key Inputs...
		// >>> NOT REALLY IMPLEMENTED YET
		// case log_KEYPRESS:
		//      put_text( "*KEY*" );
		//      break;


	case log_OIL_MGMT:
		switch ( aio_log_x_subcode1 ) 
		{
		case FILTER_IDLE:
			put_text( "#OIL MGT" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "IDLE" );
			break;
		case USER_POLISH:
			put_text( "#USR POL" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "TIMER" );
			break;
		case QUICK_FILTER:
			put_text( "# AUTO" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FILTER" );
			//  Show how many loads since previous filter: # AUTO  FILTER  18 LOADS
			put_ptr = &aio_log_x_msg3[0];
			put_text( "   LOADS" );
			put_ptr = &aio_log_x_msg3[0];
			put_xdig( aio_log_x_subcode2 );
			break;
		case MAINTENANCE_FILTER:
			put_text( "# MAINT" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FILTER" );
			//  Show how many loads since previous filter: # MAINT FILTER  18 LOADS
			put_ptr = &aio_log_x_msg3[0];
			put_text( "   LOADS" );
			put_ptr = &aio_log_x_msg3[0];
			put_xdig( aio_log_x_subcode2 );
			break;
		case DISPOSE:
			put_text( "# OIL" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "DISPOSE" );
			break;
		case FILL_POT_FROM_PAN:
			put_text( "# FILL" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FROM PAN" );
			break;
		case DRAIN_POT_TO_PAN:
			put_text( "# DRAIN" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "TO PAN" );
			break;
		case CLEAN_OUT:
			put_text( "# CLEAN" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "OUT MODE" );
			break;

		default:                      
			put_text( "#OIL MGT" );
			put_ptr = &aio_log_x_msg2[0];
			put_4dig( aio_log_x_subcode1, ZBLANK_YES );
		}

		break;

		//  "Add Oil Pulse" is the auto topoff filter state, and would be logged above
		//  via log_OIL_MGMT, but we have defined a special log code so that we can 
		//  also log the two level sense delta values when we do an add oil pulse.
	case log_OIL_ADD_PULSE:
		{
			signed char delta;
			
			put_text( "#ADD OIL" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "PULSE" );

			//  Left, Right delta values are stored as signed, 8 bit numbers, -128 to +127.
			//  NOTE: Internally, a level probe that is 15�F *colder* than the oil tmp
			//  has a delta value of 15.  However, for display we will show as "-15".
			//  NOTE: ONLY HAVE ROOM FOR "SIGN + 2 DIGITS"  (-99 to +99)
			put_ptr = &aio_log_x_msg3[0];
			delta = aio_log_x_subcode1;             //  Stored as signed 8-bit value.
			if ( delta > 99 )                       //  Only have room for sign plus 2 digits
			delta = 99;
			else if ( delta < -99 ) 
			delta = -99;
			put_signed_3dig( -delta, USE_PLUS_SIGN );

			put_ptr++;

			delta = aio_log_x_subcode2;
			if ( delta > 99 ) 
			delta = 99;
			else if ( delta < -99 ) 
			delta = -99;
			put_signed_3dig( -delta, USE_PLUS_SIGN );
		}
		break;

		//  Initialization, resets
	case log_USER_INIT:
		put_text( "*INIT*" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "-USER-" );
		break;

	case log_AUTO_INIT:
		put_text( "*INIT*" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "-AUTO-" );
		put_ptr = &aio_log_x_msg3[0];
		if (aio_log_x_subcode1 == 1)
		{
			put_text( "FADESYS" );  // i.e. FADESYS1
		}
		else
		{
			put_text ( "RUN SYS" );
		}	
		put_1dig(aio_log_x_subcode2);
		break;

		//          case log_FRYER_TYPE:
		//               put_text( "FRYER =" );
		//
		//               put_ptr = &aio_log_x_msg2[0];
		//               if ( aio_log_x_subcode1 > FRYER_MAX_VALUE )           //  Old values were bit-mapped "Fryer options"
		//                    aio_log_x_subcode1 = aio_log_x_subcode1 & 0x07;
		//               put_text( fryer_type_text7[aio_log_x_subcode1] );
		//               break;
		

	case log_STATS_RESET:
		put_text( "STATS" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( ">RESET<" );
		break;

	case log_STATS_FADE:          // Stats record found "messed up" at power up
		put_text( "STATS" );
		if ( aio_log_x_subcode1 > 0 )
		aio_log_x_msg1[5] = '0'+aio_log_x_subcode1;   //  Identify stats1, stats2, or stats3 record
		put_ptr = &aio_log_x_msg2[0];
		put_text( "FADED" );
		break;

		// >>> Change this logged error, EEPROM is now micro SD.  cjv.					

	case log_STATS_EE_BAD:        //  Stats record read from EEPROM is bad --
		put_text( "STATS" );     //  we'll keep the "bad" data and give it a good checkvalue again
		if ( aio_log_x_subcode1 > 0 )
		aio_log_x_msg1[5] = '0'+aio_log_x_subcode1;   //  Identify stats1, stats2, or stats3 record
		put_ptr = &aio_log_x_msg2[0];
		put_text( "EE BAD" );
		break;

	case log_USAGE_RESET:         //  Usage data reset (either manually, or along with stats reset)
		put_text( "USAGE" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( ">RESET<" );
		break;


		//  MMC Memory Card
	case log_MMC_MEMORY_CARD:
		put_text( "+ MMC +" );
		put_ptr = &aio_log_x_msg2[0];
		if ( aio_log_x_subcode1 == log_MMC_LOST_IT )
		put_text( "LOST" );
		else if ( aio_log_x_subcode1 == log_MMC_FOUND_IT )
		put_text( "FOUND" );
		else put_3dig( aio_log_x_subcode1, ZBLANK_NO );
		break;
		
		//  Activity Log: bad end_rec value at pwr up (RAM fade), had to recover from eeprom
	case log_ALOG_INDEX_RECOVERY:
		put_text( "A-LOG  " );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "INDEX" );
		put_ptr = &aio_log_x_msg3[0];
		put_text( "RECOVERY" );
		break;
		
	case log_MISC_EVENT:
		//  Assume "Left" side to start with.
		//  If necessary, we'll change to 'R'ight below
		switch ( aio_log_x_subcode1 )     //  Top bit (msb) indicates Left/Right
		{
		case log_IS_POT_FILLED:
			put_text( "IS POT" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FILLED ?" );
			break;

		case log_FILTER_NOW_YES_NO:
			put_text( "FLTR NOW" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "YES/NO ?" );
			//  Show how many loads since previous filter: FLTR NOW YES/NO ? 14 LOADS
			put_ptr = &aio_log_x_msg3[0];
			put_text( "   LOADS" );
			put_ptr = &aio_log_x_msg3[0];
			put_xdig( aio_log_x_subcode2 );
			break;

		case log_CHECK_JIB:
			put_text( "*CHECK*" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "*JIB*" );
			break;

		case log_FILTER_MENU:
			put_text( "*FILTER*" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "*MENU*" );
			break;

		case log_FILTER_MENU_EXIT:
			put_text( "--EXIT--" );   
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FLT MENU" );
			break;

		case log_FILTER_IN_USE:
			put_text( "*FILTER*" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "UNAVAIL*" );
			break;

		case log_DRAINED_BELOW_PROBE:
			put_text( "DRAINED" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "BELOW PR" );
			break;

		case log_FILLED_ABOVE_PROBE:
			put_text( "FILLED" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "ABOVE PR" );
			break;

		case log_REACHED_LEVEL_PROBES:
			put_text( "REACHED" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "LVL PRBS" );
			break;

		case log_INVALID_DETECT_AT_PROBE:
			put_text( "XX FALSE" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "DETECT!" );
			break;

		case log_IS_VAT_EMPTY_PROMPT:
			put_text( "IS VAT" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "EMPTY ?" );
			break;

		case log_RECOVERY_FAULT_REMINDER:
			put_text( "/ RECOVR" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FAULT" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "REMINDER" );
			break;

		case log_ENTER_LOW_TMP:
			put_text( "LOW TEMP" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "<---" );
			break;

		case log_EXIT_LOW_TMP:
			put_text( "TEMP OK" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "--->" );
			break;

		case log_USER_PRESSED_PWR_BTN:
			put_text( ">>>USER:" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "PWR BTN" );
			break;
			
		case log_PAD_CLOGGED_DETECT:
			put_text( "CLOGGED" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "DETECT" );
			put_ptr = &aio_log_x_msg3[0];
			if ( aio_log_x_subcode2 == 0 )
			put_text( "-WASHING" );
			else {
				put_text( "-FILLING" );
			}
			break;                    

		case log_CHANGE_PAD_PROMPT:
		case log_MCD_CHANGE_PAD_PROMPT:
			put_text( "CHANGE" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FLTR PAD" );
			put_ptr = &aio_log_x_msg3[0];
			if ( aio_log_x_subcode1 == log_MCD_CHANGE_PAD_PROMPT )
			{
				put_text( "**MCD**" );
			}
			else if ( aio_log_x_subcode2 == 0 )
			{
				put_text( "-CLOGGED" );
			}
			else {
				put_3dig( aio_log_x_subcode2, ZBLANK_YES );
				put_text( " HRS" );
			}
			break;                    

		case log_IS_THERE_OIL_IN_PAN:
			put_text( "CAUTION:" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "OIL IN" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "THE PAN?" );
			break;

// >>> Can't find this aio_log_x_code anywhere.

		case log_OIL_IN_PAN_STATUS:
			put_text( "+ OIL IN" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "PAN +" );
			put_ptr = &aio_log_x_msg3[0];
			if ( aio_log_x_subcode2 == 0 )
			put_text( "= FALSE" );
			else put_text( "= TRUE" );
			break;

		case log_FILTER_STOPPED:
		case log_FILTER_RESUMED:
		case log_FILTER_QUIT:
			put_text( "#FILTER" );
			put_ptr = &aio_log_x_msg2[0];
			if ( aio_log_x_subcode1 == log_FILTER_STOPPED )
			put_text( "STOPPED!" );
			else if ( aio_log_x_subcode1 == log_FILTER_RESUMED )
			put_text( ">RESUMED" );
			else put_text( "X QUIT X" );
			break;

		case log_ENTER_ESAVE_HEAT:
			put_text( "$ E-SAVE" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( ">>BEGIN" );   
			break;

		case log_EXIT_ESAVE_HEAT:
			put_text( "$ E-SAVE" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "--EXIT--" );   
			break;

		case log_ASK_CONFIRM:
		case log_ASK_CONTINUE:
		case log_ASK_QUIT:
			put_text( "ASK:" );
			put_ptr = &aio_log_x_msg2[0];
			if ( aio_log_x_subcode1 == log_ASK_CONFIRM )
			put_text( "CONFIRM?" );   
			else if ( aio_log_x_subcode1 == log_ASK_CONTINUE )
			put_text( "CONTINU?" );   
			else put_text( "QUIT?" );   
			break;
			
		case log_BEGIN_DRAIN:
			put_text( "@ DRAIN" );
			break;
			
		case log_BEGIN_WASH:
			put_text( "@ WASH" );
			break;
			
		case log_BEGIN_RINSE:
			put_text( "@ RINSE" );
			break;
			
		case log_BEGIN_POLISH:
			put_text( "@ POLISH" );
			break;
			
		case log_BEGIN_FILL:
			put_text( "@ FILL" );
			break;
			
		case log_MCD_SERVICE_REQD_PROMPT:
			put_text( "PROBLEM" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "FIXED?" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "**MCD**" );
			break;

		case log_PWR_BTN_IGNORED:
			//  Pwr Btn pressed during Cook Alarm or EOC --
			//  probably a user error, so we rejected it.
			put_text( "    ----" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "PWR BTN" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "IGNORED" );
			break;

		case log_RECOVERY_TEST_START:
			put_text( "/ RECOVR" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "START" );
			break;

		case log_RECOVERY_TEST_END:
			put_text( "/ RECOVR" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "END" );
			put_ptr = &aio_log_x_msg3[0];
			if ( aio_log_x_subcode2 < 255 )
			{
				put_xdig( aio_log_x_subcode2 );
				put_text( " SECS" );
			}
			else put_text( "255+ SEC" );
			break;

		case log_RECOVERY_TEST_QUIT:
			put_text( "/ RECOVR" );
			put_ptr = &aio_log_x_msg2[0];
			put_text( "QUIT" );
			break;

      case log_OPENED_PURGE_VALVE:
           put_text( "PURGE:" );
           put_ptr = &aio_log_x_msg2[0];
           put_text( "*OPENED*" );
           break;

      case log_CLOSED_PURGE_VALVE:
           put_text( "PURGE:" );
           put_ptr = &aio_log_x_msg2[0];
           put_text( "-CLOSED-" );
           break;

		case log_DAYLIGHT_SAVING_ADJ:
			put_text( "Auto-Adj" );
			// SubCode 2 = TRUE if changed to DST, FALSE if changed to Std Time
			put_ptr = &aio_log_x_msg2[0];
			put_text( (aio_log_x_subcode2) ? "Std->DST" : "DST->Std" );
			break;

      default:
			put_text( "MISC-" );
			put_3dig( aio_log_x_subcode1, ZBLANK_YES );
		}
		break;  // End of misc. events.

		//  User response to a prompt
	case log_USER_RESPONSE:
		put_text( ">>>USER:" );
		put_ptr = &aio_log_x_msg2[0];
		if ( aio_log_x_subcode2 == log_NO )
		put_text( "'NO'" );
		else if ( aio_log_x_subcode2 == log_YES )
		put_text( "'YES'" );
		else if ( aio_log_x_subcode2 == log_OK )
		put_text( "'OK'" );
		else if ( aio_log_x_subcode2 == log_TIMEOUT)
		put_text( "TIMEOUT" );
		else put_3dig( aio_log_x_subcode2, ZBLANK_YES );
		break;

	case log_SYS_FADE:            // Sys record found "messed up" at power up
		put_text( "SYS" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "FADED" );
		break;

	case log_PROD_FADES:          // Product record(s) found "messed up" at power up
		put_2dig( aio_log_x_subcode1, ZBLANK_YES );
		put_text( " PRODS" );

		put_ptr = &aio_log_x_msg2[0];
		put_text( "FADED" );
		break;


	case log_VAT_TMPS:
		put_text( "." );					// "Vat Temps" is kind of a generic record to log overall status.
		break;								// Every event record now records all temps, all modes, etc.

	case log_24_VDC_SUPPLY:
		put_text( "24V SPLY" );

		put_ptr = &aio_log_x_msg2[0];
		if ( aio_log_x_subcode1 == 0 )
		put_text( "+GOOD+" );
		else put_text( "TRIPPED" );
		break;

	case log_OIL_DISPOSED_CNT:
		put_text( "-D-  OIL" );        //  "-D-" just to make it easy to stand out

		put_ptr = &aio_log_x_msg2[0];
		put_text( "DISPOSE" );
		put_ptr = &aio_log_x_msg3[0];
		put_text( "COUNTED" );
		break;

		//  U S B   D r i v e ,   S D   M e m o r y   C a r d   S t a t u s
	case LOG_USB_DRIVE:
		// opt. put_ptr = &aio_log_x_msg1[0];
		put_text( "+ USB +" );

		put_ptr = &aio_log_x_msg2[0];
		switch ( aio_log_x_subcode1 )
		{
		case usb_LOST_IT:
			put_text( "LOST" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "hcc=" );
			put_xdig( aio_log_x_subcode2 );
			break;

		case usb_FOUND_IT:
			put_text( "FOUND" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "hcc=" );
			put_xdig( aio_log_x_subcode2 );
			break;

		case usb_UNMOUNT_REQ:
			put_text( "RMV REQ" );
			break;

		case usb_UNMOUNT_CANCELED:
			put_text( "RMV CNCL" );
			break;

		default:
			put_3dig( aio_log_x_subcode1, ZBLANK_NO  );
			*put_ptr++ = ' ';
			put_3dig( aio_log_x_subcode2, ZBLANK_NO );
			break;
		}
		break;


	case LOG_SD_MEMORY_CARD:
		// opt. put_ptr = &aio_log_x_msg1[0];
		put_text( "+SDMem+" );

		put_ptr = &aio_log_x_msg2[0];
		switch ( aio_log_x_subcode1 )
		{
		case sdmc_LOST_IT:
			put_text( "LOST" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "hcc=" );
			put_xdig( aio_log_x_subcode2 );
			break;

		case sdmc_FOUND_IT:
			put_text( "FOUND" );
			put_ptr = &aio_log_x_msg3[0];
			put_text( "hcc=" );
			put_xdig( aio_log_x_subcode2 );
			break;

		default:
			put_3dig( aio_log_x_subcode1, ZBLANK_NO  );
			*put_ptr++ = ' ';
			put_3dig( aio_log_x_subcode2, ZBLANK_NO );
			break;
		}
		break;					

	case log_MENU_EXIT_TO_BOOTLOADER:
		put_text( "EXIT TO" );
		put_ptr = &aio_log_x_msg2[0];
		put_text( "BOOT" );
		put_ptr = &aio_log_x_msg3[0];
		put_text( "LOADER" );
		break;

		//  Miscellaneous
	default: 
		put_3dig( aio_log_x_code, ZBLANK_YES );
		*put_ptr++ = '-';
		put_3dig( aio_log_x_subcode1, ZBLANK_NO );
	}
	
}


// ----------------------------------------------------------------------------------------------------------
//  s h o w _ a c t i v i t y _ l o g _ i n f o
//
// ----------------------------------------------------------------------------------------------------------

//  (Use same log variables declared above for show_err_log_info()

void show_activity_log_info( void )     // <<< NOTE: AT THIS TIME, ONLY SUPPORTS HP NAVIGATION MODE
     {
     //  All of these variables must be static
     static  uint16_t            browse_index;   //  What record are we viewing?
     static  alog_info_type  		alog_info;
     static  char                alog_info_msg1[8];
     static  char                alog_info_msg2[8];
     static  char                alog_info_msg3[8];

     /*  I n i t ?  */
     if (prog_substep == 0)  
          {
          //  reset the id message display
          prog_id_msg_step = 0;
          prog_tmr = 0;

          //  Browse index will get updated again when we step from the 
          //  "*NOW*" step to the first (most recent) activity log record
          browse_index = alog_end_rec_num;

          //  Start with dummy value for the activity log record number.
          //  ("alog_info.ee_rec_num != ee_index" forces read from eeprom)
          alog_info.ee_rec_num = 0xFFFF;

          //  Start on the "legend" step
          prog_substep++;
          }

     //  D I S P L A Y S 
     if ( need_disp_update )  
          {
          //  S u b s t e p s : 
          //   0 = init;   1 = legend;   2 = "0. *now*";   3 = display log[0]..log[MAX] 

          // -------------------- Substep 2 = Display "NOW" time -------------------- 
          if ( prog_substep == 2 ) 
               {
               //  Light the UP and DOWN button leds: used to step through log records
               BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED+DOWN_ARROW_LED+UP_ARROW_LED );

               //  Display sequence:  hr:min, date, blank (repeats on a 4-second cycle)
               if ( prog_tmr == 0 ) prog_tmr = 4*16;

               //  Display the "NOW" timestamp (running value)  Show TIME first, then DATE
               if ( prog_tmr > ((2*16)+4) )  
                    {
                    //  First half -- display the hours and minutes (AM/PM or 24-hr as selected by sys option)
                    //  1 1:5 9 P   :3 5   * N O W *
                    disp_tod_hh_mm_5dig( tod_time.hour, tod_time.min, &main_disp.digit[0] );
                    //  Show the seconds value
                    put_ptr = &main_disp.digit[6];    
                    put_2dig( tod_time.sec, ZBLANK_NO );
                    //  For "NOW" step, we want to blink the colon.  (For log records, leave on steady.) 
                    if ( blink_tmr & BLINK_1HZ ) BIT_SET( main_disp.dec_pts, DIG1_COLON+DIG5_COLON );
                    }
               else if ( prog_tmr > (4) )  
                    {
                    //  Second half of sequence -- display day number
                    //    D E C - 2 5      * N O W *
                    put_ptr = &main_disp.digit[1];
                    // put_2dig( tod_month, ZBLANK_YES );
                    put_text( tod_month_text3[tod_date.month] );
                    *put_ptr++ = '-';
                    put_2dig( tod_date.date, ZBLANK_NO );
                    }
               put_ptr = &main_disp.digit[10];
               put_text( "*NOW*" );
               }

          // ------ Substep 3 = Display log record (i.e. data from the log array) ------
          else if ( prog_substep == 3 ) 
               {
               //  A c t i v i t y   L o g   I n f o
               //  If record already in alog_rd_rec doesn't match the log_index,
               //  then read the "browse_index" record in from eeprom, extract
               //  the compressed data to a "user friendly" format, then call
               //  the routine that creates the text descriptions for us.
               if( alog_info.ee_rec_num != browse_index )
                    {
                    //  This routine BUSY-WAIT for completion of the read function.
                    alog_fetch_event_from_file( &alog_info, browse_index );

                    //  Copy code & subcodes into the global "log_x_" variables and
                    //  then call the routine that creates text info for us
                    aio_log_x_code = alog_info.code;
                    aio_log_x_subcode1 = alog_info.subcode1;
                    aio_log_x_subcode2 = alog_info.subcode2;

                    //  Specify the Deg Symbol in case it's needed
                    aio_log_x_deg_symbol = CHAR_DEGREE;     //  Use our internal display char

                    //  Get the text descriptions -- results in aio_log_x_msg[] vars
                    if ( aio_log_x_code <= 99 )
                         aio_get_log_x_err_code_msgs_1_to_3();
                    else aio_get_log_x_activity_code_msgs_1_to_3();

                    //  Finally, copy the text from global vars into our own vars
                    //  (Other routines -- like MMC dump -- might use global msg vars...)
                    memcpy( &alog_info_msg1, &aio_log_x_msg1, sizeof(aio_log_x_msg1) );
                    memcpy( &alog_info_msg2, &aio_log_x_msg2, sizeof(aio_log_x_msg2) );
                    memcpy( &alog_info_msg3, &aio_log_x_msg3, sizeof(aio_log_x_msg3) );
                    }

               //  Light the UP and DOWN button leds: used to step through log records
               BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED+DOWN_ARROW_LED+UP_ARROW_LED
                                        +LEFT_TMR1_BTN_LED+LEFT_TMR2_BTN_LED );

               //  Display the timestamp -- log events have date/time timestamp 
               //        1 2:3 4 P  :5 6   X X X X X X X
               //        J U L - 0 3       X X X X X X X
               //        - - - - - - - - - - - - - - - -

               //        < 1 2 3 4 >       - - - - -             <== Empty Record
               if ( (alog_info.cdate == 0) || key_is_pressed(NUMBER_10_KEY) )  
                    {
                    //  This slot empty -- show slot number so user sees something changing if he
                    //  auto-repeat's through a whole section of empty slots...
                    //  (Also: for test/debug, show slot number if #10 key pressed)
                    main_disp.digit[0] = '<';
                    put_ptr = &main_disp.digit[1];
                    put_4dig( alog_info.ee_rec_num, ZBLANK_NO );
                    main_disp.digit[5] = '>';
                    }
               else if ( key_is_pressed(LEFT_TMR1_KEY) )  
                    {
                    //  Press and hold Left TIMER1 button to display month and date
                    put_ptr = &main_disp.digit[0];
                    put_text( tod_month_text3[alog_info.date.month] );
                    *put_ptr++ = '-';
                    put_2dig( alog_info.date.date, ZBLANK_NO );
                    //  Indicate LEFT or RIGHT here, as appropriate
                    if ( alog_info.l_r_vat != 'X' )
                         main_disp.digit[7] = alog_info.l_r_vat;
                    }
               else if ( key_is_pressed(LEFT_TMR2_KEY) )  
                    {
                    //  ALL log events have a logged temperature value.
                    //  Press and hold left TIMER2 button to view logged vat tmp.
                    put_ptr = &main_disp.digit[0];
                    if (alog_info.l_r_vat == 'L')
                    {			// If Left vat event, display left vat temperature.
                       put_tmp_value( alog_info.left_vat_oil_tmp_f );
                    }
                    else		// Right vat, or not vat specific: display right vat temperature.
                    {
                       put_tmp_value( alog_info.right_vat_oil_tmp_f );
                    }

                    //  Indicate LEFT or RIGHT vat here, as appropriate
                    if ( alog_info.l_r_vat != 'X' )
                         main_disp.digit[7] = alog_info.l_r_vat;
                    }
               else {
                    //  Display the hours and minutes (AM/PM or 24-hr as selected by sys option)
                    disp_tod_hh_mm_5dig( alog_info.time.hour, alog_info.time.min, &main_disp.digit[0] );

                    //  Show the seconds value
                    put_ptr = &main_disp.digit[6];
                    put_2dig( alog_info.time.sec, ZBLANK_NO );
                    //  Turn on colon between Hr and Min.  Turn on colon before Sec
                    BIT_SET( main_disp.dec_pts, DIG1_COLON+DIG5_COLON );
                    }
               // -------------- Display the Activity / Event -----------------
               put_ptr = &main_disp.digit[9];
               if ( alog_info.cdate == 0 )  
                    {
                    //  Date == 0  ==>  this must be an empty slot
                    put_text( "-----" );
                    }
               else {
                    //  If first char of a msg == NUL, that msg (& later msgs) are blank.
                    //  If only one message, show constantly.  Else if two or three
                    //  messages, show as a sequence with brief blank period at end.
                    if ( alog_info_msg2[0] == 0 )
                         {
                         //  Msg2 & Msg3 are blank -- just show Msg1 continuously
                         memcpy( &main_disp.digit[8], alog_info_msg1, 8 );
                         }
                    else if ( alog_info_msg3[0] == 0 )
                         {
                         //  Use the prog_tmr to sequence the msgs:
                         //  16/16ths per msg (1.0 sec) + 4/16 blank at end.
                         if ( prog_tmr == 0 ) prog_tmr = 16+16+4;

                         //  Msg3 is blank: Show Msg1, Msg2, blank period, repeat
                         if ( prog_tmr > (16+4) )
                              memcpy( &main_disp.digit[8], alog_info_msg1, 8 );
                         else if ( prog_tmr > 4 )
                              memcpy( &main_disp.digit[8], alog_info_msg2, 8 );
                         //  Else blank for last 1/4 second
                         }
                    else {
                         //  Use the prog_tmr to sequence the msgs:
                         //  16/16ths per msg (1.0 sec) + 4/16 blank at end.
                         if ( prog_tmr == 0 ) prog_tmr = 16+16+16+4;

                         //  Have 3 msgs: Show Msg1, Msg2, Msg3, blank period, repeat
                         if ( prog_tmr > (16+16+4) )
                              memcpy( &main_disp.digit[8], alog_info_msg1, 8 );
                         else if ( prog_tmr > (16+4) )
                              memcpy( &main_disp.digit[8], alog_info_msg2, 8 );
                         else if ( prog_tmr > 4 )
                              memcpy( &main_disp.digit[8], alog_info_msg3, 8 );
                         //  Else blank for last 1/4 second
                         }
                    }

               }

          /* --------------- Substep 1 = Display legend -------------------- */
          else {
               //  Light Back, Next leds -- next step, prev step only enabled on Legend display.
               //  Light the "UP" button led -- user should press UP to view log records.
               BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED+DOWN_ARROW_LED );

               //  Display the normal tech mode step ID...
               if ( prog_mode_active == TWO_BTN_INFO_MODE ) 
                    {
                    disp_info_step_id();
                    put_ptr = &main_disp.digit[2];
                    put_text( "ACTVTY LOG" );
                    }
               else {
                    disp_prog_step_id( stats_activity_log_msg, 8 );
                    
                    //  Put the "hint" ID at the end of the display
                    put_ptr = &main_disp.digit[11];
                    put_text( "A-LOG" );
                    }
                 
               }
          }


     //  K E Y   H A N D L E R
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 ) 
          {
          //  no key pressed... 
          }

     else if ( new_key == UP_ARROW_KEY ) 
          {
          //  Activity log -- UP moves forward in time (toward NEWER records)
          //  Newest record is at alog_end_rec_num.  Oldest record is end_rec+1.
          if ( prog_substep == 3 ) 
               {
               //  If already at newest record, climb back up to the "*NOW*" step
               if ( browse_index == alog_end_rec_num )
                    prog_substep--;
               //  Else increment the index to go forward in time...
               else {
                    if ( browse_index < ALOG_MAX_EE_REC )
                         browse_index++;
                    else browse_index = 0;
                    }
               prog_tmr = 0;
               enable_key_repeat( UP_ARROW_KEY, INITIAL_KEY_REPEAT, FAST_KEY_REPEAT );
               }
          else if ( prog_substep == 2 ) 
               {
               prog_substep--;
               prog_tmr = 0;
               }
          else do_bad_key_sound();
          
          new_key = 0;
          }

     else if ( new_key == DOWN_ARROW_KEY )  
          {
          //  Activity log -- DOWN moves backward in time (decrement index toward OLDER records)
          //  Newest record is at alog_index.  Oldest record is alog_index+1.
          if ( prog_substep == 3 )  
               {
               //  If already at oldest record -- can't go any further...
               if ( browse_index == ((alog_end_rec_num+1) % ALOG_NUM_EE_RECS) )
                    do_bad_key_sound();
               //  Else decrement the index to back up in time...
               else {
                    if ( browse_index > 0 )
                         browse_index--;
                    else browse_index = ALOG_MAX_EE_REC;
                    }
               prog_tmr = 0;
               enable_key_repeat( DOWN_ARROW_KEY, INITIAL_KEY_REPEAT, FAST_KEY_REPEAT );
               }
          else if ( prog_substep == 2 ) 
               {
               //  Presently on "now" substep -- advance to log display
               prog_substep++;
               prog_tmr = 0;
               browse_index = alog_end_rec_num;
               if ( browse_index > ALOG_MAX_EE_REC ) browse_index = 0;
               }
          else {
               //  Still on "legend" substep
               prog_substep++;
               prog_tmr = 0;
               }

          new_key = 0;
          }

     else if ( (new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY) )
          {
          //  No "bad key sound" for these buttons -- used to view date and msg3 data
          new_key = 0;
          }

     //  - - -  H P   E x i t   K e y s  - - -
     else if ( new_key == LEFT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( key_is_pressed(RIGHT_ARROW_KEY) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_BACK;
          }

     else if ( new_key == RIGHT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( key_is_pressed(LEFT_ARROW_KEY) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }

     else do_bad_key_sound();
     
     new_key = 0;


     // ========  A u t o - R e p e a t   K e y s  ( A - L o g   O n l y ) ========

     if ( rpt_key == 0 ) 
          {
          //  no key pressed... 
          }

     else if ( rpt_key == UP_ARROW_KEY ) 
          {
          //  If already at newest record, climb back up to the "*NOW*" step
          if ( browse_index == alog_end_rec_num )
               prog_substep--;
          //  Else increment the index to go forward in time...
          else {
               if ( browse_index < ALOG_MAX_EE_REC )
                    browse_index++;
               else browse_index = 0;
               }
          prog_tmr = 0;
          rpt_key = 0;
          }

     else if ( rpt_key == DOWN_ARROW_KEY )  
          {
          //  If already at oldest record -- can't go any further...
          if ( browse_index == ((alog_end_rec_num+1) % ALOG_NUM_EE_RECS) )
               do_bad_key_sound();
          //  Else decrement the index to back up in time...
          else {
               if ( browse_index > 0 )
                    browse_index--;
               else browse_index = ALOG_MAX_EE_REC;
               }
          prog_tmr = 0;
          rpt_key = 0;
          }


     }







/*  end of file  */


