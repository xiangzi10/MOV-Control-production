/* *********************************************************************** */
/*                                                                         */
/*                           D a t a E n t r . C                           */
/*                                                                         */
/*  This file supplies the general-use Data Entry outines.                 */
/* *********************************************************************** */

#define  FILE_DataEntr_C


#include "MyDefs.h"
#include "SysParms.h"    /*  Language Code?  */
#include "KeyInp.h"      /*  Key Codes, + general-use "key" & "key_rpt" vars, etc  */
#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "Msgs.h"
#include "SpkrCtrl.h"
#include "Misc.h"        /*  Time, Tmp increment and decrement routines  */
#include "DataEntr.h"


// Variables:

//  d i s p _ p t r ,   d i s p _ w i d t h
//  These variables define where the data entry operation is to take place.
//  The caller must guarantee sufficient room for the indicated number of characters
//  starting at the indicated display digit.
//
//  For numeric items, the "disp_width" value defines the width of the entry
//  field.  The low_limit and high_limit variables actually describe the range of
//  acceptable values.
//
//  For text items, the "disp_width" value also describes the length of the text item
//  that is being programmed.

char *de_disp_ptr;         //  Caller must set this to point to first display character
                                                  
uint8_t  de_disp_width;       //  Caller must set to specify number of chars that can be
                                        //  displayed/edited in the defined display field.

// =========================  N U M E R I C   E N T R Y  ============================

//  o r i g _ d a t a _ v a l u e 
//  At the start of a numeric data entry operation, the caller must place the current
//  (original) numeric value into the "de_orig_data_value".  When the data entry
//  operation is complete, the new value (if any) is returned to the caller in the
//  "data_entry_value" variable.  The caller must copy that value back into the real
//  programming parameter variable.

uint16_t  de_orig_data_value;        //  Must be set by caller


//  A c c e p t a n c e   L i m i t s   (for "do_numeric_data_entry")
//  The following variables are the limits against which the entry value is compared,
//  in deciding whether to accept or reject the new value entered by the user.
//  The caller must specify these limits, although the value can change on the fly,
//  as when the user is entering in a calibration value on a live analog input.  The 
//  only values that really count are the values in the limit variables when the "Enter"
//  button (or equivalent) is pressed.

uint16_t  de_low_limit;
uint16_t  de_high_limit;


//  D e f a u l t   R e s e t   V a l u e
//  The LEFT_ARROW and RIGHT_ARROW buttons are normally used to move the blinking cursor
//  left and right within the data entry field.  However, if the LEFT_ARROW and 
//  RIGHT_ARROW buttons are pressed simultaneously, the numeric entry value will be
//  immediately reset to this specified "default" value.  NO VALIDATION IS PERFORMED FOR
//  THIS VALUE!  The caller must assure that a valid value is defined.

uint16_t  de_default_value;


//  d e _ n u m e r i c _ f o r m a t
//  NOTE: To make sure this parameter isn't forgotten, it is passed as a parameter
//  in the "do_numeric_data_entry()" routine!.  Setting it directly isn't necessary.
//
//  For numeric data entry, we need special handling for TIME values (xx:xx).
//  We store time values as pure seconds or pure minutes.  The mm:ss time value "02:15",
//  for example, is stored as 135 seconds (2x60 + 15).  The data entry routine has
//  special handling to display time values (to avoid zero-blanking as "  : 5"),
//  and has special handling for interpetting entered values as time values.
//
//  NOTE: "Time" data entry operations should always use 4 characters (disp_width=4).

uint8_t  de_numeric_format;
// Contants defined in h file.
//#define de_SIMPLE_NUMERIC 0        //  Simple number, with leading zeroes blanked
//#define de_TIME_VALUE     1        //  Pure seconds shown as xx:xx (mm:ss)



                                    

// =============================  T E X T   E N T R Y  ================================

//  d a t a _ e n t r y _ t e x t 
//  At the start of a text data entry operation, the caller must place the current
//  (original) text into the "data_entry_text" character array, and specify the total
//  number of characters via the "de_disp_width" (below).
//
//  When the data entry operation is complete, the new text (if any) is returned to
//  the caller in the "data_entry_text" array.  The caller must copy it back into the
//  actual programming parameter string.
//
//  NOTE: This text variable is a simple, "blank filled" character array.  It is NOT 
//  a string! (no terminating \0 byte.)  For example, if only the first five characters
//  of a 10 character field are used, then the remaining five characters should be set 
//  to blanks.  All 10 characters should always be "printable", ASCII characters.
//
//  NOTE: This text variable is also used for numeric entry.  Key entries are stored
//  in the text array -- in ASCII format -- until an "Enter" key is pressed, at which
//  time the data entry routine converts the text digits to a numeric value, and
//  compares it to the acceptance range of values.
char  de_data_entry_text[10];




// =======================  S T A T U S   &   R E T U R N S  ==========================

//  d a t a _ e n t r y _ s t e p 
//  Current step in data entry process.
uint8_t  de_data_entry_step;
// Moved to include file.
//#define  de_INIT              0         //  Start of data entry user-io for this parameter
//#define  de_UNCHANGED         1         //  User has not yet changed anything
//#define  de_ENTERING          2         //  New entry presently in progress
//#define  de_ACCEPTING         3         //  Brief hang-time on accepted value
//#define  de_REJECTING         4         //  New value was NOT accepted -- reject message
//#define  de_EXIT              5         //  Move on to next value (consult de_exit_key)

uint8_t  de_accept_reject_code;
#define  de_ACCEPTED          0
#define  de_REJECTED_TOO_LOW  1
#define  de_REJECTED_TOO_HIGH 2
// #define  de_REJECTED_INVALID  3



//  d a t a _ e n t r y _ v a l u e 
//  This variable is used as a working value during data entry.  When the data entry
//  operation is complete, the new value (if any) is returned to the caller in the
//  "data_entry_value" variable.  The caller must copy that value back into the real
//  programming parameter variable.

uint16_t de_data_entry_value;      //  Working value used by data entry routine

//  d e _ g o t _ n e w _ v a l u e
//  This flag is used to indicate to the caller that a new value (the value currently in
//  the data_entry_value var) was accepted.  The caller can clear this flag when it has
//  copied the new value and updated the appropriate parameter variable.
uint8_t  de_got_new_value;  

//  e x i t _ k e y
//  What "Enter" key was used to terminate the entry step?  Could be up-arrow, 
//  down-arrow, checkmark key, etc.  Caller needs to know so that he can move backward
//  to previous parameter or forward to next parameter as appropriate.
uint8_t  de_exit_key;





// >>> ==================================================================================
//  These are only needed to support the old "INC / DEC" style of data entry

/*  d a t a _ e n t r y _ o p t i o n
 *  This flag indicates various options with the data entry operation.
 *  We might indicate that rollover (high to low, or low to high) is okay -- good for list items.  */
uint8_t  de_data_entry_option;
// Moved to include file.
//#define DEO_STD_NUMERIC  0    /*  Normal numeric, stops at low limit or high limit  */
//#define DEO_ROLLOVER_OK  1    /*  rolls over from high limit to low limit, or low limit to high  */

/*  R e p e a t   I n c   D e c 
 *  This variable describes the nature of the auto-repeat functions of the increment and decrement buttons.
 *  If repeat_inc_dec = 0, then no auto-repeat on the UP or DOWN buttons is performed. If repeat_inc_dec = 1,
 *  then auto-repeats still step by 1's.  If repeat_inc_dec = 5, then auto-repeats jump to multiples of 5.
 *
 *  TEXT: Text data entry inc/dec is hardcoded for a fast auto-repeat, always stepping one character value at a time.  */

uint8_t  de_repeat_rate;         /*  Key auto-repeat rate  */

uint8_t  de_repeat_inc_dec;      /*  repeat inc/dec: 0, 1, or 5  */



//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)


// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)

extern const song_type  general_exit_song[];
extern const song_type  auto_exit_warning_song[];

extern const song_type  data_entry_accept_song[];
extern const song_type  bad_entry_song[];

// #pragma memory=default



//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)

extern const char lcoded_too_low_text8[MAX_LCODE+1][9];
extern const char lcoded_too_high_text8[MAX_LCODE+1][9];

// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================


                                   

/* -------------------  L O C A L   V A R I A B L E S  ----------------------- */

//  d a t a _ e n t r y _ t m r 
//  (can't be declared static because Tmr ISR needs to see it...) 
uint8_t  data_entry_tmr_16hz;		// General use timer: 16Hz countdown, stops at 0

static uint8_t  text_index;		//  Index into the data_entry_text[] char array 




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */


// #pragma function=banked

// #pragma codeseg( DataEntr_Code )


 #define ACCEPTING_16THS   8       //  Very brief hang time after new value accepted
 #define REJECTING_16THS  16       //  "TOO HIGH", "TOO LOW" message for 1 second
  
// ======================================================================================
// =========================== T E X T   D A T A   E N T R Y ============================
// ======================================================================================


//  NOTE: the "alpha char" array is indexed 1..10 for keys 1..10.
//  Once a binary 0 is located in the sequence, the sequence should be restarted.
//  For example, if the sequence for the key is listed as 'P', 'Q', 'R', '6', 0,
//  then the sequence should be P, Q, R, 6, P, Q, R, etc.

const char alpha_keypad_char[11][6] =
             { { '-', '-', '-', '-',  0,   0 },    //  0  (index slot 0 not used)
               { 'A', 'B', 'C', 'c', '1',  0 },    //  1
               { 'D', 'E', 'F', '2',  0,   0 },    //  2
               { 'G', 'H', 'I', '3',  0,   0 },    //  3
               { 'J', 'K', 'L', '4',  0,   0 },    //  4
               { 'M', 'N', 'O', '5',  0,   0 },    //  5
               { 'P', 'Q', 'R', '6',  0,   0 },    //  6
               { 'S', 'T', 'U', '7',  0,   0 },    //  7
               { 'V', 'W', 'X', '8',  0,   0 },    //  8
               { 'Y', 'Z', '-', '9',  0,   0 },    //  9
               { '*', ' ', '+', '0',  0,   0 } };  //  10  (key '0')

const char russian_alpha_keypad_char[11][6] =
             { { '-', '-', '-', '-',  0,   0 },    //  0  (index slot 0 not used)
               { 0xC0, 0xC1, 0xC2, 0xC3, '1',  0 },    //  1
               { 0xC4, 0xA8, 0xC5, 0xC6, '2',  0 },    //  2
               { 0xC7, 0xC8, 0xC9, 0xCA, '3',  0 },    //  3
               { 0xCB, 0xCC, 0xCD, 0xCE, '4',  0 },    //  4
               { 0xCF, 0xD0, 0xD1, 0xD2, '5',  0 },    //  5
               { 0xD3, 0xD4, 0xD5, 0xD6, '6',  0 },    //  6
               { 0xD7, 0xD8, 0xD9,  '7',   0,  0 },    //  7
               { 0xDA, 0xDB, 0xDC,  '8',   0,  0 },    //  8
               { 0xDD, 0xDE, 0xDF,  '9',   0,  0 },    //  9
               {  '-',  '*',  ' ',  '+', '0',  0 } };  //  10  (key '0')

static uint8_t prev_alpha_key;       //  Keycode for key 1, 2, 3, ... 0 for alpha entry
static uint8_t key_char_index;       //  For this key, what char index above


//---------------------------------------------------------------------------------------
//  d o _ t e x t _ d a t a _ e n t r y 
//
//  This routine lets the user edit alphanumeric text.
//
//  At the start of data entry, the caller must copy the original text value 
//  into the "data_entry_text" array.
//
//  Caller must set the "data_entry_disp_ptr" to the appropriate display digit.
//  Caller must set the "data_entry_disp_width" to number of characters of text.
//
//  For simplicity, this routine will not accomodate text entry longer than the available
//  display width.  
//---------------------------------------------------------------------------------------

void do_text_data_entry( void )
     {
     uint8_t  temp_byte;

     //  I n i t ?
     if ( de_data_entry_step == de_INIT )
          {
          reset_all_msg_disp();

          //  Reset the "got new value" flag 
          de_got_new_value = FALSE;

          //  Reset the cursor positions to start of text 
          text_index = 0;          //  position 0..X in data_entry_text[] array

          //  Alpha entry "cell phone style"
          prev_alpha_key = 0;
          
          //  Advance past the "init" step to normal entry step for text
          data_entry_tmr_16hz = 0;     //  Could have X second delay before lighting keypad leds
          de_data_entry_step = de_UNCHANGED;

          set_blink_tmr( 0 );
          }

     //  K e y   H a n d l e r
     //  See if user has pressed a data entry button yet...  Or some other button 

     if ( new_key == 0 )
          {
          //  No key pressed...
          }

     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
          {
          //  New key?  Or same as last time?
          if ( new_key != prev_alpha_key )
               {
               //  New char -- start at first alpha char for this key
               key_char_index = 0;

               if ( language_code == LCODE_RUSSIAN )
                    de_data_entry_text[text_index] = russian_alpha_keypad_char[new_key][key_char_index];
               else de_data_entry_text[text_index] = alpha_keypad_char[new_key][key_char_index];

               prev_alpha_key = new_key;
               }
          else {
               //  Same key as before -- get next char in the sequence for this key
               key_char_index++;

               if ( language_code == LCODE_RUSSIAN )
                    temp_byte = russian_alpha_keypad_char[new_key][key_char_index];
               else temp_byte = alpha_keypad_char[new_key][key_char_index];

               if ( temp_byte == 0 )
                    {
                    key_char_index = 0;
                    if ( language_code == LCODE_RUSSIAN )
                         temp_byte = russian_alpha_keypad_char[new_key][key_char_index];
                    else temp_byte = alpha_keypad_char[new_key][key_char_index];
                    }
               de_data_entry_text[text_index] = temp_byte;
               }
          //  Just changed the "current" value 
          de_got_new_value = TRUE;
          de_data_entry_step = de_ENTERING;
          //  Postpone cursor blink for a while
          data_entry_tmr_16hz = 24;
          new_key = 0;
          }

     else if ( new_key == RIGHT_ARROW_KEY )
          {
          //  Advance the cursor position to NEXT digit
          if ( text_index < (de_disp_width-1) )
               {
               //  Advance cursor, make sure blink is NOT postponed
               text_index++;
               data_entry_tmr_16hz = 0;
               }
          else do_bad_key_sound();
          //  If we were doing alpha entry, this resets the sequence
          prev_alpha_key = 0;
          new_key = 0;
          }               

     else if ( new_key == LEFT_ARROW_KEY )
          {
          //  Back up the cursor position to PREVIOUS digit
          if ( text_index > 0 )
               {
               //  Move cursor, make sure blink is NOT postponed
               text_index--;
               data_entry_tmr_16hz = 0;
               }
          else do_bad_key_sound();
          //  If we were doing alpha entry, this resets the sequence
          prev_alpha_key = 0;
          new_key = 0;
          }               

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY)
                          || (new_key == RIGHT_CHECKMARK_KEY) 
                          || (new_key == RIGHT_X_KEY) )
          {
          //  Just got an "Enter" button -- save it so caller knows
          //  whether to move forward or backward, exit, etc.
          de_exit_key = new_key;

          //  No rejection possible for text entry.
          //  If new value entered, do a real brief "hang time" display
          if ( de_data_entry_step == de_ENTERING )
               {
               start_song( data_entry_accept_song );
               //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.
               
               de_got_new_value = TRUE;
               de_data_entry_step = de_ACCEPTING;
               data_entry_tmr_16hz = ACCEPTING_16THS;
               }
          //  Else if value unchanged, immediate exit
          else {
               de_data_entry_step = de_EXIT;
               }

          new_key = 0;
          }               

     else {
          //  Any other key is left in new_key for handling by caller.
          //  But this key should still reset the cell-phone key sequence.
          //  (If we were doing cell-phone alpha entry...)
          prev_alpha_key = 0;
          }

     //  T i m e   t o   E x i t ?
     //  If we're doing the "accepting" hang time display, are we done?
     if ( (de_data_entry_step == de_ACCEPTING) && (data_entry_tmr_16hz == 0) )
          {
          de_data_entry_step = de_EXIT;      //  exit_key already saved
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  The caller should have already taken care of labels, decimal points,
          //  units, etc.  We only need to display the current parameter value...

          //  Display current value:  copy "field width" number of characters
          //  from the data entry text array into the indicated display area.
          memcpy( de_disp_ptr, &de_data_entry_text[0], de_disp_width );

          if ( (de_data_entry_step == de_UNCHANGED) && (data_entry_tmr_16hz > 0) )
               {
               // brief delay when we start out before we turn on keypad leds
               }
          else BIT_SET( number_btn_leds, ALPHA_KEYPAD_LEDS );

          if ( de_data_entry_step == de_ENTERING )
               BIT_SET( misc_leds, PROG_SUBMIT_LED );

          //  BLINK the current cursor position... and blink the LEFT/RIGHT arrows:
          //    when the arrows are blinking, they are used to move the cursor...
          if ( (de_data_entry_step == de_ACCEPTING)
                || ((de_data_entry_step == de_UNCHANGED) && (data_entry_tmr_16hz > 0))  )
               {
               //  Brief "Hang Time" when accepting value -- show it 
               //  exactly as we are accepting it.               
               }
          else if ( blink_tmr & BLINK_2HZ )
               {
               //  B l i n k   O n   P h a s e
               //  If we are in blink ON phase, leave non-blank char as is,
               //  or if char at cursor is a blank replace blank with '_'.
               if ( de_data_entry_text[text_index] == ' ' )
                    *(de_disp_ptr + text_index) = '_';
               //  Blink the "cursor move" LED's same as cursor
               //  (ie blink the back next arrows when used for cursor) 
               BIT_SET( misc_leds, (LEFT_ARROW_LED+RIGHT_ARROW_LED) );
               }
          else {
               //  B l i n k   O f f   P h a s e
               //  blank the cursor position, ...unless just recently pressed alpha key
               if ( data_entry_tmr_16hz == 0 )
                    *(de_disp_ptr+text_index) = ' ';
               }
               
          }

     }    //  end of do_text_data_entry()







/* ============================================================================ */
/* ================== N U M E R I C   D A T A   E N T R Y ===================== */
/* ============================================================================ */

const char numeric_keypad_char[11] =
             { ' ', '1', '2', '3', '4', '5', '6', '7', '8', '9', '0' };  //  (slot 0 not used)


//---------------------------------------------------------------------------------------
//  c o n v _ d a t a _ v a l u e _ t o _ t e x t 
//
//  This routine converts the value currently in "de_data_entry_value" to ASCII text
//  characters, with the result starting at "de_data_entry_text[0]", and a length
//  as indicated by "de_disp_width".
//---------------------------------------------------------------------------------------

static void conv_data_value_to_text( void )
     {
     //  CURRENTLY HANDLES ONLY POSITIVE NUMBERS!
     
     //  Convert number to text based on specified field width
     put_ptr = &de_data_entry_text[0];

     //  If we are working with a TIME value, we always use 4 digits
     if ( de_numeric_format == de_TIME_VALUE )
          {
          //  Convert pure seconds value to minutes and seconds display
          put_2dig( (de_data_entry_value / 60), ZBLANK_YES );
          put_2dig( (de_data_entry_value % 60), ZBLANK_NO );
          }

     else {
          //  Convert number to text based on specified field width
          switch ( de_disp_width )
               {
               case 1:
                    *put_ptr = '0' + de_data_entry_value;
                    break;               

               case 2:
                    put_2dig( de_data_entry_value, ZBLANK_YES );
                    break;               

               case 3:
                    put_3dig( de_data_entry_value, ZBLANK_YES );
                    break;               

               case 4:
                    put_4dig( de_data_entry_value, ZBLANK_YES );
                    break;               

               case 5:
                    put_5dig( de_data_entry_value, ZBLANK_YES );
                    break;               
               }
          }
     
     }



//---------------------------------------------------------------------------------------
//  c o n v _ t e x t _ t o _ d a t a _ v a l u e _ a n d _ c h e c k _ i t
//
//  This routine converts the ASCII characters currently in "de_data_entry_text" to 
//  a numeric value, starting with the character at "de_data_entry_text[0]", and a text
//  length as indicated by "de_disp_width".  
//
//  This routine is designed to work with calculator-style entry, where all digits are 
//  entered into the rightmost position, causing all previous digits to shift to the
//  left one position.  This type of entry would allow leading blanks, but no trailing
//  blanks.
//
//  However, all non-numeric characters -- including blanks -- are treated as if they
//  don't even exist.  For example, the text " 98 x7" would be converted to the number
//  987 (nine hundred eighty-seven).  The text "123   " would be converted to 123.
//  These types of situations shouldn't actually be possible, however.
//---------------------------------------------------------------------------------------

static void conv_text_to_data_value_and_check_it( void )
     {
     uint8_t  i;
     uint8_t  temp_byte;

     //  CURRENTLY HANDLES ONLY POSITIVE NUMBERS!

     de_data_entry_value = 0;

     //  Examine each digit position, from left to right.
     //  For each numeric digit found, multiply current sum by 10, then add new digit
     for ( i = 0; i <= (de_disp_width-1); i++ )
          {
          temp_byte = de_data_entry_text[i];
          if ( (temp_byte >= '0') && (temp_byte <= '9') )
               {
               //  Convert ASCII digit '0'..'9' to binary value 0..9
               de_data_entry_value = (10 * de_data_entry_value) + (temp_byte - '0');
               }
          }

     //  Special conversion for TIME values:
     //  If this is a time value, the hundreds digits should be minutes (or hours).
     //  For example, a value of 1234 would be 12 min 34 sec, or (12*60) + 34 seconds
     //  Note: this will also normalize time values: 12:90 ==> 810 seconds ==> 13:30.
     if ( de_numeric_format == de_TIME_VALUE )
          de_data_entry_value = 60*(de_data_entry_value / 100) + (de_data_entry_value % 100);
     
     //  (At this point, no "invalid" possibility for numeric values...)
     if ( de_data_entry_value > de_high_limit )
          de_accept_reject_code = de_REJECTED_TOO_HIGH;

     else if ( de_data_entry_value < de_low_limit )
          de_accept_reject_code = de_REJECTED_TOO_LOW;

     else de_accept_reject_code = de_ACCEPTED;

     }


//---------------------------------------------------------------------------------------
//  d o _ n u m e r i c _ d a t a _ e n t r y 
//
//  This routine lets the user edit numeric data.
//
//  At the start of data entry, the caller must copy the original numeric value 
//  into the "de_orig_data_value" variable (16-bit integer).
//
//  Caller must set the "de_disp_ptr" to the appropriate display digit.
//  Caller must set the "de_disp_width" to number of digits available for entry.
//
//  The "format" value can indicate "Time" format for special handling of pure seconds
//  or pure minutes values that are displayed as mm:ss or hh:mm values.  The "Simple"
//  format displays the value as a simple numeric variable with leading zeroes blanked.
//  NOTE: To assure this parameter isn't forgotten, this value is passed as a parameter
//  in the call to "do_numeric_data_entry()".  It is not necessary for the caller to
//  set the value of de_numeric_format directly.
//
//  A "new value" is not attempted until an "Enter" button is pressed.  At that point,
//  this routine analyzes the entry and determines whether or not it is valid and
//  within the acceptable range.  If invalid or out of range, a rejection message is
//  displayed, then the entry field is reset to the original value.
//
//  This routine implements a CALCULATOR STYLE numeric entry.
//  All new keys are entered into the right-most display position, and all other keys
//  are shifted left.  The Left-arrow and Right-arrow keys are NOT used for this mode.
//
//        EXAMPLE:       1234           <-- Original value
//        -------
//           press [9]      9           <-- entry field cleared on first key
//           press [8]     98
//           press [7]    987
//           press [/] (checkmark)   New value accepted as 987 (unless out of range)          
//
//---------------------------------------------------------------------------------------

void do_numeric_data_entry( uint8_t numeric_format )
                                                    
     {
     uint8_t data_entry_side = (de_disp_ptr < &main_disp.digit[NUM_MAIN_DIGITS / 2]) ?
   		  LEFT_SIDE : RIGHT_SIDE;

     //  Save flag indicating Time Variable or not
     de_numeric_format = numeric_format;

     //  I n i t ?
     if ( de_data_entry_step == de_INIT )
          {
          reset_all_msg_disp();

          //  Reset the "got new value" flag 
          de_got_new_value = FALSE;

          //  Initialize the data entry text to the original value
          de_data_entry_value = de_orig_data_value;

          //  Adjust max data value based on field width
          switch ( de_disp_width )
               {
               case 1:   
                    if ( de_data_entry_value > 9 )
                         de_data_entry_value = 9;
                    break;               

               case 2:   
                    if ( de_data_entry_value > 99 )
                         de_data_entry_value = 99;
                    break;               

               case 3:   
                    if ( de_data_entry_value > 999 )
                         de_data_entry_value = 999;
                    break;               

               case 4:   
                    if ( de_data_entry_value > 9999 )
                         de_data_entry_value = 9999;
                    break;               

               case 5:   //  Only have a 16-bit data value...  
                    // if ( de_data_entry_value > 99999 )
                    //      de_data_entry_value = 99999;
                    break;               
               }

          //  Make sure starting value is within range...
          if ( de_data_entry_value < de_low_limit )
               {
               de_data_entry_value = de_low_limit;
               }
          else if ( de_data_entry_value > de_high_limit )
               {
               de_data_entry_value = de_high_limit;
               }

          //  If any of these checks altered the value...
          if ( de_data_entry_value != de_orig_data_value )
               de_got_new_value = TRUE;


          //  Convert the data value to text digits for display
          //  (Automatically adjusts if programming a Time value)
          conv_data_value_to_text();

          //  Advance past the "init" step to normal entry step for text
          data_entry_tmr_16hz = 0;     //  Could have X second delay before lighting keypad leds
          de_data_entry_step = de_UNCHANGED;
          }

     //  K e y   H a n d l e r
     //  See if user has pressed a data entry button yet...  Or some other button 

     if ( new_key == 0 )
          {
          //  No key pressed...
          }

     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
          {
          //  If this is first entry character, clear out the entry field
          if ( de_data_entry_step != de_ENTERING )
               {
               de_data_entry_step = de_ENTERING;
               de_data_entry_text[0] = ' ';
               de_data_entry_text[1] = ' ';
               de_data_entry_text[2] = ' ';
               de_data_entry_text[3] = ' ';
               }
          //  Else already entering: shift all characters left one position (up to 5 characters)
          else {          
               if ( de_disp_width > 1 )
                    memmove( &de_data_entry_text[0], &de_data_entry_text[1], 5 );
               }
               
          //  Put newest character into the right-most position of entry field
          de_data_entry_text[de_disp_width-1] = numeric_keypad_char[new_key];

          new_key = 0;
          }

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY)
               // Only accept left check mark or X when displaying data entry on the left side
               || ( (new_key == LEFT_CHECKMARK_KEY) && (LEFT_SIDE == data_entry_side) )
               || ( (new_key == LEFT_X_KEY) && (LEFT_SIDE == data_entry_side) )
               // Only accept right check mark or X when displaying data entry on the right side
               || ( (new_key == RIGHT_CHECKMARK_KEY) && (RIGHT_SIDE == data_entry_side) )
               || ( (new_key == RIGHT_X_KEY) && (RIGHT_SIDE == data_entry_side) ) )
          {
          //  Just got an "Enter" button -- save it so caller knows
          //  whether to move forward or backward, exit, etc.
          de_exit_key = new_key;

          //  If value unchanged, immediate exit
          if ( de_data_entry_step == de_UNCHANGED )
               {
               de_data_entry_step = de_EXIT;
               }
          else {
               //  Convert to numeric, check validity, check against hi/lo limits
               //  (Automatically adjusts Time values as needed.)
               conv_text_to_data_value_and_check_it();
               
               //  Make sure we have a valid entry.  If not, reject it.
               if ( de_accept_reject_code == de_ACCEPTED )
                    {
                    //  If new value accepted, do a real brief "hang time" display
                    start_song( data_entry_accept_song );
                    //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.

                    //  Convert the data value to text digits for display
                    //  (Automatically adjusts if programming a Time value)
                    conv_data_value_to_text();

                    de_got_new_value = TRUE;
                    de_data_entry_step = de_ACCEPTING;
                    data_entry_tmr_16hz = ACCEPTING_16THS;
                    }
               else {
                    //  If value not accepted, display a reject message, then reset
                    do_bad_key_sound();
                    de_data_entry_step = de_REJECTING;
                    data_entry_tmr_16hz = REJECTING_16THS;     //  16 = 1 second
                    }
               }

          new_key = 0;
          }               

     //  Any other key is left in new_key for handling by caller.


     //  T i m e   t o   E x i t ?   R e j e c t   M s g   D o n e ?
     //  If we're doing the "accepting" hang time display, are we done?
     if ( (de_data_entry_step == de_ACCEPTING) && (data_entry_tmr_16hz == 0) )
          {
          de_data_entry_step = de_EXIT;      //  exit_key already saved
          }
     else if ( (de_data_entry_step == de_REJECTING) && (data_entry_tmr_16hz == 0) )
          {
          de_data_entry_step = de_INIT;      //  start all over again
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  The caller should have already taken care of labels, decimal points,
          //  units, etc.  We only need to display the current parameter value...
          if ( de_data_entry_step == de_REJECTING )
               {
               //  We take over the entire 8-character display...
               if ( de_disp_ptr <= &main_disp.digit[7] )
                    put_ptr = &main_disp.digit[0];
               else put_ptr = &main_disp.digit[8];

               if ( de_accept_reject_code == de_REJECTED_TOO_LOW )
                    put_text( lcoded_too_low_text8[language_code] );
               else if ( de_accept_reject_code == de_REJECTED_TOO_HIGH )
                    put_text( lcoded_too_high_text8[language_code] );
               else put_text( "INVALID" );   //  <-- this option should not be possible...
               //  (At end of reject message, we reset everthing to substate 0 -- below)
               }
          else {
               if ( (de_data_entry_step == de_UNCHANGED) && (data_entry_tmr_16hz > 0) )
                    {
                    // brief delay when we start out before we turn on keypad leds
                    }
               else BIT_SET( number_btn_leds, NUMERIC_KEYPAD_LEDS );

               if ( de_data_entry_step == de_ENTERING )
                    {
                    if (RIGHT_SIDE == data_entry_side)
                         {
                         BIT_SET( misc_leds, PROG_SUBMIT_LED );
                         }
                    else
                         {
                         BIT_SET( misc_leds, PROG_SUBMIT_LED_LEFT );
                         }
                    }

               if ( (de_data_entry_step != de_ENTERING) || (blink_tmr & BLINK_4HZ) )
                    {
                    //  Unchanged: Display original value, with no blinking.
                    //  Entry: While user entering a new number, we blink until accepted.
                    //  Accepting: Brief "Hang Time" after accepting new value.
                    memcpy( de_disp_ptr, &de_data_entry_text[0], de_disp_width );
                    }
               }
          }

     }    //  end of do_text_data_entry()



//---------------------------------------------------------------------------------------
//  d o _ o p t i o n _ s e l e c t _ d a t a _ e n t r y 
//
//  This routine lets the user select a value from a list of options.
//  The CALLER is responsible for all user io display of the selected option.
//
//  At the start of data entry, the caller must copy the original numeric value into
//  the "de_orig_data_value" variable.
//
//  "data_entry_disp_ptr" and "data_entry_disp_width" need not be set.
//
//  A "new value" is not attempted until an "Enter" button is pressed.  At that point,
//  this routine signals "de_got_new_value = TRUE".  There are no "reject" displays
//  for this routine, as user is stopped from leaving the range of valid values.
//
//---------------------------------------------------------------------------------------

void do_option_select_data_entry( void )
     {
     //  I n i t ?
     if ( de_data_entry_step == de_INIT )
          {
          reset_all_msg_disp();

          //  Reset the "got new value" flag 
          de_got_new_value = FALSE;

          //  Initialize the data entry value to the original value
          de_data_entry_value = de_orig_data_value;
          if ( de_data_entry_value < de_low_limit )
               {
               de_data_entry_value = de_low_limit;
               de_got_new_value = TRUE;
               }
          else if ( de_data_entry_value > de_high_limit )
               {
               de_data_entry_value = de_high_limit;
               de_got_new_value = TRUE;
               }

          //  Advance past the "init" step to normal entry step for text
          data_entry_tmr_16hz = 0;     //  Could have X second delay before blink Left/Right leds
          de_data_entry_step = de_UNCHANGED;

          set_blink_tmr( 0 );
          }

     //  K e y   H a n d l e r
     //  See if user has pressed a data entry button yet...  Or some other button 

     if ( new_key == 0 )
          {
          //  No key pressed...
          }

     else if ( new_key == RIGHT_ARROW_KEY )
          {
          de_data_entry_step = de_ENTERING;
          if ( de_data_entry_value < de_high_limit )
               de_data_entry_value++;
          else de_data_entry_value = de_low_limit;
          new_key = 0;
          }               

     else if ( new_key == LEFT_ARROW_KEY )
          {
          de_data_entry_step = de_ENTERING;
          if ( de_data_entry_value > de_low_limit )
               de_data_entry_value--;
          else de_data_entry_value = de_high_limit;
          new_key = 0;
          }               

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY)
                         || (new_key == RIGHT_CHECKMARK_KEY) 
                         || (new_key == RIGHT_X_KEY) )
          {
          //  Just got an "Enter" button -- save it so caller knows
          //  whether to move forward or backward, exit, etc.
          de_exit_key = new_key;

          //  If value unchanged, immediate exit
          if ( (de_data_entry_step == de_UNCHANGED)
                 || (de_data_entry_value == de_orig_data_value) )
               {
               de_data_entry_step = de_EXIT;
               }
          else {
               //  If new value accepted, do a real brief "hang time" display
               start_song( data_entry_accept_song );
               //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.

               de_got_new_value = TRUE;
               de_data_entry_step = de_ACCEPTING;
               data_entry_tmr_16hz = ACCEPTING_16THS;
               }

          new_key = 0;
          }               

     //  Any other key is left in new_key for handling by caller.

     //  T i m e   t o   E x i t ?   R e j e c t   M s g   D o n e ?
     //  If we're doing the "accepting" hang time display, are we done?
     if ( (de_data_entry_step == de_ACCEPTING) && (data_entry_tmr_16hz == 0) )
          {
          de_data_entry_step = de_EXIT;      //  exit_key already saved
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  The only thing this routine handles is lighting the Left/Right Arrow LED's!
          //  The CALLER must handle the display of the current option.
          if ( (de_data_entry_step == de_UNCHANGED) && (data_entry_tmr_16hz > 0) )
               {
               // brief delay when we start out before we turn on Left/Right leds
               }
          else if ( blink_tmr & BLINK_2HZ )
               BIT_SET( misc_leds, (LEFT_ARROW_LED+RIGHT_ARROW_LED) );

          if ( de_data_entry_step == de_ENTERING )
               BIT_SET( misc_leds, PROG_SUBMIT_LED );
          }

     }    //  end of do_text_data_entry()



// ======================================================================================
//
//              O L D - S T Y L E   I N C / D E C   R O U T I N E S 
//
//  These routines are here just temporarily to support a few date/time programming
//  routines and similar in tech and mfg modes
// ======================================================================================


/*-------------------------------------------------------------------------------------------------------------------
*  t r u n c _ t o _ 5 x
*
*  This function will return the highest even multiple of 5 that is less than or equal to the number passed here.
*  Basically, if the original number is an even number of 5, the same value is returned.
*  Otherwise, the function returns the next lower even multiple of 5.
*
*  For example, trunc_to_5x(0) = 0; trunc_to_5x(8) = 5; trunc_to_5x(30) = 30,  trunc_to_5x(33)=30,  etc.
*
*  To increment a number "N" to the NEXT HIGHER multiple of 5:
*      N = trunc_to_5x(N) + 5;
*
*  To decrement a number "N" (N must be > 0) to the NEXT LOWER multiple of 5:
*      N = trunc_to_5x(N-1);    <--- WATCH FOR N = 0!  CANNOT HANDLE INDEX = -1!
*
*--------------------------------------------------------------------------------------------------------------------*/
int16_t trunc_to_5x( int16_t N )
     {

     /*  Back up to equal or lower multiple of 5 by discarding whatever remainder we 
      *  have when we divide the original number by 5  */
     return( (N - (N % 5)) );

     }


/*------------------------------------------------------------------------------------------------------------------
 *  n e x t _ m u l t _ o f _ 5
 *
 *  This function will return the next higher multiple of 5 for the integer value passed here.
 *  
 *  For example:    next_mult_of_5(0) = 5;     next_mult_of_5(3) = 5;      next_mult_of_5(5) = 10;
 *                  next_mult_of_5(33) = 35;   next_mult_of_5(99) = 100;   next_mult_of_5(100) = 105;
 *------------------------------------------------------------------------------------------------------------------ */
int16_t next_mult_of_5( int16_t N )
     {
     if ( N >= 0 )
          {
          //  Positive numbers:
          //  Truncate to equal or lower multiple of 5 (could be same number we're on), then step ahead 5
          return( trunc_to_5x(N) + 5 );
          }
     else {
          //  For Negative numbers:
          //  convert to positive, head toward 0 to mult of 5, then convert neg again to return
          return( -( prev_mult_of_5(-N) ) );          
          }

     }


/*------------------------------------------------------------------------------------------------------------------
 *  p r e v _ m u l t _ o f _ 5
 *
 *  This function will return the next higher multiple of 5 for the integer value passed here.
 *
 *  For example:    next_mult_of_5(0) = 5;     next_mult_of_5(3) = 5;      next_mult_of_5(5) = 10;
 *                  next_mult_of_5(33) = 35;   next_mult_of_5(99) = 100;   next_mult_of_5(100) = 105;
 * ------------------------------------------------------------------------------------------------------------------ */
int16_t prev_mult_of_5( int16_t N )
     {
     if ( N > 0 )
          {
          //  Positive numbers:
          //  Step back 1, then truncate to equal or lower multiple of 5
          return( trunc_to_5x(N-1) );
          }
     else if ( N == 0 )
          {
          //  If exactly on 0, return -5 as "previous multiple of 5"
          return( -5 );
          }
     else {
          //  Negative numbers:
          //  convert to positive, head away from 0 to bigger mult of 5, then convert neg again to return
          return( -( next_mult_of_5(-N) ) );          
          }

     }



/*-------------------------------------------------------------------------------------------------------------------
*  t r u n c _ t o _ 1 0 x
*
*  This function will return the highest even multiple of 10 that is less than or equal to the number passed here.
*  Basically, if the original number is an even number of 10, the same value is returned.
*  Otherwise, the function returns the next lower even multiple of 10.
*
*  For example, trunc_to_10x(0) = 0; trunc_to_10x(18) = 10; trunc_to_10x(30) = 30,  trunc_to_10x(33)=30,  etc.
*
*  To increment a number "N" to the NEXT HIGHER multiple of 10:
*      N = trunc_to_10x(N) + 10;
*
*  To decrement a number "N" (N must be > 0) to the NEXT LOWER multiple of 10:
*      N = trunc_to_10x(N-1);    <--- WATCH FOR N = 0!  CANNOT HANDLE INDEX = -1!
*
*--------------------------------------------------------------------------------------------------------------------*/
int16_t trunc_to_10x( int16_t N )
     {

     //  Back up to equal or lower multiple of 10 by discarding whatever remainder we 
     //  have when we divide the original number by 10 
     return( (N - (N % 10)) );

     }


/*------------------------------------------------------------------------------------------------------------------
 *  n e x t _ m u l t _ o f _ 1 0
 *
 *  This function will return the next higher multiple of 10 for the integer value passed here.
 *  
 *------------------------------------------------------------------------------------------------------------------ */
int16_t next_mult_of_10( int16_t N )
     {
     if ( N >= 0 )
          {
          //  Positive numbers:
          //  Truncate to equal or lower multiple of 10 (could be same number we're on), then step ahead 10
          return( trunc_to_10x(N) + 10 );
          }
     else {
          //  For Negative numbers:
          //  convert to positive, head toward 0 to mult of 10, then convert neg again to return
          return( -( prev_mult_of_10(-N) ) );          
          }

     }


/*------------------------------------------------------------------------------------------------------------------
 *  p r e v _ m u l t _ o f _ 1 0
 *
 *  This function will return the next higher multiple of 10 for the unsigned integer value passed here.
 *
 * ------------------------------------------------------------------------------------------------------------------ */
int16_t prev_mult_of_10( int16_t N )
     {
     if ( N > 0 )
          {
          //  Positive numbers:
          //  Step back 1, then truncate to equal or lower multiple of 10
          return( trunc_to_10x(N-1) );
          }
     else if ( N == 0 )
          {
          //  If exactly on 0, return -10 as "previous multiple of 10"
          return( -10 );
          }
     else {
          //  Negative numbers:
          //  convert to positive, head away from 0 to bigger mult of 10, then convert neg again to return
          return( -( next_mult_of_10(-N) ) );          
          }

     }



/* ============================================================================ */
/* ================== N U M E R I C   D A T A   E N T R Y ===================== */
/* ============================================================================ */


/*-----------------------------------------------------------------------------
*  d o _ i n c _ d e c _ n u m e r i c _ d a t a _ e n t r y 
*
*  This routine lets the user edit numeric data.
*
*  At the start of data entry, the caller must copy the original numeric value 
*  into the "data_entry_value" variable (16-bit unsigned integer).
*
*  (The caller is responsible for setting other stuff too.)
*-----------------------------------------------------------------------------*/

/*  Substep definitions for this step  */

void do_inc_dec_numeric_data_entry( void )
     {
     /*  I n i t ?  */
     if ( de_data_entry_step == de_INIT )
          {
          reset_all_msg_disp();
          data_entry_tmr_16hz = 0;

          /*  Reset the "got new value" flag  */
          de_got_new_value = FALSE;
          
          /*  Advance past the "init" step to normal entry step  */
          de_data_entry_step = 1;
          }


     /* This routine supports increment/decrement programming ONLY! (no calculator-style entry)
      *  The displayed value may be incremented or decremented using UP and DOWN buttons.  */

     // ** NOTE: We have special handling in several places below to cover the case where "list"
     //  type programming is used (i.e. "wraparound" okay) and where only one value is allowed:
     //  low_limit is the same as high_limit.  In this case, we won't light the UP/DOWN led's if
     //  we are already on the only allowed value -- i.e. "can't change the existing value".
     //  This situation is most likely to occur when we are selecting an option for a variable,
     //  like a communications protocol, for example, where for lack of hardware or for whatever
     //  reason only a single option is presently available.
    
     
     /*  D i s p l a y s  */
     if ( need_disp_update )
          {
          /*  The caller should have already taken care of labels, decimal points,  */
          /*  units, etc. and displaying the current data_entry_value...            */

          /*  Light the normal data entry LED's, including UP and DOWN leds, and BACK, NEXT arrows  */
          BIT_SET( misc_leds, (LEFT_ARROW_LED+DOWN_ARROW_LED+UP_ARROW_LED+RIGHT_ARROW_LED) );
 
          if ( de_data_entry_option == DEO_ROLLOVER_OK )
               {
               //  ** Very specialized case: only one value selectable, and value already set there...
               if ( (de_low_limit == de_high_limit) 
                         && (de_data_entry_value == de_high_limit) )
                    BIT_CLEAR( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
               }
          else {
               //  If normal entry mode (stop at limits), turn off the UP LED if we can't go any higher,
               //  and turn off the DOWN LED if we can't go any lower.
               if ( de_data_entry_value >= de_high_limit )
                    BIT_CLEAR( misc_leds, UP_ARROW_LED );
               if ( de_data_entry_value <= de_low_limit )
                    BIT_CLEAR( misc_leds, DOWN_ARROW_LED );
               }
          }

     /*  K e y   H a n d l e r  */
     
     if ( new_key == 0 )
          {
          /*  No key pressed...  */
          }

     else if ( new_key == UP_ARROW_KEY )
          {
          /*  If UP and DOWN buttons BOTH PRESSED... reset to "default" value  */
          if ( key_is_pressed(DOWN_ARROW_KEY) )
               {
               de_data_entry_value = de_default_value;
               de_got_new_value = TRUE;
               }
          /*  Else user is attempting an INCREMENT: can we do it?  */
          else if ( de_data_entry_value < de_high_limit )
               {
               /*  Set up for auto-repeat on this key  */
               if ( de_repeat_inc_dec > 0 )
                    enable_key_repeat( UP_ARROW_KEY, INITIAL_KEY_REPEAT, de_repeat_rate );
               /*  Increment, and set the "changed" flag  */
               de_data_entry_value++;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }                    
          //  At or above high limit:  Is wrap-around to low value allowed?
          //  (**Note: special handling here to test for only one value allowed -- low_lmt = hi_lmt)
          else if ( (de_data_entry_option == DEO_ROLLOVER_OK) 
                              && (de_data_entry_value != de_low_limit) )
               {
               /*  Set up for auto-repeat on this key  */
               if ( de_repeat_inc_dec > 0 )
                         enable_key_repeat( UP_ARROW_KEY, INITIAL_KEY_REPEAT, de_repeat_rate );
               /*  Wrap around to the low limit...  */
               de_data_entry_value = de_low_limit;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          /*  Else cannot increment any higher  */
          else do_bad_key_sound();

          new_key = 0;
          }
          
     else if ( new_key == DOWN_ARROW_KEY )
          {
          /*  If UP and DOWN buttons BOTH PRESSED... reset to "default" value  */
          if ( key_is_pressed(UP_ARROW_KEY) )
               {
               de_data_entry_value = de_default_value;
               de_got_new_value = TRUE;
               }
          /*  Else user is attempting a DECREMENT: can we do it?  */
          else if ( de_data_entry_value > de_low_limit )
               {
               /*  Set up for auto-repeat on this key (can cancel below if necessary) */
               if ( de_repeat_inc_dec > 0 )
                    enable_key_repeat( DOWN_ARROW_KEY, INITIAL_KEY_REPEAT, de_repeat_rate );
               /*  Increment, and set the "changed" flag  */
               de_data_entry_value--;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }                    
          //  At or below low limit:  Is wrap-around to high value allowed?
          //  (**Note: special handling here to test for only one value allowed -- low_lmt = hi_lmt)
          else if ( (de_data_entry_option == DEO_ROLLOVER_OK) 
                              && (de_data_entry_value != de_high_limit) )
               {
               /*  Set up for auto-repeat on this key  */
               if ( de_repeat_inc_dec > 0 )
                    enable_key_repeat( DOWN_ARROW_KEY, INITIAL_KEY_REPEAT, de_repeat_rate );
               /*  Wrap around to the upper limit...  */
               de_data_entry_value = de_high_limit;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          /*  Else cannot decrement any lower  */
          else do_bad_key_sound();

          new_key = 0;
          }
     /*  Else some other key?  Might be "global" key (TEMP, OPTIONS, etc)  */
     /*  Pass key back to caller routine to see if it knows what to do...  */


     /*  A U T O - R E P E A T   K E Y S   */
     /*  See if we are auto-repeating the UP or DOWN programming buttons  */
     if ( rpt_key == 0 )
          {
          /* No repeat in progress, or not time to repeat yet */
          }
               
     else if ( rpt_key == UP_ARROW_KEY )
          {
          if ( de_data_entry_value < de_high_limit )
               {
               /*  Increment by 1 or by 5?  */
               if ( de_repeat_inc_dec == 5 )
                    de_data_entry_value = next_mult_of_5( de_data_entry_value );
               else if ( de_repeat_inc_dec == 10 )
                    de_data_entry_value = next_mult_of_10( de_data_entry_value );
               else de_data_entry_value++;
               /*  Don't let mult-of-5 or 10 jump go past top limit  */
               if ( de_data_entry_value > de_high_limit )
                    de_data_entry_value = de_high_limit;

               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          /*  At or above high limit:  Is wrap-around to low value allowed?  */
          else if ( de_data_entry_option == DEO_ROLLOVER_OK )
               {
               /*  Wrap around to the low limit...  */
               de_data_entry_value = de_low_limit;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          else {
               /*  If at upper limit, beep & disable further repeats  */
               do_bad_key_sound();
               disable_key_repeat();
               }
          rpt_key = 0;
          }

     else if ( rpt_key == DOWN_ARROW_KEY )
          {
          if ( de_data_entry_value > de_low_limit )
               {
               /*  Decrement by 1 or by 5?  */
               if ( de_repeat_inc_dec == 5 )
                    de_data_entry_value = prev_mult_of_5( de_data_entry_value );
               else if ( de_repeat_inc_dec == 10 )
                    de_data_entry_value = prev_mult_of_10( de_data_entry_value );
               else de_data_entry_value--;

               /*  Don't let mult-of-5, 10 jump go below low limit  */
               if ( de_data_entry_value < de_low_limit )
                    de_data_entry_value = de_low_limit;

               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          /*  At or below low limit:  Is wrap-around to high value allowed?  */
          else if ( de_data_entry_option == DEO_ROLLOVER_OK )
               {
               /*  Wrap around to the low limit...  */
               de_data_entry_value = de_high_limit;
               /*  Just changed the "current" value  */
               de_got_new_value = TRUE;
               }
          else {
               /*  If at lower limit, beep & disable further repeats  */
               do_bad_key_sound();
               disable_key_repeat();
               }
          rpt_key = 0;
          }

     }  





/*  end of file  */


