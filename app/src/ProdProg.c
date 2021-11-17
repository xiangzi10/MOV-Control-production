/* *********************************************************************** */
/*                                                                         */
/*                          P r o d P r o g . C                            */
/*                                                                         */
/*  This file supplies the Product Programming routines.                   */
/* *********************************************************************** */

#define  FILE_ProdProg_C

#include "MyDefs.h"

#include "Display_public.h"
#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"

#include "Analog.h"      /*  Current temperature (for "view actual tmp" mode)  */
#include "CookMode.h"    /*  Last selected product number, etc.  */
#include "DataEntr.h"    /*  Data entry routines...  */
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "Display.h"
#include "eeFileIo.h"
#include "FryrMode.h"
#include "KeyInp.h"      /*  Key Codes, + general-use "key" & "key_rpt" vars, etc  */
#include "Misc.h"        /*  temporary variables, tmp conversions C <--> F  */
#include "Msgs.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine...  */
#include "Products.h"    /*  Product records, etc  */
#include "Prog.h"        /*  prog_step, etc.; Time incr and decr routines, ...  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "Put.h"
#include "SpkrCtrl.h"
#include "SysParms.h"    /*  Multiple intervals enabled?  */



/*  E X T E R N A L   V A R I A B L E S  */

//extern const uint16_t prod_leds_tbl[12];


/*  E X T E R N A L   R O U T I N E S   */



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)

extern const song_type  short_beep_song[];
extern const song_type  general_exit_song[];
extern const song_type  auto_exit_warning_song[];
extern const song_type  good_entry_song[];
extern const song_type  good_event_song[];
extern const song_type  cancel_song[];


extern const char lcoded_yes_text4[MAX_LCODE+1][5];
extern const char lcoded_no_text4[MAX_LCODE+1][5];

extern const char prod_prog_intro_msg[];
extern const char prog_prod_i_msg[];

extern const char select_prog_prod_msg[];
extern const char prog_modify_yes_no_msg[];

extern const char yes_no_then_blanks_msg[];
extern const char canceled_msg[];

extern const char prog_name_msg[];
extern const char prog_cook_secs_msg[];
extern const char prog_cook_tmp_msg[];
extern const char prog_abbrev_msg[];
extern const char prog_load_comp_msg[];
extern const char prog_load_comp_ref_msg[];
extern const char prog_load_anticip_secs_msg[];
extern const char prog_cooking_pc_factor_msg[];
extern const char prog_quality_secs_msg[];
extern const char prog_aif_disable_yes_no_msg[];
extern const char prog_assign_btn_msg[];
#if COOK_QUANTITY_ENABLED
extern const char prog_quantity_input_required_msg[];
#endif


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)

extern const song_type  good_event_song[];


//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)

extern const char lcoded_alarm_text4[MAX_LCODE+1][5];
extern const char lcoded_seconds_text3[MAX_LCODE+1][4];
extern const char lcoded_hours_text3[MAX_LCODE+1][4];

// #pragma memory=default


// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */
                                   

void do_alarm_max_active_time_step( void );

/*   V A R I A B L E   D E C L A R A T I O N S    */

/*  p r o d u c t  */
/*  All programming is performed in a dedicated Programming Product record.  */
prod_type   prog_prod;

uint8_t    prog_prod_num;        /* Product number */

/*  This flag indicates whether or not any information in the prog_product  */
/*  record has been changed.  TRUE ==> changed, need to update saved info.  */
uint8_t    prog_prod_changed; 



/*  a l a r m s :
*  These variable track which product we are programming,  
*  and where we are within that product (what interval, etc).
*  */
uint8_t           prog_alarm_index;     /*  Index number: 0..MAX_ALARM  */
uint8_t           prog_alarm_num;       /*  User number: 1..NUM_OF_ALARMS  */




/* -------------------  " L o c a l "   V a r i a b l e s  -------------------- */
/* These variables are declared static to hide them from other routines,     */
/* and to let us use simple names without fear of conflict from other routines. */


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
*
*  */

/* ................  d e f i n e d   i n   p r o g . h  ................
     uint8_t  prog_travel_code;   

     #define  STEP_FWD           1      //  Advance to the "next" step
     #define  STEP_BACK          2      //  Backup to the "previous" step
     #define  EXIT_THIS_MODE     3      //  Exit from this mode or menu
   ................................................................... */

//  Additional travel codes for Product Programming...

//  On "Select Product" step:
#define GO_MODIFY_YES_NO_STEP 4    //  Checkmark on Select Product ==> "Modify? Yes/No"

//  On "MODIFY? YES/NO" step:
#define GO_SELECT_PROD_STEP   5    //  "No" -- go back to the product select step
#define GO_PROG_FIRST_STEP    6    //  "Yes" -- go to the first programming step



/* Miscellaneous indices, etc. */
// static  uint8_t  i, j;  >>> j not used in current code.  cjv.
static  uint8_t  i;


#define ACTIVATE_COPY_P_H_16THS  (2*16)


/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */


#define PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT   /*  Stepping through Prog items  */




/* ******************************************************************************** */
/* ************************  A L A R M   R O U T I N E S  ************************* */
/* ******************************************************************************** */


/*-----------------------------------------------------------------------------
*  s o r t _ a l a r m s _ a s c e n d i n g
*
*  This routine examines alarm 1..num_of_alarms in the prog_prod record,
*  sorts the alarms into ascending order (because alarms are now programmed
*  as elapsed time from start of cook cycle).  For example, if alarm[0] is 60
*  seconds and alarm[1] is 20 seconds, then the order will be reversed so that
*  alarm[0] is 20 seconds and alarm[1] is 60 seconds.  The first alarm will
*  activate 20 seconds after the start of the cook cycle, and the second alarm
*  will activate 60 seconds after the start of the cook cycle.
*
*-----------------------------------------------------------------------------*/
#if PROD_REC_NUM_ALARMS == 2

static void sort_alarms_ascending( void )
{
	// This version works only if we have EXACTLY two alarms.
	// It performs a simple comparison of the alarms and swaps them if necessary.
	alarm_type  temp_alarm;

	//  Since we only have two alarms, we'll just handle sorting directly
	if ( prog_prod.alarm[1].secs == 0 )
     {
		//  Never a need to sort if second alarm is 0, regardless of first
     }
	else if ( (prog_prod.alarm[1].secs < prog_prod.alarm[0].secs)
					|| (prog_prod.alarm[0].secs == 0) )
	{
		//  Else if first is 0 and second one isn't, or if second one < first,
		//  then we need to swap the order of the two alarms.
		temp_alarm = prog_prod.alarm[0];
		prog_prod.alarm[0] = prog_prod.alarm[1];
		prog_prod.alarm[1] = temp_alarm;
	}
}

#else

static void sort_alarms_ascending( void )
{
	// This version is a Bubble Sort and works for any number of alarms.
	alarm_type  temp_alarm;
	uint8_t		j;
	uint8_t		i;

	//  This routine will collate the alarms into ascending order, except that
	//  alarms set to 0:00 will end up at the end of the list. We'll do this by
	//  substituting a high value for 0:00 alarms, then changing back when done.
	for ( i = 0; i < PROD_REC_NUM_ALARMS; i++ )
	{
		if ( prog_prod.alarm[i].secs == 0 )
			prog_prod.alarm[i].secs = 9999;
	}

	//  B U B B L E   S O R T :   "i" will be the ending index.
	//  Each pass moves the highest value to the end of the list,  so we won't
	//  need to check that last value in the next pass.  For example, if we had
	//  10 alarms, we would examine alarm[0] through alarm[9] in the first pass.
	//  When the first pass is complete, we know the highest value is in alarm[9],
	//  so the next pass only needs to look at alarm[0] through alarm[8], etc.
	for ( i = (PROD_REC_NUM_ALARMS-1);  i > 0;  i-- )
	{
		//  "j" will be the working index.  Scan through the current list of
		//  alarms:  if alarm[j] is < alarm[j+1], then swap the two alarms.
		for ( j = 0;  j < i;  j++  )
		{
			if ( prog_prod.alarm[j].secs > prog_prod.alarm[j+1].secs )
			{
				//  Need to "swap" alarm[j] and alarm[j+1].
				temp_alarm = prog_prod.alarm[j];
				prog_prod.alarm[j] = prog_prod.alarm[j+1];
				prog_prod.alarm[j+1] = temp_alarm;
			}
		}
	}

	//  Finally, change the 9999's back to 0:00's
	for ( i = 0; i < PROD_REC_NUM_ALARMS; i++ )
	{
		if ( prog_prod.alarm[i].secs == 9999 )
			prog_prod.alarm[i].secs = 0;
	}

}

#endif


/* ******************************************************************************** */
/* *****************   F E T C H / S A V E   P R O D U C T S   ******************** */
/* ******************************************************************************** */


/* -----------------------------------------------------------------------------------------------------------------
 *  s a v e _ p r o g _ p r o d u c t
 *
 *  This routine calculates a checkvalue for the current prog_prod record, then copies the current prog_prod
 *  record into the appropriate slot of the "product" array and sets the status flag to indicate that the product
 *  needs to be saved to eeprom.  The data in the prog_prod record should already be valid and complete -- except
 *  for having a valid checkvalue.  The "prog_prod_num" should indicate the product number of the record being saved.
 *
 *  By copying into the product, we free ourselves to immediately make further changes to the prog_prod record, 
 *  including further setpoint changes, or even immediately selecting another product to program (P1, P2, etc).
 *
 *  This routine takes care of resetting the "need to save" flag to FALSE, etc.
 * ----------------------------------------------------------------------------------------------------------------- */
static void save_prog_prod( void )
{
	/*  Only one interval -- don't need to sort intervals...  */

	//  Sort the alarms.  Delete any zeroed alarms
	sort_alarms_ascending();

	/*  Calculate the new checkvalue.  */
	prog_prod.checkvalue = calcd_prod_checkvalue( &prog_prod );

	/*  Now copy the current prog_prod record into the ram array record, and set the
	*  flag to indicate this record needs to be written to permanent storage in EEPROM.  
	*  (Actual "write to EE" stuff taken care of by the "product mgr"...)   */
	prod[prog_prod_num] = prog_prod;
	finish_prod_edit_and_save( prog_prod_num );

	/*  Reset the "need to save" flags and timer  */
	prog_prod_changed = FALSE;

	//  Tell ModBus routines to send the "Product Record Changed" action
	_queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, prog_prod_num );

	//  If internal memory card is missing or non-responsive, signal a fresh error message.
	if ( eeSdMemoryCardReady == FALSE )
	{
		ee_eeprom_card_error_yna = YN_YES;
	}
}


/*-----------------------------------------------------------------------------
*  f e t c h _ p r o g _ p r o d u c t
*
*  This routine simply copies the currently selected programming product
*  from the "product" array into the prog_prod record.
*
*  This routine takes care of resetting the "prog_prod_changed" flag.
*-----------------------------------------------------------------------------*/
static void fetch_prog_prod( void )
     {
     /*  Fetch the "prog_prod_num" record from the ram array  */
     prog_prod = prod[prog_prod_num];

     /*  Reset the "need to save" flag  */
     prog_prod_changed = FALSE;
     
     }



/* ******************************************************************************** */
/* *********************  P R O D U C T   S E L E C T I O N  ********************** */
/* ******************************************************************************** */



/*-----------------------------------------------------------------------------
*  d o _ s e l e c t _ p r o g _ p r o d _ s t e p
*
*  This routine lets the user select the product to be programmed.
*-----------------------------------------------------------------------------*/

static void do_select_prog_prod_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  If current prog record changed, save it now
          if ( prog_prod_changed )
               save_prog_prod( );    // resets "changed" flag, etc.
          prog_tmr = 0;
          //  Advance past the "init" step
          prog_substep = 1;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Display the "SELECT PROG PRODUCT" prompt (uses entire display line)
          //  (This message sets the "msg_signal_code" for product leds blinking)
          if ( prog_tmr > 0 )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "PROD-" );
               put_xdig( prog_prod_num+1 );
               reset_all_msg_disp();
               }
          else disp_msg( select_prog_prod_msg, &main_disp.digit[0], 8 );
            
          memcpy( &main_disp.digit[8], &prog_prod.name, PROD_NAME_NUM_CHARS );

          //  Turn on ALL of the product LED's.
          BIT_SET( misc_leds, MENU_SELECT_LED+MENU_EXIT_LED ); 
          
          //  Blink the Left/Right select arrow LED's.
          if ( blink_tmr & BLINK_2HZ )
               {
               BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );  
               }

          //  Light all assigned product button LED's.  Blink if assigned to selected product.
          number_btn_leds = 0;
          for ( i = 0; i <= MAX_PROD_BTN_NUM; i++ )
               {
               if ( sys3.prod_btn_assign[i] <= MAX_PROD_INDEX )
                    {
                    //  LED has a valid product assignment:
                    //  Blink if same product as prog_prod_num, else LED on steady.
                    if ( (sys3.prod_btn_assign[i] != prog_prod_num) || (blink_tmr & BLINK_2HZ) )
                         BIT_SET( number_btn_leds, prod_leds_tbl[i] );
                    } 
               }  
          }

     //  K e y   H a n d l e r
     //  See if user has pressed a product button yet...  Or some other button.
     //  new_key is reset to 0 below -- no keys passed on by this routine.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }
     //  Select product directly via the product button
     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )  
          {
          //  Convert to product number index by consulting assign array
          //  (If prod_btn_assign[x] > MAX_PROD_INDEX, button is unassigned)
          if ( sys3.prod_btn_assign[new_key-1] <= MAX_PROD_INDEX )
               {
               prog_prod_num = sys3.prod_btn_assign[new_key-1]; 
               fetch_prog_prod();
               prog_tmr = 32;      //  Activate "PROD-X" display in left side digits
               }
          else do_bad_key_sound();
          new_key = 0;
          }
     //  LEFT or RIGHT scrolls (decr or incr) selected product number
     else if ( new_key == LEFT_ARROW_KEY )
          {
          if ( prog_prod_num > 0 )
               prog_prod_num--;
          else prog_prod_num = MAX_PROD_INDEX;
          fetch_prog_prod();
          prog_tmr = 32;      //  Activate "PROD-X" display in left side digits
          new_key = 0;
          }
     else if ( new_key == RIGHT_ARROW_KEY )
          {
          if ( prog_prod_num < MAX_PROD_INDEX )
               prog_prod_num++;
          else prog_prod_num = 0;
          fetch_prog_prod();
          prog_tmr = 32;      //  Activate "PROD-X" display in left side digits
          new_key = 0;
          }
     //  Select Product: Checkmark selects and advances to "Modify?" step
     else if ( new_key == RIGHT_CHECKMARK_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = GO_MODIFY_YES_NO_STEP;
          new_key = 0;  // consume key
          }      
     //  Select Product: "X" exits and returns to previous menu level
     else if ( new_key == RIGHT_X_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = EXIT_THIS_MODE;
          new_key = 0;  // consume key
          }      

     //  Else all other keys are returned to outer block for navigation
                         
     }



/*-----------------------------------------------------------------------------
*  d o _ m o d i f y _ y e s _ n o _ s t e p
*
*  Once the user has selected a product, we offer "MODIFY"  "YES NO".
*  If the user chooses Yes, we activate programming for this product.
*  If the user choosed No, we return to the product select step.
*-----------------------------------------------------------------------------*/

static void do_modify_yes_no_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          prog_tmr = 8;
          //  Advance past the "init" step
          prog_substep = 1;
          }

     //  Displays
     if ( need_disp_update )
          {
          //  Keep right side displays blank for a moment
          if ( prog_tmr > 0 )
               {
               //  Display the product name in the left side, keep right side blank
               memcpy( &main_disp.digit[0], &prog_prod.name[0], PROD_NAME_NUM_CHARS );
               }
          else {
               //  Left side display shows the selected product name
               memcpy( &main_disp.digit[0], &prog_prod.name, PROD_NAME_NUM_CHARS );
     
               //  Right side display shows MODIFY YES/NO
               disp_msg( prog_modify_yes_no_msg, &main_disp.digit[8], 8 );

               BIT_SET( misc_leds, MENU_SELECT_LED+MENU_EXIT_LED );
               if ( blink_tmr & BLINK_4HZ )
                    {
                    if ( blink_tmr & BLINK_1HZ )
                         BIT_CLEAR( misc_leds, MENU_SELECT_LED );
                    else BIT_CLEAR( misc_leds, MENU_EXIT_LED );  
                    }
               }
          }

     //  Modify? "YES" ==> go to the first programming step for this product
     if ( new_key == RIGHT_CHECKMARK_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = GO_PROG_FIRST_STEP;
          new_key = 0;  // consume key
          }      
     //  Modify? "No" ==> return to the product selection step
     else if ( new_key == RIGHT_X_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = GO_SELECT_PROD_STEP;
          new_key = 0;  // consume key
          }      
     }


/*-----------------------------------------------------------------------------
*  d o _ p r o d _ n a m e _ s t e p
*
*  This routine lets the user set name for the currently selected product.
*-----------------------------------------------------------------------------*/

static void do_prod_name_step( void )
     {
     /*  I n i t ?  */
     if ( prog_substep == 0 )
          {
          reset_all_msg_disp();
          /*  Set up for text data entry / initialize  */
          de_data_entry_step = de_INIT;
          /*  Copy current name value into data entry variable  */
          memcpy( de_data_entry_text, prog_prod.name, PROD_NAME_NUM_CHARS );
          /*  Advance past the "init" step  */
          prog_substep++;
          }

     //  D a t a   E n t r y 
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = PROD_NAME_NUM_CHARS;
     do_text_data_entry();

     //  D i s p l a y s 
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
          //  Display the "NAME" prompt
          disp_msg( prog_name_msg, &main_disp.digit[0], 8 );
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry string into the prog_prod name 
          memcpy( prog_prod.name, de_data_entry_text, PROD_NAME_NUM_CHARS );
          //  User has customized name.  Leave alone if we change languages.
          prog_prod.name_was_edited = TRUE; 

          prog_prod_changed = TRUE;

          //  Reset the data entry flag -- we got the new value... 
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }



/*-----------------------------------------------------------------------------
*  d o _ p r o d _ a b b r e v _ s t e p
*
*  This routine lets the user set abbrev. name for the currently selected product.
*-----------------------------------------------------------------------------*/

static void do_prod_abbrev_step( void )
     {
     /*  I n i t ?  */
     if ( prog_substep == 0 )
          {
          reset_all_msg_disp();
          /*  Set up for text data entry / initialize  */
          de_data_entry_step = de_INIT;
          /*  Copy current name value into data entry variable  */
          memcpy( de_data_entry_text, prog_prod.abbrev, PROD_ABBREV_NUM_CHARS );
          /*  Advance past the "init" step  */
          prog_substep++;
          }

     //  D a t a   E n t r y 
     de_disp_ptr = &main_disp.digit[9];
     de_disp_width = PROD_ABBREV_NUM_CHARS;
     do_text_data_entry();

     //  D i s p l a y s 
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  Display the "COOK ID" prompt
          disp_msg( prog_abbrev_msg, &main_disp.digit[0], 8 );
          main_disp.digit[8] = '"';
          main_disp.digit[9+PROD_ABBREV_NUM_CHARS] = '"';
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry string into the prog_prod name 
          memcpy( prog_prod.abbrev, de_data_entry_text, PROD_ABBREV_NUM_CHARS );
          //  User has customized name.  Leave alone if we change languages.
          prog_prod.name_was_edited = TRUE; 

          prog_prod_changed = TRUE;

          //  Reset the data entry flag -- we got the new value... 
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }




/* -----------------------------------------------------------------------------
*  d o _ c o o k _ t i m e _ s t e p
*
*  This routine lets the user edit the time for the product's cook time
* -----------------------------------------------------------------------------*/

static void do_cook_time_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.cook_secs;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y 
     de_low_limit = 0;
     de_high_limit = max_cook_secs;
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  Only single interval supported here...
          disp_msg( prog_cook_secs_msg, &main_disp.digit[0], 8 );

          //  Want colon ON in the time display (except during "entry rejected" message)
          if ( de_data_entry_step != de_REJECTING )          
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod cook time
          prog_prod.cook_secs = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }


/*-----------------------------------------------------------------------------
*  d o _ c o o k _ t m p _ s t e p
*
*  This routine lets the user set the time for the current interval.
*-----------------------------------------------------------------------------*/

static void do_cook_tmp_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize 
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.oil_tmp_setpt_f;
          //  If CENTIGRADE -- convert from F to C for data entry 
          if ( deg_c_mode )
               de_orig_data_value = degf_to_degc( de_orig_data_value );
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     if ( deg_c_mode )
          {
          de_low_limit = min_setpt_tmp_c;
          de_high_limit = max_setpt_tmp_c;
          de_default_value = default_cook_setpt_c;
          }
     else {
          de_low_limit = min_setpt_tmp_f;
          de_high_limit = max_setpt_tmp_f;
          de_default_value = default_cook_setpt_f;
          }
     de_disp_ptr = &main_disp.digit[9];
     de_disp_width = 3;
     do_numeric_data_entry( de_SIMPLE_NUMERIC );

     //  D i s p l a y s
     if ( need_disp_update  )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_cook_tmp_msg, &main_disp.digit[0], 8 );
          
          //  Display the current (data entry) temperature as "XXX�F" or "XXX�C".
          //  (Except not while displaying "entry rejected" message)
          if ( de_data_entry_step != de_REJECTING )
               {
               main_disp.digit[13] = CHAR_DEGREE;
               if ( deg_c_mode )
                    main_disp.digit[14] = 'C';
               else main_disp.digit[14] = 'F';
               }
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod intvl load comp
          if ( deg_c_mode )
               prog_prod.oil_tmp_setpt_f = degc_to_degf( de_data_entry_value );
          else prog_prod.oil_tmp_setpt_f = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }




/*-----------------------------------------------------------------------------
*  d o _ l o a d _ c o m p _ s t e p
*
*  This routine lets the user set the load compensation factor for the 
*  currently selected interval.
*-----------------------------------------------------------------------------*/

static void do_load_comp_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for text data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.load_comp;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = max_load_comp;
     de_default_value = default_load_comp;
     de_disp_ptr = &main_disp.digit[10];
     de_disp_width = 2;
     do_numeric_data_entry( de_SIMPLE_NUMERIC );

     //  D i s p l a y s
     if ( need_disp_update )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_load_comp_msg, &main_disp.digit[0], 8 );

          //  If current value is 0, override the data entry display with "OFF"
          if ( ((de_data_entry_step == de_UNCHANGED) || (de_data_entry_step == de_ACCEPTING))
                    && (de_data_entry_value == 0) )
               {
               //  If load comp set to 0, we'll display "OFF"
               put_ptr = &main_disp.digit[9];
               put_text( "OFF" );
               }
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod load comp
          prog_prod.load_comp = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     } 


/*--------------------------------------------------------------------------------------------------------------------
*  d o _ l o a d _ c o m p _ o f s _ s t e p
*
*  This routine lets the user set the load comp tmp offset for the current interval.
*---------------------------------------------------------------------------------------------------------------------*/

static void do_load_comp_ref_step( void )
     {
     int16_t TempInt16;

	  //  I n i t ?
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize 
          de_data_entry_step = de_INIT;
          //  Calc ref value = setpt + offset.  (ie setpt 360, offset -8  ==>  ref 352)
          de_orig_data_value = prog_prod.oil_tmp_setpt_f + prog_prod.load_comp_ofs_f;
          //  If CENTIGRADE -- convert from F to C for data entry 
          if ( deg_c_mode )
               de_orig_data_value = degf_to_degc( de_orig_data_value );
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     //  Limits based relative to programmed setpoint...  Calc in Fahrenheit
     de_low_limit = prog_prod.oil_tmp_setpt_f - max_load_comp_ofs_f;
     de_high_limit = prog_prod.oil_tmp_setpt_f;
     de_default_value = prog_prod.oil_tmp_setpt_f - default_load_comp_ofs_f;
     if ( deg_c_mode )
          {
          //  If necessary, convert limits to Celsius
          de_low_limit = degf_to_degc( de_low_limit );
          de_high_limit = degf_to_degc( de_high_limit );
          de_default_value = degf_to_degc( de_default_value );
          }
     de_disp_ptr = &main_disp.digit[9];
     de_disp_width = 3;
     do_numeric_data_entry( de_SIMPLE_NUMERIC );

     //  D i s p l a y s
     if ( need_disp_update  )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_load_comp_ref_msg, &main_disp.digit[0], 8 );
          
          //  Display the current (data entry) temperature as "XXX�F" or "XXX�C".
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               {
               main_disp.digit[13] = CHAR_DEGREE;
               if ( deg_c_mode )
                    main_disp.digit[14] = 'C';
               else main_disp.digit[14] = 'F';
               }
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod intvl load comp 
          if ( deg_c_mode )
               TempInt16 = degc_to_degf( de_data_entry_value ) - prog_prod.oil_tmp_setpt_f;
          else TempInt16 = de_data_entry_value - prog_prod.oil_tmp_setpt_f ;
          //  Safety: Offset must be a 0 or neg value... (could be F --> C --> F rounding problem?) 
          if ( TempInt16 > 0 ) 
               TempInt16 = 0;
          else if ( (-TempInt16) > max_load_comp_ofs_f )     //  (max_ofs is a positive value)
               TempInt16 = -max_load_comp_ofs_f;

          prog_prod.load_comp_ofs_f = TempInt16;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }     

     }

/*--------------------------------------------------------------------------------------------------------------------
*  d o _ l o a d _ c o m p _ r e f _ u n a v a i l _ s t e p
*
*  This routine shows the load_comp_ref setting as unavailable ("----") because Load Comp setting is OFF.
*---------------------------------------------------------------------------------------------------------------------*/

static void do_load_comp_ref_unavail_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          prog_substep++;
          }

     //  D i s p l a y s 
     if ( need_disp_update  )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_load_comp_ref_msg, &main_disp.digit[0], 8 );

          //  Load Comp is set to OFF, so the Load Comp Ref parameter is unavailable
          put_ptr = &main_disp.digit[9];
          put_text( "---" );
          }

     //  K E Y   H A N D L E R
     if ( new_key == 0 )
          {
          //  no new key pressed...
          }
     else if ( new_key == UP_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_BACK;
          new_key = 0;
          }
     else if ( new_key == DOWN_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_FWD;
          new_key = 0;
          }
     else if ( new_key == RIGHT_X_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = GO_SELECT_PROD_STEP;
          new_key = 0;
          }
     else {
          do_bad_key_sound();
          new_key = 0;
          }

     }


/*-----------------------------------------------------------------------------
*  d o _ l o a d _ a n t i c i p _ s e c s _ s t e p
*
*  This routine lets the user set the load compensation factor for the 
*  currently selected interval.
*-----------------------------------------------------------------------------*/

static void do_load_anticip_secs_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for text data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.load_anticip_secs;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = max_load_anticip_secs;
     de_default_value = default_load_anticip_secs;
     de_disp_ptr = &main_disp.digit[10];
     de_disp_width = 2;
     do_numeric_data_entry( de_SIMPLE_NUMERIC );

     //  D i s p l a y s
     if ( need_disp_update )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  FULL HT      XX SEC
          //  ........   ........
          disp_msg( prog_load_anticip_secs_msg, &main_disp.digit[0], 8 );

          //  Display the data units ("seconds")
          // (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               {
               put_ptr = &main_disp.digit[13];
               put_text( lcoded_seconds_text3[language_code] );
               }
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod load comp
          prog_prod.load_anticip_secs = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }

     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     
     }


/*-----------------------------------------------------------------------------
*  d o _ c o o k i n g _ p c _ f a c t o r _ s t e p
*
*  This routine lets the user set the load compensation factor for the 
*  currently selected interval.
*----------------------------------------------------------------------------- */

static void do_cooking_pc_factor_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for text data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.cooking_pc_factor;
          //  Programming in Celsius?
          if ( deg_c_mode )
               de_orig_data_value = (5 * de_orig_data_value) / 9;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = max_cooking_pc_factor;
     de_default_value = default_cooking_pc_factor;
     if ( deg_c_mode )
          {
          de_default_value = (5 * de_default_value) / 9;
          de_high_limit = (5 * de_high_limit) / 9;
          }
     de_disp_ptr = &main_disp.digit[10];
     de_disp_width = 2;
     do_numeric_data_entry( de_SIMPLE_NUMERIC );


     //  D i s p l a y s
     if ( need_disp_update )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  COOK PC      XX�F
          //  ........   ........
          disp_msg( prog_cooking_pc_factor_msg, &main_disp.digit[0], 8 );
          
          //  Display the units (�F or �C)
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               {
               main_disp.digit[13] = CHAR_DEGREE;
               if ( deg_c_mode )
                    main_disp.digit[14] = 'C';
               else main_disp.digit[14] = 'F';
               }
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod pc factor
          if ( deg_c_mode )
               prog_prod.cooking_pc_factor = (9 * de_data_entry_value) / 5;
          else prog_prod.cooking_pc_factor = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }

     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }
 

  
/*-----------------------------------------------------------------------------
*  d o _ a l a r m _ t i m e _ s t e p
*
*  This routine lets the user set the time for the current cooking alarm.
*-----------------------------------------------------------------------------*/

static void do_alarm_time_step( uint8_t alarm_index )
     {
	  if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.alarm[alarm_index].secs;
          //  Advance past the "init" step
          prog_substep++;
          }

	  // Safety: Hold alarm_num to valid index.  McD allows only 2.  Others allow 3.
	  if (alarm_index > PROD_REC_MAX_ALARM)
	  {
		  alarm_index = PROD_REC_MAX_ALARM;
	  }

     //  D a t a   E n t r y 
     de_low_limit = 0;
     de_high_limit = prog_prod.cook_secs;  //  Max value is overall cook time
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  For legend, we'll display "DUTY 1" or use equiv lang translation
          memcpy( &main_disp.digit[0], (char*) &(lcoded_alarm_text4[language_code]), 4 );
          main_disp.digit[5] = '1' + alarm_index;

          //  Want colon ON in the time display
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod alarm time
          prog_prod.alarm[alarm_index].secs = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }


/*-----------------------------------------------------------------------------
*  d o _ a l a r m _ m a x _ t i m e _ s t e p
*
*-----------------------------------------------------------------------------*/
#if 0
static void do_alarm_max_active_time_step( uint8_t alarm_num )
     {
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = sys2.alarm_max_active_secs;
          de_orig_data_value = sys2.alarm_max_active_secs;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = prog_prod.cook_secs;  //  Max value is overall cook time
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  For legend, we'll display "DUTY 1" or use equiv lang translation
          memcpy( &main_disp.digit[0], (char*) &(lcoded_alarm_text4[language_code]), 4 );
          main_disp.digit[5] = '1' + alarm_num;

          //  Want colon ON in the time display
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod alarm time
   	    if(de_data_entry_value > MAX_ALARM_ACTIVE_SECONDS) de_data_entry_value = MAX_ALARM_ACTIVE_SECONDS;
   	    sys2.alarm_max_active_secs = de_data_entry_value;
   	    finish_sys2_edit_and_save( 0 );

          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }

     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }

     }
#endif


/*-----------------------------------------------------------------------------
*  d o _ q u a l _ t i m e _ s t e p
*
*  This routine lets the user set the HOLD time for the current product.
*-----------------------------------------------------------------------------*/

static void do_qual_time_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.quality_secs;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y 
     de_low_limit = 0;
     de_high_limit = max_quality_secs;
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_quality_secs_msg, &main_disp.digit[0], 8 );

          //  Want colon ON in the time display
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               {
               BIT_SET( main_disp.dec_pts, DIG9_COLON );

               //  TO ACCOMODATE QUAL TIMES > 99 MINUTES:
               //  Any Qual Time 1:xx or 2:xx is interpreted as Hours:Min instead of Min:Sec.
               //  So 2:00 will show "2:00 HRS".  1:15 will show as "1:15 HRS".
               //  3:00 will show as "3:00    " and will be min:sec like normal.
               //  Setting still saved like normal setting: 2:00 HRS saved as 120 (seconds).
               //  Code in cook mode will check setting when starting QTmr and will
               //  adjust all 1:xx and 2:xx times (60..179 seconds) by multiplying by 60.
               //  "120 seconds" will be mult by 60 so it counts down as 120 minutes.
               if ( ((de_data_entry_value >= 60) && (de_data_entry_value <= 179))
                       &&  ((de_data_entry_step == de_UNCHANGED)    // 60 = 1:00, 179 = 2:59
                             || (de_data_entry_step == de_ACCEPTING)) )
                   {
                   put_ptr = &main_disp.digit[13];
                   put_text( lcoded_hours_text3[language_code] );
                   }
               }
               
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod quality time
          prog_prod.quality_secs = de_data_entry_value;
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     } 



/*-----------------------------------------------------------------------------------------------------------
 *  d o _ a i f _ d i s a b l e d _ s t e p
 *
 *  If currently set for FILTER_MODE_GLOBAL, the user is simply allowed to indicate whether this product
 *  is to be included in filter cycle counts:  YES indicates that this product IS included in filter 
 *  cycle counts;  NO indicates this product is exempt from filter cycle counts (unlimited cycles).
 *---------------------------------------------------------------------------------------------------------*/

static void do_aif_disabled_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for text data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = prog_prod.product_flags & PRODUCT_FLAG_AIF_DISABLE;
          if ( de_orig_data_value > 1 ) 
               de_orig_data_value = 1;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;   //  "NO"
     de_high_limit = 1;  //  "YES"
     de_default_value = 0;
     do_option_select_data_entry();

     //  D i s p l a y s
     if ( need_disp_update )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_aif_disable_yes_no_msg, &main_disp.digit[0], 8 );

          put_ptr = &main_disp.digit[8];
          if ( de_data_entry_value == 0 )
               put_text( lcoded_no_text4[language_code] );
          else put_text( lcoded_yes_text4[language_code] );
          }

     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod record
          //  If "GLOBAL" mode and "include" = YES, then save value as current "global cycles" setting.
          //  (This helps if user later changes to Mixed mode -- see comments above.)
          if ( de_data_entry_value )
               {
               prog_prod.product_flags |= PRODUCT_FLAG_AIF_DISABLE;
               }
          else
               {
               prog_prod.product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
               }
          prog_prod_changed = TRUE;
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = GO_SELECT_PROD_STEP;
          else prog_travel_code = STEP_FWD;
          }     

     }  




// --------------------------------------------------------------------------------------
//  d o _ a s s i g n _ b t n _ s t e p
//
//  This routine lets the user assign the current product to one or more button 
//  positions.  The user presses and holds a button to assign it to this product.
//  The user can press and hold again to "unassign" the button (assign ==> 0xFF).
// --------------------------------------------------------------------------------------

static void do_assign_btn_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          prog_tmr = 0;
          prog_hold_key = 0;
          prog_substep++;
          }

     //  Any "Press-and-hold" in progress?
     if ( prog_hold_key != 0 )
          {
          if ( key_is_pressed( prog_hold_key ) )
               {
               //  Still being held
               if ( prog_tmr == 0 )
                    {
                    //  If timer expired, time to toggle the button assignment
                    if ( sys3.prod_btn_assign[prog_hold_key-1] == prog_prod_num )
                         sys3.prod_btn_assign[prog_hold_key-1] = 0xFF;
				else
					sys3.prod_btn_assign[prog_hold_key-1] = prog_prod_num;

                    sys_record_vat_config_item_changed = TRUE;
                    finish_sys3_edit_and_save( 3*16 );

                    start_song( good_event_song );
                    prog_hold_key = 0;
                    }
               //  Else not held long enough yet... keep going
               }
          else {
               //  Key has been released... Do nothing...
               prog_hold_key = 0;
               }
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          uint8_t i;
          
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_msg( prog_assign_btn_msg, &main_disp.digit[0], 8 );

          memcpy( &main_disp.digit[8], &prog_prod.name, PROD_NAME_NUM_CHARS );

          //  Light up any prod button that is already assigned to this product
          for ( i = 0; i <= MAX_PROD_BTN_NUM; i++ )
               {
               if ( sys3.prod_btn_assign[i] == prog_prod_num )
                    BIT_SET( number_btn_leds, prod_leds_tbl[i] );
               }
          //  If press and hold is currently in progress, blink that LED...
          if ( prog_hold_key != 0 )
               {
               if ( blink_tmr & BLINK_4HZ )
                    BIT_SET( number_btn_leds, prod_leds_tbl[prog_hold_key-1] );
			else
				BIT_CLEAR( number_btn_leds, prod_leds_tbl[prog_hold_key-1] );
               }
          }

     //  Any keys to handle?     
     if ( new_key == 0 )
          {
          //  do nothing -- no new key pressed...
          }
     //  Product Button?
     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
          {
          //  Product key is a press and hold operation...
          prog_hold_key = new_key;
          prog_tmr = 2*16;         //  Must hold for 2 seconds... (spec said 3...)
          }
     //  Exit keys?
     else if ( new_key == UP_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_BACK;
          }
     else if ( (new_key == DOWN_ARROW_KEY) || (new_key == RIGHT_CHECKMARK_KEY) )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_FWD;
          }
     else if ( new_key == RIGHT_X_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = GO_SELECT_PROD_STEP;
          }
     else {
          do_bad_key_sound();
          }

     new_key = 0;
     }  

#if COOK_QUANTITY_ENABLED
/*---------------------------------------------------------------------------------------
 *  d o _ q t y _ i n p u t _ r e q d _ s t e p
 *
 *  Sets whether the user will be prompted to enter a quantity that is cooking when a
 *   cook timer is started.  This is primarily used for KFC's/YRI's data collection system,
 *   SCK communications protocol.
 *
 *  If set for YES, the user will be prompted for a quantity when starting a cook cycle.
 *   If set for NO, there will be no prompt and a value of 0xFF will be sent over the
 *   communications protocol.
 *-------------------------------------------------------------------------------------*/
static void do_qty_input_reqd_step( void )
{
   //  I n i t ?
   if ( prog_substep == 0 )
   {
      reset_all_msg_disp();
      //  Set up for text data entry / initialize
      de_data_entry_step = de_INIT;
      de_orig_data_value = prog_prod.product_flags & PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
      //  Convert to simple 0 (NO) or 1 (YES)
      if ( de_orig_data_value > 1 )
      {
         de_orig_data_value = 1;
      }

      //  Advance past the "init" step
      prog_substep++;
   }
    
   //  D a t a   E n t r y
   de_low_limit = 0;   //  "NO"
   de_high_limit = 1;  //  "YES"
   de_default_value = de_orig_data_value;
   do_option_select_data_entry();
     
   //  D i s p l a y s
   if ( need_disp_update )
   {
      // Turn on navigation LEDs for this step
      BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+RIGHT_TMR2_BTN_LED+RIGHT_X_LED );

      disp_msg( prog_quantity_input_required_msg, &main_disp.digit[0], 8 );

      put_ptr = &main_disp.digit[8];
      if ( de_data_entry_value == 0 )
      {
         put_text( lcoded_no_text4[language_code] );
      }
      else
      {
         put_text( lcoded_yes_text4[language_code] );
      }
   }

   //  N e w   V a l u e ?

   if ( de_got_new_value )
   {
      //  Copy the data entry value into the prog_prod record
      //  If "GLOBAL" mode and "include" = YES, then save value as current "global cycles" setting.
      //  (This helps if user later changes to Mixed mode -- see comments above.)
      if ( de_data_entry_value == 0 )
      {
         prog_prod.product_flags &= ~PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
      }
      else
      {
         prog_prod.product_flags |= PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
      }

      prog_prod_changed = TRUE;
      //  Reset the data entry flag -- we got the new value...
      de_got_new_value = FALSE;
   }

   //  E x i t ?
   //  When data entry routine hits "Exit" state, its time to move on...
   if ( de_data_entry_step == de_EXIT )
   {
      prog_substep = THIS_STEP_DONE;

      if ( de_exit_key == UP_ARROW_KEY )
      {
         prog_travel_code = STEP_BACK;
      }
      else if ( de_exit_key == RIGHT_X_KEY )
      {
         prog_travel_code = GO_SELECT_PROD_STEP;
      }
      else
      {
         prog_travel_code = STEP_FWD;
      }
   }

}
#endif   //COOK_QUANTITY_ENABLED


/** TT code
 *  button assignment with product index and button number;
 */
extern const song_type  bad_entry_song[];
void remote_assign_btn_step( uint8_t prod_idx, uint8_t btn_num )
     {

	 if ((prod_idx > MAX_PROD_INDEX) || (btn_num > MAX_PROD_BTN_NUM))
	      {
		       start_song( bad_entry_song );
		       return;
	      }

     sys3.prod_btn_assign[btn_num] = prod_idx;
     sys_record_vat_config_item_changed = TRUE;
     finish_sys3_edit_and_save( 3*16 );

     start_song( good_event_song );
     }
     
/*-----------------------------------------------------------------------------
*  d o _ p r o d _ p r o g _ u s e r _ i o
*
*  This routine provides Product Programming mode.
*-----------------------------------------------------------------------------*/
void do_prod_prog_user_io( void )
     {
	uint8_t allAccessMode;		// Do we have access to ALL parameters? or just a subset?

     //  I n i t ?
     if (prog_step == 0) 
          {
          // >>> Can we select the most recently used product here?
          prog_prod_num = 0;

          fetch_prog_prod();
          
          // Move on to the first step (password? introduction?)
          prog_step = 1; 
          prog_substep = 0;
          }

	// AUTO-EXIT?
     //  We will automatically exit from Product Program mode if no key activity is 
     //  observed for N seconds (typ. 2 minutes).  We'll give a few warning beeps as
     //  the timeout limit nears.  If we haven't has any keys for N seconds, this 
     //  routine will call for exit by setting prog_step = EXIT_PROG_MODE.
     check_prog_auto_exit();

	// ALL ACCESS?
	// Do we get ALL the settings in the same prog mode?
	// Or core settings in Level 1 and advanced settings only in Level 2? (like original McD LOV)
	if (thisSoftwareGetsProdProgAllAccess)
	{
		allAccessMode = TRUE;		// Some software versions always get all access
	}
	else									// Else hidden function -- only if you hold Checkmark in at power on.
	{
		allAccessMode = prog_advanced_features_active;
	}

     //  Now call the user-io routine for the current step...
     switch ( prog_step )
          {

#define PROD_PROG_INTRO_STEP 1
          case 1:             //  Introduction message 
               do_prog_mode_intro( prod_prog_intro_msg );

               //  "X" button exits and returns to previous menu level
               if ( new_key == RIGHT_X_KEY )
                    {
                    prog_substep = THIS_STEP_DONE;
                    prog_travel_code = EXIT_THIS_MODE;
                    new_key = 0;  // consume key
                    }      
               break;

#define SELECT_PROD_STEP  2
          case 2:             //  Select product to program 
               do_select_prog_prod_step();
               break;

#define MODIFY_YES_NO_STEP  3
          case 3:             //  Modify? Yes/No
               do_modify_yes_no_step();
               break;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

//  PROD SELECTN mode from 1st level menu:
#define ALL_ACCESS_FIRST_STEP 4			// Accesses all product settings in one mode.
#define PROD_PROG_ONLY_FIRST_STEP 4		// McD First Level Product Programming -- limited settings.

          case 4:             //  Set product name
               do_prod_name_step();
               break;

          case 5:             //  Interval[0] time setting
               do_cook_time_step();
               break;

          case 6:             //  Interval[0] temperature setting
               do_cook_tmp_step();
               break;

          case 7:             //  Three-letter ID displayed while cooking
               do_prod_abbrev_step();
               break;

          case 8:             //  Cook Alarm[i] time setting
               do_alarm_time_step( 0 );
               break;

          case 9:             //  Cook Alarm[i] time setting
               do_alarm_time_step( 1 );
               break;

#define PROD_PROG_ALARM_3_STEP 10
	case 10:				// McD doesn't have a third alarm!  Don't allow this call!
               do_alarm_time_step( 2 );
         	 	break;

         case 11:            //  Quality/Hold timer setting
               do_qual_time_step();
               break;

          case 12:
               do_aif_disabled_step();
               break;

          case 13:
               do_assign_btn_step();
               break;

#define PROD_PROG_ONLY_LAST_STEP 13
#if COOK_QUANTITY_ENABLED
          case 14:
        	   do_qty_input_reqd_step();
        	   break;
#undef PROD_PROG_ONLY_LAST_STEP
#define PROD_PROG_ONLY_LAST_STEP 14
#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

//  PROD COMP mode from 2nd level menu: We only loop around through these steps.
#define PROD_COMP_ONLY_FIRST_STEP ((PROD_PROG_ONLY_LAST_STEP)+1)
          case PROD_COMP_ONLY_FIRST_STEP:
               do_load_comp_step();
               break;

          case ((PROD_COMP_ONLY_FIRST_STEP)+1):
               //  If the Load Comp setting is OFF, the Load Comp Ref parameter is unavailable
               if ( prog_prod.load_comp == 0 )
                    do_load_comp_ref_unavail_step();
		         else
			           do_load_comp_ref_step();
               break;

          case ((PROD_COMP_ONLY_FIRST_STEP)+2):
               do_load_anticip_secs_step();
               break;

          case ((PROD_COMP_ONLY_FIRST_STEP)+3):
               do_cooking_pc_factor_step();
               break;

#define PROD_COMP_ONLY_LAST_STEP ((PROD_COMP_ONLY_FIRST_STEP)+3)
#define ALL_ACCESS_LAST_STEP ((PROD_COMP_ONLY_FIRST_STEP)+3)

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

          default:  //  Else if not "EXIT" code, step is Invalid!
               if ( prog_step != EXIT_PROG_MODE )
		{
                    prog_step = 0;     
		}
               break;

          }  // end of switch


     //  U n h a n d l e d   K e y s ?
     //  All routines must locally handle navigation keys.
     //  No global handling of keys here...
     if ( new_key != 0 )
          {
          do_bad_key_sound();
          new_key = 0;
          }
     

     /* ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ---- */
     /*  This code watches for a signal that the current programming step is    */
     /*  done.  When the current step IS done, this code examines the request   */
     /*  in the "prog_travel_code" variable, and decides what the next "prog_step"   */
     /*  value must be in order to meet that request.                           */
     if ( prog_substep == THIS_STEP_DONE )
          {
          //  Reset the substep...
          prog_substep = 0;

          //  ---------------- Exit from Product Prog Mode? -------------------
          if ( prog_travel_code == EXIT_THIS_MODE )
               {
               prog_step = EXIT_PROG_MODE;
			//  (note: do_menu_exit_sound() called below by exit code)
               }

          //  ------------ Product just selected: Modify? Yes/No --------------
          else if ( prog_travel_code == GO_MODIFY_YES_NO_STEP )
               {
               prog_step = MODIFY_YES_NO_STEP;
               do_menu2_activate_sound();
               }

          //  ---------------- Return to Product Selection --------------------
          else if ( prog_travel_code == GO_SELECT_PROD_STEP )
               {
               //  Go back to the intro step to get the "PRODUCT SELECTN" msg
               prog_step = PROD_PROG_INTRO_STEP;
               // prog_step = SELECT_PROD_STEP;
               do_menu2_exit_sound();
               }

          //  ---------------- Go to First Programming step -------------------
          else if ( prog_travel_code == GO_PROG_FIRST_STEP )
               {
			if ( allAccessMode )
			{
                    prog_step = ALL_ACCESS_FIRST_STEP;
			}
               else if ( prog_mode_active == PROD_COMP_PROG_MODE )
			{
				prog_step = PROD_COMP_ONLY_FIRST_STEP;
			}
			else
			{
				prog_step = PROD_PROG_ONLY_FIRST_STEP;
			}

               start_song( good_event_song );
               }

          // -------------------------- STEP BACK -----------------------------
          else if ( prog_travel_code == STEP_BACK )
               {
			// ARE WE ON FIRST STEP OF A LOOP?  (Loop depends on ProdProg or ProdComp or AllAccess)
			// Circle back around to the last step of that loop.

			// All Access steps through ALL available product settings.
			if ( allAccessMode )
                    {
                    if ( prog_step == ALL_ACCESS_FIRST_STEP )
				{
                         prog_step = ALL_ACCESS_LAST_STEP;
                    }
				else
               {
               		  prog_step--;
               }
               } 
			// Else if NOT all access: Which loop are we in? ProdProg or ProdComp?
			else
			{
				// If on first step of ProdProg, we must be in ProdProg loop.
				if ( prog_step == PROD_PROG_ONLY_FIRST_STEP )
				{
					prog_step = PROD_PROG_ONLY_LAST_STEP;
				}
				// Else if in first step of ProdComp, we must be in ProdComp loop.
				else if ( prog_step == PROD_COMP_ONLY_FIRST_STEP )
				{
					prog_step = PROD_COMP_ONLY_LAST_STEP;
				}
				// Else not at start of either loop -- just back up one place wherever we are.
				else
				{
					prog_step--;
				}
			}
			// SPECIAL CASES:
			// If we just landed on the Alarm #3 step of software that doesn't support it,
			// skip over it by backing up again to the Alarm #2 step.
			if ( (prog_step == PROD_PROG_ALARM_3_STEP) && (PROD_REC_NUM_ALARMS < 3) )
			{
				prog_step--;
			}
		}

          /* ------------------------------- STEP FWD ----------------------------------- */
		else
                    {
			// ARE WE ON LAST STEP OF A LOOP?  (Loop depends on ProdProg or ProdComp or AllAccess)
			// Circle back around to the first step of that loop.

			// All Access steps through ALL available product settings.
			if ( allAccessMode )
			{
                    if ( prog_step == ALL_ACCESS_LAST_STEP )
                         {
                         prog_step = ALL_ACCESS_FIRST_STEP;
                         //  Now is a good time to save changes
                         if ( prog_prod_changed )
					{
                              save_prog_prod();
                         }
                    }
				else
                    {
					prog_step++;
				}
			}
			// Else if NOT all access: Which loop are we in? ProdProg or ProdComp?
			else
			{
				// If on last step of ProdProg, we must be in ProdProg loop.
				if ( prog_step == PROD_PROG_ONLY_LAST_STEP )
				{
					prog_step = PROD_PROG_ONLY_FIRST_STEP;
                    //  Now is a good time to save changes
                    if ( prog_prod_changed )
					{
                         save_prog_prod();
                    }
				}
				// Else if on last step of ProdComp, we must be in ProdComp loop.
				else if ( prog_step == PROD_COMP_ONLY_LAST_STEP )
                    {
					prog_step = PROD_COMP_ONLY_FIRST_STEP;
                    //  Now is a good time to save changes
                    if ( prog_prod_changed )
					{
                         save_prog_prod();
                    }
				}
				// Else not at end of either loop -- just advance one place wherever we are.
				else
               	{
               		  prog_step++;
               	}
               } 

			// SPECIAL CASES:
			// If we just landed on the Alarm #3 step of software that doesn't support it,
			// skip over it by advancing again to the next step.
			if ( (prog_step == PROD_PROG_ALARM_3_STEP) && (PROD_REC_NUM_ALARMS < 3) )
			{
				prog_step++;
          }
		}
	}

     //  H e a t   L E D
     if ( need_disp_update )
	{
          upd_outps_leds();
	}

     /* ----------------  E x i t   P r o g   M o d e ?  ----------------------- */
     /*  If _prog_step == EXIT_PROG_MODE, its time to deactivate program mode!   */
     if ( prog_step == EXIT_PROG_MODE )
          {
          /*  Need to save product programming record before exit?  */
          if ( prog_prod_changed )
		{
               save_prog_prod();     /* saves to Ram array */
		}

          //  Validate our "dedicated product" settings.  If we have moved the products
          //  around in the prod_btn_assign array, this might alter our dedicated
          //  products.  If we have changed the setpoint temperature of a dedicated
          //  product, this routine will update the sys vat tmp info as needed.
          cm_validate_dedicated_prods_info();

          //  Return to the previous menu (if any)
          return_to_previous_prog_mode();
          do_menu_exit_sound();

          /*  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
           *  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG -- 
           *  then we need to cancel the "p&h to exit" function right now...  */
          prog_p_h_code = 0;
          }
     }    /* end of do_prod_prog_user_io */


/*  end of file  */
