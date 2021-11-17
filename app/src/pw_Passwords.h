/* *********************************************************************** */
/*                                                                         */
/*                       p w _ P a s s w o r d s . C                       */
/*                                                                         */
/* *********************************************************************** */

//#define  FILE_pw_Passwords_H
#ifndef PW_PASSWORDS_H
#define PW_PASSWORDS_H
//  ------------------------------  P a s s w o r d   E n t r y  ----------------------------------

//  p w d _ e n t r y _ s t e p
//  This variable is used to run the password entry routine.  Callers should initialize to "PWD_INIT" 
//  at the start of the entry routine, then wait for the pwd_entry_step to hit one of the "exit"
//  steps: accepted, rejected, or timeout.
extern uint8_t  pw_pwd_entry_step;

//  Password Entry Steps
#define  PWD_INIT             0
#define  PWD_ENTRY_ID_MSG     1    //  Still entering password: mode id msg "SP PROG" displayed
#define  PWD_ENTRY_CODE_MSG   2    //  Still entering password: "ENTER CODE" message displayed
#define  PWD_ACCEPTING        3    //  Brief "hang time" display after a valid password has been entered
#define  PWD_REJECTING        4    //  Brief "rejected" display after an invalid password has been entered

//  These are the "exit" steps -- password entry operation all done
#define  PWD_ACCEPTED         5    //  Good password entered -- activate the appropriate program mode
#define  PWD_REJECTED         6    //  Invalid password entered -- deny entry to the program mode
#define  PWD_TIMEOUT          7    //  Auto-exit -- long time without any keys being pressed

//  This value set up to test for "any of the exit steps"...
#define  PWD_DONE             5    //  Routines can test "if (pwd_entry_step >= PWD_DONE)..."



//  p w d _ i d _ m s g _ p t r
//  The routine calling for password entry services should supply a pointer to the "pwd id" message 
//  to be displayed in the main display digits.  This is normally a static message "PROG", "TECH", etc.,
//  identifying which programming mode the user will be trying to access.  The password entry routine 
//  automatically alternates this ID message with a scrolling "ENTER CODE..." message. 
extern const char *pw_pwd_id_msg_ptr;

//  p w d _ t a r g e t _ p t r 
//  The caller must set a pointer to the beginning of the target (valid) password (can point to ROM constant)
extern const char *pw_pwd_target_ptr;



/* =====================  F U N C T I O N   P R O T O T Y P E S  ==================== */


// #pragma function=banked

uint8_t pw_bad_pwd_data( char *pwd_ptr );
void pw_activate_pwd_entry( uint8_t first_key_entry );
// >>> old version void pw_do_pwd_entry( uint8_t max_pwd_digits );
void pw_do_pwd_entry16( uint8_t password_size );
void pw_do_pwd_entry8( char *disp8_ptr, uint8_t password_size );
void pw_prog_sys_password_var( uint8_t pwd_type );       // 'M' for sys.mgr_password,  'T' for sys.tech_password


// #pragma function=default

#endif // PW_PASSWORDS_H

/*  end of file  */


