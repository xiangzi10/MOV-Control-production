/* *********************************************************************** */
/*                                                                         */
/*                              P r o g . H                                */
/*                                                                         */
/*  This file supplies the Common PROGRAMMING variables and routines,      */
/*  may be used by any of the "programming" routines.                      */
/* *********************************************************************** */

// #define  FILE_Prog_H

#ifndef PROG_H
#define PROG_H


//  V A R I A B L E   D E C L A R A T I O N S 

//  McDonald's wants only simple program options on the 1st level menu,
//  and makes us access Load Comp, etc., through a completely different
//  mode on the 2nd level menu.  I am going to implement a special feature
//  that lets you have access to ALL settings in the same mode if you
//  hold either of the checkmark buttons in at power up (either hard pwr up
//  or vat power up).  The "advanced mode" status will be retained until
//  the next hard power down.  Also, it will be reset each time the date
//  rolls over to the next day, so that "advanced mode" isn't perpetual
//  in 24-hour stores.
extern uint8_t prog_advanced_features_active;


//  Any programming mode active?  If so, which one?
//  FALSE / 0 if no programming mode is active...
extern uint8_t  prog_mode_active;

#define  LEVEL_X_ACTIVATION             1    //  Push and hold TMP+INFO to activate level 1, 2, 3 menus

// ------  L E V E L   1  ------
#define  LEVEL_1_PROG_MENU              2

#define  PROD_PROG_MODE                 3
#define  AIF_CLK_PROG_MODE              4
#define  CLEAN_OUT_ACTIVATION_MODE      5
#define  SETUP_MODE                     6 

// ------  L E V E L   2  ------
#define  LEVEL_2_PROG_MENU              7

#define  PROD_COMP_PROG_MODE            8
#define  E_LOG_INFO_MODE                9
#define  PASSWORD_PROG_MODE             10
#define  ALERT_TONE_PROG_MODE           11


// ------  L E V E L   3  ------
#define  LEVEL_3_PROG_MENU              12

#define  TECH_RESETS_MODE               13
#define  SPECIAL_PROG_MODE              14
#define  CLOCK_SET_MODE                 15
#define  DATA_COM_PROG_MODE             16
#define  HEAT_CTRL_PROG_MODE            17
#define  TECH_MODE                      18
#define  STATS_MODE                     19
#define	FLASH_SOFTWARE_MODE				 20


// ------  I N F O   M E N U  ------
#define  INFO_MODE_MENU                 21

#define  FILTER_INFO_MODE               22

// >>> Insert new "Energy stats" mode here.

#define  USAGE_INFO_MODE                23
#define  LAST_LOAD_LEFT_INFO_MODE       24
#define  LAST_LOAD_RIGHT_INFO_MODE      25
#define  LAST_LOAD_OVERALL_INFO_MODE    26


// ------  O T H E R  ------
#define  TWO_BTN_INFO_MODE              27
#define  MFG_MODE                       28 

#define  PROG_MODE_MAX_VALUE  28    //  Max valid value for programming mode



/*  p r o g _ s t e p :   */
/*  Current step in programming mode.  */
extern uint8_t  prog_step;

#define  EXIT_PROG_MODE  99        /*  Special value to trigger exit from programming mode  */

/*  p r o g _ s u b s t e p :   */
/*  Current "substep" of the current step.  Substep 0 ==> initialize the new step.   */
/*  Step handler, or menu handling code, etc., can set the substep = THIS_STEP_DONE  */
/*  to signal the dispatcher at the bottom of the routine that the current step is   */
/*  complete.  Whatever code sets the substep = THIS_STEP_DONE should also assign a  */
/*  value to the "travel_code" to instruct the dispatcher where to go next.          */
extern uint8_t  prog_substep;

#define  THIS_STEP_DONE  99      /*  Step handler assigns 0xFF when current step is complete  */




/*  p r o g _ s t e p _ l e t t e r : 
*   This variable is used to support option parameters under the current "step" of a programming mode.
*   For example, in Special Program mode, we might have step SP-6 "Idle Mode Enabled? Yes/No", and
*   step SP-7 "Filter Tacking Enabled? Yes/No".  If "idle enabled" and "filter tracking enabled" are
*   both set to YES, then we will show the user program related parameters and allow changes:
*
*         SP-6    IDLE MODE ENABLED ?        YES
*         SP-6A   IDLE SETPT                 250�F
*         SP-6B   AUTO-IDLE MINUTES            5
*         SP-6C   USE P12 FOR IDLE?          YES
*         SP-7    FILTER TRACKING ENABLED    YES
*         SP-7A   SUGGEST FILTER AT...        90%
*         SP-7B   FILTER LOCKOUT AT...       120%
*         SP-8    ETC...
*
*   However, if IDLE MODE is DISABLED, then the related parameters won't even be displayed...
*
*         SP-6    IDLE MODE ENABLED ?         NO
*         SP-7    FILTER TRACKING ENABLED    YES
*         SP-7A   SUGGEST FILTER AT...        90%
*         SP-7B   FILTER LOCKOUT AT...       120%
*         SP-8    ETC...
* 
*   Note that ALL FOUR idle parameters will be included in prog_step = SP+6.  The main case statement in  
*   Special Program mode that handles the current step will need to have a case statement itself that
*   handles the parameters individually.  By having all belong to the same "prog_step" value, and then
*   distinguishing the individual parameters by the "prog_step_letter" variable, we make it easier to
*   handle the case statements, the "prog step id" routine, and the "next step" / "previous step" dispatcher
*   code, which will now check for special handling if prog-step = SP-6, etc.
*
*  NOTE: Each programming mode will need to reset the "prog_step_letter" to 0 to avoid having the "display_prog_step"
*  routine show a letter after the step number.  This reset or assignment will normally be part of the dispatcher code.
* 
*/

extern uint8_t  prog_step_letter;    /*  0 ==>  No letter, not a subordinate step.  */
                                        /*  1 ==>  "A"   ("SP-6A", etc.)  */
                                        /*  2 ==>  "B"   ("SP-6B", etc.)  */





//  p r o g _ m f g _ m o d e _ t y p e
//  If we are presently in Mfg Mode, this flag indicates whether we are in the "intro" (password entry, etc.)
//  "controller test" (testing bare controller circuit board in test fixture), or in "fryer test"
//  (testing assembled fryer in the test booth).
//
//  NOTE: This flag should only be consulted after already confirming "prog_mode_active == MFG_PROG_MODE".
//  This flag is undefined otherwise, so it could happen to have one of these values -- or any other.

extern uint8_t prog_mfg_mode_type;
#define MFG_INTRO             1
#define MFG_ELEC_ASSY_TEST    2         //  Testing bare CPU boards in a test fixture
#define MFG_FRYER_TEST        3         //  Testing a complete fryer
#define MFG_PANEL_TEST        4         //  Testing assembled controllers in a test fixture


/*  p r o g _ i d _ m s g _ s t e p ,   p r o g _ i d _ m s g _ t m r ,   p r o g _ i d _ s t e p _ n u m
*  The Special Program, Tech mode, and Mfg mode, etc., identify the current programming step by alternately 
*  displaying the step number ( "SP-1", "T-5", etc.) and displaying the scrolling legend message.  The step number
*  display makes it a lot easier to locate specific steps -- ie "press and release the NEXT button until you
*  get to Special Program step SP-7".
*
*  These variables, along with the "display_prog_step_id()" routine, are used to create the id display.
*  The "prog_id_msg_step" variable may be reset to 0 by the application routines in order to force a fresh start
*  of the step id (back to the "SP-X" display).
*  */

extern uint8_t  prog_id_msg_step;    /*  Current step of the identification sequence  */

extern uint8_t  prog_id_msg_tmr;     /*  16 Hz countdown, stops at 0  */

/* Step number in USER's terms -- ie the first parameter we program in Special Program mode might actually
*  be at prog_step == 3 (enter password on prog_step == 1, display introduction on prog_step == 2), but from
*  the user's viewpoint, this is step "SP-1", etc.  */

extern uint8_t  prog_id_num;         /*  Step number in USER'S terms -- ie first parameter = "1"...  */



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
*  circle back around to the LAST step of intvl #1.
*
*  This travel code is also be set by the "menu" system.  If the user presses [*] to call up the "options" menu, 
*  then chooses the "SELECT PRODUCT" option, the menu handling code will set prog_substep = THIS_STEP_DONE to finish
*  the current step, and set travel_code = GO_SELECT_PRODUCT (locally defined).  The dispatcher code will handle the rest.
*  */
extern uint8_t  prog_travel_code;

#define  STEP_FWD           1      //  Advance to the "next" step
#define  STEP_BACK          2      //  Backup to the "previous" step
#define  EXIT_THIS_MODE     3      //  Exit from this mode or menu

/* ..........................................................................................
   NOTE: additional travel codes may be defined within the specific routines
E x a m p l e
#define  GO_SELECT_PRODUCT  4      / *  Jump directly to the "select product" step  * /
#define  GO_COPY_PRODUCT    5      / *  Jump directly to the "copy product" step  * / 
........................................................................................... */





/*  p r o g _ t m r  */
extern  uint16_t prog_tmr;        /*  General use timer: 16Hz countdown, stops at 0.    */
                              /*  (WORD-size timer can run for up to 68 minutes...) */


/*  M i s c e l l a n e o u s   v a r i a b l e s  */
extern uint8_t  prog_hold_key;  /*  general use for press-and-hold buttons  */

extern uint8_t  prog_index;     /*  general use index variable  */

extern int16_t   prog_tmp1_f;    /*  utility variable for tmp calibrations, heat-ups, etc.   */

extern int16_t   prog_tmp2_f;    /*  utility variable for tmp calibrations, heat-ups, etc.   */

extern int16_t   prog_tmp3_f;    /*  utility variable for tmp calibrations, heat-ups, etc.   */


extern prod_type prog_prod;      // All programming si performed in a dedicated Programming Product Record.
extern uint8_t prog_prod_num;

/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */

// #define  PROG_BACK_KEY        X_KEY
// #define  PROG_NEXT_KEY        CHECKMARK_KEY

#define  PROG_BACK_LED        LEFT_ARROW_LED
#define  PROG_NEXT_LED        RIGHT_ARROW_LED

/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
*  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
*  the user might have more changes coming.  This avoids writing to eeprom for every single increment
*  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
*  we have saved an unnecessary write to our limited-write-cycles eeprom chip.  */
#define PROG_SYS_SAVE_DELAY_16THS  (3*16)




// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */










/* =====================  F U N C T I O N   P R O T O T Y P E S  ==================== */


// #pragma function=banked



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ c t r l _ p o s i t i o n _ i d
*
*  This routine is based on prog_sys_numeric_byte_var but modified for the control
*  id position.
*-----------------------------------------------------------------------------*/
void prog_sys_ctrl_position_id( void );       /*  ID message pointer  */

/*---------------------------------------------------------------------------------------------------------------------
*  c h e c k _ p r o g _ a u t o _ e x i t
*
*  This routine checks the key_inputs_idle_clk to see how long its been since we've seen a key being pressed. 
*  If we reach the "auto-exit" threshold, this routine will request an exit from the current programming mode
*  by setting "prog_step" = EXIT_PROG_MODE.  As the auto-exit condition nears, this routine will begin sounding
*  a series of warning beeps, to make the user aware that the auto-exit is close.
*----------------------------------------------------------------------------------------------------------------------*/

void check_prog_auto_exit( void );



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ n u m e r i c _ b y t e _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx byte var...
*-----------------------------------------------------------------------------*/

void prog_sys_numeric_byte_var( uint8_t *sys_var_ptr,               	/*  Pointer to the sys.xxx byte variable  */
                          const uint8_t sys_var_low_limit,          	/*  Lowest allowed value  */
                          const uint8_t sys_var_high_limit,         	/*  Highest allowed value  */
                          const uint8_t sys_var_default_value,      	/*  UP+DOWN simultaneously ==> reset to default  */
                          const char *sys_var_id_msg_ptr,         	/*  ID message pointer  */
                          const uint8_t disp_char_start_index,       /* main_disp.digit array index */
                          const uint8_t disp_width );           		/* max. characters to display */



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ n u m e r i c _ w o r d _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx word var...
*-----------------------------------------------------------------------------*/

void prog_sys_numeric_word_var( uint16_t *sys_var_ptr,   //  Pointer to the sys.xxx byte variable
						const uint16_t sys_var_low_limit,      //  Lowest allowed value
						const uint16_t sys_var_high_limit,     //  Highest allowed value
						const uint16_t sys_var_default_value,  //  UP+DOWN simultaneously ==> reset to default
						const char *sys_var_id_msg_ptr);			//  ID message pointer

/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ t i m e _ x x _ x x _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx time var...
*  The sys variable is either pure seconds or pure minutes.
*  The display and entry method is to show mm:ss or hh:mm.
*
*  NOTE: This is pure hh:mm or mm:ss variable.  It is NOT time-of-day!
*-----------------------------------------------------------------------------*/

void prog_sys_time_xx_xx_var( uint16_t *sys_var_ptr,               /*  Pointer to the sys.xxx word variable  */
                          const uint16_t sys_var_low_limit,          /*  Lowest allowed value  */
                          const uint16_t sys_var_high_limit,         /*  Highest allowed value  */
                          const uint16_t sys_var_default_value,      /*  UP+DOWN simultaneously ==> reset to default  */
                          const char *sys_var_id_msg_ptr );       /*  ID message pointer  */

/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ t m p _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx "percent" byte var...
*-----------------------------------------------------------------------------*/

void prog_sys_tmp_var( int16_t *sys_var_ptr,               /*  Pointer to the sys.xxx_tmp_f integer variable  */
                       int16_t sys_var_low_limit,          /*  Lowest allowed value, already in CELSIUS if necessary!  */
                       int16_t sys_var_high_limit,         /*  Highest allowed value, already in CELSIUS if necessary!  */
                       int16_t sys_var_default_value,      /*  UP+DOWN simultaneously ==> reset to default  */
                 const char *sys_var_id_msg_ptr );     /*  ID message pointer  */

/*  N O T E :  Low/High/Default values *must* be passed here already in CELSIUS if needed!  (see above)  */

/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ p c n t _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx "percent" byte var...
*-----------------------------------------------------------------------------*/

void prog_sys_pcnt_var( uint8_t *sys_var_ptr,                  /*  Pointer to the sys.xxx byte variable  */
                        const uint8_t sys_var_low_limit,       /*  Lowest allowed value  */
                        const uint8_t sys_var_high_limit,      /*  Highest allowed value  */
                        const uint8_t sys_var_default_value,   /*  UP+DOWN simultaneously ==> reset to default  */
                        const char *sys_var_id_msg_ptr );   /*  ID message pointer  */


/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ l i s t _ v a r
*
*  This routine lets the user set the indicated "multiple choice" sys.xxx setting.
*  The user is allowed to step through an appropriate list of options, which are
*  tailored to the specific sys variable being programmed.  The checksum for the 
*  sys settings is recalculated as needed.
*
*  The "list code" passed here as a parameter indicates how the byte setting 
*  should be indicated --  0 = "NO",  1 = "YES",   or 0 = "OFF", 1 = "ON", etc.
*  The available list options are pretty much targetted to the various 
*  system parameter variables -- ie normal no/yes or off/on settings, plus
*  list of available language codes, and list allowing selection of �F/�C.
*-----------------------------------------------------------------------------*/

//  List codes: is this a No/Yes type setting?  Off/On?  DegF/DegC?  Language?
#define LIST_NO_YES                   0   //  0 ==> NO,  1 ==> YES
#define LIST_F_C                      1   //  0 ==> �F,  1 ==> �C
#define LIST_LANGUAGES                2   //  Language Codes...
#define LIST_MELT_OPTIONS             3   //  Melt cycle options codes...
#define LIST_FILTER_MODES             4   //  Filter tracking modes: OFF, MIXED, GLOBAL
#define LIST_WORLD_ZONES              5   //  Zone/Locale: US, Europe, Other, etc.

void prog_sys_list_var( uint8_t  *sys_var_ptr,            /*  Pointer to the sys.xxx byte variable  */
                        const uint8_t  list_code,         /*  What type of parameter is this (see codes above)  */
                        const uint8_t  default_value,     /*  Value used for "UP + DOWN simultaneously" reset...  */
                        const uint8_t  max_value,         /*  Maximum programmable value...  */
                        const char  *sys_var_id_msg_ptr );   /*  Parameter ID message  */



//-----------------------------------------------------------------------------------------------------------
//  p r o g _ s y s _ m i s c _ o p t i o n 
//
//  This routine lets the user select a NO or YES setting for the indicated sys.misc_options bit.
//-----------------------------------------------------------------------------------------------------------

void prog_sys_misc_option_no_or_yes( 
                     const uint16_t  option_mask,          //  Bit mask or bit in sys.misc_options variable
                     const char  *sys_var_id_msg_ptr );     //  Parameter ID message

void prog_sys_misc_option_opt0_or_opt1(
                     const uint16_t  option_mask,          //  Bit mask or bit in sys.misc_options variable
                     const char  *opt0_text8_ptr,      //  Option text for bit = 0
                     const char  *opt1_text8_ptr,      //  Option text for bit = 1
                     const char  *sys_var_id_msg_ptr); //  Parameter ID message



//-----------------------------------------------------------------------------------------------------------
//  p r o g _ s y s _ f r y e r _ t y p e _ b i t _ o p t 0 _ o r _ o p t 1
//
//  Lets user program one of the bits in the sys.fryer_type variable.
//
//  The "opt0" option is for the bit = 0 selection, and the "opt1" option is for the bit = 1 selection.
//  The user, however, should probably be presented with selections labeled '1' and '2' rather than '0' and '1'.
//
//  Example:  "ft_SPLIT_VAT"  opt0 = "FULL"   opt1 = "SPLIT"
//-----------------------------------------------------------------------------------------------------------

void prog_sys_fryer_type_bit_opt0_or_opt1(
                     const uint8_t  option_mask,		 //  Bit mask or bit in sys.fryer_type variable
                     const char  *opt0_text8_ptr,      //  Option text for bit = 0
                     const char  *opt1_text8_ptr,      //  Option text for bit = 1
                     const char  *sys_var_id_msg_ptr); //  Parameter ID message



//---------------------------------------------------------------------------------------
//  p r o g _ d r a i n _ v a l v e _ o p t i o n s
//
//  This routine lets the use select the split vat drain valve configuration bits
//  (sys1.fryer_type LEFT_MANUAL_DRAIN_VALVE and RIGHT_MANUAL_DRAIN_VALVE bits).
//
//  For a full vat fryer, the user can choose from "NORMAL" and "MANUAL". For a full vat
//  fryer, this routine affects only the ft_RIGHT_MANUAL_DRAIN_VALVE bit -- the LEFT bit
//  is unchanged by this routine.
//
//  For a split vat fryer, the user can choose from "NORMAL", "L-MANUAL", "R-MANUAL",
//  and "L+R MANL".  Both the LEFT and the RIGHT bits are set according to the choice.
//  "NORMAL" means both the left and right vats are motorized.
//  "L-MANUAL" means ONLY the left vat is manual -- the right vat is normal (motorized).
//  "R-MANUAL" means ONLY the right vat is manual -- the left vat is normal (motorized).
//  "L+R MANL" means BOTH the left vat and the right vat are manual.
//---------------------------------------------------------------------------------------

void prog_drain_valve_options( void );


/*-----------------------------------------------------------------------------
*  p r o g _ f r y e r _ s e r i a l _ n u m
*
*-----------------------------------------------------------------------------*/
void prog_fryer_serial_num( void );


/*----------------------------------------------------------------------------------------------------------------
 *  d o _ s y s _ o r _ t o t a l _ i n i t _ s t e p
 *
 *  This rtn gives the user the option to perform a System init (Sp Prog mode) or Total init (Tech/Mfg).
 *---------------------------------------------------------------------------------------------------------------- */
uint8_t do_sys_or_total_init_step( const uint8_t init_type );     /*  'S' = System Init (retain stats information)  */
                                                            /*  'T' = Total Init (factory init -- reset stats)  */


// #pragma function=default

#endif // PROG_H

/*  end of file  */


