/* *********************************************************************** */
/*                                                                         */
/*                       p w _ P a s s w o r d s . C                       */
/*                                                                         */
/* *********************************************************************** */

#define  FILE_pw_Passwords_C


#include "MyDefs.h"
#include "SysParms.h"
//#include "Products.h"
#include "Prog.h"

#include "Analog.h"
#include "Defxxxxx.h"    /*  Default cook product, etc.  */

#include "Misc.h"        /*  Temp variables, etc.  */
#include "KeyInp.h"

#include "Display_public.h"
#include "Display.h"     /*  Display variables and routines  */

#include "Msgs.h"

#include "SpkrCtrl.h"

#include "Put.h"         /*  Routines to put data into display variables  */

#include "pw_Passwords.h"


// Variables:

uint8_t  pw_pwd_entry_step;
const char *pw_pwd_id_msg_ptr;
const char *pw_pwd_target_ptr;

//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)

extern const char pw_enter_code_msg[];
//extern const char pw_invalid_pwd_msg[];
extern const char pw_invalid_pwd_8_msg[];
extern const char pw_invalid_pwd_16_msg[];

extern const char pw_change_mgr_code_msg[];
extern const char pw_change_tech_code_msg[];
extern const char pw_change_usage_code_msg[];
extern const char pw_enter_new_code_msg[];
extern const char pw_repeat_new_code_msg[];
extern const char pw_checkmark_done_x_quit_msg[];
extern const char pw_accept_new_code_msg[];
extern const char pw_reject_new_code_msg[];
extern const char pw_cancel_new_code_msg[];



// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)

extern const song_type  auto_exit_warning_song[];
extern const song_type  short_beep_song[];

extern const song_type  good_entry_song[];
extern const song_type  bad_entry_song[];
extern const song_type  cancel_song[];

// #pragma memory=default

 
//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)


// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================
 


//  p w d _ e n t r y
//  This is the array that the user's keystrokes are received into.
//  Note: this is NOT a null-terminated string -- pwd_entry[0] holds the number
//  of keys entered, and pwd_entry[1]..[N] hold the N ASCII digits entered.
static uint8_t  pwd_entry[9];      


/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
 *  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
 *  the user might have more changes coming.  This avoids writing to eeprom for every single increment
 *  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
 *  we have saved an unnecessary write to our limited-write-cycles eeprom chip.  */
#define PROG_SYS_SAVE_DELAY_16THS  (3*16)




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma function=banked

// #pragma codeseg( pw_Passwords_Code )


/*-----------------------------------------------------------------------------------------------------------------
 *  p w _ b a d _ p w d _ d a t a ( p w d _ p t r )
 *
 *  This routine analyzes the password passed here (via pointer) and determines whether the password is valid
 *  or not.  A valid password consists of 1 to N key strokes, and each key should be a number from '1' to '9'.
 *  If the password is determined to be invalid, a TRUE is returned, and the sysparms initialize routine will
 *  probably initialize the password to the default value.
 *-----------------------------------------------------------------------------------------------------------------*/

#define MAX_PWD_KEYS (8)      // Also used by the password programming routine below

uint8_t pw_bad_pwd_data( char *pwd_ptr )
     {
     uint8_t i;

     //  Passwords are stored as an array of characters, where pwd[0] is the number of keys in the sequence,
     //  and pwd[1]..pwd[n] are the key strokes, stored as ASCII numbers '0' through '9'.
     //  Extra characters beyond the "n" keystrokes may be undefined and are not validated here.

     //  First of all, make sure the number of keystrokes is valid.
     if ( (*(pwd_ptr+0) == 0) || (*(pwd_ptr+0) > MAX_PWD_KEYS) )
          return( TRUE );
          
     for ( i=1; i<=*(pwd_ptr+0); i++ )
          {
          //  Key strokes are stored as ASCII numbers...
          if ( (*(pwd_ptr+i) < '0') || (*(pwd_ptr+i) > '9') )
               return( TRUE );
          }

     //  If we make it this far, everything looks good...
     return( FALSE );
     }


/*-----------------------------------------------------------------------------------------------------------------
 *  p w _ d o _ p w d _ e n t r y 
 *
 *  This routine handles all of the "password entry" steps.  The caller must have already assigned appropriate
 *  values to the pwd_mode_id_msg_ptr and the pw_pwd_target_ptr.  This routine will let the user enter code digits
 *  until the entered password has the same number of digits as the target password.  At that point, this routine
 *  will compare the entered value to the target value: if they match, this routine will signal "THIS_STEP_DONE"
 *  in prog_substep, and will specify a travel code of "PWD_ACCEPTED", indicating that access to the appropriate
 *  programming mode should now be granted.  If the passwords don't match, this routine will signal THIS_STEP_DONE
 *  and will specify a prog_travel_code of "PWD_REJECTED".
 *
 *-----------------------------------------------------------------------------------------------------------------*/

#define PWD_AUTO_EXIT_WARNING_SECS (16)

#define PWD_AUTO_EXIT_SECS (20)

//  Normal "PROD PROG", "SP PROG", etc = 2 seconds
#define INITIAL_ID_PROMPT_16THS  (2*16)
#define REPEAT_ID_PROMPT_16THS   (2*16)

//  Each time user enters another code digit, we'll wait 4 seconds before going back to the ENTER CODE prompt.
#define ENTRY_ID_PROMPT_16THS    (4*16)

#define ACCEPTING_HANG_TIME_16THS  4    //  Very brief hang time after good entry accepted

void pw_activate_pwd_entry( uint8_t first_key_entry )
     {
     //  NOTE: This routine will not work correctly with a one-digit password...
     reset_all_msg_disp();

     //  Start out on the ID prompt ("PROG", "SP PROG", etc.) 
     pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
     prog_tmr = INITIAL_ID_PROMPT_16THS;

     //  Increment the "number of keys entered so far" (in pw_pwd_entry[0])
     pwd_entry[0] = 1;
     //  Add the new entry number (converted to ASCII) to the array of keys entered so far.
     //  Count is in pw_pwd_entry[0]; First key is in pw_pwd_entry[1]; second key is in pw_pwd_entry[2]; etc.
     pwd_entry[1] = first_key_entry - NUMBER_1_KEY;
     }

/*  >>> Old version when password was allowed full display (16 character) access.
    >>> New version use 16 or 8 characters for programming passwords; so, one
    >>> side could be cooking when other is disposing (which could require pw).
void pw_do_pwd_entry( uint8_t max_pwd_digits )
     {
     //  N e e d   t o   I n i t ?
     if ( pw_pwd_entry_step == 0 ) 
          {
          reset_all_msg_disp();
          pwd_entry[0] = 0;   //  Zero-out the number of bytes entered

          //  Start out on the ID prompt ("PROG", "SP PROG", etc.) 
          pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
          prog_tmr = INITIAL_ID_PROMPT_16THS;
          }

     //  ** BACKDOOR **
     //  If right tmp probe unplugged, back door password always works.
     //  But if routine called for a 4-digit password, we need to allow option to enter up to 8 digits.
     if ( rtd[RIGHT_TMP].status >= AINP_FAILED )
          max_pwd_digits = 8;
     else if ( max_pwd_digits > MAX_PWD_KEYS )
          max_pwd_digits = MAX_PWD_KEYS;

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  step 1: Entering Pwd -- Display ID Prompt (ie "PROG") 
          //  step 2: Entering Pwd -- Display "ENTER CODE" prompt (until msg_is_done).
          //  step 3: "Pwd Accept" display -- brief (1/4 sec) hang time after good password entered.
          //  step 4: "Bad Code" display -- password entry rejected

          //  P a s w o r d   R e j e c t e d :
          if ( pw_pwd_entry_step == PWD_REJECTING )  
               {
               //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
               //  We only need to turn on whatever leds/dec pts we actively want on.
               disp_msg( pw_invalid_pwd_msg, &main_disp.digit[0], 16 );

               //  Turn the speaker on when the reject message sets "signal" == 1
               //  (ie speaker on/off is embedded with the message definition.)
               if ( (*msg_mgr_ptr).signal_code == 1 )  
                    {
                    disp_io_req_spkr_tone = CANCEL_TONE;
                    }
               }
          //  E l s e   S t i l l   E n t e r i n g ,   o r   A c c e p t e d / H a n g t i m e
          else {
               //  Turn on the led's over the number buttons
               number_btn_leds = keypad_number_leds;

               //  Substeps 1 (ID prompt): Show the ID ("PROG", "TECH", etc.)
               if ( pw_pwd_entry_step == PWD_ENTRY_ID_MSG )  
                    {
                    //  Display the "ID" message (typ "PROG", "SP PROG", etc.)
                    disp_msg( pw_pwd_id_msg_ptr, &main_disp.digit[0], 8 );
                    //  Time to switch over to scrolling "ENTER CODE" part of display?
                    if ( msg_is_done() )
                         pw_pwd_entry_step = PWD_ENTRY_CODE_MSG;
                    }
               //  Substep 2: Display the scrolling "ENTER CODE" message
               else if ( pw_pwd_entry_step == PWD_ENTRY_CODE_MSG )  
                    {
                    disp_msg( pw_enter_code_msg, &main_disp.digit[0], 8 );
                    //  Time to switch back over to "PROG" (id) part of display?
                    if ( msg_is_done() ) 
                         pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
                    }
               //  Substep 3 (accept/hangtime): Show the ID ("PROG", "TECH", etc.)
               else {
                    //  Display the "ID" message (typ "PROG", "SP PROG", etc.)
                    disp_msg( pw_pwd_id_msg_ptr, &main_disp.digit[0], 8 );
                    }

               //  E c h o   " m a s k e d "   p a s s w o r d   e n t r y :    " * * _ _ _ _"
               //  First, lay down the '_'s that mark the entry field
               memset( &main_disp.digit[8], '_', max_pwd_digits );
     
               //  Now go back and put a '*' for each key pressed so far.
               //  First byte of "entry" string holds number of digits entered.
               temp_byte = pwd_entry[0];
               if ( temp_byte > 0 )  
                    {
                    //  (Make sure number of digits doesn't exceed echo characters)
                    if ( temp_byte > max_pwd_digits ) temp_byte = max_pwd_digits;
                    //  Now display the *'s...
                    memset( &main_disp.digit[8], '*', temp_byte );
                    }
               }
          }

     //  K e y   H a n d l e r
     //  (We won't process any keys if we are just doing the brief "acceptance" hang time display...
     //   If the user just finished entering the password, he might already be stepping forward...)

     if ( pw_pwd_entry_step == PWD_REJECTING )  
          {
          //  REJECT MESSAGE: Discard all keys pressed during "Bad Code" display.
          new_key = 0;
          }

     else if ( pw_pwd_entry_step == PWD_ACCEPTING )  
          {
          //  On hang time, leave keys in the buffer -- we'll let user step ahead.
          //  Keys left in buffer will be processed normally as soon as 1/4 sec hang time complete.
          }
     
     else {          
          uint8_t  keypad_value;

          //  Else on pwd steps 1 or 2:  Still doing the password entry

          if ( new_key == 0 ) 
               {
               //  No key pressed...
               }

          else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )  
               {
               // Convert key to keypad entry value.  Invalid keys get set to 0xFF here.
               keypad_value = key_numeric_value[new_key];
          
               //  Each time user enters a code digit, we'll reset the display back to "PROG" (mode id) part
               pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
               prog_tmr = ENTRY_ID_PROMPT_16THS;
     
               //  Increment the "number of keys entered so far" (in pwd_entry[0])
               pwd_entry[0]++;
               //  Add the new entry number to the array of keys entered so far.
               //  Count is in pw_pwd_entry[0]; 
               //  First key is in pw_pwd_entry[1]; second key is in pw_pwd_entry[2]; etc.
               pwd_entry[ pwd_entry[0] ] = keypad_value;

               //  Is the entry complete?  If so, check good or bad...
               //  If user enters invalid code, let him keep entering keys until he hits max number of keys
               //  allowed.  Otherwise, if he gets reject message after 3 keys have been entered, then he knows
               //  the password is a 3-digit code.
               if ( (pwd_entry[0] == (*pw_pwd_target_ptr)) && 
                         ( memcmp(&pwd_entry,pw_pwd_target_ptr,(*pw_pwd_target_ptr)+1) == 0 )  )    
                    {
                    //  MATCH!  Good password entered!  Move on to brief "accepted" substep.
                    start_song( good_entry_song );
                    pw_pwd_entry_step = PWD_ACCEPTING;
                    prog_tmr = ACCEPTING_HANG_TIME_16THS;
                    }
               //  ** B A C K D O O R **  
               //  If RIGHT PROBE INPUT UNPLUGGED, hardcoded backdoor password always works
               else if ( (rtd[RIGHT_TMP].status >= AINP_FAILED) 
                         && (pwd_entry[0] == backdoor_password8[0])
                         && ( memcmp(&pwd_entry,&backdoor_password8,(backdoor_password8[0]+1)) == 0 ) )  
                    {
                    //  MATCH!  Good password entered!  Move on to brief "accepted" substep.
                    start_song( good_entry_song );
                    pw_pwd_entry_step = PWD_ACCEPTING;
                    prog_tmr = ACCEPTING_HANG_TIME_16THS;
                    }
               //  Else not a match -- has user filled up maximum number of key strokes yet?
               else if ( pwd_entry[0] >= (max_pwd_digits) )  
                    {
                    //  INVALID!  Bad password entered!  Move on to "bad code" pwd reject step. 
                    pw_pwd_entry_step = PWD_REJECTING;
                    reset_all_msg_disp();
                    }

               new_key = 0;
               }
               
          //  If we have entered one or more keys for the password and user presses 
          //  the "X" button, we simply reset the password to the empty state again.
          //  User must press "X" a second time to exit this password entry mode.
          else if ( (new_key == RIGHT_X_KEY) && (pwd_entry[0] > 0) ) 
               {
               pwd_entry[0] = 0;
               new_key = 0;
               }

          //  Else all other keys are passed back to the caller for handling

          }  //  end of key handler


     //  D o n e ?   Ready to return an ACCEPT or a REJECT?

     //  REJECTING is the "BAD CODE" display after a password has been rejected...
     if ( (pw_pwd_entry_step == PWD_REJECTING) && (msg_is_done()) )
          {
          pw_pwd_entry_step = PWD_REJECTED;
          }
     //  ACCEPTING is the brief "hang time" display after a good password has been entered...
     else if ( (pw_pwd_entry_step == PWD_ACCEPTING) && (prog_tmr == 0) )
          {
          pw_pwd_entry_step = PWD_ACCEPTED;          
          }
     //  E l s e   A u t o - e x i t ?  ( n o   k e y   a c t i v i t y ) 
     else if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_WARNING_SECS )  
          {
          if ( SongIsPlaying == FALSE )
               start_song( auto_exit_warning_song );

          if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_SECS ) 
               {
               //  TIMEOUT!  User has waited too long between keys.
               //  Request exit from ProgMenu mode -- ProgMenu main block will handle exit sound, etc.
               pw_pwd_entry_step = PWD_TIMEOUT;
               }
          }

     }
*/

//  Key handler is identical for the 8-digit and 16-digit routines.
static void do_pwd_entry_key_handler( char reset_entry_key, uint8_t password_size )    //  Which "X" button resets the entry field?
     {
     if ( pw_pwd_entry_step == PWD_REJECTING )  
          {
          //  REJECT MESSAGE: Discard all keys pressed during "Bad Code" display.
          new_key = 0;
          }

     else if ( pw_pwd_entry_step == PWD_ACCEPTING )  
          {
          //  On hang time, leave keys in the buffer -- we'll let user step ahead.
          //  Keys left in buffer will be processed normally as soon as 1/4 sec hang time complete.
          }
     
     else {          
          uint8_t  keypad_value;

          //  Else on pwd steps 1 or 2:  Still doing the password entry

          // Convert key to keypad entry value.  No key, invalid keys get set to 0xFF here.
          keypad_value = key_numeric_value[new_key];
          
          if ( new_key == 0 ) 
               {
               //  No key pressed...
               }

          else if ( new_key == reset_entry_key )
               {
               //  Right-side "X" key can be used to clear out the entry field
               if ( pwd_entry[0] > 0 )
                    {
                    pwd_entry[0] = 0;   //  Zero-out the number of bytes entered
                    new_key = 0;
                    }
               //  Else if entry already cleared, pass key back to caller.
               //  If caller support it, key can be used to exit from pwd entry.
               }

          else if ( keypad_value <= 9 )  
               {
               //  Each time user enters a code digit, we'll reset the display back to "PROG" (mode id) part
               pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
               prog_tmr = ENTRY_ID_PROMPT_16THS;
     
               //  Increment the "number of keys entered so far" (in pwd_entry[0])
               pwd_entry[0]++;
               //  Add the new entry number to the array of keys entered so far.
               //  Count is in pw_pwd_entry[0]; 
               //  First key is in pw_pwd_entry[1]; second key is in pw_pwd_entry[2]; etc.
               pwd_entry[ pwd_entry[0] ] = keypad_value;

               //  Is the entry complete?  If so, check good or bad...
               //  If user enters invalid code, let him keep entering keys until he hits max number of keys
               //  allowed.  Otherwise, if he gets reject message after 3 keys have been entered, then he knows
               //  the password is a 3-digit code.
               if ( (pwd_entry[0] == (*pw_pwd_target_ptr)) && 
                         ( memcmp(&pwd_entry,pw_pwd_target_ptr,(*pw_pwd_target_ptr)+1) == 0 )  )    
                    {
                    //  MATCH!  Good password entered!  Move on to brief "accepted" substep.
                    start_song( good_entry_song );
                    pw_pwd_entry_step = PWD_ACCEPTING;
                    prog_tmr = ACCEPTING_HANG_TIME_16THS;
                    }

               //  If target password is the USAGE password, we'll also accept the MGR (level 1) password
               else if ( (pw_pwd_target_ptr == &(sys3.usage_password4[0])) 
                        && (pwd_entry[0] == sys3.level1_password4[0]) // entry size is same as mgr pw size. 
                        && ( memcmp(&pwd_entry,&(sys3.level1_password4),((sys3.level1_password4[0])+1)) == 0 )  )    
                    {
                    //  MATCH!  Good password entered!  Move on to brief "accepted" substep.
                    start_song( good_entry_song );
                    pw_pwd_entry_step = PWD_ACCEPTING;
                    prog_tmr = ACCEPTING_HANG_TIME_16THS;
                    }

               //  ** B A C K D O O R **  
               //  If RIGHT PROBE INPUT UNPLUGGED, hardcoded backdoor password always works
               else if ( (rtd[RIGHT_TMP].status >= AINP_FAILED) 
                         && (pwd_entry[0] == backdoor_password8[0])
                         && ( memcmp(&pwd_entry,&backdoor_password8,(backdoor_password8[0]+1)) == 0 ) )  
                    {
                    //  MATCH!  Good password entered!  Move on to brief "accepted" substep.
                    start_song( good_entry_song );
                    pw_pwd_entry_step = PWD_ACCEPTING;
                    prog_tmr = ACCEPTING_HANG_TIME_16THS;
                    }
               //  Else not a match -- has user filled up maximum number of key strokes yet?
               // >>> old version else if ( pwd_entry[0] >= (sizeof(pwd_entry)-1) )  
               else if ( pwd_entry[0] >= password_size )  
                    {
                    //  INVALID!  Bad password entered!  Move on to "bad code" pwd reject step. 
                    pw_pwd_entry_step = PWD_REJECTING;
                    reset_msg_disp( &main_disp.digit[0] );
                    }

               new_key = 0;
               }

          //  Else some other key?  Might be "global" key (FWD, BACK, etc)
          //  Pass key back to prog main block to see if it knows what to do...
          
          }  //  end of key handler

     }

//---------------------------------------------------------------------------------------
//  p w _ d o _ p w d _ e n t r y 1 6
//
//  Password entry routine that uses all 16 digits of the display
//---------------------------------------------------------------------------------------
void pw_do_pwd_entry16( uint8_t password_size )          //  Using all 16 digits for password entry
{
     uint8_t temp_byte;

     //  N e e d   t o   I n i t ?
     if ( pw_pwd_entry_step == 0 ) 
          {
          reset_msg_disp( &main_disp.digit[0]);
          pwd_entry[0] = 0;   //  Zero-out the number of bytes entered

          //  Start out on the ID prompt ("PROG", "SP PROG", etc.) 
          pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
          prog_tmr = INITIAL_ID_PROMPT_16THS;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  step 1: Entering Pwd -- Display ID Prompt (ie "PROG") for fixed duration.
          //  step 2: Entering Pwd -- Display "ENTER CODE" prompt (until msg_is_done).
          //  step 3: "Pwd Accept" display -- brief (1/4 sec) hang time after good password entered.
          //  step 4: "Bad Code" display -- password entry rejected

          //  P a s w o r d   R e j e c t e d :
          if ( pw_pwd_entry_step == PWD_REJECTING )  
               {
               //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
               //  We only need to turn on whatever leds/dec pts we actively want on.
               disp_msg( pw_invalid_pwd_16_msg, &main_disp.digit[0], 16 );

               //  Turn the speaker on when the reject message sets "signal" == 1
               //  (ie speaker on/off is embedded with the message definition.)
               if ( (*msg_mgr_ptr).signal_code == 1 )  
                    {
                    disp_io_req_spkr_tone = CANCEL_TONE;
                    }
               }
          //  E l s e   S t i l l   E n t e r i n g ,   o r   A c c e p t e d / H a n g t i m e
          else {
               //  Turn on the led's over the number buttons
               number_btn_leds = keypad_number_leds;

               //  Substep 2: Display the scrolling "ENTER CODE" message
               if ( pw_pwd_entry_step == PWD_ENTRY_CODE_MSG )  
                    {
                    disp_msg( pw_enter_code_msg, &main_disp.digit[0], 8 );
                    //  Time to switch back over to "PROG" (id) part of display?
                    if ( msg_is_done() ) 
                         {
                         pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
                         prog_tmr = REPEAT_ID_PROMPT_16THS;
                         //  (Msg disp automatically resets when we change msgs.)
                         }
                    }
               //  Substeps 1 (ID prompt) or 3 (accept/hangtime): Show the ID ("PROG", "TECH", etc.)
               else {
                    //  Display the "ID" message (typ "PROG", "SP PROG", etc.)
                    disp_msg( pw_pwd_id_msg_ptr, &main_disp.digit[0], 8 );
                    //  If still on entry step (ie not on "accepting" hang time step)...
                    if ( pw_pwd_entry_step == PWD_ENTRY_ID_MSG )  
                         {
                         //  Time to switch over to scrolling "ENTER CODE" part of display?
                         if ( prog_tmr == 0 )
                              pw_pwd_entry_step = PWD_ENTRY_CODE_MSG;
                         //  Note: substep #2 is self-timed by message content. 
                         //  Also, msg disp automatically resets when we change msgs.
                         }
                    }

               //  E c h o   " m a s k e d "   p a s s w o r d   e n t r y :    " * * _ _ _ _"
               //  First, lay down the '_'s that mark the entry field
               memset( &main_disp.digit[8], '_', 8 );
     
               //  Now go back and put a '*' for each key pressed so far.
               //  First byte of "entry" string holds number of digits entered.
               temp_byte = pwd_entry[0];

               //  Now display the *'s...
               //  (Make sure number of digits doesn't exceed echo characters)
               if ( temp_byte > 8 ) temp_byte = 8;
               memset( &main_disp.digit[8], '*', temp_byte );
               }
          }

     //  K e y   H a n d l e r
     //  (We won't process any keys if we are just doing the brief "acceptance" hang time display...
     //   If the user just finished entering the password, he might already be stepping forward...)

     do_pwd_entry_key_handler( RIGHT_X_KEY, password_size );     //  Right-side "X" key can reset the entry field

     //  D o n e ?   Ready to return an ACCEPT or a REJECT?

     //  REJECTING is the "BAD CODE" display after a password has been rejected...
     if ( (pw_pwd_entry_step == PWD_REJECTING) && (msg_is_done()) )
          {
          pw_pwd_entry_step = PWD_REJECTED;
          }
     //  ACCEPTING is the brief "hang time" display after a good password has been entered...
     else if ( (pw_pwd_entry_step == PWD_ACCEPTING) && (prog_tmr == 0) )
          {
          pw_pwd_entry_step = PWD_ACCEPTED;          
          }
     //  E l s e   A u t o - e x i t ?  ( n o   k e y   a c t i v i t y ) 
     else if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_WARNING_SECS )  
          {
          if ( SongIsPlaying == FALSE )
               start_song( auto_exit_warning_song );

          if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_SECS ) 
               {
               //  TIMEOUT!  User has waited too long between keys.
               //  Request exit from ProgMenu mode -- ProgMenu main block will handle exit sound, etc.
               pw_pwd_entry_step = PWD_TIMEOUT;
               }
          }
}


//---------------------------------------------------------------------------------------
//  p w _ d o _ p w d _ e n t r y 8
//
//  Password entry routine that uses only one half of the display or the other
//---------------------------------------------------------------------------------------

#define PWD8_ID_PROMPT_16THS   (1*16)

void pw_do_pwd_entry8( char *disp8_ptr, uint8_t password_size )          //  Using only 8 digits for password entry
     {
     uint8_t temp_byte;

	  //  N e e d   t o   I n i t ?
     if ( pw_pwd_entry_step == 0 ) 
          {
          reset_msg_disp( disp8_ptr );
          pwd_entry[0] = 0;   //  Zero-out the number of bytes entered

          //  Start out on the ID prompt ("PROG", "SP PROG", etc.) 
          pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
          //  For 8-digit version, DON'T have long initial prompt
          prog_tmr = PWD8_ID_PROMPT_16THS;      
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  step 1: Entering Pwd -- Display ID Prompt (ie "PROG") for fixed duration.
          //  step 2: Entering Pwd -- Display "ENTER CODE" prompt (until msg_is_done).
          //  step 3: "Pwd Accept" display -- brief (1/4 sec) hang time after good password entered.
          //  step 4: "Bad Code" display -- password entry rejected

          //  P a s w o r d   R e j e c t e d :
          if ( pw_pwd_entry_step == PWD_REJECTING )  
               {
               //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
               //  We only need to turn on whatever leds/dec pts we actively want on.
               disp_msg( pw_invalid_pwd_8_msg, disp8_ptr, 8 );

               //  Turn the speaker on when the reject message sets "signal" == 1
               //  (ie speaker on/off is embedded with the message definition.)
               if ( (*msg_mgr_ptr).signal_code == 1 )  
                    {
                    disp_io_req_spkr_tone = CANCEL_TONE;
                    }
               }
          //  E l s e   S t i l l   E n t e r i n g ,   o r   A c c e p t e d / H a n g t i m e
          else {
               //  Turn on the led's over the number buttons
               number_btn_leds = keypad_number_leds;

               //  Everything must fit into one 8-digit display
               //  Initially we show the prompts.  Once user starts entering we show the *****.
               //  But if no new keys for 10 seconds, repeat the prompts...
               if ( (pwd_entry[0] > 0) && (key_inputs_idle_secs < 10) )
                    {
                    //  Echo "masked" password entry " * *_ _ _ _"
                    //  First, lay down the '_'s that mark the entry field
                    memset( disp8_ptr, '_', 8 );
     
                    //  Now go back and put a '*' for each key pressed so far.
                    //  First byte of "entry" string holds number of digits entered.
                    temp_byte = pwd_entry[0];
                    if ( temp_byte > 8 ) temp_byte = 8;
                    memset( disp8_ptr, '*', temp_byte );
                    }

               //  Substep 2: Display the scrolling "ENTER CODE" message
               else if ( pw_pwd_entry_step == PWD_ENTRY_CODE_MSG )  
                    {
                    disp_msg( pw_enter_code_msg, disp8_ptr, 8 );
                    //  Time to switch back over to "PROG" (id) part of display?
                    if ( msg_is_done() ) 
                         {
                         pw_pwd_entry_step = PWD_ENTRY_ID_MSG;
                         prog_tmr = PWD8_ID_PROMPT_16THS;
                         //  (Msg disp automatically resets when we change msgs.)
                         }
                    }

               //  Substeps 1 (ID prompt) or 3 (accept/hangtime): Show the ID ("PROG", "TECH", etc.)
               else {
                    //  Display the "ID" message (typ "PROG", "SP PROG", etc.)
                    disp_msg( pw_pwd_id_msg_ptr, disp8_ptr, 8 );
                    //  If still on entry step (ie not on "accepting" hang time step)...
                    if ( pw_pwd_entry_step == PWD_ENTRY_ID_MSG )  
                         {
                         //  Time to switch over to scrolling "ENTER CODE" part of display?
                         if ( prog_tmr == 0 )
                              pw_pwd_entry_step = PWD_ENTRY_CODE_MSG;
                         //  Note: substep #2 is self-timed by message content. 
                         //  Also, msg disp automatically resets when we change msgs.
                         }
                    }
               }
          }

     //  K e y   H a n d l e r
     //  (We won't process any keys if we are just doing the brief "acceptance" hang time display...
     //   If the user just finished entering the password, he might already be stepping forward...)

     if ( disp8_ptr == &main_disp.digit[0] )
          temp_byte = LEFT_TMR2_KEY;          //  Which 'X' button to reset the entry field?
     else temp_byte = RIGHT_TMR2_KEY;

     do_pwd_entry_key_handler( temp_byte, password_size );   

     //  D o n e ?   Ready to return an ACCEPT or a REJECT?

     //  REJECTING is the "BAD CODE" display after a password has been rejected...
     if ( (pw_pwd_entry_step == PWD_REJECTING) && (msg_is_done()) )
          {
          pw_pwd_entry_step = PWD_REJECTED;
          }
     //  ACCEPTING is the brief "hang time" display after a good password has been entered...
     else if ( (pw_pwd_entry_step == PWD_ACCEPTING) && (prog_tmr == 0) )
          {
          pw_pwd_entry_step = PWD_ACCEPTED;          
          }
     //  E l s e   A u t o - e x i t ?  ( n o   k e y   a c t i v i t y ) 
     else if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_WARNING_SECS )  
          {
          if ( SongIsPlaying == FALSE )
               start_song( auto_exit_warning_song );

          if ( key_inputs_idle_secs >= PWD_AUTO_EXIT_SECS ) 
               {
               //  TIMEOUT!  User has waited too long between keys.
               //  Request exit from ProgMenu mode -- ProgMenu main block will handle exit sound, etc.
               pw_pwd_entry_step = PWD_TIMEOUT;
               }
          }

     }


//-----------------------------------------------------------------------------------------------------------
//  p w _ p r o g _ s y s _ p a s s w o r d _ v a r
//
//  This routine lets the user program a new value for the sys.xxx_password pointed to by the parameter.
//  The user will need to enter the new password twice (match) in order to update the value in 
//  sys.user_password.  This routine will update the password and calculate a new checkvalue.
//-----------------------------------------------------------------------------------------------------------

#define PROG_PWD_ENTRY_AUTO_EXIT_SECS (30)

static uint8_t prog_pwd_entry1[MAX_PWD_KEYS+1];
static uint8_t prog_pwd_entry2[MAX_PWD_KEYS+1];

void pw_prog_sys_password_var( uint8_t pwd_type )    // 'M' for sys.mgr_password,  'T' for sys.tech_password
     {                                            //             'U' for sys.usage_password
     uint8_t max_pwd_digits;
     uint8_t temp_byte;

     /*  N e e d   t o   I n i t ?  */
     if ( prog_substep == 0 )
          {
          /*  Reset the id msg stuff  */
          prog_id_msg_step = 0;
          prog_pwd_entry1[0] = 0;   //  Zero-out the number of bytes entered for both entries
          prog_pwd_entry2[0] = 0;   

          /*  Start out on the ID prompt ("PROG", "SP PROG", etc.)  */
          prog_substep = 1;
          }

     //  McDonald's passwords are 4 digits max.  Henny Penny passwords up to 8.
     if ( pwd_type == 'T' )
          max_pwd_digits = 8;
     else max_pwd_digits = 4;
     
     
     //  P a s s w o r d   P r o g r a m m i n g   S t e p s
     //  1: Initial Prompt "Change Code?"  /  "1 = YES"
     //  2: Enter code 1st time
     //  3: Enter code 2nd time
     //  4: Match/Accept Code
     //  5: Mismatch/Reject Code
     //  6: "Cancelled" message

     //  --------------------------------------------------------------------------------
     //  I n i t i a l   " C h a n g e   C o d e ? "   P r o m p t
     if ( prog_substep == 1 )  
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  NOTE: Caller is responsible for lighting navigation leds (left/right, or up/down)

               //  Blink the LED over the number 1 button 
               if ( blink_tmr & BLINK_2HZ )
                    number_btn_leds = N1_BTN_LED;

               //  Display the "CHANGE CODE?" / "1 = YES" message 
               if ( pwd_type == 'T' )
                    {
                    disp_prog_step_id( pw_change_tech_code_msg, 8 );
                    put_ptr = &main_disp.digit[8];
                    put_text( "CODE" );
                    }
               else if ( pwd_type == 'U' )
                    {
                    disp_prog_step_id( pw_change_usage_code_msg, 8 );
                    put_ptr = &main_disp.digit[8];
                    put_text( "USAGE" );
                    }
               else {
                    disp_prog_step_id( pw_change_mgr_code_msg, 8 );
                    put_ptr = &main_disp.digit[8];
                    put_text( "MGR" );
                    }
               }
     
          //  Now see what new key (if any) was pressed. 
          if ( new_key == 0 )  
               {
               //  No key pressed...
               }
          //  #1 button = "YES"
          else if ( new_key == NUMBER_1_KEY ) 
               {
               //  YES -- User wants to change the password!
               prog_substep = 2;
               new_key = 0;
               }
          //  Else pass key back to prog main block below (step fwd, step back, etc.)
          }

     //  --------------------------------------------------------------------------------
     //  E n t e r   N e w   C o d e   1 s t   a n d   2 n d   T i m e
     else if ( (prog_substep == 2) || (prog_substep == 3) )  
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  INFO and PROG buttons are used for Cancel and Done
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, (MENU_SELECT_LED+MENU_EXIT_LED) );
               //  Turn on the led's over the number buttons
               number_btn_leds = keypad_number_leds;
               //  Display the "Enter new code..." message (or "Repeat new code" for 2nd time)
               //  Once user begins entering new code, we simply toggle "/=DONE" / "X=QUIT".
               if ( prog_substep == 2 )
                    {
                    if ( prog_pwd_entry1[0] == 0 )
                         disp_msg( pw_enter_new_code_msg, &main_disp.digit[0], 8 );
                    else disp_msg( pw_checkmark_done_x_quit_msg, &main_disp.digit[0], 8 );
                    }
               else {
                    if ( prog_pwd_entry2[0] == 0 )
                         disp_msg( pw_repeat_new_code_msg, &main_disp.digit[0], 8 );
                    else disp_msg( pw_checkmark_done_x_quit_msg, &main_disp.digit[0], 8 );
                    }

               //  Masked echo of the password entry
               //  First, lay down the '_'s that mark the entry field 
               memset( &main_disp.digit[8], '_', max_pwd_digits );
               if ( prog_substep == 2 )
                    temp_byte = prog_pwd_entry1[0];
               else temp_byte = prog_pwd_entry2[0];
               //  Now go back and put a '*' for each key pressed so far.
               if ( temp_byte > 0 )  
                    {
                    //  (Make sure number of digits doesn't exceed echo characters)
                    if ( temp_byte > max_pwd_digits ) temp_byte = max_pwd_digits;
                    //  Now display the *'s... 
                    memset( &main_disp.digit[8], '*', temp_byte );
                    }
               }
     
          //  Now see what new key (if any) was pressed. 
          if ( new_key == 0 )  
               {
               //  No key pressed...  Time to auto-exit?
               if ( key_inputs_idle_secs >= PROG_PWD_ENTRY_AUTO_EXIT_SECS )  
                    {
                    //  AUTO-CANCEL -- user took too long to enter codes
                    prog_substep = 6;
                    start_song( cancel_song );
                    }
               }
          //  X button to Cancel...
          else if ( new_key == RIGHT_X_KEY ) 
               {
               //  CANCEL -- User wants to escape, not change the password
               prog_substep = 6;
               start_song( cancel_song );
               new_key = 0;
               }
          //  Checkmark button to Advance to next step...
          else if ( new_key == RIGHT_CHECKMARK_KEY ) 
               {
               //  Entering new code for the first time?
               if ( prog_substep == 2 )  
                    {
                    if ( prog_pwd_entry1[0] < 1 )
                         do_bad_key_sound();      //  Have to have X characters in password!
                    else {
                         //  Okay -- advance to next step: Repeat entry.
                         prog_substep = 3;
                         }
                    }
               //  Else entering new code for the second time...
               else {
                    if ( prog_pwd_entry2[0] < 1 )
                         do_bad_key_sound();      //  Have to have X characters in password!
                    else {
                         //  Okay -- second entry is complete!  Does it match the first entry?
                         if ( memcmp(&prog_pwd_entry1, &prog_pwd_entry2, prog_pwd_entry1[0]+1) == 0 )  
                              {
                              //  MATCHED!  Accept the new code (copy into sys.xxx_password)
                              if ( pwd_type == 'T' )
                                   memcpy( sys3.level3_password8, &prog_pwd_entry1, prog_pwd_entry1[0]+1 );
                              else if ( pwd_type == 'U' )
                                   memcpy( sys3.usage_password4, &prog_pwd_entry1, prog_pwd_entry1[0]+1 );
                              else memcpy( sys3.get_mgr_password4, &prog_pwd_entry1, prog_pwd_entry1[0]+1 );
                              finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );  // new checkvalue; ee save; etc
                              //  Advance to the "Accepted" step
                              prog_substep = 4;
                              start_song( good_entry_song );
                              }
                         else {
                              //  MISMATCH!  Reject the new code
                              prog_substep = 5;
                              start_song( bad_entry_song );
                              }
                         }
                    }
               new_key = 0;
               }
          //  Buttons 1..N to enter new password
          else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
               {
               //  Once user begins entering the code, we simply toggle "P=DONE", "I=QUIT".
               //  We reset to the "P=DONE" part (start of message) each time a new key is pressed.
               reset_all_msg_disp();
               if ( prog_substep == 2 )  
                    {
                    // First time entering
                    if ( prog_pwd_entry1[0] < max_pwd_digits )  
                         {
                         //  Increment the "number of keys entered so far" (in pw_pwd_entry[0]) 
                         prog_pwd_entry1[0]++;
                         //  Add the new entry number to the array of keys entered so far.
                         //  Count is in pw_pwd_entry[0]; 
                         //  1st key is in pw_pwd_entry[1]; 2nd key is in pw_pwd_entry[2]; etc.
                         prog_pwd_entry1[ prog_pwd_entry1[0] ] = key_numeric_value[new_key];
                         }
                    else do_bad_key_sound();
                    }
               else {
                    // Second time entering
                    if ( prog_pwd_entry2[0] < max_pwd_digits )  
                         {
                         //  Increment the "number of keys entered so far" (in pw_pwd_entry[0]) 
                         prog_pwd_entry2[0]++;
                         //  Add the new entry number to the array of keys entered so far.
                         prog_pwd_entry2[ prog_pwd_entry2[0] ] = key_numeric_value[new_key];
                         }
                    else do_bad_key_sound();
                    }
               new_key = 0;
               }
          //  Else pass key back to prog main block below (step fwd, step back, etc.)

          }

     //  --------------------------------------------------------------------------------
     //  A c c e p t   o r   R e j e c t   N e w   C o d e ,   O r   C a n c e l l e d
     else if ( (prog_substep >= 4) && (prog_substep <= 6) )  
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  Display the "CHANGE CODE?" / "1 = YES" message 
               if ( prog_substep == 4 )
                    disp_msg( pw_accept_new_code_msg, &main_disp.digit[0], 16 );
               else if ( prog_substep == 5 )
                    disp_msg( pw_reject_new_code_msg, &main_disp.digit[0], 16 );
               else disp_msg( pw_cancel_new_code_msg, &main_disp.digit[0], 16 );
               //  After message is done, reset to "Change Code?" again
               if ( msg_is_done() )
                    prog_substep = 0;
               }
     
          //  Discard any keys pressed at this time...
          new_key = 0;
          }

     //  --------------------------------------------------------------------------------
     else prog_substep = 0;   //  Invalid???


     }




