/* ***********************************************************************************
 *
 *                                P r o g M e n u . h
 *
 * *********************************************************************************** */

#ifndef PROGMENU_H
#define PROGMENU_H 

/*  Program modes "press and hold" operations...
 *  We need to press and hold the PROG button for a second or so to activate the programming menu,
 *  and we also need to press and hold the PROG button for a second or so to exit programming modes.
 *
 *  This variable is used to monitor the "press and hold" status of the PROG button for these operations.
 *  When activating program modes, this variable is only associated with the initial part of the press and hold
 *  activity -- before the programming menu is actually displayed.  */
extern uint8_t  prog_p_h_code;

#define  P_H_FOR_LEVEL_X      1         //  Push and hold TMP+INFO to activate Level 1 or Level 2 menus
#define  P_H_FOR_INFO_MODE    2         //  Push and hold INFO to activate to activate Info Mode

// #define  P_H_TO_EXIT     3    /*  Push and hold PROG to exit from a programming mode  */

/*  Timer for PROG key press-and-hold... */
extern uint8_t prog_p_h_tmr;       /*  16 Hz countdown timer   */

typedef struct
{
	uint8_t  prog_mode;
	uint8_t  prog_step;
}  ProgMenuStack;

extern ProgMenuStack prog_menu_stack[10];
extern uint8_t prog_menu_depth;

//  F u n c t i o n   P r o t o t y p e s

// #pragma function=banked
 
void blink_yes_no_btn_leds( vat_data_type *this_vat );

void do_err_log_info_mode_user_io( void );

void remember_current_prog_mode( void );
void return_to_previous_prog_mode( void );

void activate_p_h_for_level_x( void );

void activate_p_h_for_info_mode( void );

// void activate_p_h_to_exit( void );

void monitor_prog_p_h_function( void );

// void activate_prog_menu_level_2( void );

void do_level_x_activation_user_io( void );

void do_aif_clk_prog_user_io( void );

void do_clean_out_activation_user_io( void );

void do_password_prog_mode_user_io( void );

void do_filter_after_prog_mode( void );

void do_tech_resets_mode_user_io( void );

void do_alert_tone_prog_mode_user_io( void );

void do_level_1_prog_menu_user_io( void );

void do_level_2_prog_menu_user_io( void );

void do_level_3_prog_menu_user_io( void );

// #pragma function=default

#endif // PROGMENU_H

/*  end of file  */



