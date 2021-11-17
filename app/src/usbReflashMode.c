// ************************************************************************************************
//
//                               u s b R e f l a s h M o d e . c
//
//  Activated when user selects "reflash software" from the USB menu.  Verifies we have a valid
//  bootloader in ROM, then closes files, turns off outputs, etc., & jumps to the bootloader menu.
// ************************************************************************************************

#define  FILE_usbReflashMode_c

// CMSIS includes
#include <stm32f2xx.h>

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>

#include "LovBoard.h"
//#include "board.h"

// hcc FAT File System includes
//#include "hcc/src/api/api_fat.h"
//#include "hcc/src/api/api_mdriver_mst.h"    // usb mass storage driver includes
//#include "hcc/src/api/api_mdriver_mmcsd.h"  // sdio driver includes

//#include "protos.h"


//#include "BackupDomain.h"

#include "MyDefs.h"

#include "FryrMode.h"

#include "SysParms.h"    /*  System settings  */

#include "Products.h"    /*  Product record definitions -- for total init  */

#include "Stats.h"       /*  user init count  */

#include "KeyInp.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */

#include "om_OilMgmt.h"

#include "Put.h"
#include "Display.h"
#include "Misc.h"

#include "DataLog.h"     /*  Data logger definitions  */
#include "repReport.h"
//#include "Rs232.h"
// #include "Rs485.h"

#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "CookMode.h"

#include "ActivityLog.h"

#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */

//#include "dmDotMatrix.h"
#include "DataEntr.h"     /*  Data entry routines...  */
#include "Msgs.h"

//#include "fmFunctionMenuIo.h"

#include "PwrOnOff.h"

//#include "cmCookMenu.h"		//  <-- just to get eeFileIo to include ok
#include "eeFileIo.h"

// #include "watchdog.h"

#include "Watchdog_public.h"

#include "sysApi.h"

//   S o n g s
extern const song_type  general_exit_song[];
extern const song_type  good_event_song[];
extern const song_type  medium_beep_song[];
extern const song_type  cancel_song[];


//   T e x t


//   M e s s a g e s
extern const char  msg999_cantReflashStandaloneApp[];
extern const char  msg999_cantReflashWhileCooking[];
extern const char  msg999_cantReflashWhileFiltering[];


//  These symbols are defined in the Linker Config file
extern uint32_t HARD_RESET_VECTOR_TABLE[];
extern uint32_t SOFT_APP_VECTOR_TABLE[];
extern uint32_t MY_VECTOR_TABLE[];

#define I_AM_STANDALONE_APP (&MY_VECTOR_TABLE==&HARD_RESET_VECTOR_TABLE)



//*************************************************************************************************
//
//											L O C A L   V A R I A B L E S
//
//*************************************************************************************************



#define DL_PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT




//  U S B   R E M O V E   O P T I O N    ("Remove" option directly from USB Menu)
//  These are the "prog_step" values for this routine
#define  refl_INIT								0
#define  refl_BOOTLOADER_PENDING_SCREEN	1		// shutting down, preparing to jump to bootloader
#define  refl_CANT_REFLASH_SCREEN   		2		// "can't reflash while cooking" or "filtering"

// #define	EXIT_PROG_MODE		99    <-- defined in prog.h



//*************************************************************************************************
//
//					F U N C T I O N S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  PUBLIC FUNCTIONS
void usbDoReflashModeUserIo( void );


//  PRIVATE FUNCTIONS
static void doBootloaderPendingScreen( void );
static void doCantReflashScreen( void );


//*************************************************************************************************
//
//		 									P U B L I C   F U N C T I O N S
//
//*************************************************************************************************



//-------------------------------------------------------------------------------------------------
//  u s b D o R e f l a s h M o d e U s e r I o
//
//  This routine provides the outer block for the USB Menu "Reflash Software" option user I/O
//-------------------------------------------------------------------------------------------------

void usbDoReflashModeUserIo( void )
{
	uint8_t  loopCount;

	//  I n i t
	if ( prog_step == 0 )
	{
		prog_step = refl_BOOTLOADER_PENDING_SCREEN;
		prog_substep = 0;
	}

	//  Check this first: Can't reflash while cooking, or while a filter is in progress.
	//  (If we checked "fryer on" first, could tell user "turn off" while he was cooking.)
	if ( (I_AM_STANDALONE_APP) || (left_vat.cooking_right_now == TRUE) || (right_vat.cooking_right_now == TRUE) 
		 	|| (left_vat.oil_mgmt_mode != FILTER_IDLE) || (right_vat.oil_mgmt_mode != FILTER_IDLE) )
	{
		if ( prog_step != refl_CANT_REFLASH_SCREEN )
		{
			prog_step = refl_CANT_REFLASH_SCREEN;
			prog_substep = 0;
		}
	}
   
	//  Else proceed with the reflash!
	else
	{
		if ( prog_step != refl_BOOTLOADER_PENDING_SCREEN )
		{
			prog_step = refl_BOOTLOADER_PENDING_SCREEN;
			prog_substep = 0;
		}
   }

	//  NOTE: These USB MENU prog modes are very different from other "program" modes.
	//  The user doesn't step forward and backward through steps, and consequently
	//  there is no "this step done" handler at the bottom of the switch statement below.
	//  Instead, the steps here operate more like a state machine, where the various steps
	//  directly transition to other steps based on user key presses, or based on other status
	//  changes (drive inserted or removed, report printing complete, etc.)
   loopCount = 0;
	do
	{
		//  Call the user-io handler for the current step...
		//  If we transition to a new step, go around a second time to let new step initialize.
		switch ( prog_step )
		{
			case refl_BOOTLOADER_PENDING_SCREEN:
				doBootloaderPendingScreen();
				break;

			case refl_CANT_REFLASH_SCREEN:
				doCantReflashScreen();
				break;

			default:
				//  If none of the above, step is Invalid!
				prog_step = EXIT_PROG_MODE;		//  Completely bail out of this prog mode
				break;
		} 	//  switch

		loopCount++;

	} while ( (prog_substep == 0) && (prog_step != EXIT_PROG_MODE) && (loopCount < 3) );

	//  H e a t   L E D
	if ( need_disp_update )
   {
		upd_outps_leds();
	}

	//  -----------  U n h a n d l e d   N e w   K e y   P r e s s ?  ----------
	switch ( new_key )
	{
		case 0:
			//  no unhandled new_key -- do nothing
			break;

		case RIGHT_X_KEY:
			start_song( cancel_song );
			prog_step = EXIT_PROG_MODE;
			new_key = 0;
			break;			

		default:
			//  Beeeeep!  Don't know what to do with this new_key...
			do_bad_key_sound();
			new_key = 0;
			break;
	}

   //  A u t o - E x i t
	//  Most of these screens will auto-exit after a period of inactivity.  While printing reports,
	//  however, auto-exit is continuously postponed by holding the progAutoExitSecs to 0.  Once
	//  the report completes and the display returns to a normal menu, the progAutoExitSecs are
	//  allowed to count up normally, and auto-exit will occur N secs after returning to the menu.
	check_prog_auto_exit();			//  sets prog_step = EXIT_PROG_MODE if time to auto-exit

	// --------------  E x i t   P r o g   M o d e ?  ----------------
	//  If prog_step == um_EXIT_USB_MENU, its time to deactivate this prog mode.
	if ( prog_step == EXIT_PROG_MODE )
	{
		// Time to exit Flash Control mode
		prog_mode_active = FALSE;
		if ( SongIsPlaying == FALSE )
		{
			start_song( general_exit_song );
		}
	}
}    // end of do_dc_prog_mode_user_io



//*************************************************************************************************
//
//		 									P R I V A T E   F U N C T I O N S
//
//*************************************************************************************************



//-------------------------------------------------------------------------------------------------
//  d o   B o o t l o a d e r   P e n d i n g   S c r e e n
//
//  User has selected "REFLASH" and we have begun the process of switching control to the
//  bootloader program.  Display "Please Wait" or something similar until ready to go.
//  It takes a few seconds to shut down datalogging, close files, etc.
//-------------------------------------------------------------------------------------------------

#define MAX_SHUTDOWN_DELAY_16THS  (10*16)		// Max time to wait before FORCING shutdown
#define OK_TO_RESTART_16THS (8*16)				// Show "Please Wait" at least 2 seconds before jump.

static void doBootloaderPendingScreen( void )
{
	//  I n i t ?    (we don't have multiple substeps here)
	if ( prog_substep == 0 )
	{
		reset_msg_disp(&main_disp.digit[0]);
		//  Activate the "Shutdown Pending" flag -- all file users should begin shutting down
		ocActivateSystemShutdownRequest();
		prog_tmr = MAX_SHUTDOWN_DELAY_16THS;
		prog_substep = 1;
	}

	// We must repeatedly call the "Continue" routine to keep the shutdown request alive.
	ocContinueSystemShutdownRequest();

	// Keep both vats off and ignore power switches, treating on/off switches as panic exit.
	left_vat.virtual_on_off_switch = right_vat.virtual_on_off_switch = VIRTUAL_SW_OFF;
	req_pwr_sw_on_off_ignore = TRUE;

	// Phase 1 is waiting until okay to shut everything down.  "Please wait..."
	if (prog_substep == 1)
	{
		// DISPLAYS
		if (need_disp_update)
		{
			BIT_SET(misc_leds, PROG_EXIT_LED);
			put_ptr = &main_disp.digit[0];
			put_text("PLEASE  WAIT...");
		}

		// KEY HANDLER
		switch ( new_key )
		{
		case 0:
			//  No key pressed...
			break;

		case LEFT_ON_OFF_KEY:
		case RIGHT_ON_OFF_KEY:
		case RIGHT_X_KEY:
			start_song( cancel_song );
			ocCancelSystemShutdownRequest();
			prog_step = EXIT_PROG_MODE;
			new_key = 0;
			break;

			//  Else some other key?  Might be "global" key (FWD, BACK, TEMP, etc)
			//  Pass new_key back to Prog main loop to see if it knows what to do...

		}  // end of key handler switch statement

		// If ready to shut down, or if max time we'll wait has expired: blank the displays and go to
		// substep 2.  Then delay one more 1/8th of a second to make sure driver chips updated, then exit.
		if ( (prog_tmr <= OK_TO_RESTART_16THS) 	// display "Please Wait" at least X seconds...
				&& ((ocOkToShutdownSystem == TRUE) || (prog_tmr == 0)) && (need_disp_update) )
		{
			// Blank the displays and LEDs (we just displayed "Please wait" above).  We coordinate with
			// "need_disp_update" so we know high level driver info updated to blanks in this main loop.
			prog_substep = 2;
			put_ptr = &main_disp.digit[0];
			put_text("                ");
			misc_leds = 0;
			number_btn_leds = 0;
		}
	}
	// Phase 2 is brief delay period to make sure display driver *chips* get updated (to blanks) before
	// we jump to the boot loader.  Otherwise, we freeze for a short (but very noticeable) time with
	// junk chars on the displays as we transition over and boot loader initializes and takes over.
	else 	// substep 2
	{
		if (need_disp_update)
		{
			// We blanked the displays at previous "need_disp_update" flag, and now have *another*
			// need_disp_update flag (1/8 sec later) so we know that by now the blank display
			// info has surely made it to the display driver chips.

			// TIME TO JUMP TO BOOTLOADER:
			eeCloseAllFiles();
			// LOG THIS "Jump to Bootloader" event... but this only goes to RAM activity log cache
			// at this point because the files are closed.  Hopefully still in cache on reboot back
			// to app, then gets logged to the file after we restart.
			alog_add_to_activity_log(0, log_MENU_EXIT_TO_BOOTLOADER, 0, 0 );

			// Here we go...
			InitInterAppPointers();
			*p_reasonForBootloader = rfb_MENU_REQUEST;
			*p_menuRequested = MAIN_MENU;	// UPDATE_MENU;
			ExitToBootLoader();		//  <-- We never come back -- this reboots to bootloader code
		}
	}
}

//-------------------------------------------------------------------------------------------------
//  d o C a n t R e f l a s h S c r e e n
//
//  User has selected "REFLASH" but the fryer is currently cooking or filtering, etc.
//  Prompt "Can't Reflash While Cooking" or similar.  Typically the user's only response would
//  be to press the 'X' button to cancel out, but if all the forbidden activities stop, we will
//  transition back to the Main Screen.
//
//-------------------------------------------------------------------------------------------------
static void doCantReflashScreen( void )
{
	//  I n i t ?    (we don't have multiple substeps here)
	if ( prog_substep == 0 )
	{
		reset_msg_disp(&main_disp.digit[0]);
		prog_substep = 1;
	}

	//  D i s p l a y s
	if ( need_disp_update )
	{
		BIT_SET( misc_leds, PROG_EXIT_LED );
		
		if ( I_AM_STANDALONE_APP )
		{
			disp_msg( msg999_cantReflashStandaloneApp, &main_disp.digit[0], 16 );
		}
		else if (( left_vat.cooking_right_now == TRUE ) || ( right_vat.cooking_right_now == TRUE ))
		{
			disp_msg( msg999_cantReflashWhileCooking, &main_disp.digit[0], 16 );
		}
		else if ((left_vat.oil_mgmt_mode != FILTER_IDLE) || (right_vat.oil_mgmt_mode != FILTER_IDLE))
		{
			disp_msg( msg999_cantReflashWhileFiltering, &main_disp.digit[0], 16 );
		}
	}


	//  K e y   H a n d l e r
	switch ( new_key )
	{
		case 0:
			//  No key pressed...
			break;

		case RIGHT_X_KEY:
			start_song( cancel_song );
			prog_step = EXIT_PROG_MODE;
			new_key = 0;
			break;

	//  Else some other key?  Might be "global" key (FWD, BACK, TEMP, etc)
	//  Pass new_key back to Prog main loop to see if it knows what to do...

	}  // end of key handler switch statement

   //  T r a n s i t i o n
	//  If forbidden activities have vanished, we're done here: go to the main screen
	if ( (I_AM_STANDALONE_APP == FALSE)
		 	&& (left_vat.cooking_right_now == FALSE) && (right_vat.cooking_right_now == FALSE)
				&& (left_vat.oil_mgmt_mode == FILTER_IDLE) && (right_vat.oil_mgmt_mode == FILTER_IDLE) )
	{
		prog_step = refl_BOOTLOADER_PENDING_SCREEN;
		prog_substep = 0;
	}


}



//  end of file


