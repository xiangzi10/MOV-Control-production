/* *********************************************************************** */
/*                                                                         */
/*                             S t a t s . C                               */
/*                                                                         */
/*  This file provides routines and variables that support the statistics  */
/*  monitoring and maintenance routines.                                   */
/*                                                                         */
/* *********************************************************************** */

#define FILE_Stats_C

#include "MyDefs.h"
#include "LegacyMain.h"
#include "FryrMode.h"
#include "Products.h"
#include "SysParms.h"
#include "DefXxxxx.h"
#include "Analog.h"      /*  Analog inputs -- used to validate high tmps  */
#include "Display.h"     //  "stable display right now" flag
#include "CookMode.h"
#include "Misc.h"
#include "Prog.h"
#include "Errors.h"
#include "tk_TimeKeeper.h"    // Access to time-of-day variables
#include "Stats.h"
#include "eeFileIo.h"
#include "Filter.h"
#include "DigInp.h"
#include "OutpCtrl.h"
#include "PwrOnOff.h"
#include "ActivityLog.h"


/*  T E X T   a n d   M E S S A G E S  */


/*  V A R I A B L E   D E C L A R A T I O N S    */

uint8_t  stats1_status __attribute__((section(".battBup_noinit")));
uint8_t  stats2_status __attribute__((section(".battBup_noinit")));
uint8_t  stats3_status __attribute__((section(".battBup_noinit")));

stats1_type  stats1 __attribute__((section(".battBup_noinit")));   //  Monitored stats: hours, high tmps, etc.
stats2_type  stats2 __attribute__((section(".battBup_noinit")));   //  Cooking Stats: cook counts, last load, etc.
stats3_type  stats3 __attribute__((section(".battBup_noinit")));   //  Event stats: Filters, resets, errors, etc.

uint16_t  stats_cdate __attribute__((section(".battBup_noinit")));           //  Compressed date (century day):  "Jan 1, 2000" = 1, etc.
uint8_t  stats_day_of_the_week __attribute__((section(".battBup_noinit"))); //  0 = Sunday, 6 = Saturday

uint16_t  stats_save_delay_tmr_1hz __attribute__((section(".battBup_noinit")));	//  1 Hz countdown timer, stops at 0.
                                           		//  Writes to EE held off while timer > 0.

//  Real-time Event counts
uint8_t  rt_pwr_up_cnt __attribute__((section(".battBup_noinit")));     

uint8_t  rt_sys_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
uint8_t  rt_cook_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
uint8_t  rt_stats_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
uint8_t  rt_prod_ram_fade_cnt __attribute__((section(".battBup_noinit")));     

uint8_t  rt_ram_data_trashed_cnt __attribute__((section(".battBup_noinit")));
uint8_t  rt_data_total_loss_cnt __attribute__((section(".battBup_noinit")));

uint8_t  rt_user_init_cnt __attribute__((section(".battBup_noinit")));
uint8_t  rt_auto_init_cnt __attribute__((section(".battBup_noinit")));


//  " L a s t   L o a d " :   This is the record (one for each timer) that is kept updated 
//  in real time by the cook mode routines.  When the cook cycle is stopped, the 
//  "st_update_cook_cycle_stats()" copies this data into the stats2.last_load[x] record.
//  These arrays are indexed by Timer Position: 0..3 (LTmr1=0, LTrm2=1, RTmr1=2, RTmr2=3)
last_load_type  rt_last_load[4] __attribute__((section(".battBup_noinit")));      


//  These variables indicate the TIMER INDEX of the last load cooked overall,
//  the index of the last load cooked on the left side, and the index of the
//  last load cooked on the right side.  These variables are always updated at
//  the start of a cook cycle, whether operating in SplitVat or FullVat mode.
//  (ie Full Vat still cooks left side and right side)
uint8_t rt_last_load_overall_index __attribute__((section(".battBup_noinit"))); //  Which cook timer (0..3) was started most recently
uint8_t rt_last_load_left_index __attribute__((section(".battBup_noinit")));    //  Which timer was started most recently on left side
uint8_t rt_last_load_right_index __attribute__((section(".battBup_noinit")));   //  Which timer was started most recently on right side


//  We will keep a running average of temperatures during cook cycles...
uint8_t  rt_need_to_update_avg_tmp[4] __attribute__((section(".battBup_noinit")));   //  Update once per second -- interrupt driven
int32_t  rt_avg_tmp_accumulator[4] __attribute__((section(".battBup_noinit")));      //  Accumulator for temperature sum
uint16_t  rt_avg_tmp_samples[4] __attribute__((section(".battBup_noinit")));          //  Number of samples in the accumulator

//  Also track how long cycle beeps "DONE" before being acknowledged
//  (Reset to 0 by cook routines at EOC, incr by 16hz interrupt)
uint16_t  rt_eoc_clk_16hz[4] __attribute__((section(".battBup_noinit")));


//  Run-time Record temperatures
int16_t   rt_highest_left_oil_tmp_f __attribute__((section(".battBup_noinit")));
int16_t   rt_highest_right_oil_tmp_f __attribute__((section(".battBup_noinit")));
int16_t   rt_highest_cpu_tmp_f __attribute__((section(".battBup_noinit")));

//  "Delayed" high tmps -- we'll wait one extra sampling period before entering high tmps into the record book
//  -- just to see if the probe we're monitoring is on its way to an error condition... 
int16_t   d_rt_highest_left_oil_tmp_f __attribute__((section(".battBup_noinit")));
int16_t   d_rt_highest_right_oil_tmp_f __attribute__((section(".battBup_noinit")));
int16_t   d_rt_highest_cpu_tmp_f __attribute__((section(".battBup_noinit")));


//  Run-time 10Hz accumulators -- updated each time output driver updated
uint8_t  rt_pwr_live_10ths_accum __attribute__((section(".battBup_noinit")));        //  CPU running hours

uint8_t  rt_left_melt_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_cook_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_idle_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_filter_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_heat_10ths_accum __attribute__((section(".battBup_noinit")));

uint8_t  rt_right_melt_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_cook_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_idle_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_filter_time_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_heat_10ths_accum __attribute__((section(".battBup_noinit")));

uint8_t  rt_left_auto_add_oil_cnt __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_auto_add_oil_cnt __attribute__((section(".battBup_noinit")));

// Gas: fan and ignition stats.
uint8_t	rt_fan_on_10ths_accum __attribute__((section(".battBup_noinit")));

uint8_t	rt_left_ign_mod_on_10ths_accum __attribute__((section(".battBup_noinit")));
uint8_t	rt_right_ign_mod_on_10ths_accum __attribute__((section(".battBup_noinit")));

uint8_t	rt_left_pilot_try_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_left_fan_dropout_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_left_pilot_success_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_left_ign_mod_dropout_cnt __attribute__((section(".battBup_noinit")));

// >>> Add in later. cjv.
//uint8_t	rt_left_reset_ign_mod_cnt __attribute__((section(".battBup_noinit")));
//uint8_t	rt_left_esave_fan_off_10ths_accum __attribute__((section(".battBup_noinit")));

uint8_t	rt_right_pilot_try_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_right_fan_dropout_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_right_pilot_success_cnt __attribute__((section(".battBup_noinit")));
uint8_t	rt_right_ign_mod_dropout_cnt  __attribute__((section(".battBup_noinit")));

// >>> Add in later. cjv.
//uint8_t	rt_right_reset_ign_mod_cnt __attribute__((section(".battBup_noinit")));
//uint8_t	rt_right_esave_fan_off_10ths_accum __attribute__((section(".battBup_noinit")));

//  Day stats 
uint16_t  rt_day_left_pwr_on_10ths_accum __attribute__((section(".battBup_noinit"))); //  WORD size (incr to 3000 = 1 minute) -- used to incr day minutes
uint16_t  rt_day_right_pwr_on_10ths_accum __attribute__((section(".battBup_noinit"))); 

uint8_t  rt_left_vat_filtered_event_yn __attribute__((section(".battBup_noinit")));      //  Set to YES to signal user has filtered the oil
uint8_t  rt_right_vat_filtered_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has filtered the oil

uint8_t  rt_left_vat_filter_declined_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has declined "Filter Now" prompt
uint8_t  rt_right_vat_filter_declined_event_yn __attribute__((section(".battBup_noinit")));    //  Set to YES to signal user has declined "Filter Now" prompt

uint8_t  rt_left_vat_disposed_event_yn __attribute__((section(".battBup_noinit")));      //  Set to YES to signal user has disposed the oil
uint8_t  rt_right_vat_disposed_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has disposed the oil

uint8_t  rt_left_vat_recovery_test_event_yn __attribute__((section(".battBup_noinit")));       //  Set YES when we complete a recovery test.
uint8_t  rt_right_vat_recovery_test_event_yn __attribute__((section(".battBup_noinit")));      //  Stats routine will record time into daily stats.


//  R u n - T i m e   E r r o r   L o g g i n g 
//  Error conditions are logged via these real-time variables.
uint8_t  rt_left_err_event_yn __attribute__((section(".battBup_noinit")));           //  Set to YES to signal we have a new error to log
uint8_t  rt_left_err_event_code __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_err_event_letter __attribute__((section(".battBup_noinit")));
int16_t  rt_left_err_event_data __attribute__((section(".battBup_noinit")));
uint8_t  rt_left_err_event_global __attribute__((section(".battBup_noinit")));

uint8_t  rt_right_err_event_yn __attribute__((section(".battBup_noinit"))); 
uint8_t  rt_right_err_event_code __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_err_event_letter __attribute__((section(".battBup_noinit")));
int16_t  rt_right_err_event_data __attribute__((section(".battBup_noinit")));
uint8_t  rt_right_err_event_global __attribute__((section(".battBup_noinit")));

/* +++++++++++++  S t a t s N V R a m   D a t a S e g   ++++++++++++++++++
*  In order to preserve these variables through power interruptions, and 
*  perhaps even through software upgrades, they are assigned specifically
*  to their own data segment.
*  +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory=dataseg(Stats_NVRam)



/*  " L o c a l "   V a r i a b l e s  */
/*  These variables are declared static to hide them from other     */
/*  routines, and to let us use simple names without fear of conflict  */
/*  from other routines.                                               */

static uint8_t i;


/* ++++++++++  e n d   o f   S t a t s N V R a m   d a t a s e g  +++++++++++ */



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++   C o d e S e g   +++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */


/* ************************************************************************* */
/* ***********************   S T A T I S T I C S   ************************* */
/* ************************************************************************* */


//---------------------------------------------------------------------------------------
//  c a l c d _ s t a t s 1 _ c h e c k v a l u e
//
//  This routine calculates the checkvalue for the ram-based "stats" record and returns
//  the calculated value to the caller.
//
//  The "checkvalue" field must always be the first field (word) in the stats record.
//  This routine uses a byte pointer to calculate the checkvalue of individual bytes in
//  the record starting 2 bytes after the start of the record, up to the end of the record.
//---------------------------------------------------------------------------------------
static uint16_t calcd_stats1_checkvalue( stats1_type *stats1_ptr )
{

	//  Skip the stats1.chkvalue field by starting 2 bytes past the start of the record
	return(  calcd_checkvalue( ((uint8_t*)stats1_ptr)+2, sizeof(stats1_type)-2 )  );
	
}

//---------------------------------------------------------------------------------------
//  c a l c d _ s t a t s 2 _ c h e c k v a l u e
//
//---------------------------------------------------------------------------------------
static uint16_t calcd_stats2_checkvalue( stats2_type *stats2_ptr )
{

	//  Skip the stats2.chkvalue field by starting 2 bytes past the start of the record
	return(  calcd_checkvalue( ((uint8_t*)stats2_ptr)+2, sizeof(stats2_type)-2 )  );
	
}

//---------------------------------------------------------------------------------------
//  c a l c d _ s t a t s 3 _ c h e c k v a l u e
//
//---------------------------------------------------------------------------------------
static uint16_t calcd_stats3_checkvalue( stats3_type *stats3_ptr )
{

	//  Skip the stats3.chkvalue field by starting 2 bytes past the start of the record
	return(  calcd_checkvalue( ((uint8_t*)stats3_ptr)+2, sizeof(stats3_type)-2 )  );
	
}


/*-----------------------------------------------------------------------------------------------------------
 *  s t _ a d d _ i t e m _ t o _ e r r o r _ l o g 
 *
 *  This routine adds another entry to the error log, shifting all existing entries down one position,
 *  and discarding the oldest entry, if necessary.  The Error code and subcode passed here are entered
 *  into the log, with the current "pwr live" running hours.
 *
 *  Normal error codes are automatically entered into the log by the "add_rt_accums_to_stats_record"
 *  routine below.  The error detection code puts the current error code into the "rt_err_event_yn",
 *  etc., to signal when an error has occurred.
 *
 *  However, other routines may directly record items into the error log by calling this routine and
 *  using a special error code and subcode to identify the event they are logging.  For example, the
 *  error code "0" is a special case value for the E-log display routine: if the error code == 0,
 *  the E-log display routine will display a predefined text string, as selected by the error subcode
 *  value.  Error code = 0 & subcode = 0 is used to identify "empty" slots in the log, and will result
 *  in just dashes being displayed.  But error code = 0 and subcode = 1, for example, could be used to
 *  log some particular event, like when the user performs an "initialize" function, or when the 
 *  controller signals a slow heat-up warning, etc., to the user.
 *-----------------------------------------------------------------------------------------------------------*/
void st_add_item_to_err_log( uint8_t left_right_vat, uint8_t e_code, uint8_t e_letter, int16_t e_data )
     {                        //  left_right = 'L'eft, 'R'ight, or ' ' (blank) for global)

     /*  L O G   T H E   E R R O R   C O D E S   &   T I M E S T A M P  */
     /*  The newest log record always goes into slot 0.  Shift all records one position down...  */
     memmove( &stats3.err_log[1], &stats3.err_log[0], (NUM_ERR_LOG_RECS-1)*sizeof(err_log_type) );

     stats3.err_log[0].left_right = left_right_vat;   //  'L'eft, 'R'ight, or ' ' (blank) for global
     //  Record the current timestamp.  
     stats3.err_log[0].cdate = tod_cdate;    //  "century day": day number since Jan 1, 2000
     stats3.err_log[0].ctime = tod_ctime;    //  Time of day: number of sec's since midnight, div by 2
     //  Record the error code & subcode 
     stats3.err_log[0].code = e_code;
     stats3.err_log[0].letter = e_letter;
     stats3.err_log[0].data = e_data;

     //  Note this as "updated".  Next regular stats update will finish with
     //  real checkvalue, and will set status = "ok / unsaved"
     stats3.checkvalue = CHECKVALUE_PLACEHOLDER;
     stats3_status = ST_MODIFIED;
     }



// --------------------------------------------------------------------------------------
//  s t _ u p d a t e _ c o o k _ c y c l e _ s t a t s
//
//  This function updates the various cook cycle stats at the end of a cook cycle.
//  These are the stats in the "stats2" record, and include daily and usage cook counts,
//  cook "stop" counts, daily "quit early" counts, etc.
//
//  NOTE: Cook Counts are indexed by prod_btn_num, 0..9, NOT by product number 0..39
// --------------------------------------------------------------------------------------
void st_update_cook_cycle_stats( const uint8_t prod_btn_num, const uint8_t stop_code,
                                 const uint8_t left_right_vat, const uint8_t tmr_posn )
                                 //  tmr_posn = 0..3: 
                                 //  0=Left Tmr1, 1=Left Tmr2, 2=Right Tmr1, 3=Right Tmr2
     {
     //  Just Stopped a cook cycle!  We'll be updating lots of "stats2" values.

     //  C o o k   C o u n t s
     //  NOTE: Cook counts, etc., are maintained for each of the 10 product *buttons*,
     //  not for each of the 40 products!  The "prod_btn_num" index passed here is a
     //  number 0..9 corresponding to control panel product buttons #1..#10.  If we are
     //  cooking product #35, but it is assigned to front-panel button #4, then the index
     //  passed here should be '3' (ie button #4 converted to zero-based 0..9 index).

     //  'a' = stopped in first 30 seconds,  'b' = after 30, more than 30 remain
     //  'c' = in last 30 seconds,   'd' = stopped when beeping "done".
     switch ( stop_code )
          {
          case 'a':  stats2.stop_cnt_a++;  break;
          case 'b':  stats2.stop_cnt_b++;  break;
          case 'c':  stats2.stop_cnt_c++;  break;
          case 'd':  stats2.stop_cnt_d++;  break;
          }
          
     //  Track how many cycles canceled early each day (in first 30 seconds).
     //  (Note: We can't cancel a cook cycle after the first 30 seconds.)
     if ( stop_code == 'a' )
          {
          stats2.day_cook_quit_early_cnt[stats_day_of_the_week]++;
          stats2.usage_cook_quit_early_cnt++;
          }

     //  C o o k   C o u n t s
     //  Count all cook cycles EXCEPT those canceled in the "just started" phase (first 30 seconds)
     //  (Note: we don't hold off here during Clock Set mode -- if we do, this cook
     //   count would be lost.  Better to throw the count in on current day...)
     if ( stop_code != 'a' )
          {
          //  Also increment the Daily cook counts
          //  (Note: prod_btn_num is an index 0..9, corresponding to buttons #1 to #10)
          stats2.day_cook_cnt[stats_day_of_the_week][prod_btn_num]++;
          //  For DAY cook counts, don't roll over -- stop at 255...
          if ( stats2.day_cook_cnt[stats_day_of_the_week][prod_btn_num] == 0)
               stats2.day_cook_cnt[stats_day_of_the_week][prod_btn_num]--;
               
          //  Increment the "Usage" cook count (medium term accum)
          stats2.usage_cook_cnt[prod_btn_num]++;

          //  Increment the long-term cook count for this product
          stats2.prod_cook_cnt[prod_btn_num]++;

          //  Increment the "Vat Total Cook Counts" values
          if ( left_right_vat == 'L' )
               {
               stats2.day_left_vat_cook_cnt[stats_day_of_the_week]++;
               stats2.usage_left_vat_cook_cnt++;
               stats2.left_vat_cook_cnt++;
               }
          else {
               stats2.day_right_vat_cook_cnt[stats_day_of_the_week]++;
               stats2.usage_right_vat_cook_cnt++;
               stats2.right_vat_cook_cnt++;
               }
          }
     
     //  L a s t   L o a d 
     //  Copy the final "last load" data from the cook-mode maintained "rt_last_load" data
     //  NOTE: stats.last_load data IS NOT updated during the cook cycle!  Only updated
     //  from the rt_last_load info here at the END of the cook cycle.  (This would give
     //  us the option to *not* save for cook cycles stopped after just a few seconds --
     //  keep last "real" cycle.  Also, save numerous chksum recalcs on stats2 record.)
     //  Display routines should reference "rt_last_load[i]" whenever cm_cooking_right_now is TRUE.
     stats2.last_load[tmr_posn] = rt_last_load[tmr_posn];

     //  Calculate the new checkvalue, set "need to save" for next periodic save (2 hrs)
     stats2.checkvalue = calcd_stats2_checkvalue( &stats2 );
     stats2_status = ST_OK_UNSAVED;

     }



/*-----------------------------------------------------------------------------
*  r e s e t _ s t a t s _ r t _ a c c u m s
*
*  This routine simply resets all the "run-time" statistics accumulators 
*  to "empty" values (zero accumulations).
*-----------------------------------------------------------------------------*/
static void reset_stats_rt_accums( void )
     {
     /*  Run-time counts  */
     rt_pwr_up_cnt = 0;
    
     /*  Ram fade counts  */
     rt_sys_ram_fade_cnt = 0;
     rt_cook_ram_fade_cnt = 0;
     rt_prod_ram_fade_cnt = 0;
     rt_stats_ram_fade_cnt = 0;

     rt_ram_data_trashed_cnt = 0;
     rt_data_total_loss_cnt = 0;

     rt_user_init_cnt = 0;
     rt_auto_init_cnt = 0;

     //  We have an array of 4 "last load" records -- one for each timer position
     memset( &rt_last_load, 0, sizeof(rt_last_load) );
     rt_last_load_overall_index = 0;
     rt_last_load_left_index = 0;
     rt_last_load_right_index = 2;

     //  Error log / count
     rt_left_err_event_yn = YN_NO;
     rt_left_err_event_code = 0;
     rt_left_err_event_letter = ' ';
     rt_left_err_event_data = 0;
     rt_right_err_event_yn = YN_NO;
     rt_right_err_event_code = 0;
     rt_right_err_event_letter = ' ';
     rt_right_err_event_data = 0;

     //  Run-time hours 10ths accumulators 
     rt_pwr_live_10ths_accum = 0;

     rt_left_melt_time_10ths_accum = 0;
     rt_left_cook_time_10ths_accum = 0;
     rt_left_idle_time_10ths_accum = 0;
	  rt_left_filter_time_10ths_accum = 0;
     rt_left_heat_10ths_accum = 0;

     rt_right_melt_time_10ths_accum = 0;
     rt_right_cook_time_10ths_accum = 0;
     rt_right_idle_time_10ths_accum = 0;
	  rt_right_filter_time_10ths_accum = 0;
     rt_right_heat_10ths_accum = 0;

     rt_left_auto_add_oil_cnt = 0;
     rt_right_auto_add_oil_cnt = 0;

     //  LVG fan and gas ignition stats:
	  // -----------------------------------------------------------------------------		
	  rt_fan_on_10ths_accum = 0;
	  
	  rt_left_ign_mod_on_10ths_accum = 0;
	  rt_right_ign_mod_on_10ths_accum = 0;
	  
	  rt_left_pilot_try_cnt = 0;
	  rt_left_fan_dropout_cnt = 0;
	  rt_left_pilot_success_cnt = 0;
	  rt_left_ign_mod_dropout_cnt = 0;
	  
	  rt_right_pilot_try_cnt = 0;
	  rt_right_fan_dropout_cnt = 0;
	  rt_right_pilot_success_cnt = 0;
	  rt_right_ign_mod_dropout_cnt = 0;
	  // -----------------------------------------------------------------------------		
	  
	  //  Day stats (also used for "Usage" stats)
     rt_day_left_pwr_on_10ths_accum = 0;
     rt_day_right_pwr_on_10ths_accum = 0;

     rt_left_vat_filtered_event_yn = YN_NO;
     rt_right_vat_filtered_event_yn = YN_NO;

     rt_left_vat_filter_declined_event_yn = YN_NO;
     rt_right_vat_filter_declined_event_yn = YN_NO;

     rt_left_vat_disposed_event_yn = YN_NO;
     rt_right_vat_disposed_event_yn = YN_NO;

     rt_left_vat_recovery_test_event_yn = YN_NO;
     rt_right_vat_recovery_test_event_yn = YN_NO;
     
     //  Run-time Record temperatures -- Reset to 0's 
     rt_highest_left_oil_tmp_f = 0;
     rt_highest_right_oil_tmp_f = 0;
     rt_highest_cpu_tmp_f = 0;

     d_rt_highest_left_oil_tmp_f = 0;
     d_rt_highest_right_oil_tmp_f = 0;
     d_rt_highest_cpu_tmp_f = 0;
}


/*---------------------------------------------------------------------------------------
*  s t _ r e s e t _ u s a g e _ d a t a
*
*  This routine simply resets all of the "Usage" data in the stats record to "empty" 
*  values, then updates the checkvalues and requests saves for each of the stats records.
*--------------------------------------------------------------------------------------*/
void st_reset_usage_data( void )
     {
     //  Reset all of the usage data
     stats1.usage_left_pwr_on_hours = 0;
     stats1.usage_left_pwr_on_minutes = 0;
     stats1.usage_right_pwr_on_hours = 0;
     stats1.usage_right_pwr_on_minutes = 0;
     stats1.usage_left_auto_add_oil_cnt = 0;
     stats1.usage_right_auto_add_oil_cnt = 0;
     stats1_status = ST_MODIFIED;

     //  Zero-out every byte in the usage cook count arrays
     memset( &stats2.usage_cook_cnt[0], 0, sizeof(stats2.usage_cook_cnt) );
     stats2.usage_cook_quit_early_cnt = 0;
     stats2.usage_left_vat_cook_cnt = 0;
     stats2.usage_right_vat_cook_cnt = 0;

     stats2_status = ST_MODIFIED;

     //  Indicate the day that this "Usage" data got reset
     stats3.usage_left_vat_filtered_cnt = 0;
     stats3.usage_right_vat_filtered_cnt = 0;
     stats3.usage_left_vat_filter_declined_cnt = 0;
     stats3.usage_right_vat_filter_declined_cnt = 0;
     stats3.usage_left_vat_disposed_cnt = 0;
     stats3.usage_right_vat_disposed_cnt = 0;
     stats3.usage_since_cdate = tod_cdate;
     stats3.usage_since_ctime = tod_ctime;
     stats3_status = ST_MODIFIED;

     //  Finally, update the checkvalue for the stats record, update satus, save...
     st_finish_stats_updates_and_save( 0 );      //  0 ==> Immediate save
     
     //  Log this "reset usage" into the activity log
     alog_add_to_activity_log( 0, log_USAGE_RESET, 0, 0 );
     }


/*---------------------------------------------------------------------------------------
 *  s t _ r e s e t _ a l l _ s t a t s _ a n d _ s a v e 
 *
 *  This routine simply resets the entire stats record to "empty" values, updates the 
 *  checkvalues, and requests a save of the stats record.  It also resets all the
 *  "run time" (rt_xxx) accumulators.
 *-------------------------------------------------------------------------------------*/
void st_reset_all_stats_and_save( void )
     {
     //  Reset the run-time accumulators
     reset_stats_rt_accums();

     //  Zero-out *every* byte in the stats record... (including Usage data)
     memset( &stats1, 0, sizeof(stats1) );
     memset( &stats2, 0, sizeof(stats2) );
     memset( &stats3, 0, sizeof(stats3) );
     stats1_status = ST_MODIFIED;
     stats2_status = ST_MODIFIED;
     stats3_status = ST_MODIFIED;

     //  Note what version of the record (structure) this is
     stats3.stats_version = CURRENT_STATS_VERSION;

     //  Note when this reset was performed
     stats3.reset_cdate = tod_cdate;
     stats3.reset_ctime = tod_ctime;

     //  Also, the "Usage" data got reset
     stats3.usage_since_cdate = tod_cdate;
     stats3.usage_since_ctime = tod_ctime;

     //  Also save the "last update" date and time (whether date is "validated" or not...)
     stats1.last_upd_cdate = tod_cdate;
     stats1.last_upd_ctime = tod_ctime;


     //  Finally, update the checkvalue for the stats record, update status, save...
     st_finish_stats_updates_and_save( 0 );      //  0 ==> Immediate save
     
     //  Also, reset the "most recent" Recovery Test info
     left_vat.last_recovery_test_secs = 0;
     right_vat.last_recovery_test_secs = 0;

     //  Log this "reset usage" into the activity log
     alog_add_to_activity_log( 0, log_USAGE_RESET, 0, 0 );
     
     //  Log this "reset stats" into the activity log
     alog_add_to_activity_log( 0, log_STATS_RESET, 0, 0 );

     }


//---------------------------------------------------------------------------------------
//  s t _ f i n i s h _ s t a t s _ u p d a t e s _ a n d _ s a v e
//
//  Finish checkvalue calculations, as needed, and update status' to OK_UNSAVED.
//  Set the "save delay timer" to the specified value, except if save_delay_secs
//  passed here is a negative value, leave the running delay timer as is.
//---------------------------------------------------------------------------------------
void st_finish_stats_updates_and_save( int16_t save_delay_secs )
     {
     if ( stats1_status == ST_MODIFIED )
          {
          stats1.checkvalue = calcd_stats1_checkvalue( &stats1 );
          stats1_status = ST_OK_UNSAVED;
          }

     if ( stats2_status == ST_MODIFIED )
          {
          stats2.checkvalue = calcd_stats2_checkvalue( &stats2 );
          stats2_status = ST_OK_UNSAVED;
          }

     if ( stats3_status == ST_MODIFIED )
          {
          stats3.checkvalue = calcd_stats3_checkvalue( &stats3 );
          stats3_status = ST_OK_UNSAVED;
          }

     //  If negative value passed here, leave save delay timer as is.
     //  Else load the save delay timer (could be '0', for immediate save to eeprom)
     if ( save_delay_secs >= 0 )
          stats_save_delay_tmr_1hz = save_delay_secs;
     }


//---------------------------------------------------------------------------------------
//  v a l i d a t e _ s t a t s _ r t _ a c c u m s
//
//  This routine validates the current values in the "run-time" statistics
//  accumulators.  Values may be altered or reset where appropriate.
//---------------------------------------------------------------------------------------
static void validate_stats_rt_accums( void )
     {

     //  For ANY non-zero value in rt_pwr_up_cnt, the "add_rt_accums" routine will ONLY
     //  add 1 to the stats record count, and will reset rt_pwr_up_cnt to 0.  No real 
     //  need to validate/fix value of rt_pwr_up_cnt here.

     //  Run-time Record temperatures -- Shouldn't be much higher than the current
     //  temperature values.  If too high, simply reset to 0.  If this is a legitimate
     //  high temp value we will be seeing it again right away -- we'll get it next
     //  update cycle...  (i.e. If high from last cycle more than 4 deg above current,
     //  reset the rt_high value to 0 so it won't go into stats record)
     if ( rt_highest_left_oil_tmp_f > rtd[LEFT_TMP].user_value+4 )
          rt_highest_left_oil_tmp_f = 0;

     if ( rt_highest_right_oil_tmp_f > rtd[RIGHT_TMP].user_value+4 )
          rt_highest_right_oil_tmp_f = 0;

     if ( rt_highest_cpu_tmp_f > cpu_tmp.user_value+4 )
          rt_highest_cpu_tmp_f = 0;
     }


//---------------------------------------------------------------------------------------
//  a d d _ r t _ a c c u m s _ t o _ s t a t s _ r e c o r d
//
//  This routine shifts the accumulated data from the run-time accumulators to
//  the stats record, reduces or resets the accumulators as necessary,
//  and updates the checkvalue for the stats record.
//---------------------------------------------------------------------------------------
static void add_rt_accums_to_stats_record( void )
{
	//  We'll be updating plenty of values in stats1 record.  Stats2 and Stats3
	//  status get set to "modified" only if we actually update them...
	stats1_status = ST_MODIFIED;
	
	//  IF WE HAVE A "RELIABLE" DATE AND TIME, record the current date and time of this
	//  stats record update.  We validate the date and time at the end of the power up
	//  delay.  Don't update the stats.last_upd_date and time here until we finish the
	//  power up delay.
	if ( pwr_up_delay == FALSE )
	{
		stats1.last_upd_cdate = tod_cdate;      //  "century day" day number since Jan 1, 2000
		stats1.last_upd_ctime = tod_ctime;      //  time of day: number of twosec's since midnight
	}
	
	//  T o D   C l o c k - r e l a t e d :  Skip if user is presently in clock set mode!
	//  (i.e. if user is presently changing date and time, we'll keep working with old 
	//  tod values saved into the stats record just before user entered Clock Set mode.)
	if ( prog_mode_active != CLOCK_SET_MODE )  
	{
		//  Calculate "logical" day of the week for daily stats accumulation.  This
		//  might not match the real day of the week: the first few hours after midnight
		//  might be included with the previous day.  For example, 12:00AM to 2:00AM
		//  Tuesday might be accumulated as Monday data (since it is the tail end of
		//  the Monday night shift).
		if ( tod_ctime >= sys2.begin_new_day_ctime )
		{
			//  After 3:00AM (ex.), "stats day" is always the same as the real day
			stats_cdate = tod_cdate;
			stats_day_of_the_week = tod_day_of_the_week;
		}
	  	else 
		{
			//  Else we are in early morning hours (just after midnight).
			//  Actual date we are accumulating for is essentially "today - 1".
			stats_cdate = tod_cdate - 1;
			//  Also need to back up to prev day-of-the-week.  If early Sunday (0),
			//  keep accum as Saturday (6);  Else just back up one day.
			if ( tod_day_of_the_week == 0 )
			     stats_day_of_the_week = 6;    
			else stats_day_of_the_week = tod_day_of_the_week - 1;
		}
	
		//  R e s e t   D a i l y   A c c u m u l a t o r s ?
		//  Did we just roll over to a new logical day?  Or possibly the same
		//  day-of-the-week as before but this is a new week (i.e. fryer only plugged
		//  in on Fridays, should reset each new Friday)
		//
		//  We know what bin (day) we should be accumulating into.  If the existing
		//  *date* for that bin does not match our present stats date, we need to reset
		//  the bin and install the new date.
		if ( stats3.day_cdate[stats_day_of_the_week] != stats_cdate )
		{
			//  New Day!  Reset daily totals for the new day
			stats1.day_left_pwr_on_minutes[stats_day_of_the_week] = 0;
			stats1.day_right_pwr_on_minutes[stats_day_of_the_week] = 0;
			stats1.day_left_auto_add_oil_cnt[stats_day_of_the_week] = 0;
			stats1.day_right_auto_add_oil_cnt[stats_day_of_the_week] = 0;
			
			for ( i = 0; i <= MAX_PROD_BTN_NUM; i++ ) 
			{
				stats2.day_cook_cnt[stats_day_of_the_week][i] = 0;
			}
			stats2.day_left_vat_cook_cnt[stats_day_of_the_week] = 0;
			stats2.day_right_vat_cook_cnt[stats_day_of_the_week] = 0; 
			stats2.day_cook_quit_early_cnt[stats_day_of_the_week] = 0;
			stats2_status = ST_MODIFIED;
			
			stats3.day_cdate[stats_day_of_the_week] = stats_cdate;
			stats3.day_left_vat_filtered_cnt[stats_day_of_the_week] = 0;
			stats3.day_right_vat_filtered_cnt[stats_day_of_the_week] = 0;
			stats3.day_left_vat_filter_declined_cnt[stats_day_of_the_week] = 0;
			stats3.day_right_vat_filter_declined_cnt[stats_day_of_the_week] = 0;
			stats3.day_left_vat_disposed_cnt[stats_day_of_the_week] = 0;
			stats3.day_right_vat_disposed_cnt[stats_day_of_the_week] = 0;
			stats3_status = ST_MODIFIED;
			
			//  Advanced Programming Features disabled at each hard power up.
			//  In case of 24-hour store, however, we will also disable features
			//  each time we start a new day.  Otherwise, advanced features would
			//  stay active perpetually for 24-hour stores.
			prog_advanced_features_active = FALSE;
		}
	}

	// ----------------------  T I M E   A C C U M U L A T O R S  ----------------------
	//  Running hours "10ths" accumulators.  Each 10 accummulated is one more second of
	//  "on time" for the stats record.  Note: we could accumulate several seconds of data
	//  between updates, especially during the power up delay sequence.
	
	//  +++ Disable interrupts for a moment +++  The 10ths accumulators are incremented
	//  within the 300Hz interrupt-driven "update_io_board_outp_drvrs_300hz" routine. 
//     disable_interrupt();																															 >>> Removed for now to get ARM code running.  cjv.

	//  R u n n i n g   " P w r   L i v e "   H o u r s 
	while ( rt_pwr_live_10ths_accum >= 10 )
	{
		// Accumulate another second of pwr-on time
		rt_pwr_live_10ths_accum = rt_pwr_live_10ths_accum - 10;
		stats1.pwr_live_secs++;
	}
	
	//  L e f t   S i d e   M o d e   t i m e s :
	//  Melt mode, Cook mode, Standby_Idle mode, Filter mode...
	while ( rt_left_melt_time_10ths_accum >= 10 )
	{
		rt_left_melt_time_10ths_accum -= 10;
		stats1.left_melt_secs++;
	}
	while ( rt_left_cook_time_10ths_accum >= 10 )
	{
		rt_left_cook_time_10ths_accum -= 10;
		stats1.left_cook_secs++;
	}
	while ( rt_left_idle_time_10ths_accum >= 10 )    // IDLE ADDED: 2/1/2013 JLD
	{
		rt_left_idle_time_10ths_accum -= 10;        // IDLE ADDED: 2/1/2013 JLD
		stats1.left_idle_secs++;                    // IDLE ADDED: 2/1/2013 JLD
	}
	// Keeps track of time in oil mgmt modes.
	while ( rt_left_filter_time_10ths_accum >= 10 )
	{
		rt_left_filter_time_10ths_accum -= 10;
		stats1.left_filter_secs++;
	}
	
	//  R i g h t   S i d e   M o d e   t i m e s :
	//  Melt mode, Cook mode, Standby_Idle mode, Filter mode...
	while ( rt_right_melt_time_10ths_accum >= 10 )
	{
		rt_right_melt_time_10ths_accum -= 10;
		stats1.right_melt_secs++;
	}
	while ( rt_right_cook_time_10ths_accum >= 10 )
	{
		rt_right_cook_time_10ths_accum -= 10;
		stats1.right_cook_secs++;          
	}
	while ( rt_right_idle_time_10ths_accum >= 10 )   // IDLE ADDED: 2/1/2013 JLD
	{
		rt_right_idle_time_10ths_accum -= 10;       // IDLE ADDED: 2/1/2013 JLD
		stats1.right_idle_secs++;                   // IDLE ADDED: 2/1/2013 JLD
	}
	// Keeps track of time in oil mgmt modes.
	while ( rt_right_filter_time_10ths_accum >= 10 )
	{
		rt_right_filter_time_10ths_accum -= 10;
		stats1.right_filter_secs++;          
	}

	//  A u t o   A d d   O i l   P u l s e s ?
	if ( rt_left_auto_add_oil_cnt > 0 )   
	{
		stats1.day_left_auto_add_oil_cnt[stats_day_of_the_week] += rt_left_auto_add_oil_cnt;
		stats1.usage_left_auto_add_oil_cnt += rt_left_auto_add_oil_cnt;
		rt_left_auto_add_oil_cnt = 0;
	}
	if ( rt_right_auto_add_oil_cnt > 0 )   
	{
		stats1.day_right_auto_add_oil_cnt[stats_day_of_the_week] += rt_right_auto_add_oil_cnt;
		stats1.usage_right_auto_add_oil_cnt += rt_right_auto_add_oil_cnt;
		rt_right_auto_add_oil_cnt = 0;
	}


     //  +++ Briefly enable interrupts so we don't hold off anything too long +++ 
//     enable_interrupt();																																	 >>> Removed for now to get ARM code running.  cjv.
//     i++;      //  dummy operation: need at least 1 instr in between CLI & SEI
//     disable_interrupt();																																 >>> Removed for now to get ARM code running.  cjv.

	//  D a i l y / U s a g e   P w r   O n   h o u r s 
	//  Increment today's pwr on minutes every time we accumulate 600 10ths
	//  (i.e. 60 seconds * 10 hz)  But DON'T do anything here if day-of-the-week is
	//  invalid, or if user is setting date/time right now.
	if ( (stats_day_of_the_week <= 6) && (prog_mode_active != CLOCK_SET_MODE)  )
	{
		if ( rt_day_left_pwr_on_10ths_accum >= 600 )
		{
			stats1.day_left_pwr_on_minutes[stats_day_of_the_week]++;
			stats1.usage_left_pwr_on_minutes++;
			if ( stats1.usage_left_pwr_on_minutes >= 60 )  
			{
				stats1.usage_left_pwr_on_minutes -= 60;
				stats1.usage_left_pwr_on_hours++;
			}
			rt_day_left_pwr_on_10ths_accum -= 600;
		}
	
		if ( rt_day_right_pwr_on_10ths_accum >= 600 )
		{
			stats1.day_right_pwr_on_minutes[stats_day_of_the_week]++;
			stats1.usage_right_pwr_on_minutes++;
			if ( stats1.usage_right_pwr_on_minutes >= 60 )  
			{
				stats1.usage_right_pwr_on_minutes -= 60;
				stats1.usage_right_pwr_on_hours++;
			}
			rt_day_right_pwr_on_10ths_accum -= 600;
		}
	}
	// -------------------------  O u t p u t s   U s a g e  ---------------------------

	//  ----- Left-side Heat output usage ----- 
	while ( rt_left_heat_10ths_accum >= 10 )
	{
		//  Accumulate another second of heat output "on" time
		rt_left_heat_10ths_accum -= 10;
		stats1.left_heat_on_secs++;
		
		//  If cooking right now, add another second of "heat_on_secs" time to the
		//  rt_last_load.  NOTE: This is updating the *rt* last load data --
		//  the official stats2.last_load is updated from rt_last_load at end of cycle!
		//  This can continue incrementing the rt_last_load heat  data long after the
		//  cook cycle has ended!  rt_last_load only reliable *during* the cook cycle
		//  -- snapshot copied into stats2.last_load at the moment the cook cycle ends.
		if ( left_vat.cooking_cnt > 0 )
		{
			//  If split vat, left side timers belong to left vat
			if ( sys1.fryer_type & ft_SPLIT_VAT )
		   {
		   	rt_last_load[0].heat_on_secs++;
		   	rt_last_load[1].heat_on_secs++;
		   }
		}
	}

	//  ----- Right-side Heat output usage ----- 
	while ( rt_right_heat_10ths_accum >= 10 )
	{
		//  Accumulate another second of heat output "on" time
		rt_right_heat_10ths_accum -= 10;
		stats1.right_heat_on_secs++;
		
		//  (See notes above)
		if ( right_vat.cooking_cnt > 0 )
		{
			//  If full vat, left side timers belong to right vat
			if ( !(sys1.fryer_type & ft_SPLIT_VAT) )
			{
				rt_last_load[0].heat_on_secs++;
				rt_last_load[1].heat_on_secs++;
			}
			//  Right side times always belong to right vat
			rt_last_load[2].heat_on_secs++;
			rt_last_load[3].heat_on_secs++;
		}                         
	}

	// LVG:  Ignition system output usage.
	
	if (sys1.fryer_type & ft_GAS )
	{
		// ON TIMES:
		
		while ( rt_fan_on_10ths_accum >= 10 )
		{
			//  Accumulate another second of heat output "on" time
			rt_fan_on_10ths_accum -= 10;
			stats1.draft_fan_on_secs++;
		}	
		
		while ( rt_left_ign_mod_on_10ths_accum >= 10 )
		{
			//  Accumulate another second of heat output "on" time
			rt_left_ign_mod_on_10ths_accum -= 10;
			stats1.left_ign_mod_on_secs++;
		}
		
		while ( rt_right_ign_mod_on_10ths_accum >= 10 )
		{
			//  Accumulate another second of heat output "on" time
			rt_right_ign_mod_on_10ths_accum -= 10;
			stats1.right_ign_mod_on_secs++;
		}
	
		// COUNTS:  Only allow 1 count each per accumulator period.
		
		// LEFT VAT.
		if ( rt_left_pilot_try_cnt > 0 )
		{
			stats1.left_pilot_try_cnt++;
			rt_left_pilot_try_cnt = 0;
		}
		if ( rt_left_pilot_success_cnt > 0 )
		{
			stats1.left_pilot_success_cnt++;
			rt_left_pilot_success_cnt = 0;
		}
		if ( rt_left_fan_dropout_cnt > 0 )
		{
			stats1.left_fan_dropout_cnt++;
			rt_left_fan_dropout_cnt = 0;
		}
		if ( rt_left_ign_mod_dropout_cnt > 0 )
		{
			stats1.left_ign_mod_dropout_cnt++;
			rt_left_ign_mod_dropout_cnt = 0;
		}
		
		// RIGHT VAT:
		if ( rt_right_pilot_try_cnt > 0 )
		{
			stats1.right_pilot_try_cnt++;
			rt_right_pilot_try_cnt = 0;
		}
		if ( rt_right_pilot_success_cnt > 0 )
		{
			stats1.right_pilot_success_cnt++;
			rt_right_pilot_success_cnt = 0;
		}
		if ( rt_right_fan_dropout_cnt > 0 )
		{
			stats1.right_fan_dropout_cnt++;
			rt_right_fan_dropout_cnt = 0;
		}
		if ( rt_right_ign_mod_dropout_cnt > 0 )
		{
			stats1.right_ign_mod_dropout_cnt++;
			rt_right_ign_mod_dropout_cnt = 0;
		}
	}

	//  +++ Enable interrupts again +++   
     //  Remaining stats values don't need interrupt protection.
//     enable_interrupt();																																		 >>> Removed for now to get ARM code running.  cjv.


	//  D a i l y / U s a g e   " F i l t e r e d "   c o u n t ,   " D e c l i n e d "   c o u n t
	//  If user just now filtered oil, increment today's "number of times filtered" cnt.
	//  (But not if day-of-the-week is invalid, or user is setting date/time right now)
	if ( (stats_day_of_the_week <= 6) && (prog_mode_active != CLOCK_SET_MODE)  )
	{
		//  Filter performed
		if ( rt_left_vat_filtered_event_yn == YN_YES )
		{
			stats3.day_left_vat_filtered_cnt[stats_day_of_the_week]++;
			stats3.usage_left_vat_filtered_cnt++;
			stats3_status = ST_MODIFIED;
			rt_left_vat_filtered_event_yn = YN_NO;
		}

		if ( rt_right_vat_filtered_event_yn == YN_YES )
		{
			stats3.day_right_vat_filtered_cnt[stats_day_of_the_week]++;
			stats3.usage_right_vat_filtered_cnt++;
			stats3_status = ST_MODIFIED;
			rt_right_vat_filtered_event_yn = YN_NO;
		}

		//  Filter declined: "Filter Now" "Yes/No" --> user selected "No"
		if ( rt_left_vat_filter_declined_event_yn == YN_YES )
		{
			stats3.day_left_vat_filter_declined_cnt[stats_day_of_the_week]++;
			stats3.usage_left_vat_filter_declined_cnt++;
			stats3_status = ST_MODIFIED;
			rt_left_vat_filter_declined_event_yn = YN_NO;
		}

		if ( rt_right_vat_filter_declined_event_yn == YN_YES )
		{
			stats3.day_right_vat_filter_declined_cnt[stats_day_of_the_week]++;
			stats3.usage_right_vat_filter_declined_cnt++;
			stats3_status = ST_MODIFIED;
			rt_right_vat_filter_declined_event_yn = YN_NO;
		}

		//  Dispose (discard oil) performed
		if ( rt_left_vat_disposed_event_yn == YN_YES )
		{
			stats3.day_left_vat_disposed_cnt[stats_day_of_the_week]++;
			stats3.usage_left_vat_disposed_cnt++;
			stats3_status = ST_MODIFIED;
			alog_add_to_activity_log( &left_vat, log_OIL_DISPOSED_CNT, 0, 0 );
			rt_left_vat_disposed_event_yn = YN_NO;
		}

		if ( rt_right_vat_disposed_event_yn == YN_YES )
		{
			stats3.day_right_vat_disposed_cnt[stats_day_of_the_week]++;
			stats3.usage_right_vat_disposed_cnt++;
			stats3_status = ST_MODIFIED;
			alog_add_to_activity_log( &right_vat, log_OIL_DISPOSED_CNT, 0, 0 );
			rt_right_vat_disposed_event_yn = YN_NO;
		}

		//  Recovery Test (time heat-up from 250�F to 300�F)
		//  NOTE: recov time MSB = 1 ==> recovery test was QUIT -- did not complete
		if ( rt_left_vat_recovery_test_event_yn == YN_YES )
		{
			stats3.day_left_recovery_test_secs[stats_day_of_the_week] = left_vat.last_recovery_test_secs; 
			stats3_status = ST_MODIFIED;
			rt_left_vat_recovery_test_event_yn = YN_NO; 
		}
		
		if ( rt_right_vat_recovery_test_event_yn == YN_YES )
		{
			stats3.day_right_recovery_test_secs[stats_day_of_the_week] = right_vat.last_recovery_test_secs;
			stats3_status = ST_MODIFIED;
			rt_right_vat_recovery_test_event_yn = YN_NO;
		}

	}

	//  -----------------------  E r r o r   E v e n t   L o g  ------------------------
	//  First of all, if Left and Right sides are both going to log the same global
	//  error, log just one copy of the global error & reset the flags for left & right.
	if ( (rt_left_err_event_yn == YN_YES) && (rt_right_err_event_yn == YN_YES)
			&& (rt_left_err_event_code == rt_right_err_event_code)
			&& (rt_left_err_event_global == TRUE) )
	{
		//  Increment the count that tracks how many error codes have been displayed.
		stats3.err_cnt++;
		stats3_status = ST_MODIFIED;
		st_add_item_to_err_log( ' ', rt_left_err_event_code, rt_left_err_event_letter,
												rt_left_err_event_data );
		//  reset the error event flags
		rt_left_err_event_yn = YN_NO;
		rt_right_err_event_yn = YN_NO;
	}

	//  LEFT: Do we have a new error event to log?
	if ( rt_left_err_event_yn == YN_YES )
	{
		//  Increment the count that tracks how many error codes have been displayed.
		stats3.err_cnt++;
		stats3_status = ST_MODIFIED;
		st_add_item_to_err_log( 'L', rt_left_err_event_code, rt_left_err_event_letter,
												rt_left_err_event_data );
		//  reset the error event flag
		rt_left_err_event_yn = YN_NO;
	}

	//  RIGHT: Do we have a new error event to log?
	if ( rt_right_err_event_yn == YN_YES )
	{
		//  Increment the count that tracks how many error codes have been displayed.
		stats3.err_cnt++;
		stats3_status = ST_MODIFIED;
		st_add_item_to_err_log( 'R', rt_right_err_event_code,
		rt_right_err_event_letter, 
		rt_right_err_event_data );
		//  reset the error event flag
		rt_right_err_event_yn = YN_NO;
	}


	//  -----------------------  P o w e r   U p   C o u n t s  ------------------------
	//  Run-time counts:  "Ram Fades" can only be tallied when PwrUp count is tallied.
	if ( rt_pwr_up_cnt > 0 )
	{
		//  Allow only 1 power-up count per accumulator period
		stats3.pwr_up_cnt++;
		stats3_status = ST_MODIFIED;
		rt_pwr_up_cnt = 0;

		//  --------------------  R a m   F a d e s ?  -----------------------
		//  RAM Fades:  If ram copies no good at power up, count as a "fade".
		if ( rt_sys_ram_fade_cnt > 0 )
		{
			stats3.sys_ram_fade_cnt++;
			rt_sys_ram_fade_cnt = 0;
		}
		
		if ( rt_cook_ram_fade_cnt > 0 )
		{
			stats3.cook_ram_fade_cnt++;
			rt_cook_ram_fade_cnt = 0;
		}
		
		if ( rt_prod_ram_fade_cnt > 0 )
		{
			//  Product Record ram-fade count:
			//  should be <= number of products in ram array
			if ( rt_prod_ram_fade_cnt > NUM_PRODS )
			{
				rt_prod_ram_fade_cnt = NUM_PRODS;
			}
			stats3.prod_ram_fade_cnt += rt_prod_ram_fade_cnt;
			rt_prod_ram_fade_cnt = 0;
		}
		
		if ( rt_stats_ram_fade_cnt > 0 )
		{
			stats3.stats_ram_fade_cnt++;
			rt_stats_ram_fade_cnt = 0;
		}
	}

	//  "Data Trashed" counts occur when data messed up *after* pwr up -- while running.
	//  (Could have several cnts in one monitoring period: sys, one or more prods, etc.)
	if ( rt_ram_data_trashed_cnt > 0 )
	{
		stats3.ram_data_trashed_cnt += rt_ram_data_trashed_cnt;
		stats3_status = ST_MODIFIED;
		rt_ram_data_trashed_cnt = 0;
	}

	//  "total loss" counts (ram & ee copies both bad):  could have several at once 
	if ( rt_data_total_loss_cnt > 0 )
	{
		stats3.data_total_loss_cnt += rt_data_total_loss_cnt;
		stats3_status = ST_MODIFIED;
		rt_data_total_loss_cnt = 0;
	}


	//  user inits, auto-inits: only 1 each per accumulator period
	if ( rt_user_init_cnt > 0 )
	{
		stats3.user_init_cnt++;
		stats3_status = ST_MODIFIED;
		rt_user_init_cnt = 0;
	}
	if ( rt_auto_init_cnt > 0 )
	{
		stats3.auto_init_cnt++;
		stats3_status = ST_MODIFIED;
		rt_auto_init_cnt = 0;
	}


	//  H i g h e s t   T e m p e r a t u r e s
	//  Run-time Record temperatures:  Compare highest value seen in last accumulator
	//  period to the stats "record high" value.  Update stats record where appropriate,
	//  and always reset the run-time high-temp to 0 so we monitor high tmp of each
	//  individual 1-2 second long accumulator period.
	//
	//  NOTE: We actually delay logging high temps by 1 sampling period in order to see
	//  if the tmp input is on its way to an error condition.  That is, if we log a new
	//  high tmp value here now, we might see next time we're here that the tmp input is
	//  an open circuit or error condition -- so the value we logged was an artificially
	//  high value as the probe input opened up.  Consequently, we'll give ourselves one
	//  extra stats accumulator period before we put rt_highest_xxx_tmps into the actual
	//  stats highest tmps.  
	//
	//  The rt_highest_tmp values are tracked by the "monitor_record_highs" routine.
	//  If monitor_record_highs() sees an error condition, it resets the current 
	//  rt_highest_xxx_tmp AND resets the d_rt_highest_xxx_tmp values to 0 so that 
	//  neither one can contribute to the actual stats record highest tmp value.
	//  
	//  As we leave an error condition and return to good values, the "AINP_UNAVAIL" 
	//  (unavailable delay) status value will keep us from logging high tmps as the 
	//  value filters down from the error condition temperature values.

	//  d_rt_highest_xxx_tmp's are the "delayed" values -- the value of 
	//  rt_highest_xxx_tmp from the PREVIOUS accumulator period.

	//  See if last period's high temp exceeds stats record high tmp
	if ( d_rt_highest_left_oil_tmp_f > stats1.highest_left_oil_tmp_f )
	{
		stats1.highest_left_oil_tmp_f = d_rt_highest_left_oil_tmp_f;
	}
	//  Remember THIS period's high for examination NEXT time...
	d_rt_highest_left_oil_tmp_f = rt_highest_left_oil_tmp_f;
	//  Reset the run-time accumulator to 0 for the upcoming period
	rt_highest_left_oil_tmp_f = 0;

	//  See if last period's high temp exceeds stats record high tmp
	if ( d_rt_highest_right_oil_tmp_f > stats1.highest_right_oil_tmp_f )
	{
		stats1.highest_right_oil_tmp_f = d_rt_highest_right_oil_tmp_f;
	}	
	d_rt_highest_right_oil_tmp_f = rt_highest_right_oil_tmp_f;
	rt_highest_right_oil_tmp_f = 0;

	//  CPU temps...
	if ( d_rt_highest_cpu_tmp_f > stats1.highest_cpu_tmp_f )
	{	
		stats1.highest_cpu_tmp_f = d_rt_highest_cpu_tmp_f;
	}	
	d_rt_highest_cpu_tmp_f = rt_highest_cpu_tmp_f;
	rt_highest_cpu_tmp_f = 0;


	//  Finally, update the checkvalue(s) for the stats record(s)
	//  Don't ask for immediate save -- just let the periodic save keep running as is.
	st_finish_stats_updates_and_save( -1 );  // -1 ==> keep "save delay tmr" as is

}



/*-----------------------------------------------------------------------------------------------------------
 *  u p g r a d e _ s t a t s _ r e c o r d _ a n d _ s a v e
 *
 *  This routine upgrades the existing stats record -- which has been determined to be a valid record of
 *  an older format -- to the "current" version of the stats record.  All existing data is retained, but
 *  all new fields (added since this older format was used) will be initialized to "empty" values.
 *  A new checkvalue is calculated and an "immediate" save of the record is requested.
 *---------------------------------------------------------------------------------------------------------*/

/* ****************

void upgrade_stats_record_and_save( void )
     {
     uint8_t  old_version;
     
     //  Remember what version we're starting with, for logging into activity log
     old_version = stats3.stats_version;
     
     switch ( stats.stats_version )
          {
          case 0:   //  Upgrade from version 0 to version 1
               //  Zero out all bytes from end of version 0 record to end of version 1 record...
               memset( ((uint8_t*)&stats)+STATS_VER_0_SZ, 0, STATS_VER_1_SZ-STATS_VER_0_SZ );
               // V V V  Fall through and do all upgrades below, up to current version
               
          case 1:   //  Upgrade from version 1 to version 2
               memset( ((uint8_t*)&stats)+STATS_VER_1_SZ, 0, STATS_VER_2_SZ-STATS_VER_1_SZ );
               // V V V  Fall through and do all upgrades below, up to current version

//  For future versions...
//        case 2:   //  Upgrade from version 2 to version 3
//             memset( ((uint8_t*)&stats)+STATS_VER_2_SZ, 0, STATS_VER_3_SZ-STATS_VER_2_SZ );
//             // V V V  Fall through and do all upgrades below, up to current version
                    
          }

     //  Note what version of the record (structure) this is now
     stats3.stats_version = CURRENT_STATS_VERSION;

     //  Also save the "last update" date and time (whether date is "validated" or not...)
     stats1.last_upd_cdate = tod_cdate;
     stats1.last_upd_ctime = tod_ctime;

     //  Finally, update the checkvalue for the stats record, update satus, save...
xxx
     finish_stats_record_edit_and_save( 0 );      //  0 ==> Immediate save
     
     //  Log this "stats upgrade" into the activity log
     al_add_to_alog_2subs( LOG_STATS_UPGRADE, old_version, CURRENT_STATS_VERSION );
     }
******************* */



//---------------------------------------------------------------------------------------
//  s t _ p u _ i n i t 0 _ s t a t s _ m a n a g e r  
//                                           (called before timer interrupts enabled)
//
//  NOTE: This routine is called very early in the power up sequence -- before interrupts
//  are running and therefore before the EEPROM is accessible.
//
//  This routine performs power-up initialization of the statistics monitoring system.
//  The ram copies of the stats records are checkvalue validated.  If the checkvalue is
//  bad, the stats status flag is set to indicate that we need to refresh the record
//  from the EEPROM copy ("need to fetch").
//
//  The run-time accumulator variables are initialized as appropriate.
//---------------------------------------------------------------------------------------
void st_pu_init0_stats_manager( void )
{
	//  Note: we won't necessarily reset the "need to save" flag.  If the flag = 
	//  "Need to save", and the stats record looks good, we'll leave things as they are.
	//  Its possible that we lost power just as we were about to write the stats record
	//  out to eeprom.  If we automatically reset the flag here, the stats rec in eeprom
	//  won't get updated, and eventually (after a ram fade or ram data trash) the "old"
	//  stats could suddenly re-appear.  (If code below sees the stats data is bad,
	//  however, it will be sure to cancel save...)
	if ( stats1_status > ST_MAX_VALUE )
	{
		stats1_status = ST_OK;    //  reset ONLY if invalid...
	}	
	if ( stats2_status > ST_MAX_VALUE )
	{
		stats2_status = ST_OK;
	}	
	if ( stats3_status > ST_MAX_VALUE )
	{
		stats3_status = ST_OK;
	}	
	
	//  If all RAM records good, we'll continue with what we have in RAM
	if ( ((stats1.checkvalue == CHECKVALUE_PLACEHOLDER) || (stats1.checkvalue == calcd_stats1_checkvalue(&stats1)))
			&& ((stats2.checkvalue == CHECKVALUE_PLACEHOLDER) || (stats2.checkvalue == calcd_stats2_checkvalue(&stats2)))
			&& ((stats3.checkvalue == CHECKVALUE_PLACEHOLDER) || (stats3.checkvalue == calcd_stats3_checkvalue(&stats3))) )
	{
		//  Stats records in ram still look okay.  Validate the run-time
		//  accumulators, but keep whatever data they hold (unless unreasonable).
		validate_stats_rt_accums();
		rt_pwr_up_cnt++;
	}
	//  Else if any RAM record bad, assume the RAM "faded" during pwr loss
	//  Read ALL stats records back in from eeprom (to keep them in synch).
	else 
	{
		//  Set flags to request "read the stats records in from eeprom".
		//  (If even just 1 is bad, we always read all 3 from eeprom to keep synch.)
		//  Stats records will be read in by Stats Mgr below when main loop runs.
		stats1_status = ST_NEED_TO_FETCH;
		stats2_status = ST_NEED_TO_FETCH;
		stats3_status = ST_NEED_TO_FETCH;
		
		//  If checkvalue is bad, don't trust run-time accumulators... zero them
		//  ...but tally another pwr up, plus "stats ram fade" count
		reset_stats_rt_accums();
		rt_pwr_up_cnt = 1;
		rt_stats_ram_fade_cnt = 1;
		//  Log this "stats fade detected" into the activity log cache
		alog_add_to_activity_log( 0, log_STATS_FADE, 0, 0 );
	}
	
	//  Validate the save delay timer (periodic saves when tmr cnts down to 0)
	if ( stats_save_delay_tmr_1hz > STATS_AUTOSAVE_SECS )
	{
		stats_save_delay_tmr_1hz = STATS_AUTOSAVE_SECS;
	}	
}


//---------------------------------------------------------------------------------------
//  s t _ c a l l _ s t a t s _ m a n a g e r 
//
//  This routine periodically (about once per second?) updates the stats records with 
//  data from the rt_xxx real-time variables.  Also, whenever "stats_save_delay_tmr_1hz"
//  counts down to 0, it automatically saves any stats records marked "ok/unsaved"
//  (writes them to eeprom) then reloads the save delay timer with the default (2 hr)
//  automatic save period.  (To save CPU time, Stats records that have not been modified
//  since the previous save are not written out to EEPROM.)
//
//  NOTE: Because the stats data is not "mission critical" for fryer operation, and
//  because we now have very little trouble with RAM corruption while running, we DO NOT
//  periodically check the stats record checksums for validity.  We only validate stats
//  checksums at power up.  If any of the checksums is bad at pwr up, we read ALL stats
//  records back in from eeprom (i.e. back up to the last saved stats info).  This
//  assures that usage data, for example, which is spread out in all 3 stats records,
//  is kept in tact and synchronized.
//---------------------------------------------------------------------------------------
void st_call_stats_manager( void )
{
uint8_t MicroSDWriteResult;
uint8_t MicroSDReadResult;

	//  - - - - - - - -  V A L I D A T E / U P D A T E   S T A T S ?  - - - - - - - - -
	//  Periodically update stats records from real-time accumulators: shift the last
	//  few seconds of data from real-time accumulators into the actual stats record,
	//  and update the checkvalues, etc.  Call for auto-save at prescribed period.
	//
	//  NOTE: If digital input routines detect we might be losing AC power right now,
	//  don't try to do anything with stats record.  We could get it half updated and 
	//  then totally lose power.  This would result in a "trashed" (faded) stats record
	//  (bad checkvalue) at the next power up.
	if ( (rt_pwr_live_10ths_accum >= 10) && (pwr_fail_warning == FALSE) )
	{
		//  If the stats record is already known to be "BAD" (already requested to
		//  fetch it back from eeprom.dat), then leave real-time data sitting in the
		//  rt_xxx accumulatores.  Otherwise, move rt data into stats records.
		if ( (stats1_status != ST_NEED_TO_FETCH) && (stats2_status != ST_NEED_TO_FETCH) &&
			  (stats3_status != ST_NEED_TO_FETCH) )
		{
			//  Validate the accumulators as best we can
			validate_stats_rt_accums();
			//  Move real-time accumulated data into official stats records.
			add_rt_accums_to_stats_record();
		}

	}          

	//  - - - - - - - - - - - -  T i m e   t o   S a v e ?  - - - - - - - - - - - - 
	//  If "Save Delay" timer has counted down to 0, automatically request 
	//  "Save to EEPROM" for any stats block that has been changed since last save.
	//  Immediately request save the instant we see a system shutdown (reflash?) is pending.
	if ( ( stats_save_delay_tmr_1hz == 0 ) || (ocSystemShutdownRequested == TRUE) )
	{
		if ( stats1_status == ST_OK_UNSAVED )
		{	
			stats1_status = ST_NEED_TO_SAVE;
		}	
		if ( stats2_status == ST_OK_UNSAVED )
		{	
			stats2_status = ST_NEED_TO_SAVE;
		}	
		if ( stats3_status == ST_OK_UNSAVED )
		{	
			stats3_status = ST_NEED_TO_SAVE;
		}	
		//  Reload the "periodic auto-save" timer
		stats_save_delay_tmr_1hz = STATS_AUTOSAVE_SECS;
	} 

	//  P o w e r   F a i l ?
	//  Don't start any reads or writes if a power loss is imminent.
	if ( pwr_fail_warning == TRUE )
	{
		//  Can't risk losing power in the middle of a read or right.
	}

	//  S y s t e m   S h u t d o w n   P e n d i n g ?
	//  Handling for STATS is different from most other items.  The stats records get updated
	//  in RAM but don't get written to memory card for hours at a time.  Therefore, when we
	//  see a shutdown (reflash) is pending, we want to IMMEDIATELY try to save all stats records.
	//  "Need to save" is set above.  We won't shut down until all we need to save *is* saved.
	//  NOTE: Shutdown state WILL give up and move on if NOT saved after some reasonable time.
	else if ( (ocSystemShutdownRequested == TRUE) && (stats1_status != ST_NEED_TO_SAVE)
			&& (stats2_status != ST_NEED_TO_SAVE) && (stats3_status != ST_NEED_TO_SAVE) )
	{
		//  If we are about to reflash - wait until all data saved before signaling "ok"
		ocStatsMgrShutdownOk = TRUE;
	}

	//  S D   C a r d   N o t   A v a i l a b l e ?
	//  Can't read or write if memory card is missing or is not accessible
	else if ( eeSdMemoryCardReady == FALSE )
	{
		// Don't try to read or write if internal micro-SD card is not accessible.
		// If micro sd card is not there, then can't read/write so give permission for shutdown.
		if (ocSystemShutdownRequested == TRUE)
		{
			ocStatsMgrShutdownOk = TRUE;	
		}	
	}

	//  S t a t s 1 :   N e e d   t o   S a v e ?
	else if ( stats1_status == ST_NEED_TO_SAVE )
	{
		if ( stats1.checkvalue == CHECKVALUE_PLACEHOLDER )
		{
			stats1.checkvalue = calcd_stats1_checkvalue( &stats1 );
		}

		ee_buf.stats1 = stats1;
		MicroSDWriteResult = eeWriteFile_EepromDat(&ee_buf.stats1, ee_addr_of_stats1, sizeof( stats1_type ));
		//  (Note: for Stats we DON'T generate an "E-46" for mem write error.)
		
		//  Clear the "need to save" status
		stats1_status = ST_OK;
	}

	//  S t a t s 2 :   N e e d   t o   S a v e ?
	else if ( stats2_status == ST_NEED_TO_SAVE )
	{
		if ( stats2.checkvalue == CHECKVALUE_PLACEHOLDER )
		{
			stats2.checkvalue = calcd_stats2_checkvalue( &stats2 );
		}

		ee_buf.stats2 = stats2;
		MicroSDWriteResult = eeWriteFile_EepromDat(&ee_buf.stats2, ee_addr_of_stats2, sizeof( stats2_type ));
		//  (Note: for Stats we DON'T generate an "E-46" for mem write error.)

		//  Clear the "need to save" status
		stats2_status = ST_OK;
	}

	//  S t a t s 3 :   N e e d   t o   S a v e ?
	else if ( stats3_status == ST_NEED_TO_SAVE )
	{
		if ( stats3.checkvalue == CHECKVALUE_PLACEHOLDER )
		{
			stats3.checkvalue = calcd_stats3_checkvalue( &stats3 );
		}

		ee_buf.stats3 = stats3;
		MicroSDWriteResult = eeWriteFile_EepromDat(&ee_buf.stats3, ee_addr_of_stats3, sizeof( stats3_type ));
		//  (Note: for Stats we DON'T generate an "E-46" for mem write error.)

		//  Clear the "need to save" status
		stats3_status = ST_OK;
	}
			
	//  S t a t s 1 :   N e e d   t o   F e t c h ?
	//  (These generally can happen only at power up...)
	else if ( stats1_status == ST_NEED_TO_FETCH )
	{
		MicroSDReadResult = eeReadFile_EepromDat(&ee_buf.stats1 , ee_addr_of_stats1 , sizeof( stats1_type ));

		if ( (MicroSDReadResult == 0) &&
			  (ee_buf.stats1.checkvalue == calcd_stats1_checkvalue(&ee_buf.stats1)) )
		{
			//  G o o d ! The record we just read looks good!
			stats1 = ee_buf.stats1;
			stats1_status = ST_OK;
			//  DryFire/FPS: "unprotected" time.  We keep a back-up copy
			//  of this data in stats1 record.  Restore it to orig. now.
			// >>> df_unprotected_on_time_1hz = 
			// >>>               stats1.df_unprotected_on_time_1hz_copy;
		}	
		else
		{
			//  RAM copy bad, EEPROM copy bad: we'll keep what we
			//  read from eeprom and give it a good checksum.  Better
			//  to keep trashed record that *might* still hold useful
			//  data than to zero everything out and have no data.
			stats1 = ee_buf.stats1;
			stats1.checkvalue = calcd_stats1_checkvalue( &stats1 );
			//  Log this "stats error detected" into the activity log
			// >>> al_add_to_alog_1sub( LOG_STATS_EE_BAD, 1 );
			//  We'll want to write "good" record back to eeprom
         stats1_status = ST_NEED_TO_SAVE;
		}	
	}               

	//  S t a t s 2 :   N e e d   t o   F e t c h ?
	else if ( stats2_status == ST_NEED_TO_FETCH )
	{
		MicroSDReadResult = eeReadFile_EepromDat(&ee_buf.stats2 , ee_addr_of_stats2 , sizeof( stats2_type ));

		if ( (MicroSDReadResult == 0) &&
			  (ee_buf.stats2.checkvalue == calcd_stats2_checkvalue(&ee_buf.stats2)) )
		{
			//  G o o d ! The record we just read looks good!
			stats2 = ee_buf.stats2;
			stats2_status = ST_OK;
		}
		else
		{
         //  RAM copy bad, EEPROM copy bad: we'll keep what we read from eeprom and give it
         //  a good checksum.  Better to keep trashed record that *might* still hold useful
         //  data than to zero everything out and have no data.
			stats2 = ee_buf.stats2;
			stats2.checkvalue = calcd_stats2_checkvalue( &stats2 );
			// >>> al_add_to_alog_1sub( LOG_STATS_EE_BAD, 2 );
			//  We'll want to write "good" record back to eeprom
         stats2_status = ST_NEED_TO_SAVE;
		}	
	}               

	//  S t a t s 3 :   N e e d   t o   F e t c h ?
	else if ( stats3_status == ST_NEED_TO_FETCH )
	{
		MicroSDReadResult = eeReadFile_EepromDat(&ee_buf.stats3 , ee_addr_of_stats3 , sizeof( stats3_type ));

		if ( (MicroSDReadResult == 0) &&
			  (ee_buf.stats3.checkvalue == calcd_stats3_checkvalue(&ee_buf.stats3)) )
		{
			//  G o o d ! The record we just read looks good!
			stats3 = ee_buf.stats3;
			stats3_status = ST_OK;
		}
		else
		{
         //  RAM copy bad, EEPROM copy bad: we'll keep what we read from eeprom and give it
         //  a good checksum.  Better to keep trashed record that *might* still hold useful
         //  data than to zero everything out and have no data.
			stats3 = ee_buf.stats3;
			stats3.checkvalue = calcd_stats3_checkvalue( &stats3 );
			// >>> al_add_to_alog_1sub( LOG_STATS_EE_BAD, 3 );
			//  We'll want to write "good" record back to eeprom
         stats3_status = ST_NEED_TO_SAVE;
		}
	}	
}



/* end of file */

