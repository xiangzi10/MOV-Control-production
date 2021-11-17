/* *********************************************************************** */
/*                                                                         */
/*                           D a t a E n t r . H                           */
/*                                                                         */
/*  This file supplies the general-use Data Entry outines.                 */
/* *********************************************************************** */

// #define  FILE_DataEntr_H

#ifndef DATAENTR_H
#define DATAENTR_H

//  This file supports keypad style data entry.
//
//  Numbers are entered via a numeric keypad, and completed with an "Enter" key of some
//  kind -- UP, DOWN, Checkmark, or "X", etc.  Once a number is entered, it is checked
//  against the low and high acceptance limits.  If the number is invalid or out of
//  range, a rejection message is displayed, and the entry returns to the original
//  value.  Otherwise, the number is accepted, and the caller updates the orig. variable.
//  
//  Text items are entered using "cell phone" style keypad entry, where repeated presses
//  of the same key cycle through a sequence of alpha characters assigned to that key.
//  There is no validity check for text items, so whatever is in the data entry text
//  variable when the "Enter" key is pressed will be accepted as the new value.


//   V A R I A B L E   D E C L A R A T I O N S 

extern uint8_t  data_entry_tmr_16hz;		// General use timer: 16Hz countdown, stops at 0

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

extern char *de_disp_ptr;         //  Caller must set this to point to first display character
                                                  
extern uint8_t  de_disp_width;       //  Caller must set to specify number of chars that can be
                                        //  displayed/edited in the defined display field.

// =========================  N U M E R I C   E N T R Y  ============================

//  o r i g _ d a t a _ v a l u e 
//  At the start of a numeric data entry operation, the caller must place the current
//  (original) numeric value into the "de_orig_data_value".  When the data entry
//  operation is complete, the new value (if any) is returned to the caller in the
//  "data_entry_value" variable.  The caller must copy that value back into the real
//  programming parameter variable.

extern uint16_t  de_orig_data_value;        //  Must be set by caller


//  A c c e p t a n c e   L i m i t s   (for "do_numeric_data_entry")
//  The following variables are the limits against which the entry value is compared,
//  in deciding whether to accept or reject the new value entered by the user.
//  The caller must specify these limits, although the value can change on the fly,
//  as when the user is entering in a calibration value on a live analog input.  The 
//  only values that really count are the values in the limit variables when the "Enter"
//  button (or equivalent) is pressed.

extern uint16_t  de_low_limit;
extern uint16_t  de_high_limit;


//  D e f a u l t   R e s e t   V a l u e
//  The LEFT_ARROW and RIGHT_ARROW buttons are normally used to move the blinking cursor
//  left and right within the data entry field.  However, if the LEFT_ARROW and 
//  RIGHT_ARROW buttons are pressed simultaneously, the numeric entry value will be
//  immediately reset to this specified "default" value.  NO VALIDATION IS PERFORMED FOR
//  THIS VALUE!  The caller must assure that a valid value is defined.

extern uint16_t  de_default_value;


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

// uint8_t  de_numeric_format; no need to extern, constant passed to data entry routines.

#define de_SIMPLE_NUMERIC 0        //  Simple number, with leading zeroes blanked
#define de_TIME_VALUE     1        //  Pure seconds shown as xx:xx (mm:ss)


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
extern char  de_data_entry_text[10];

// =======================  S T A T U S   &   R E T U R N S  ==========================

//  d a t a _ e n t r y _ s t e p 
//  Current step in data entry process.
extern uint8_t  de_data_entry_step;

#define  de_INIT              0         //  Start of data entry user-io for this parameter
#define  de_UNCHANGED         1         //  User has not yet changed anything
#define  de_ENTERING          2         //  New entry presently in progress
#define  de_ACCEPTING         3         //  Brief hang-time on accepted value
#define  de_REJECTING         4         //  New value was NOT accepted -- reject message
#define  de_EXIT              5         //  Move on to next value (consult de_exit_key)

//  d a t a _ e n t r y _ v a l u e 
//  This variable is used as a working value during data entry.  When the data entry
//  operation is complete, the new value (if any) is returned to the caller in the
//  "data_entry_value" variable.  The caller must copy that value back into the real
//  programming parameter variable.

extern uint16_t de_data_entry_value;      //  Working value used by data entry routine

//  d e _ g o t _ n e w _ v a l u e
//  This flag is used to indicate to the caller that a new value (the value currently in
//  the data_entry_value var) was accepted.  The caller can clear this flag when it has
//  copied the new value and updated the appropriate parameter variable.
extern uint8_t  de_got_new_value;  

//  e x i t _ k e y
//  What "Enter" key was used to terminate the entry step?  Could be up-arrow, 
//  down-arrow, checkmark key, etc.  Caller needs to know so that he can move backward
//  to previous parameter or forward to next parameter as appropriate.
extern uint8_t  de_exit_key;





// >>> ==================================================================================
//  These are only needed to support the old "INC / DEC" style of data entry

/*  d a t a _ e n t r y _ o p t i o n
 *  This flag indicates various options with the data entry operation.
 *  We might indicate that rollover (high to low, or low to high) is okay -- good for list items.  */
extern uint8_t  de_data_entry_option;

#define DEO_STD_NUMERIC  0    /*  Normal numeric, stops at low limit or high limit  */
#define DEO_ROLLOVER_OK  1    /*  rolls over from high limit to low limit, or low limit to high  */

/*  R e p e a t   I n c   D e c 
 *  This variable describes the nature of the auto-repeat functions of the increment and decrement buttons.
 *  If repeat_inc_dec = 0, then no auto-repeat on the UP or DOWN buttons is performed. If repeat_inc_dec = 1,
 *  then auto-repeats still step by 1's.  If repeat_inc_dec = 5, then auto-repeats jump to multiples of 5.
 *
 *  TEXT: Text data entry inc/dec is hardcoded for a fast auto-repeat, always stepping one character value at a time.  */

extern uint8_t  de_repeat_rate;         /*  Key auto-repeat rate  */

extern uint8_t  de_repeat_inc_dec;      /*  repeat inc/dec: 0, 1, or 5  */


// ======================================================================================




// #pragma function=banked


/* ***************************************************************************
*       
*       G E N E R A L   P A R A M E T E R   P R O G R A M M I N G
*
**************************************************************************** */


 

//---------------------------------------------------------------------------------------
//  d o _ t e x t _ d a t a _ e n t r y 
//
//  This routine lets the user edit alphanumeric text.
//
//  At the start of data entry, the caller must copy the original text value 
//  into the "de_data_entry_text" array.
//
//  Caller must set the "de_disp_ptr" to the appropriate display digit.
//  Caller must set the "de_disp_width" to number of characters in text.
//
//---------------------------------------------------------------------------------------
void do_text_data_entry( void );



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
void do_numeric_data_entry( uint8_t numeric_format );  
                                                    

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

void do_option_select_data_entry( void );




// >>> ==================================================================================

int16_t next_mult_of_5( int16_t orig_value );

int16_t next_mult_of_10( int16_t orig_value );

int16_t prev_mult_of_5( int16_t orig_value );

int16_t prev_mult_of_10( int16_t orig_value );

void do_inc_dec_numeric_data_entry( void );


// ======================================================================================


// #pragma function=default

#endif // DATAENTR_H

/*  end of file  */


