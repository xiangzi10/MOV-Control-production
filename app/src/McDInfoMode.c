/* *********************************************************************** */
/*                                                                         */
/*                      M c D I n f o M o d e . C                          */
/*                                                                         */
/*  This file supplies the Diagnostic Info display override routines.      */
/* *********************************************************************** */

#define  FILE_McDInfoMode_C

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"
#include "Products.h"
#include "Defxxxxx.h"
#include "KeyInp.h"
#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"    /*  Current requested setpoint temperature...  */
#include "Misc.h"
#include "Prog.h"
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "tk_TimeKeeper.h"
#include "Stats.h"
#include "HPInfoMode.h"
#include "Msgs.h"
#include "pw_Passwords.h"
#include "McDInfoMode.h"


/*  E X T E R N A L   R O U T I N E S  */


/*  E X T E R N A L   V A R I A B L E S  */
extern const char hex_char[16];

//extern const char dl_format_text7[DFC_MAX_VALUE+1][8];

/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  S o n g s
extern const song_type  general_exit_song[];
extern const song_type  info_mode_entry_song[];
extern const song_type  pip_song[];
extern const song_type  short_beep_song[];
extern const song_type  medium_beep_song[];

extern const song_type  good_event_song[];
extern const song_type  cancel_song[];


//  T e x t
extern const char lcoded_day_of_the_week_text3[MAX_LCODE+1][8][4];   //  Last slot used for "Mon-Fri" abbrev

extern const char lcoded_left_text2[MAX_LCODE+1][3];
extern const char lcoded_right_text2[MAX_LCODE+1][3];

extern const char lcoded_yes_text4[MAX_LCODE+1][5];
extern const char lcoded_no_text4[MAX_LCODE+1][5];

//  M e s s a g e s 
extern const char tech_ad_ch_x_msg[];
extern const char tech_dig_inputs_msg[];
extern const char tech_heat_outputs_test_msg[];
extern const char tech_oil_mgmt_outputs_msg[];

extern const char mcinfo_intro_msg[];
extern const char mcinfo_filter_stats_msg[];
extern const char mcinfo_review_usage_msg[];
extern const char mcinfo_last_load_x_msg[];

extern const char mcinfo_filter_stats_intro_msg[];
extern const char mcinfo_filtered_msg[];
extern const char mcinfo_filter_bypassed_msg[];
extern const char mcinfo_filter_average_msg[];

extern const char mcinfo_review_usage_intro_msg[];
extern const char mcinfo_on_hours_msg[];

extern const char mcinfo_usage_since_msg[];
extern const char mcinfo_total_cooks_msg[];
extern const char mcinfo_quit_cooks_msg[];
extern const char mcinfo_reset_usage_yes_no_msg[];
extern const char mcinfo_reset_usage_enter_code_msg[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */





/*  Other information variables  */




/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 


/*   S o n g s    */


/*   T e x t  (language coded text)   */


/*   M e s s a g e s   */


/*   O p t i o n s   M e n u   M e s s a g e s     */



// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */





/*   V A R I A B L E   D E C L A R A T I O N S    */




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( McDInfoMode_Code )

// #pragma function=banked


 
//---------------------------------------------------------------------------------------
//  d o _ f i l t e r _ i n f o _ m o d e _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_filter_info_mode_user_io( void )
{
static uint8_t day_index;
       uint16_t temp_word;
       int16_t  TempInt16;

     //  I n i t ? 
     if (prog_step == 0) 
          {
          do_menu_activate_sound();
          day_index = tod_day_of_the_week;

          prog_step = 1;
          prog_substep = 0;
          prog_tmr = 12;
          }


     //  A u t o - E x i t ?
     // >>> Auto-Exit disabled...
     //     check_prog_auto_exit();

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();


     //  Now call the user-io handler for the current step...
     if ( need_disp_update )
          {

          switch ( prog_step )
               {

               // ------ I N T R O D U C T I O N ------ 
               case 1:
                    //  This introduction step doesn't do alternating display...
                    disp_msg( mcinfo_filter_stats_intro_msg, &main_disp.digit[0], 16 );
                    if ( prog_tmr == 0 )
                         {
                         prog_step++;
                         prog_substep = 0;
                         }
                    break;

     #define FI 1
               //  These stats are indexed by "Day of the Week".
               //  Can select day-of-the-week using left/right buttons.
               case FI+1:   // ........,,,,,,,,

                    BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_EXIT_LED );

                    //  Show the Day-of-the-Week (only) in left display
                    //  (Does NOT alternate with anything else for this step)
                    memcpy( &main_disp.digit[2], &lcoded_day_of_the_week_text3[language_code][day_index], 3 ); 
                                                                    
                    //  Blink the left-right leds and the lines by day ("-FRI-")
                    //  to clue user how to change day (using left/right buttons)
                    if ( blink_tmr & BLINK_2HZ )
                         {
                         BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
                         //  Blinking lines...
                         main_disp.digit[1] = '-';
                         main_disp.digit[5] = '-';
                         }

                    //  Right display shows the date
                    put_ptr = &main_disp.digit[8];
                    temp_word = stats3.day_cdate[day_index];
                    if ( temp_word == 0 )  
                         {
                         put_text( " NO DATA");
                         }
                    else {
                         put_date_xx_xx_xx( temp_word );
                         }
                    break;
     
               //  Left vat items -- only used on Split Vat
               #define FI_FIRST_L_ITEM (FI+2)
               case FI+2:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }
                    
                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filtered_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    main_disp.digit[9] = 'L';
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );

                    //  Right display shows number of times filtered
                    put_ptr = &main_disp.digit[13];
                    put_3dig( stats3.day_left_vat_filtered_cnt[day_index], ZBLANK_YES );
                    break;

               case FI+3:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }
                    
                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filter_bypassed_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    main_disp.digit[9] = 'L';
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );

                    //  Right display shows number of times filter was bypassed
                    put_ptr = &main_disp.digit[13];
                    put_3dig( stats3.day_left_vat_filter_declined_cnt[day_index], ZBLANK_YES );
                    break;

               #define FI_LAST_L_ITEM (FI+4)
               case FI+4:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }

                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filter_average_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    main_disp.digit[9] = 'L';
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );

                    //  Right display shows avg cooks per filter
                    temp_word = stats2.day_left_vat_cook_cnt[day_index];   //  total number of cook cycles
                    TempInt16 = stats3.day_left_vat_filtered_cnt[day_index]; //  total number of filters performed

                    put_ptr = &main_disp.digit[12];
                    if ( TempInt16 == 0 )
                         {         //  No filters -- avoid divide by 0
                         put_text( " --" );
                         BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
                         }
                    else {
                         //  Mult by 10 to get 1 decimal place.  ie result 123 ==> "12.3"
                         temp_word = ( 10 * temp_word ) / TempInt16;
                         if ( temp_word <= 999 )
                              {    //  0.1 to 99.9
                              put_3dig( temp_word, ZBLANK_YES );
                              BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
                              }
                         else {    //  100 or higher (show 3 dig, no dec place)
                              put_3dig( temp_word/10, ZBLANK_YES );
                              }
                         }
                    break;

               //  Right vat items -- also used for Full vat
               case FI+5:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }

                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filtered_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    if ( sys1.fryer_type & ft_SPLIT_VAT )
                         {
                         main_disp.digit[9] = 'R';
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );
                         }

                    //  Right display shows number of times filtered
                    put_ptr = &main_disp.digit[13];
                    put_3dig( stats3.day_right_vat_filtered_cnt[day_index], ZBLANK_YES );
                    break;

               case FI+6:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }

                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filter_bypassed_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    if ( sys1.fryer_type & ft_SPLIT_VAT )
                         {
                         main_disp.digit[9] = 'R';
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );
                         }

                    //  Right display shows number of times filter was bypassed
                    put_ptr = &main_disp.digit[13];
                    put_3dig( stats3.day_right_vat_filter_declined_cnt[day_index], ZBLANK_YES );
                    break;

               case FI+7:
                    if ( prog_substep == 0 )
                         {
                         reset_msg_disp( &main_disp.digit[0] );
                         prog_substep = 1;
                         }

                    //  substep 1 = show legend msg; substep 2 = show day-of-the-week (below)
                    if ( prog_substep != 2 ) 
                         {
                         disp_msg( mcinfo_filter_average_msg, &main_disp.digit[0], 8 );
                         if ( msg_is_done() )
                              {    
                              //  Toggle to a brief display of day-of-the-week
                              prog_substep = 2;
                              prog_tmr = 16;
                              }
                         }

                    if ( sys1.fryer_type & ft_SPLIT_VAT )
                         {
                         main_disp.digit[9] = 'R';
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );
                         }

                    //  Right display shows avg cooks per filter
                    temp_word = stats2.day_right_vat_cook_cnt[day_index];   //  total number of cook cycles
                    TempInt16 = stats3.day_right_vat_filtered_cnt[day_index]; //  total number of filters performed

                    put_ptr = &main_disp.digit[12];
                    if ( TempInt16 == 0 )
                         {         //  No filters -- avoid divide by 0
                         put_text( " --" );
                         BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
                         }
                    else {
                         //  Mult by 10 to get 1 decimal place.  ie result 123 ==> "12.3"
                         temp_word = ( 10 * temp_word ) / TempInt16;
                         if ( temp_word <= 999 )
                              {    //  0.1 to 99.9
                              put_3dig( temp_word, ZBLANK_YES );
                              BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
                              }
                         else {    //  100 or higher (show 3 dig, no dec place)
                              put_3dig( temp_word/10, ZBLANK_YES );
                              }
                         }
                    break;


               default:
                    //  Else if not "EXIT" code, step is Invalid!
                    if ( prog_step != EXIT_PROG_MODE )
                         prog_step = 0;     
                    break;

               }

          //  Stats value display step?
          if ( prog_step >= FI+2 )
               {
               //  Can use Left/Right to select day-of-the-week
               BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_EXIT_LED + LEFT_ARROW_LED+RIGHT_ARROW_LED );

               //  For stat value display steps:
               //     substep 1 = legend (msg), substep 2 = day of the week (timed).
               if ( prog_substep == 2 )
                    {
                    main_disp.digit[1] = '-';
                    main_disp.digit[5] = '-';
                    memcpy( &main_disp.digit[2], &lcoded_day_of_the_week_text3[language_code][day_index], 3 ); 
                    if ( prog_tmr == 0 )
                         {
                         prog_substep = 1;
                         reset_msg_disp( &main_disp.digit[0] );
                         }
                    }
               }
                    
          }

#define FI_FIRST_ITEM (FI+1)
#define FI_LAST_ITEM  (FI+7)

     //  K e y   H a n d l e r
     //  (new_key is then reset to 0 below...)
     if ( new_key == 0 )
          {
          //  No key pressed... 
          }

     //  - - -  N a v i g a t i o n   K e y s  - - -
     else if ( new_key == LEFT_ARROW_KEY )
          {
          //  Previous day-of-the-week...
          if ( day_index > 0 )
               day_index--;
          else day_index = 6;
          //  Force to the "day-of-the-week" part of the display
          prog_substep = 2;
          prog_tmr = 16;
          }

     else if ( new_key == RIGHT_ARROW_KEY )
          {
          //  Next day-of-the-week...
          if ( day_index < 6 )
               day_index++;
          else day_index = 0;
          //  Force to the "day-of-the-week" part of the display
          prog_substep = 2;
          prog_tmr = 16;
          }

     else if ( new_key == UP_ARROW_KEY )
          {
          //  If past end, circle around to first item again
          if ( prog_step > FI_FIRST_ITEM )
               prog_step--;
          else prog_step = FI_LAST_ITEM;

          //  If not SplitVat, skip over Left-vat items
          if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_step == FI_LAST_L_ITEM) )
               prog_step = FI_FIRST_L_ITEM - 1;

          //  Force to the "legend" part of the display
          prog_substep = 0;
          }

     else if ( new_key == DOWN_ARROW_KEY )
          {
          //  Step fwd...
          prog_step++;

          //  If not SplitVat, skip over Left-vat items
          if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_step == FI_FIRST_L_ITEM) )
               prog_step = FI_LAST_L_ITEM + 1;
          //  Else if past end, circle around to first item again
          else if ( prog_step > FI_LAST_ITEM )
               prog_step = FI_FIRST_ITEM;

          //  Force to the "legend" part of the display
          prog_substep = 0;
          }

     //  - - -  E x i t   K e y s  - - -
     else if ( new_key == RIGHT_X_KEY )
          {
          //  Exit from this menu returns to normal operation
          return_to_previous_prog_mode();
          do_menu_exit_sound();
          }

     else do_bad_key_sound();


     new_key = 0;
     
     } 




//---------------------------------------------------------------------------------------
//  d o _ u s a g e _ i n f o _ m o d e _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_usage_info_mode_user_io( void )
     {
	  hour_min_sec_t    temp_hms;

     //  I n i t ? 
     if (prog_step == 0) 
          {
          do_menu_activate_sound();
          prog_step = 1;
          prog_substep = 0;
          prog_tmr = 12;
          }


     //  A u t o - E x i t ?
     // >>> Auto-Exit disabled...
     //     check_prog_auto_exit();

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();

     #define RESET_USAGE_ENTER_CODE_STEP 88   

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     //  D o i n g   a   n o r m a l   R e v i e w   U s a g e   s t e p ?
     if ( prog_step != RESET_USAGE_ENTER_CODE_STEP ) 
          {
          //  Now call the user-io handler for the current step...
          if ( need_disp_update )
               {
               if ( prog_step > 1 )
                    BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_EXIT_LED );

               put_ptr = &main_disp.digit[0];
          
               switch ( prog_step )
                    {
          
                    // ------ I N T R O D U C T I O N ------ 
                    case 1:
                         disp_msg( mcinfo_review_usage_intro_msg, &main_disp.digit[0], 16 );
                         if ( prog_tmr == 0 )
                              {
                              prog_step++;
                              prog_substep = 0;
                              }
                         break;

          #define UI 1
                    //  Steps 2..N+1 are the actual menu items FI-1 to FI-N 
                    case UI+1:   // ........,,,,,,,,
                         disp_msg( mcinfo_usage_since_msg, &main_disp.digit[0], 8 );

                         put_ptr = &main_disp.digit[8];
                         if ( (*msg_mgr_ptr).displayed_cnt & 0x01 )
                              {
                              put_date_xx_xx_xx( stats3.usage_since_cdate );
                              }
                         else {
                              conv_ctime_to_hms( stats3.usage_since_ctime, &temp_hms );
                              disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[8] );
                              BIT_SET( main_disp.dec_pts, DIG9_COLON );
                              }     
                         break;
     
                    case UI+2:
                         disp_msg( mcinfo_total_cooks_msg, &main_disp.digit[0], 8 );
               
                         put_ptr = &main_disp.digit[11];
                         //  Total up and display the total cook counts
                         put_5dig( stats2.usage_left_vat_cook_cnt+stats2.usage_right_vat_cook_cnt, ZBLANK_YES );
                         break;

                    case UI+3:
                         disp_msg( mcinfo_quit_cooks_msg, &main_disp.digit[0], 8 );
               
                         put_ptr = &main_disp.digit[11];
                         put_5dig( stats2.usage_cook_quit_early_cnt, ZBLANK_YES );
                         break;

                    #define L_ON_HRS_STEP (UI+4)
                    case UI+4:     //  We'll skip this step if NOT a split vat fryer
                         disp_msg( mcinfo_on_hours_msg, &main_disp.digit[0], 8 );

                         main_disp.digit[8] = lcoded_left_text2[language_code][0];
                         main_disp.digit[9] = lcoded_left_text2[language_code][1];
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );

                         put_ptr = &main_disp.digit[11];
                         put_5dig( stats1.usage_left_pwr_on_hours, ZBLANK_YES );
                         break;

                    case UI+5:
                         disp_msg( mcinfo_on_hours_msg, &main_disp.digit[0], 8 );

                         //  Identify Left or Right in the right side display
                         if ( sys1.fryer_type & ft_SPLIT_VAT )
                              {
                              main_disp.digit[8] = lcoded_right_text2[language_code][0];
                              main_disp.digit[9] = lcoded_right_text2[language_code][1];
                              BIT_SET( main_disp.dec_pts, DIG9_COLON );
                              }

                         put_ptr = &main_disp.digit[11];
                         put_5dig( stats1.usage_right_pwr_on_hours, ZBLANK_YES );
                         break;

                    #define RESET_USAGE_YES_NO_STEP (UI+6)
                    case UI+6:
                         //  "RESET USAGE"  /  "YES NO"
                         BIT_SET( misc_leds, MENU_SELECT_LED );
                         disp_msg( mcinfo_reset_usage_yes_no_msg, &main_disp.digit[0], 8 );
                         put_ptr = &main_disp.digit[8];
                         put_text( lcoded_yes_text4[language_code] );
                         put_text( lcoded_no_text4[language_code] );
                         break;


                    default:
                         //  Else if not "EXIT" code, step is Invalid!
                         if ( prog_step != EXIT_PROG_MODE )
                              prog_step = 0;     
                         break;
                    }
               }

#define FIRST_UI_ITEM (UI+1)
#define LAST_UI_ITEM  (UI+6)


          //  K e y   H a n d l e r
          //  (new_key is then reset to 0 below...)
          if ( new_key == 0 )
               {
               //  No key pressed... 
               }

          //  - - -  N a v i g a t i o n   K e y s  - - -
          else if ( new_key == UP_ARROW_KEY )
               {
               //  Back up...
               if ( prog_step <= FIRST_UI_ITEM )
                    prog_step = LAST_UI_ITEM;
               else prog_step--;

               //  If NOT split vat, skip the left-vat "on hours" step
               if ( (prog_step == L_ON_HRS_STEP) && !(sys1.fryer_type & ft_SPLIT_VAT) )
                    prog_step--;

               reset_msg_disp( &main_disp.digit[0] );
               prog_substep = 0;
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               //  Step Down...
               prog_step++;

               //  If NOT split vat, skip the left-vat "on hours" step
               if ( (prog_step == L_ON_HRS_STEP) && !(sys1.fryer_type & ft_SPLIT_VAT) )
                    prog_step++;

               //  If past end, circle back around                    
               if ( prog_step > LAST_UI_ITEM )
                    prog_step = FIRST_UI_ITEM;

               reset_msg_disp( &main_disp.digit[0] );
               prog_substep = 0;
               }

          else if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               //  On the "Reset Usage YES/NO" step, press Checkmark to activate
               //  the step that lets you enter the code to do the reset.
               if ( prog_step == RESET_USAGE_YES_NO_STEP )
                    {
                    prog_step = RESET_USAGE_ENTER_CODE_STEP;
                    prog_substep = 0;
                    }
               else do_bad_key_sound();
               }
               
          //  - - -  E x i t   K e y s  - - -
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Exit from this menu returns to normal operation
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               }

          else do_bad_key_sound();

          new_key = 0;
          }

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     //  E n t e r   C o d e   t o   R e s e t   U s a g e   D a t a
     //  User has selected the option to reset the Usage data.  He now must
     //  enter the password to complete the operation.
     else {
          if ( prog_substep == 0 )
               {
               pw_pwd_entry_step = PWD_INIT;
               prog_substep = 1;               
               }
               
          BIT_SET( misc_leds, PROG_EXIT_LED );

          //  Set up parameters for Usage Programming password 
          pw_pwd_id_msg_ptr = &mcinfo_reset_usage_enter_code_msg[0];
          pw_pwd_target_ptr = &sys3.usage_password4[0];

          //  Call the password entry routine.  When password entry complete or terminated,
          //  prog_substep = THIS_STEP_DONE and prog_travel_code indicates accept/reject/timeout.
          pw_do_pwd_entry16( 4 );         // "4" ==> 4-digit password entry

          //  P a s s w o r d   E n t r y   D o n e ?
          if ( pw_pwd_entry_step >= PWD_DONE )
               {
               //  Password entry done -- either pwd accepted, or rejected or timeout, etc.
               if ( pw_pwd_entry_step == PWD_ACCEPTED )
                    {
                    //  Accepted: reset the data then go "*USAGE RESET*" display
                    st_reset_usage_data();
                    prog_step = RESET_USAGE_YES_NO_STEP;
                    reset_all_msg_disp();
                    }
               else if ( pw_pwd_entry_step == PWD_REJECTED )
                    {
                    //  Rejected: already got "-BAD CODE-", return to the "legend" step
                    prog_step = RESET_USAGE_YES_NO_STEP;
                    start_song( cancel_song );
                    reset_all_msg_disp();
                    }
               else {                   
                    //  Else Time-out...  "canceled", then back to last data step
                    prog_step = RESET_USAGE_YES_NO_STEP;
                    start_song( cancel_song );
                    reset_all_msg_disp();
                    }
               }

          //  U n h a n d l e d   K e y s ?
          //  Did user press UP to return to legend?  If so, we handle that here.
          if ( new_key == RIGHT_X_KEY )
               {
               prog_step = RESET_USAGE_YES_NO_STEP;
               new_key = 0;
               }

          else if ( new_key != 0 )
               {
               do_bad_key_sound();
               new_key = 0;
               }
               
          
          }     

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

     new_key = 0;
     
     } 




//---------------------------------------------------------------------------------------
//  d o _ i n f o _ m o d e _ m e n u _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_info_mode_menu_user_io( void )
{
	//  I n i t ? 
	if (prog_step == 0) 
	{
		start_song( medium_beep_song );
		prog_step = 1;
		prog_substep = 0;
		prog_tmr = 16;
	}


	//  A u t o - E x i t ?
	// >>> Auto-Exit disabled...
	//     check_prog_auto_exit();

	//  H e a t   L E D
	if ( need_disp_update )
	{
		upd_outps_leds();
	}

	//  Now call the user-io handler for the current step...
	if ( need_disp_update )
	{
		if ( prog_step > 1 )
		{
			BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_SELECT_LED+MENU_EXIT_LED );
		}

		put_ptr = &main_disp.digit[0];
		
		switch ( prog_step )
		{
		// ------ I N T R O D U C T I O N ------ 
		case 1:
			disp_msg( mcinfo_intro_msg, &main_disp.digit[0], 16 );
			if ( msg_is_done() )
			{
				prog_step++;
				prog_substep = 0;
			}
			break;


#define INFO 1
		//  Steps 2..N+1 are the actual menu items L1-1 to L1-N 
		case INFO+1: //  FILTER STATS
			disp_msg( mcinfo_filter_stats_msg, &main_disp.digit[0], 16 );
			break;

// >>> Insert new "Energy stats" case here.						  

		case INFO+2: //  REVIEW USAGE
			disp_msg( mcinfo_review_usage_msg, &main_disp.digit[0], 16 );
			break;

		case INFO+3: //  LAST LOAD L
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				msg_sub_digit[0] = lcoded_left_text2[language_code][0];
				msg_sub_digit[1] = lcoded_left_text2[language_code][1];
			}
			else 
			{
				msg_sub_digit[0] = ' ';
				msg_sub_digit[1] = ' ';
			}
			disp_msg( mcinfo_last_load_x_msg, &main_disp.digit[0], 16 );
			break;

#define LAST_LOAD_R (INFO+4)
		case INFO+4: //  LAST LOAD R
			msg_sub_digit[0] = lcoded_right_text2[language_code][0];
			msg_sub_digit[1] = lcoded_right_text2[language_code][1];
			disp_msg( mcinfo_last_load_x_msg, &main_disp.digit[0], 16 );
			break;

		default:
			//  Else if not "EXIT" code, step is Invalid!
			if ( prog_step != EXIT_PROG_MODE )
			{
				prog_step = 0;     
			}	
			break;

		}
	}

#define FIRST_INFO_MENU_ITEM (INFO+1)
#define LAST_INFO_MENU_ITEM  (INFO+4)


	//  K e y   H a n d l e r
	//  (new_key is then reset to 0 below...)
	if ( new_key == 0 )
	{
		//  No key pressed... 
	}

	//  - - -  N a v i g a t i o n   K e y s  - - -
	else if ( new_key == UP_ARROW_KEY )
	{
		//  Step Up...
		if ( prog_step <= FIRST_INFO_MENU_ITEM )
		{
			prog_step = LAST_INFO_MENU_ITEM;
		}	
		else prog_step--;

		//  Second "Last Load" available only on Split Vat, else step back again
		if ( (prog_step == LAST_LOAD_R) && !(sys1.fryer_type & ft_SPLIT_VAT) )
		{
			prog_step--;
		}	
		
		prog_substep = 0;
	}

	else if ( new_key == DOWN_ARROW_KEY )
	{
		//  Step Down...
		prog_step++;
		
		//  Second "Last Load" available only on Split Vat, else step fwd again
		if ( (prog_step == LAST_LOAD_R) && !(sys1.fryer_type & ft_SPLIT_VAT) )
		{
			prog_step++;
		}	
		
		if ( prog_step > LAST_INFO_MENU_ITEM )
		{
			prog_step = FIRST_INFO_MENU_ITEM;
		}	

		prog_substep = 0;
	}

	else if ( new_key == RIGHT_CHECKMARK_KEY )
	{
		//  First, remember where we are right now...
		prog_menu_depth = 0;
		remember_current_prog_mode();

		//  Select the current menu item
		switch ( prog_step )
		{
		case INFO+1:
			prog_mode_active = FILTER_INFO_MODE;
			break;

			// >>> Insert new "Energy stats" case here.
			
		case INFO+2:
			prog_mode_active = USAGE_INFO_MODE;
			break;

		case INFO+3:
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				prog_mode_active = LAST_LOAD_LEFT_INFO_MODE;
			}	
			else prog_mode_active = LAST_LOAD_OVERALL_INFO_MODE;
			break;

		case INFO+4:
			//  Only available for Split Vat:
			prog_mode_active = LAST_LOAD_RIGHT_INFO_MODE;
			break;

		default:
			do_bad_key_sound();
			break;
		}
		if ( prog_mode_active != INFO_MODE_MENU )
		{
			prog_step = 0;
			do_menu_activate_sound();
		}
	}
	
	//  - - -  E x i t   K e y s  - - -
	else if ( new_key == RIGHT_X_KEY )
	{
		//  Exit from this menu returns to normal operation?
		if ( prog_menu_depth > 0 )
		{
			return_to_previous_prog_mode();
			do_menu_exit_sound();
		}
		else 
		{    //  Back to normal operation
			prog_mode_active = 0;
			start_song( general_exit_song );
		}
	}

	else do_bad_key_sound();

	new_key = 0;
} 




//  end of file 


