/* *********************************************************************** */
/*                                                                         */
/*                           P u I n t r o . C                             */
/*                                                                         */
/*  This file supplies the Power Up Introduction routines.                 */
/* *********************************************************************** */

#define  FILE_PuIntro_C

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"
#include "KeyInp.h"
#include "OutpCtrl.h"    //  update_outputs_leds() routine
#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "Msgs.h"
#include "SpkrCtrl.h"
#include "DefXXXXX.h"    /*  Default and customer-specific settings, etc.  */
#include "Analog.h"
#include "Misc.h"
#include "Prog.h"
#include "PuIntro.h"


//  p w r _ u p _ i n t r o _ c o d e 
//  Essentially, the current step and substep of intro mode. 
//  HOWEVER, we use code = 1 to init, codes 2..N for display steps, and CODE = 0 to indicate "no longer active".
//  The Main Loop sets code to 1 at pwr up.  We set to 0 when pwr up intro mode is complete, or abandoned
//  (ie if user holds a button in at power up to activate Mfg mode or 2nd level prog mode, etc.

uint8_t  pwr_up_intro_code;         //  1 = "init";  2..n = display steps;  0 = "inactive" (intro done)
uint8_t  pwr_up_intro_subcode;


/*  p w r _ u p _ i n t r o _ s y s _ i n i t _ f l a g 
 *  If the startup initialization code had to initialize the system settings, due to a bad checkvalue or
 *  a controller-type mismatch, etc, then it sets a flag so the intro code here can display a message
 *  as part of the power-up display sequence.  */

uint8_t  pwr_up_intro_sys_init_flag;  /*  0 ==>  No init performed  */

/*  E X T E R N A L   R O U T I N E S  */



/*  E X T E R N A L   V A R I A B L E S  */



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  M e s s a g e s
extern const char henny_penny_slower_intro_msg[];
extern const char sys_init_msg[];

//  T e x t 
extern const char lcoded_elec_text7[MAX_LCODE+1][8];
extern const char lcoded_gas_text3[MAX_LCODE+1][4];
extern const char lcoded_split_text8[MAX_LCODE+1][9];
extern const char lcoded_full_text6[MAX_LCODE+1][7];

//  S o n g s
extern const song_type  pwr_up_intro_song[];
extern const song_type  mfg_intro_song[];
extern const song_type  long_beep_song[];


// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */




#define  PU_ALL_ON_16THS  (32+4)   /*  All displays on for 2 seconds, then 1/4 second blank period  */

#define  PU_ID_SRL_16THS     (32+4)   /*  Display Software ID 2 seconds, then 1/4 sec blank  */

#define  PU_FRYER_TYPE_16THS (32+4)   /*  Display Fryer Type and Software Release Level for 2 secs, 1/4 sec blank  */


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( PuIntro_Code )

// #pragma function=banked


/*-----------------------------------------------------------------------------
*  d o _ p w r _ u p _ a l l _ o n _ d i s p l a y
*
*  This routine briefly turns all led displays on.
*-----------------------------------------------------------------------------*/
static void do_pwr_up_all_on_display( void )
     {
     /*  I n t r o ?   Did we just start this step?  */
     if ( pwr_up_intro_subcode == 0 )
          {
          global_disp_tmr = PU_ALL_ON_16THS;
          pwr_up_intro_subcode++;
          }

     /*   U p d a t e   D i s p l a y s   */
     /*  Display all 8's, all LED's on -- blanking period for last 1/4 second  */
     if ( (need_disp_update) && (global_disp_tmr > 4) )
          {
          /*  Don't really turn everything on -- put 8's in displays  */
          /*  (even the 14-segment displays) and turn on the led's.   */
          put_ptr = &main_disp.digit[0];
          put_fill_char( '8', NUM_MAIN_DIGITS );

          misc_leds = 0xFFFF;
          number_btn_leds = 0xFFFF;

          if ( prog_advanced_features_active )
               {
               BIT_SET( main_disp.dec_pts, DIG1_COLON + DIG5_COLON + DIG9_COLON + DIG13_COLON );
               }
          }

     //  K e y s :  Discard any keys pressed here
     if ( new_key != 0 )
          {
          do_bad_key_sound();
          new_key = 0;
          }

     //  T h i s   S t e p   D o n e ?
     //  Fixed time for the "ALL ON" display
     if ( global_disp_tmr == 0 )
          pwr_up_intro_subcode = 99;          

     
     }



/*-----------------------------------------------------------------------------
*  d o _ i n t r o _ m s g s
*
*  This routine displays the "power-up introduction" message;
*-----------------------------------------------------------------------------*/
static void do_intro_msgs( void )
{
	/*  I n t r o ?   Did we just start this step?  */
	if ( pwr_up_intro_subcode == 0 )
	{
		/*  Load up the delay timer...  */
		global_disp_tmr = PU_ID_SRL_16THS;
		pwr_up_intro_subcode = 1;
	}

	/*  U p d a t e   D i s p l a y s   */
	/*  Display ID and SRL -- blanking period for last 1/4 second  */
	if ( need_disp_update )
	{
		/*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
			*         We only need to turn on whatever leds/dec pts we actively want on.  */
		
		if ( pwr_up_intro_subcode == 1 )
		{
			if ( global_disp_tmr > 4 )   /*  Blank display for last 1/4 second  */
			{
				//  Display the software ID as is...
				if (show_henny_penny_for_intro)
				{
					disp_msg(henny_penny_slower_intro_msg, &main_disp.digit[0], 8);
					// This continually forces timer > 4 until message done, then sets tmr = 4 to advance.
					if (msg_is_done() == FALSE)
					{
						right_vat.disp_tmr = 32;		// Stay in this "tmr > 0" first phase.
					}
					else
					{
						right_vat.disp_tmr = 4;			// Else msg done -- move on to blank period.
					}
				}
				else
				{
					put_ptr = &main_disp.digit[0];
					put_text( software_id_text8 );	// Else display the software ID text for fixed time.
				}

				#ifdef DEMO_SOFTWARE
				put_ptr = &main_disp.digit[8];
				put_text ("**DEMO**" );
				#else
				//  Display the software release level & part number revision:  "1.00 -A-"
				//  (McDonalds should always be the same part number: 73658)
				put_ptr = &main_disp.digit[8];
				put_text( software_release_text8 );
				#endif
			}     
			/*  T h i s   S t e p   D o n e ?   */     
			/*  If this step is done, advance to the next substep  */
			if ( global_disp_tmr == 0 )
			{
				global_disp_tmr = PU_FRYER_TYPE_16THS;
				pwr_up_intro_subcode = 2;
			}
		}
		
		else 
		{               
			if ( global_disp_tmr > 4 )   /*  Blank display for last 1/4 second  */
			{
				//  Display fryer type: Split or Full Vat, Gas or Electric
				put_ptr = &main_disp.digit[0];
				if ( language_code == LCODE_ENGLISH )
				{    
					//  Our "text" versions just say SPLIT or FULL, but McD spec wants "SPLITVAT", "FULL VAT"
					if ( sys1.fryer_type & ft_SPLIT_VAT )
					{
						put_text( "SPLITVAT" );
					}	
					else
					{
						put_text( "FULL VAT" );
					}
				}
				else 
				{
					if ( sys1.fryer_type & ft_SPLIT_VAT )
					{
						put_text( lcoded_split_text8[language_code] );
					}	
					else put_text( lcoded_full_text6[language_code] );
				}
				put_ptr = &main_disp.digit[8];
				if ( sys1.fryer_type & ft_GAS )
				{
					put_text( lcoded_gas_text3[language_code] );
				}	
				else
				{
					put_text( lcoded_elec_text7[language_code] );
				}
				right_justify_text( &main_disp.digit[8], 8 );
			}    
			/*  T h i s   S t e p   D o n e ?   */     
			/*  If this step is done, advance to the next substep  */
			if ( global_disp_tmr == 0 )
			{
				pwr_up_intro_subcode = 99;
			}	
		}
	}

	//  K e y s :  Discard any keys pressed here
	if ( new_key != 0 )
	{
		do_bad_key_sound();
		new_key = 0;
	}
}


/*-----------------------------------------------------------------------------
*  d o _ i n i t _ o r _ u p g r a d e _ m s g 
*
*  This routine displays the "init" message or the "upgrade" message.
*-----------------------------------------------------------------------------*/
static void do_init_or_upgrade_msg( void )
     {
     /*  I n t r o ?   Did we just start this step?  */
     if ( pwr_up_intro_subcode == 0 )
          {
          /*  Main loop has already initialized or upgraded  */
          /*  the RAM copy of the system settings, and has   */
          /*  set sys_status = SYS_NEED_EE_WRITE...          */

          /* Move on to the first substep */
          pwr_up_intro_subcode++;
          }
                    

     /*   U p d a t e   D i s p l a y s   */
     if ( need_disp_update )
          {
          /*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
           *         We only need to turn on whatever leds/dec pts we actively want on.  */
          disp_msg( sys_init_msg, &main_disp.digit[0], 16 );

          /*  T h i s   S t e p   D o n e ?   */     
          /*  If this step is done, signal to intro main loop by setting substep = 99. */
          /*  Note: EEPROM Mgr routine resets req flag to FALSE when store completed.  */
          if ( msg_is_done() )
               {
               pwr_up_intro_sys_init_flag = 0;
               pwr_up_intro_subcode = 99;          
               }
          }


     //  K e y s :  Discard any keys pressed here
     if ( new_key != 0 )
          {
          do_bad_key_sound();
          new_key = 0;
          }

     }


/*-----------------------------------------------------------------------------
*  d o _ p w r _ u p _ i n t r o _ u s e r _ i o
*
*  This routine provides "power-up introduction" mode.
*-----------------------------------------------------------------------------*/
void do_pwr_up_intro_user_io( void )

     {
     //  NOTE: Pwr up activation of Mfg Mode, Level 2 Prog, toggle 1- or 2- basket, etc., now handled
     //  in Main.C by the "check_pwr_up_activations()" routine -- called just before main loop begins.

     //  I n i t ?   Note: we use code = 1 for init.  code = 0 ==> pwr up intro no longer active!
     if ( pwr_up_intro_code == 1 ) 
          {
          //  initialize 
          reset_all_msg_disp();
          //  Sound the 5-beep startup song, begin the display sequence... 
          start_song( pwr_up_intro_song );
          //  Move on to the first step (ALL ON) 
          pwr_up_intro_code++;
          pwr_up_intro_subcode = 0;
          }

     //  While doing a "Real" pwr up intro, we'll keep the fake, one-side pwr up intro's turned off.
     left_vat.fake_pwr_up_intro_code = 0;
     right_vat.fake_pwr_up_intro_code = 0;


     /*  H a n d l e   C u r r e n t   I n t r o   S t e p      */
     /*  ...unless user has held a key at power up to activate  */
     /*    Mfg Test mode or activate the 2nd level menu...      */
     if ( pwr_up_intro_code > 0 )
          {
          switch ( pwr_up_intro_code )
               {
               //  Note: Code = 1 is the "init" step -- handled above

               case 2:
                    do_pwr_up_all_on_display();
                    break;
                    
               case 3:
                    do_intro_msgs();
                    break;
                    
               case 4:
                    do_init_or_upgrade_msg();
                    break;     
     
               default:
                    //  If invalid, reset to 1 (init) 
                    pwr_up_intro_code = 1;
               }
     
#define INIT_MSG_CODE 4
#define LAST_CODE 4

          //  Once we get past the "all displays on" step, keep the Heat LED updated
          //  (Heat won't turn on until after "pwr_up_delay" expires in Main loop)
          if ( need_disp_update )
               upd_outps_leds();
               

          //  C u r r e n t   S t e p   D o n e ?
          //  Current step signals "I am done" by setting subcode = 99.
          if ( pwr_up_intro_subcode == 99 )
               {
               //  Advance to the next step
               pwr_up_intro_code++;
               pwr_up_intro_subcode = 0;
          
               //  If we just advanced to the "init msg" step,
               //  but don't need it, then skip past it...
               if ( (pwr_up_intro_code == INIT_MSG_CODE) && (pwr_up_intro_sys_init_flag == 0) )
                    pwr_up_intro_code++;

               //  If past the last step, then time to terminate "intro" mode
               if ( pwr_up_intro_code > LAST_CODE )
                    {
                    pwr_up_intro_code = 0;   // Set Code to 0 to indicate "not active"
                    }
               }

          }
          
     
     }    /* end of do_pwr_up_intro_user_io */



/*  end of file  */


