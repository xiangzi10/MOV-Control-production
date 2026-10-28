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
#include "Songs.h"
#include "SpkrCtrl.h"
#include "SysParms.h"    /*  Multiple intervals enabled?  */
#include "Text.h"


void do_alarm_max_active_time_step( void );

/*   V A R I A B L E   D E C L A R A T I O N S    */

/*  p r o d u c t  */
/*  All programming is performed in a dedicated Programming Product record.  */
prod_type   prog_prod;
uint8_t    prog_prod_idx;     // Product Index.
uint8_t    prog_prod_changed; // TRUE if product being programmed has changed.

#ifdef COOK_INTERVALS_SUPPORTED
uint8_t prog_intvl_index;      //  Array Index: 0..MAX_INTVL
uint8_t prog_intvl_num;        //  User Number: 1..NUM_OF_INTVLS
interval_type *prog_intvl_ptr; //  Pointer to current interval
#endif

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
#ifdef COOK_INTERVALS_SUPPORTED
static uint8_t i, j;
#else
static uint8_t i;
#endif

#define ACTIVATE_COPY_P_H_16THS  (2*16)


/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */


#define PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT   /*  Stepping through Prog items  */


#ifdef COOK_INTERVALS_SUPPORTED
/* ******************************************************************************** */
/* *********************  I N T E R V A L   R O U T I N E S  ********************** */
/* ******************************************************************************** */

/*---------------------------------------------------------------------------------------
 *  s e l e c t _ p r o g _ i n t v l  ( i n d e x )
 *
 *  "Select" the indicated interval by assigning intvl_index and intvl_ptr appropriately.
 *----------------------------------------------------------------------------------------*/
static void select_prog_intvl(uint8_t intvl_index)
{
    // Now set the matching interval index and pointer.
    prog_intvl_index = intvl_index;
    prog_intvl_num = prog_intvl_index + 1;
    prog_intvl_ptr = & (prog_prod.intvl[prog_intvl_index]);
}

/*-----------------------------------------------------------------------------
 *  c h e c k _ n u m _ o f _ i n t v l s _ a d j u s t
 *
 *  This routine should be called when an interval time value has been changed.
 *
 *  This routine examines the new time setting for the current prog interval and
 *  determines whether an adjustment to "num_of_cook_intvls" is necessary.
 *  num_of_cook_intvls is 1 based.  i.e. 1-n cook intervals.
 *  This routine will adjust the num_of_intvls ONLY when we are on the last interval
 *  and delete it, or when we are on the interval just past the last one and add
 *  another interval.
 *
 *  Middle intervals (ie intervals that are not the last programmed intvl)
 *  which are zeroed out DO NOT get deleted until the programming code calls
 *  the "delete_zeroed_intvls" routine.
 *
 *  N O T E :  This routine DOES NOT set the "prog_prod_changed" flag.
 *  This routine should only be called following a change to a time setpt,
 *  so the prog_prod_changed flag shoule ALREADY be set.
 *-----------------------------------------------------------------------------*/
static void check_num_of_intvls_adjust(void)
{
    //  Note: This routine doesn't need to know whether an interval time
    //  increment or decrement was just done -- it simply examines the current
    //  time setting of the current prog interval and sets num_of_intvls higher
    //  if it appears an interval was just added, or sets the num_of_intvls
    //  lower if last interval was just zeroed-out.

    //  NOTE: This routine DOES NOT have any effect when an interval is
    //  zeroed-out that is not the LAST DEFINED INTERVAL!  "Middle" intervals
    //  with times set to 0:00 remain intact until the function
    //  sort_intvls_and_delete_zeroed_intvls() is called.

    //  If on the "add?" cook interval (last interval+1), see if this is a non-zero
    //  interval time & if so increment num_of_cook_intvls.
    if (prog_intvl_num > prog_prod.num_of_intvls)
    {
        if ( (*prog_intvl_ptr).secs != 0)
        {
            //  Add a new interval!
            prog_prod.num_of_intvls = prog_intvl_num;
        }
    }
    //  Else if on the last programmed cook interval, see if interval time
    //  is zero & if so decrement num_of_cook_intvls.
    else if (prog_intvl_num == prog_prod.num_of_intvls)
    {
        if ( (*prog_intvl_ptr).secs == 0)
        {
            //  Drop the last interval!
            prog_prod.num_of_intvls = prog_intvl_num - 1;
        }
    }
}

/*-----------------------------------------------------------------------------
 *  s o r t _ i n t v l s _ a n d _ d e l e t e _ z e r o e d _ i n t v l s
 *
 *  This routine examines intervals 1..num_of_cook_intvls in the prog_prod
 *  record, sorts the interval start times into descending order, and "removes" all
 *  intervals where the time has been set to 00:00.
 *
 *-----------------------------------------------------------------------------*/

static void sort_intvls_and_delete_zeroed_intvls(void)
{
    interval_type temp_intvl;

    //  This routine will collate the intervals into descending order.  Intervals
    //  set to 0:00 will end up at the end of the list.  The intervals will then be
    //  examined and "prog_prod.num_of_intvls" will be set to the correct
    //  value, which in effect "deletes" the zeroed-out intervals.

    //  If two or more intervals, need to check and adjust the order...
    if (prog_prod.num_of_intvls >= 2)
    {
        //  B U B B L E   S O R T :
        //
        //  "i" will be the ending index.
        //  The outer loop controls the *last index of the unsorted region*.
        //  On each pass, the smallest interval is pushed to the end of the array.
        //  Once an element has been placed at its correct final position, it no longer
        //  needs to be examined on subsequent passes, so the unsorted region shrinks
        //  from the right side.
        //
        //  For example, if 10 intervals, intvl[0]-[9] would be examined in the first pass.
        //  When the first pass is complete, intvl[9] contains the least value, so the
        //  next pass only needs to look at intvl[0]-[8], etc.
        //  NOTE:  Since comparisons are done in pairs, only 9 checks are necessary
        //  for a product with 10 invervals on first pass.
        //  i.e. [0]&[1], [1]&[2], [2]&[3], ... ,[8]&[9].
        for (i = (prog_prod.num_of_intvls - 1);i > 0;i--)
        {
            //  "j" will be the working index.  Scan through the current list of
            //  intervals:  if intvl[j] is < intvl[j+1], then swap the two intervals.
            for (j = 0;j < i;j++)
            {
                if (prog_prod.intvl[j].secs < prog_prod.intvl[j + 1].secs)
                {
                    //  Need to "swap" intvl[j] and intvl[j+1].
                    temp_intvl = prog_prod.intvl[j];
                    prog_prod.intvl[j] = prog_prod.intvl[j + 1];
                    prog_prod.intvl[j + 1] = temp_intvl;
                }
            }
        }
    }

    //  C H E C K   F O R   Z E R O E D - O U T   I N T E R V A L S
    //  Intervals are now in order -- zeroed-out intervals will be at end of list.
    //  Go through all existing intervals and set "num_of_intvls" as appropriate.
    //  Where intervals have been zeroed out, set entire interval to "empty_intvl".

    j = 0; //  "j" will count the non-zero intervals...
    for (i = 0;i < prog_prod.num_of_intvls;i++)
    {
        //  If this interval is zeroed out, set to "empty" interval
        if (prog_prod.intvl[i].secs == 0)
        {
            prog_prod.intvl[i] = empty_intvl;
        }
        //  Else if NOT zeroed out, count this non-zero interval
        else
        {
            j++;
        }
    }

    //  Final Step:  set num_of_intvls to number of NON-ZERO intervals...
    prog_prod.num_of_intvls = j;
}
#endif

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
 *  for having a valid checkvalue.  The "prog_prod_idx" should indicate the product number of the record being saved.
 *
 *  By copying into the product, we free ourselves to immediately make further changes to the prog_prod record, 
 *  including further setpoint changes, or even immediately selecting another product to program (P1, P2, etc).
 *
 *  This routine takes care of resetting the "need to save" flag to FALSE, etc.
 * ----------------------------------------------------------------------------------------------------------------- */
void save_prog_prod( void )
{
#ifdef COOK_INTERVALS_SUPPORTED
    //  Sort the intervals.  Delete any zeroed intervals
    sort_intvls_and_delete_zeroed_intvls();
#else
    /*  Only one interval -- don't need to sort intervals...  */
#endif

    //  Sort the alarms.  Delete any zeroed alarms
    sort_alarms_ascending();

    /*  Calculate the new checkvalue.  */
    prog_prod.checkvalue = calcd_prod_checkvalue( &prog_prod );

    /*  Now copy the current prog_prod record into the ram array record, and set the
    *  flag to indicate this record needs to be written to permanent storage in EEPROM.
    *  (Actual "write to EE" stuff taken care of by the "product mgr"...)   */
    prod[prog_prod_idx] = prog_prod;
    finish_prod_edit_and_save( prog_prod_idx );

    /*  Reset the "need to save" flags and timer  */
    prog_prod_changed = FALSE;

    //  Tell ModBus routines to send the "Product Record Changed" action
    _queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, prog_prod_idx );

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
    //  Make sure we're working with a valid product number here...
    if (prog_prod_idx > MAX_PROD_INDEX)
    {
        prog_prod_idx = 0;
    }

    /*  Fetch the "prog_prod_idx" record from the ram array  */
    prog_prod = prod[prog_prod_idx];

    /*  Reset the "need to save" flag  */
    prog_prod_changed = FALSE;

    //  NOTE: We don't keep the prog_prod checkvalue updated with each little
    //  change here.  We'll put a "placeholder" value in the checksum.
    prog_prod.checkvalue = CHECKVALUE_PLACEHOLDER;

#ifdef COOK_INTERVALS_SUPPORTED
    //  Always start on first interval of new product record
    select_prog_intvl(0);
#endif
     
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
               put_xdig( prog_prod_idx+1 );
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
          for ( i = 0; i <= MAX_PROD_BTN_IDX; i++ )
               {
               if ( sys3.buttonToProductIdx[i] <= MAX_PROD_INDEX )
                    {
                    //  LED has a valid product assignment:
                    //  Blink if same product as prog_prod_idx, else LED on steady.
                    if ( (sys3.buttonToProductIdx[i] != prog_prod_idx) || (blink_tmr & BLINK_2HZ) )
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
          //  (If buttonToProductIdx[x] > MAX_PROD_INDEX, button is unassigned)
          if ( sys3.buttonToProductIdx[new_key-1] <= MAX_PROD_INDEX )
               {
               prog_prod_idx = sys3.buttonToProductIdx[new_key-1];
               fetch_prog_prod();
               prog_tmr = 32;      //  Activate "PROD-X" display in left side digits
               }
          else do_bad_key_sound();
          new_key = 0;
          }
     //  LEFT or RIGHT scrolls (decr or incr) selected product number
     else if ( new_key == LEFT_ARROW_KEY )
          {
          if ( prog_prod_idx > 0 )
               prog_prod_idx--;
          else prog_prod_idx = MAX_PROD_INDEX;
          fetch_prog_prod();
          prog_tmr = 32;      //  Activate "PROD-X" display in left side digits
          new_key = 0;
          }
     else if ( new_key == RIGHT_ARROW_KEY )
          {
          if ( prog_prod_idx < MAX_PROD_INDEX )
               prog_prod_idx++;
          else prog_prod_idx = 0;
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

#ifdef COOK_INTERVALS_SUPPORTED

// ----------------------------------------------------------------------------------------------------------
//  d i s p l a y _ i n t v l _ n u m b e r
//
// This routine displays the interval number & a decimal point in the first one or two digits of the display.
// This routine is good for interval numbers from 1 to 19 (index 0..18)
// ----------------------------------------------------------------------------------------------------------

static void disp_intvl_number(void)
{
    uint8_t temp_byte = (prog_intvl_index + 1);

    if (temp_byte <= 9)
    {
        main_disp.digit[0] = '0' + temp_byte;
        BIT_SET(main_disp.dec_pts, DIG0_DEC_PT);
    }
    else
    {
        main_disp.digit[0] = '1';
        main_disp.digit[1] = '0' + temp_byte - 10;
        BIT_SET(main_disp.dec_pts, DIG1_DEC_PT);
    }
}


/* -----------------------------------------------------------------------------
 *  d o _ i n t v l _ t i m e _ s t e p
 *
 *  This routine lets the user edit the time for presently selected interval.
 * -----------------------------------------------------------------------------*/
static void do_intvl_time_step(void)
{
    /*  I n i t ?  */
    if (prog_substep == 0)
    {
        reset_all_msg_disp();
        /*  Set up for data entry / initialize  */
        de_data_entry_step = de_INIT;
        /*  Copy current value into data entry variable  */
        de_orig_data_value = (*prog_intvl_ptr).secs;
        /*  Advance past the "init" step  */
        prog_substep++;
    }

    /*  D a t a   E n t r y   P a r a m e t e r s :       */
    /*  Set up the data entry limits and definitions.     */
    /*  For safety & reliability, do this each call here, */
    /*  rather than doing it just once in "init" step.    */
    de_data_entry_option = DEO_STD_NUMERIC;
    /*  Auto-repeat inc/dec jump to multiples of 5... */
    de_repeat_rate = FAST_KEY_REPEAT;
    de_repeat_inc_dec = 5;

    de_low_limit = 0;
    de_high_limit = max_intvl_secs;
    de_default_value = 0; /*  Pressing UP & DOWN simult will reset to 0:00  */

    /*  D i s p l a y s  */
    if (need_disp_update)
    {
        /*  NOTE: ALL digits, leds and dec pts/colons are turned off at the  */
        /*  top of the Main Loop.  We only need to turn ON what we want on.  */
        BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

        number_btn_leds = prod_leds_tbl[prog_prod_idx];

        /*  Display the interval number and the parameter message. */
        disp_intvl_number();      //  Puts "1.", "2.", .. "9.", "10." at start of display

        /*  Display the parameter ID after the interval number  */
        if (prog_intvl_index == 0)
        {
            disp_msg(prog_first_intvl_time_msg, &main_disp.digit[2], 10);
        }
        else
        {
            put_ptr = &msg_sub_digit[0];
            put_2dig(prog_intvl_index + 1, ZBLANK_YES);
            disp_msg(prog_chained_intvl_time_msg, &main_disp.digit[2], 9);
        }

        //  Want colon ON in the time display (except during "entry rejected" message)
        if ( de_data_entry_step != de_REJECTING )
        {
            BIT_SET(main_disp.dec_pts, DIG13_COLON);
        }
    }

    /*  D a t a   E n t r y   */
    /*  Call the data entry user-io routine  */
    de_disp_ptr = &main_disp.digit[12];
    de_disp_width = 4;
    do_numeric_data_entry(de_TIME_VALUE);

    /*  N e w   V a l u e ?  */
    /*  If the original value has been edited, grab the new value as soon   */
    /*  as possible and update the programming product.  This assures that  */
    /*  we have applied the changes to the prog product, so that they will  */
    /*  be saved if the user chooses the Menu/"Exit Prog" option to exit    */
    /*  program mode, or if an automatic timeout exit occurs.               */

    /*  (Basically, we'll update the prog_intvl.mm_ss each time even a      */
    /*  single inc or dec is made by the user in the data entry routine...) */
    if (de_got_new_value)
    {
        /*  ARE WE ADDING ANOTHER INTERVAL???  If time is currently 0:00 for this interval,
         *  and the current interval index is PAST the last already-defined interval,
         *  and this ISN'T the very FIRST interval, then we must be just now adding this interval
         *  at the END of one or more already-defined intervals.  For user's convenience,
         *  grab tmp & pressure settings from the interval just ahead of this one.  */
        if ( ( (*prog_intvl_ptr).secs == 0) && (prog_intvl_index > 0)
              && (prog_intvl_index == prog_prod.num_of_intvls))
        {
            /*  Adding another interval to the list -- copy initial interval settings from intvl[i-1].
             *  (Note: we will immediately replace time value with data entry value below...)  */
            *prog_intvl_ptr = * (prog_intvl_ptr - 1);
        }
        /*  Copy the data entry value into the prog_prod intvl time  */
        (*prog_intvl_ptr).secs = de_data_entry_value;
        prog_prod_changed = TRUE;
        /*  Reset the data entry flag -- we got the new value...  */
        de_got_new_value = FALSE;
        /*  Any change to time setting -- see if it affects nbr of intvls (ie 0 or 1 intervals)  */
        check_num_of_intvls_adjust();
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
        else // Down arrow key and check mark key.
        {
            prog_travel_code = STEP_FWD;
        }
    }

} /*  end of do_intvl_time_step()  */



/*-----------------------------------------------------------------------------
 *  d o _ i n t v l _ t m p _ s t e p
 *
 *  This routine lets the user set the time for the current interval.
 *-----------------------------------------------------------------------------*/
static void do_intvl_tmp_step(void)
{
    /*  I n i t ?  */
    if (prog_substep == 0)
    {
        reset_all_msg_disp();
        /*  Set up for data entry / initialize  */
        de_data_entry_step = de_INIT;
        /*  Copy current value into data entry variable  */
        de_orig_data_value = (*prog_intvl_ptr).oil_tmp_setpt_f;
        /*  If CENTIGRADE -- convert from F to C for data entry  */
        if (deg_c_mode)
        {
            de_orig_data_value = degf_to_degc(de_orig_data_value);
        }
        /*  Advance past the "init" step  */
        prog_substep++;
    }

    /*  D a t a   E n t r y   P a r a m e t e r s :       */
    /*  Set up the data entry limits and definitions.     */
    /*  For safety & reliability, do this each call here, */
    /*  rather than doing it just once in "init" step.    */
    de_data_entry_option = DEO_STD_NUMERIC;
    de_repeat_rate = FAST_KEY_REPEAT;
    de_repeat_inc_dec = 5; /*  Auto-repeat inc/dec jump to multiples of 5...  */
    if (deg_c_mode)
    {
        de_low_limit = min_setpt_tmp_c;
        de_high_limit = max_setpt_tmp_c;
        de_default_value = default_cook_setpt_c; /*  UP & DOWN simult will reset tmp to default  */
    }
    else
    {
        de_low_limit = min_setpt_tmp_f;
        de_high_limit = max_setpt_tmp_f;
        de_default_value = default_cook_setpt_f; /*  UP & DOWN simult will reset tmp to default  */
    }

    /*  D a t a   E n t r y   */
    /*  Call the data entry user-io routine  */
    de_disp_ptr = &main_disp.digit[11];
    de_disp_width = 3;
    do_numeric_data_entry(de_SIMPLE_NUMERIC);

    /*  D i s p l a y s  */
    if (need_disp_update)
    {
        /*  NOTE: ALL digits, leds and dec pts/colons are turned off at the  */
        /*  top of the Main Loop.  We only need to turn ON what we want on.  */
        BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

        number_btn_leds = prod_leds_tbl[prog_prod_idx];

        /*  Data entry routine turns on leds for prog_prod, BACK, FWD, UP, DOWN... */

        /*  Display the interval number in the first digit. */
        disp_intvl_number();      //  Puts "1.", "2.", .. "9.", "10." at start of display

        /*  Display the parameter ID after the interval number  */
        disp_msg(prog_intvl_tmp_msg, &main_disp.digit[2], 8);

        //  Display the current (data entry) temperature as "XXX°F" or "XXX°C".
        //  (Except not while displaying "entry rejected" message)
        if ( de_data_entry_step != de_REJECTING )
        {
            main_disp.digit[14] = CHAR_DEGREE;
            if (deg_c_mode)
                main_disp.digit[15] = 'C';
            else
                main_disp.digit[15] = 'F';
        }
    }

    /*  N e w   V a l u e ?  */
    /*  If the original value has been edited, grab the new value as soon   */
    /*  as possible and update the programming product.  This assures that  */
    /*  we have applied the changes to the prog product, so that they will  */
    /*  be saved if the user chooses the Menu/"Exit Prog" option to exit    */
    /*  program mode, or if an automatic timeout exit occurs.               */

    /*  (Basically, we'll update the prog_intvl.tmp_f each time even a      */
    /*  single inc or dec is made by the user in the data entry routine...) */
    if (de_got_new_value)
    {
        /*  Copy data entry value into the prog_prod interval tmp setpoint. */
        if (deg_c_mode)
            (*prog_intvl_ptr).oil_tmp_setpt_f = degc_to_degf(de_data_entry_value);
        else
            (*prog_intvl_ptr).oil_tmp_setpt_f = de_data_entry_value;
        prog_prod_changed = TRUE;
        /*  Reset the data entry flag -- we got the new value...  */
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
        else // Down arrow key and check mark key.
        {
            prog_travel_code = STEP_FWD;
        }
    }
} /*  end of do_intvl_tmp_step()  */

#else // Only 1 interval is used by program.

/* -----------------------------------------------------------------------------
*  d o _ c o o k _ t i m e _ s t e p
*
*  This routine lets the user edit the time for the product's cook time.
*  This function is used when 1 and only 1 interval is ever used by program.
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
*  This function is used when 1 and only 1 interval is ever used by program.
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
          
          //  Display the current (data entry) temperature as "XXX°F" or "XXX°C".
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

#endif // END OF COOK_INTERVALS_SUPPORTED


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
#ifdef COOK_INTERVALS_SUPPORTED
          // Use prog_prod's first interval set point to calculate load comp. reference set point.
          de_orig_data_value = prog_prod.intvl[0].oil_tmp_setpt_f + prog_prod.load_comp_ofs_f;
#else
          de_orig_data_value = prog_prod.oil_tmp_setpt_f + prog_prod.load_comp_ofs_f;
#endif
          //  If CENTIGRADE -- convert from F to C for data entry 
          if ( deg_c_mode )
               de_orig_data_value = degf_to_degc( de_orig_data_value );
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     //  Limits based relative to programmed setpoint...  Calc in Fahrenheit
#ifdef COOK_INTERVALS_SUPPORTED
     // Use prog_prod's first interval set point to calculate load comp. reference set point.
     de_low_limit = prog_prod.intvl[0].oil_tmp_setpt_f - max_load_comp_ofs_f;
     de_high_limit = prog_prod.intvl[0].oil_tmp_setpt_f;
     de_default_value = prog_prod.intvl[0].oil_tmp_setpt_f - default_load_comp_ofs_f;
#else
     de_low_limit = prog_prod.oil_tmp_setpt_f - max_load_comp_ofs_f;
     de_high_limit = prog_prod.oil_tmp_setpt_f;
     de_default_value = prog_prod.oil_tmp_setpt_f - default_load_comp_ofs_f;
#endif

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
          
          //  Display the current (data entry) temperature as "XXX°F" or "XXX°C".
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
          {
#ifdef COOK_INTERVALS_SUPPORTED
              TempInt16 = degc_to_degf( de_data_entry_value ) - prog_prod.intvl[0].oil_tmp_setpt_f;
#else
              TempInt16 = degc_to_degf( de_data_entry_value ) - prog_prod.oil_tmp_setpt_f;
#endif
          }
          else
          {
#ifdef COOK_INTERVALS_SUPPORTED
              TempInt16 = de_data_entry_value - prog_prod.intvl[0].oil_tmp_setpt_f;
#else
              TempInt16 = de_data_entry_value - prog_prod.oil_tmp_setpt_f;
#endif
          }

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

          //  COOK PC      XX°F
          //  ........   ........
          disp_msg( prog_cooking_pc_factor_msg, &main_disp.digit[0], 8 );
          
          //  Display the units (°F or °C)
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
#ifdef COOK_INTERVALS_SUPPORTED
     de_high_limit = prog_prod.intvl[0].secs;  //  Max value is overall cook time
#else
     de_high_limit = prog_prod.cook_secs;  //  Max value is overall cook time
#endif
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
          if ( de_data_entry_value == 0)
               {
               prog_prod.product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
               }
          else
               {
               prog_prod.product_flags |= PRODUCT_FLAG_AIF_DISABLE;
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
                    if ( sys3.buttonToProductIdx[prog_hold_key-1] == prog_prod_idx )
                    {
                        sys3.buttonToProductIdx[prog_hold_key-1] = 0xFF;
                    }
                    else
                    {
                        sys3.buttonToProductIdx[prog_hold_key-1] = prog_prod_idx;
                    }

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
          for ( i = 0; i <= MAX_PROD_BTN_IDX; i++ )
               {
               if ( sys3.buttonToProductIdx[i] == prog_prod_idx )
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
      // do_option_select_data_entry only sets the got new value flag if it EXITS with a different value then
      // it started with.  The value could be toggled several times with no save here, do_option_select_data_entry
      // must determine that a button that triggers an exit (move forward/backward to the next step) occurred.

      //  Copy the data entry value into the prog_prod record
      //  If "GLOBAL" mode and "include" = YES, then save value as current "global cycles" setting.
      //  (This helps if user later changes to Mixed mode -- see comments above.)

      if ( de_data_entry_value == 0  )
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
void remote_assign_btn_step( uint8_t prod_idx, uint8_t btn_num )
     {

     if ((prod_idx > MAX_PROD_INDEX) || (btn_num > MAX_PROD_BTN_IDX))
          {
               start_song( bad_entry_song );
               return;
          }

     sys3.buttonToProductIdx[btn_num] = prod_idx;
     sys_record_vat_config_item_changed = TRUE;
     finish_sys3_edit_and_save( 3*16 );

     start_song( good_event_song );
     }
     
// ----------------------------------------------------------------------------
// DEFINES FOR PRODUCT PROGRAMMING STEPS:
// ----------------------------------------------------------------------------
#define PROD_PROG_INTRO_STEP 1
#define SELECT_PROD_STEP     2
#define MODIFY_YES_NO_STEP   3
// First step for All Access or PROD PROG menus.
#define PROD_NAME_STEP       4
#define ALL_ACCESS_FIRST_STEP PROD_NAME_STEP     // Accesses all product settings in one mode.
#define PROD_PROG_ONLY_FIRST_STEP PROD_NAME_STEP // McD 1st Level Prod Programming -- limited settings.
#define INTVL_TIME_STEP      5
#define INTVL_TMP_STEP       6
#define INTVL_LAST_STEP INTVL_TMP_STEP
#define THREE_LETTER_ID_STEP 7

#define PROD_PROG_ALARM_3_STEP 10

#define ASSIGN_BTN_STEP 13
#define QTY_INPUT_STEP  14

#if COOK_QUANTITY_ENABLED // Extra programming step if cook quantity cc flag enabled.
#define PROD_PROG_ONLY_LAST_STEP QTY_INPUT_STEP
#else
#define PROD_PROG_ONLY_LAST_STEP ASSIGN_BTN_STEP
#endif
// First step for PROD COMP menu.
#define PROD_COMP_ONLY_FIRST_STEP ((PROD_PROG_ONLY_LAST_STEP)+1)
#define PROD_COMP_ONLY_LAST_STEP ((PROD_COMP_ONLY_FIRST_STEP)+3)
#define ALL_ACCESS_LAST_STEP ((PROD_COMP_ONLY_FIRST_STEP)+3)

// ----------------------------------------------------------------------------------
// void step_back_with_intervals (uint8_t allAccessMode)
//
// Step backward through the All Access or Product Programming menus.
//
// Passed in parameter allAccessMode:
// 0 - not all access.  Only Product Programming steps.
// 1 - all access.  Both Product Programming and Comp Menus are accessable.
//
// NOTE:  Disable Interval support by NOT defining the COOK_INTERVALS_SUPPORTED flag.
// ----------------------------------------------------------------------------------
static void step_back_with_intervals (uint8_t allAccessMode)
{
    switch (prog_step)
    {
#ifdef COOK_INTERVALS_SUPPORTED
    // Cook ID step could go to Temp step if current interval has a Time.
    // Cook ID step could go to Time step if current interval time is zero.
    case THREE_LETTER_ID_STEP:
        // Step back to Cook Interval Temperature step.
        prog_step--; // Cook Interval Temp step.
        // If this interval has a time value of zero, step back to time (skip temp).
        if (prog_prod.intvl[prog_intvl_index].secs == 0)
        {
            prog_step--; // Cook Interval Time step.
        }
        break;

    case INTVL_TIME_STEP:
        // (Note: do_intvl_time_step() has already adjusted the value of
        // product.num_of_intvls if last interval deleted or new interval added.

        // If on first step of intvl[0], back up to programming step before intervals.
        if (prog_intvl_index == 0)
        {
            prog_step--;
        }
        // Else if on first step of interval[1]-[n], step back one interval to
        // the temperature setting of the previous interval.  i.e. time[n] -> temp[n-1].
        else
        {
            // Select previous interval.
            select_prog_intvl(prog_intvl_index - 1);
            // And choose the temperature setting of the previous interval.
            prog_step = INTVL_TMP_STEP;
        }
        break;
#endif

    case ALL_ACCESS_FIRST_STEP: // Same as PROD_PROG_ONLY_FIRST_STEP.
        if (allAccessMode)
        {
            prog_step = ALL_ACCESS_LAST_STEP;
        }
        else
        {
            prog_step = PROD_PROG_ONLY_LAST_STEP;
        }
        break;

    default:
        prog_step--;
        break;
    }
}

// ----------------------------------------------------------------------------
// void advance_forward_with_intervals (uint8_t allAccessMode)
//
// Function that handles advancing through Product Programming when cook
// intervals are allowed.
// The interval value (1,2,3,4, etc.) will persist through at least two program
// steps:
// As an example a product with two cook intervals:
// prog_step         interval
// INTVL_TIME_STEP-5    1
// INTVL_TMP_STEP-6     1
// INTVL_TIME_STEP-5    2 <-- dec. prog_step (6->5) for next interval.
// INTVL_TMP_STEP-6     2
// So, the prog_step goes forward and backward when advancing through intervals.
// Same is true when decrementing through the intervals but in reverse.
//
// Passed in parameter allAccessMode:
// 0 - not all access.  Only Product Programming steps.
// 1 - all access.  Both Product Programming and Comp Menus are accessable.
//
// NOTE:  Disable Interval support by NOT defining the COOK_INTERVALS_SUPPORTED flag.
// ----------------------------------------------------------------------------

static void advance_forward_with_intervals (uint8_t allAccessMode)
{
    switch (prog_step)
    {

#ifdef COOK_INTERVALS_SUPPORTED
    case (INTVL_TIME_STEP - 1):
        // Step forward to the first interval and initialize interval handling variables.
        select_prog_intvl(0);
        prog_step = INTVL_TIME_STEP;
        break;

    case INTVL_TIME_STEP:
        // (Note: do_intvl_time_step() has already adjusted the value of
        //  product.num_of_intvls if last interval deleted or new interval added.
        //
        //  If NO intvls exist now, step fwd clear around to the "Select product" step.
        //  ("Select product" step will clean up and save product record, if changed.)
        if (prog_prod.num_of_intvls == 0)
        {
            prog_step = SELECT_PROD_STEP;
        }
        //  Else if past the last interval, move on to first step past intervals.
        //  (Either user just passed-up the opportunity to add another
        //  interval, or user just deleted last, but not only, interval.)
        else if (prog_intvl_num > prog_prod.num_of_intvls)
        {
            // Step fwd to step immediately following interval parameters.
            prog_step = (INTVL_LAST_STEP+1);
        }
        //  Else current interval does exist.  Simply advance to the next item
        //  in this interval.  (Could have time = 0:00 if intermediate intvl).
        else
        {
            prog_step++;
        }
        break;

    // From a programming perspective what is hard to envision is that the interval value stays the same
    // for two prog steps.

    case INTVL_LAST_STEP:
        // On the LAST INTERVAL ITEM? (ie done with this interval)
        // If all allowed intervals are filled up, advance to step following intervals.
        if (prog_intvl_index >= PROD_REC_MAX_INTVL_INDEX)
        {
            //  Step fwd to parameters after interval parameters.
            prog_step = (INTVL_LAST_STEP+1);
        }
        // Else advance to next interval.  Advancing is a step backwards
        // for the prog_step (INTVL_TMP_STEP -> INTVL_TIME_STEP, 6->5).
        // (note: could be going to the "add?" interval step...)
        else
        {
            // Select the "next" interval.
            select_prog_intvl(prog_intvl_index + 1);
            prog_step = INTVL_TIME_STEP;
        }
        break;
#endif

    case PROD_PROG_ONLY_LAST_STEP:
        // If ALL ACCESS then just continue advancing through menu steps.
        if (allAccessMode)
        {
            prog_step++;
        }
        // Else in the PROD PROG ONLY menu.  Return to first step of menu.
        // This is also a good place to validate and save product settings.
        else
        {
            prog_step = PROD_PROG_ONLY_FIRST_STEP;
            //  Now is a good time to save changes
            if ( prog_prod_changed )
            {
                save_prog_prod();
            }
        }
        break;

    // The only way to get to this step is if in ALL ACCESS MODE, so no reason to check for it.
    case ALL_ACCESS_LAST_STEP:
        prog_step = ALL_ACCESS_FIRST_STEP;
        //  Now is a good time to save changes
        if ( prog_prod_changed )
        {
            save_prog_prod();
        }
        break;

    default:
        prog_step++;
        break;

    } // End of switch.
}

/*-----------------------------------------------------------------------------
*  d o _ p r o d _ p r o g _ u s e r _ i o
*
*  This routine provides Product Programming mode.
*-----------------------------------------------------------------------------*/
void do_prod_prog_user_io( void )
{
    uint8_t allAccessMode; // Do we have access to ALL parameters? or just a subset?

    //  I n i t ?
    if (prog_step == 0)
    {
        // >>> Can we select the most recently used product here?
        prog_prod_idx = 0;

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
        allAccessMode = TRUE; // Some software versions always get all access
    }
    else // Else hidden function -- only if you hold Checkmark in at power on.
    {
        allAccessMode = prog_advanced_features_active;
    }

    //  Now call the user-io routine for the current step...
    switch ( prog_step )
    {
    case PROD_PROG_INTRO_STEP: //  Introduction message
        do_prog_mode_intro( prod_prog_intro_msg );

        //  "X" button exits and returns to previous menu level
        if ( new_key == RIGHT_X_KEY )
        {
            prog_substep = THIS_STEP_DONE;
            prog_travel_code = EXIT_THIS_MODE;
            new_key = 0;  // consume key
        }
        break;

    case SELECT_PROD_STEP: //  Select product to program
        do_select_prog_prod_step();
        break;

    case MODIFY_YES_NO_STEP: //  Modify? Yes/No
        do_modify_yes_no_step();
        break;

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case PROD_NAME_STEP: //  Set product name
        do_prod_name_step();
        break;

    case INTVL_TIME_STEP:
#ifdef COOK_INTERVALS_SUPPORTED
        do_intvl_time_step();
#else
        do_cook_time_step();
#endif
        break;

    case INTVL_TMP_STEP:
#ifdef COOK_INTERVALS_SUPPORTED
        do_intvl_tmp_step();
#else
        do_cook_tmp_step();
#endif
        break;

    case THREE_LETTER_ID_STEP: //  Three-letter ID displayed while cooking
        do_prod_abbrev_step();
        break;

    case 8: //  Cook Alarm[i] time setting
        do_alarm_time_step( 0 );
        break;

    case 9: //  Cook Alarm[i] time setting
        do_alarm_time_step( 1 );
        break;

    case PROD_PROG_ALARM_3_STEP: // McD doesn't have a third alarm!  Don't allow this call!
        do_alarm_time_step( 2 );
        break;

    case 11: //  Quality/Hold timer setting
        do_qual_time_step();
        break;

    case 12:
        do_aif_disabled_step();
        break;

    case ASSIGN_BTN_STEP:
        do_assign_btn_step();
        break;

#if COOK_QUANTITY_ENABLED
    case QTY_INPUT_STEP:
        do_qty_input_reqd_step();
        break;
#endif

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

//  PROD COMP mode from 2nd level menu: We only loop around through these steps.
    case PROD_COMP_ONLY_FIRST_STEP:
        do_load_comp_step();
        break;

    case ((PROD_COMP_ONLY_FIRST_STEP)+1):
        //  If the Load Comp setting is OFF, the Load Comp Ref parameter is unavailable
        if ( prog_prod.load_comp == 0 )
        {
            do_load_comp_ref_unavail_step();
        }
        else
        {
            do_load_comp_ref_step();
        }
        break;

    case ((PROD_COMP_ONLY_FIRST_STEP)+2):
        do_load_anticip_secs_step();
        break;

    case ((PROD_COMP_ONLY_FIRST_STEP)+3):
        do_cooking_pc_factor_step();
        break;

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
            // Handle ALL ACCESS or PROD PROG MENU steps or PROD COMP MENU steps.

            // ALL ACCESS steps through ALL available product settings.
            // PROD_PROG ONLY is a subset of ALL ACCESS.
            if ( ( allAccessMode ) ||
                 ((prog_step >= PROD_PROG_ONLY_FIRST_STEP) &&
                  (prog_step <= PROD_PROG_ONLY_LAST_STEP)) )
            {
                step_back_with_intervals( allAccessMode );
            }
            // IN PROD COMP MENU AREA:
            // Rollover from first step to last step.
            else if ( prog_step == PROD_COMP_ONLY_FIRST_STEP )
            {
                prog_step = PROD_COMP_ONLY_LAST_STEP;
            }
            // Back up one place in PROD COMP menu.
            else
            {
                prog_step--;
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
            // Handle ALL ACCESS or PROD PROG MENU steps or PROD COMP MENU steps.

            // ALL ACCESS steps through ALL available product settings.
            // PROD_PROG ONLY is a subset of ALL ACCESS.
            if ( ( allAccessMode ) ||
                 ((prog_step >= PROD_PROG_ONLY_FIRST_STEP) &&
                  (prog_step <= PROD_PROG_ONLY_LAST_STEP)) )
            {
                advance_forward_with_intervals( allAccessMode );
            }
            // IN PROD COMP MENU AREA:
            // Rollover from first step to last step.
            else if ( prog_step == PROD_COMP_ONLY_LAST_STEP )
            {
                prog_step = PROD_COMP_ONLY_FIRST_STEP;
                //  Now is a good time to save changes
                if ( prog_prod_changed )
                {
                    save_prog_prod();
                }
            }
            // Inc one step in PROD COMP menu.
            else
            {
                prog_step++;
            }

            // SPECIAL CASES:
            // If we just landed on the Alarm #3 step of software that doesn't support it,
            // skip over it by advancing again to the next step.
            if ( (prog_step == PROD_PROG_ALARM_3_STEP) && (PROD_REC_NUM_ALARMS < 3) )
            {
                prog_step++;
            }
        }
    } // End of THIS_STEP_DONE.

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
        //  around in the buttonToProductIdx array, this might alter our dedicated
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
