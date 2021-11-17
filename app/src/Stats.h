/* *********************************************************************** */
/*                                                                         */
/*                            S t a t s . H                                */
/*                                                                         */
/* *********************************************************************** */

/*  This "define" can be used for conditional compilation  */
// #define FILE_Stats_H

#ifndef STATS_H
#define STATS_H

//  Cook counts are maintained for each product BUTTON -- not for each product!
//  We have a pool of 40 products (0..39), but we only have 10 product buttons,
//  and we only track cook counts for each of the 10 buttons.  The control panel
//  buttons #1..#10 are indexed as 0..9 in these cook count arrays.


//  S t a t i s t i c s    R e c o r d s
//  The "stats" record holds accumulated counts and hours statistics, etc.

//  L a s t   L o a d 
typedef struct 
     {
     uint16_t  started_cdate;     //  "Century Day" that last load was started (0 ==> No Last Load data)
     uint16_t  started_ctime;     //  Time (two-seconds since midnight) last load was started

     uint8_t  prod_num;          //  What product is cooking (0..39)
     uint8_t  btn_num;           //  Button number (0..9)
     uint16_t  prog_cook_secs;    //  What was the programmed cook time
     uint8_t  secs_since_ready;  //  How long since Ready when cook cycle started?

     uint16_t  elapsed_real_secs; //  Elapsed time from start of cook until cycle stopped
     uint16_t  heat_on_secs;      //  Accumulated "heat on" time during cook cycle
     
     uint8_t  cook_substate;     //  Present or final substate reached in cook cycle
     uint16_t  eoc_or_rem_secs;   //  If stopped in EOC: How long it beeped "DONE" before user stopped it
                              //  If stopped in PreLoad or in Cooking: Time remaining in PreLoad or Cook.

     int16_t   min_tmp_f;         //  Min/Max temperatures witnessed during the cook cycle
     int16_t   max_tmp_f;
     int16_t   avg_tmp_f;         //  Integer value, in fahrenheit 

     }  last_load_type;
     

//  E r r o r   L o g :
//  We'll keep a history of the last 10 or so errors, with a timestamp reference
//  and the actual error code and subcode.
typedef struct
     {
     uint8_t  left_right;        //  'L'eft or 'R'ight, or ' ' blank for global error (ie CPU too hot)
     uint16_t  cdate;             //  Compressed date -- Century Day -- day number since Jan 1, 2000
     uint16_t  ctime;             //  Compressed time -- number of twosec's since midnight
     uint8_t  code;              //  Error code: 15 = "E-15", 41 = "E-41", etc. 
     uint8_t  letter;            //  'A', 'B', 'C', etc., to further describe error condition
     int16_t  data;              //  Additional data: might hold a temperature, pressure rdg, etc.
     } err_log_type;


// **************************************************************************************
//                                      N O T E :
//
//  To keep the stats records manageable, no record should be more than 256 bytes!
//  EEPROM allocation for these records allows 256 bytes per record.  Try to keep record
//  sizes as small as possible, and try to organize data so that it is not updated and
//  saved more frequently than necessary.
//
// **************************************************************************************


// ------------------------------ S t a t s 1   R e c o r d -----------------------------
//  The "Stats1" record holds stats that are updated continually -- running hours,
//  min/max temperatures or amps, etc.  By grouping these items together, and separating
//  the "less frequently updated" items, we reduce the overall burden of the checksum
//  calculation, etc., being performed each time we update the stats (each second or so).

typedef struct      //  * N O T E *   Size must stay at 255 bytes or less!!!
{                             //  Size = 114 (ver P.63, 2007.04.09)
	//  We put checkvalue at the START of the record to make it easier to upgrade 
	//  software and add additional items here without trashing out the Stats record.
	//  If new software only adds fields to the end of the Stat's record, then after
	//  upgrading software we can test checkvalue on the first X bytes of the record to
	//  see if data is valid for the "old" record size.  If so, we can leave all those
	//  values as is, and only initialize the additional parameters that were added.
	uint16_t  checkvalue;

	//  L a s t   S t a t s   U p d a t e
	//  These variables record the tod date and time of the last Stats record update
	//  (upd approx every second).  These variables are necessary for auto-reset of the
	//  "daily stats" variables, etc.
	uint16_t  last_upd_cdate;         //  Date: day number since Jan 1, 2000
	uint16_t  last_upd_ctime;         //  Time of day: number of twosec's since midnight


	//  Highest recorded temperatures 
	int16_t  highest_left_oil_tmp_f;
	int16_t  highest_right_oil_tmp_f;
	int16_t  highest_cpu_tmp_f;


	//  Accumulated Hours
	uint32_t  pwr_live_secs;           	//  Controller live time (hours plugged in)
	
	//  Left side - Accumulated Hours
	uint32_t  left_melt_secs;          	//  Melt/Cook/Idle/Filter time accumulated only 
	uint32_t  left_cook_secs;          	//  when pwr switch in the ON position.  The sum
	uint32_t  left_idle_secs;          
	uint32_t  left_filter_secs;        	//  Time in all oil mgmt modes.
	uint32_t  left_heat_on_secs;       	//  subject to truncation & round-off limits.

	//  Right side - Accumulated Hours
	uint32_t  right_melt_secs;
	uint32_t  right_cook_secs;
	uint32_t  right_idle_secs;         
	uint32_t  right_filter_secs;			//  Time in all oil mgmt modes.
	uint32_t  right_heat_on_secs;

	// Ignition module stats:	
	uint32_t	 draft_fan_on_secs;			//  Draft Fan on time.

	// LVG: Left
	uint32_t  left_ign_mod_on_secs;
	uint16_t	 left_pilot_try_cnt;
	uint16_t  left_fan_dropout_cnt;
	uint16_t  left_pilot_success_cnt;
	uint16_t  left_ign_mod_dropout_cnt;
	
	// LVG: Right
	uint32_t	 right_ign_mod_on_secs;
	uint16_t	 right_pilot_try_cnt;
	uint16_t  right_fan_dropout_cnt;
	uint16_t  right_pilot_success_cnt;
	uint16_t	 right_ign_mod_dropout_cnt;
	
	
	//  D a i l y   T o t a l s
	uint16_t  day_left_pwr_on_minutes[7];  //  Power on time each day -- should range
	uint16_t  day_right_pwr_on_minutes[7]; //  from 0..1440 minutes -- 24 hours

	uint16_t  day_left_auto_add_oil_cnt[7]; //  Counts PULSES of oil added by auto-top-off feature
	uint16_t  day_right_auto_add_oil_cnt[7];


	//  U s a g e   T o t a l s
	uint16_t  usage_left_pwr_on_hours;     //  Power on time -- 65535 hours = 7+ yrs
	uint8_t  usage_left_pwr_on_minutes;   //                       (at 24 hrs/day)

	uint16_t  usage_right_pwr_on_hours;
	uint8_t  usage_right_pwr_on_minutes;

	uint16_t  usage_left_auto_add_oil_cnt; //  Counts PULSES of oil added by auto-top-off feature
	uint16_t  usage_right_auto_add_oil_cnt;

} stats1_type;



// ------------------------------ S t a t s 2   R e c o r d -----------------------------
//  The "Stats2" record holds cook cycle statistics.  These values are only updated at
//  the end of a cook cycle.  This is "event driven" data that does not need to be tended
//  to on a second-by-second basis.

typedef struct      //  * N O T E *   Size must stay at 255 bytes or less!!!
     {              //  NOTE! NOTE! NOTE!  Size = 249 (ver P.80d, 2008.06.05)
     uint16_t  checkvalue;

     //  P r o d u c t   C o o k   C o u n t s 
     //  Long-term totals for each *button position*.  Note that this array is indexed
     //  by button number 0..9, corresponding to the product buttons 1..10.
     uint16_t  prod_cook_cnt[NUM_PROD_BTNS];     // <== indexed by btn_num, NOT by prod_num

     uint16_t  left_vat_cook_cnt;     //  (left vat only if split vat fryer)
     uint16_t  right_vat_cook_cnt;    //  (right vat or full vat)

     //  "Stop" counts
     uint16_t  stop_cnt_a;   //  Stops while in the "just started" phase (1st 30 seconds?)
     uint16_t  stop_cnt_b;   //  Stops while in the "middle" phase (between 1st 30 and 30 rem)
     uint16_t  stop_cnt_c;   //  Stops while in the "near done" phase (last 30 seconds?)
     uint16_t  stop_cnt_d;   //  Stops while in the "eoc" phase


     //  D a i l y   T o t a l s
     //  We track cook cycles for each day, kept in a one-week history.  These arrays are
     //  indexed by day-of-the-week 0..6.  *Auto-reset* each time we start a new day.
     uint8_t  day_cook_cnt[7][NUM_PROD_BTNS];   //  Cook counts, each *product button*, per day

     uint8_t  day_cook_quit_early_cnt[7];  // Cook cycle stopped with more than 1 second left

     uint16_t  day_left_vat_cook_cnt[7];    //  (left vat only if split vat fryer)
     uint16_t  day_right_vat_cook_cnt[7];   //  (right vat or full vat)

     //  U s a g e   T o t a l s
     //  We track cook cycles for long term accumulation -- reset by user.
     //  Some users will use these stats to determine when to change the oil.
     uint16_t  usage_cook_cnt[NUM_PROD_BTNS];    //  Cook counts, each *product button*, long term accum

     uint16_t  usage_cook_quit_early_cnt;

     uint16_t  usage_left_vat_cook_cnt;     //  (left vat only if split vat fryer)
     uint16_t  usage_right_vat_cook_cnt;    //  (right vat or full vat)


     //  L a s t   L o a d 
     //  Info for the last cook cycle that was started for each Timer
     //  tmr_posn = 0..3:  0=Left.Tmr1, 1=Left.Tmr2, 2=Right.Tmr1, 3=Right.Tmr2
     last_load_type  last_load[4];


     } stats2_type;




// ------------------------------ S t a t s 3   R e c o r d -----------------------------
//  This record is event driven -- updated only when some event (like a power up, or
//  an error, or a filter operation) is performed.

typedef struct      //  * N O T E *   Size must stay at 255 bytes or less!!!
     {                             //  Size = 185 (ver P.63, 2007.04.09)
     uint16_t  checkvalue;             //  (added 16 bytes for "dispose" cnts P.81h)

     uint8_t  stats_version;

     //  We'll keep a record of when the stats were last reset
     uint16_t  reset_cdate;
     uint16_t  reset_ctime;

     //  Event counts
     uint16_t  pwr_up_cnt;             //  Counts number of power-ups (resets)
     
     uint16_t  sys_ram_fade_cnt;       //  "FADE" counts -- these counters tabulate the
     uint16_t  cook_ram_fade_cnt;      //  number of times we detect bad checkvalues at
     uint16_t  prod_ram_fade_cnt;      //  pwr-up and need to re-read sys settings,
     uint16_t  stats_ram_fade_cnt;     //  statistics, or product records from EEPROM.

     uint16_t  ram_data_trashed_cnt;   //  Counts number of times RAM data records get
                                   //  "trashed" -- ie corrupted data/bad checkvalues
                                   //  -- while system is running (excludes fades...)

     uint16_t  data_total_loss_cnt;    //  Counts number of times ALL copies of a data
                                   //  record were bad, forcing the system to re-init
                                   //  to defaults.  Basically, counts E-41 errors.

     uint16_t  user_init_cnt;          //  Number of times "init" performed by user demand
     
     uint16_t  auto_init_cnt;          //  Number of times "init" performed automatically
                                   //  by control by power-up routines...

     uint16_t  err_cnt;                //  Number of times error codes have been displayed.


     //  D a i l y   T o t a l s
     //  We track cook cycles, filters, and hours on for each day, kept in a one-week history.
     //  These arrays are indexed by day-of-the-week 0..6.  *Auto-reset* each time we start a new day.

     //  NOTE: The day-of-the-week for these stats is a *logical* day-of-the-week.  Based on the
     //  sys.begin_new_day_twosec parameter, we might accumulate late night data from 12:00AM to 2:00AM
     //  Tuesday, for example, as Monday data.  We would reset and begin using the Tuesday bin at 2:00AM.
     
     uint16_t  day_cdate[7];           //  *Logical* date that the data was recorded for

     uint8_t  day_left_vat_filtered_cnt[7];    //  Number of times filtered each day
     uint8_t  day_right_vat_filtered_cnt[7];

     uint8_t  day_left_vat_filter_declined_cnt[7]; //  Filter Now?  Yes No --> User selects "NO" to postpone
     uint8_t  day_right_vat_filter_declined_cnt[7];

     uint8_t  day_left_vat_disposed_cnt[7];     //  Number of times user did the "Dispose" function
     uint8_t  day_right_vat_disposed_cnt[7];    //  (discard oil).  Generally once every 2-3 weeks?

     uint16_t  day_left_recovery_test_secs[7];   //  Seconds to heat from 250�F to 300�F (cold start)
     uint16_t  day_right_recovery_test_secs[7];  //  NOTE: If top bit = 1 ==> Test was Quit early -- 
                                             //     did not actually reach the final temperature!

     //  U s a g e   T o t a l s
     //  We track cook cycles, filters, and hours on for long term accumulation -- reset by user.
     //  Some users will use these stats to determine when to change the oil.
     
     uint16_t  usage_since_cdate;      //  Date & time that the usage totals have accumulated from
     uint16_t  usage_since_ctime;
     
     uint16_t  usage_left_vat_filtered_cnt;     //  Number of times filtered
     uint16_t  usage_right_vat_filtered_cnt;

     uint16_t  usage_left_vat_filter_declined_cnt; //  Filter Now?  Yes No --> User selects "NO" to postpone
     uint16_t  usage_right_vat_filter_declined_cnt;

     uint16_t  usage_left_vat_disposed_cnt;     //  Number of times user did the "Dispose" function
     uint16_t  usage_right_vat_disposed_cnt;    //  (discard oil).  Generally once every 2-3 weeks?


     //  E r r o r   L o g
     //  Log of Errors:  Keep timestamp history of the last recorded errors, 
     //  including error code and subcode, and date & time of activation.
#define NUM_ERR_LOG_RECS 25
#define MAX_ERR_LOG_INDEX (NUM_ERR_LOG_RECS-1)
     err_log_type  err_log[NUM_ERR_LOG_RECS];

     } stats3_type;

#define CURRENT_STATS_VERSION 1



/* +++++++++++++  S t a t s N V R a m   D a t a S e g   ++++++++++++++++++
*  In order to preserve these variables through power interruptions, and 
*  perhaps even through software upgrades, they are assigned specifically
*  to their own data segment.
*  +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory=dataseg(Stats_NVRam)



/* ************************************************************************* */
/* ***********************   S T A T I S T I C S   ************************* */
/* ************************************************************************* */

//  s t a t s _ s t a t u s
//  This flag indicates if the stats record has been updated and needs to be saved to 
//  eeprom, or the stats record has faded out or been trashed out and needs to be read
//  in again from eeprom.

extern uint8_t  stats1_status __attribute__((section(".battBup_noinit")));
extern uint8_t  stats2_status __attribute__((section(".battBup_noinit")));
extern uint8_t  stats3_status __attribute__((section(".battBup_noinit")));

#define ST_OK             0
#define ST_NEED_TO_FETCH  1   //  RAM copy bad -- Need to fetch from EEPROM
#define ST_FETCHING       2   //  Presently reading in from EEPROM
#define ST_MODIFIED       3   //  RAM copy changed/updated: needs chksum calcd
#define ST_OK_UNSAVED     4   //  Update/chksum done, but record not saved yet
#define ST_NEED_TO_SAVE   5   //  RAM copy needs to be written to EEPROM
#define ST_SAVING         6   //  Presently saving to EEPROM

#define ST_MAX_VALUE      6

//  NOTE: "Need to Save" is set only when we are ready to save the record out to eeprom.
//  If we auto-save every 2 hours, for example, then most of the time, the stats1_status
//  would have the value "Ok Unsaved".  At the end of the 2 hours, the value is then
//  set to "Need to Save", which causes the record to be written to eeprom as soon as
//  possible.




//  S t a t i s t i c s 
//  This record holds the hours logs and counts statistics.
  
extern stats1_type  stats1 __attribute__((section(".battBup_noinit")));   //  Monitored stats: hours, high tmps, etc.

extern stats2_type  stats2 __attribute__((section(".battBup_noinit")));   //  Cooking Stats: cook counts, last load, etc.

extern stats3_type  stats3 __attribute__((section(".battBup_noinit")));   //  Event stats: Filters, resets, errors, etc.


//  s t a t s _ d a y _ o f _ t h e _ w e e k
//  The daily stats that we track (cook cycles, number of filter, number of hours on, etc.) do not
//  necessarily run according to the real "day".  Instead, we optionally allow late-night hours to
//  accumulate with the previous day.  This variable indicates the logical day of the week for which
//  we are presently accumulating daily stats information.  The time at which we switch over to
//  a new day is configured via the "sys.begin_new_day_twosec" variable.
//
//  For example, assume a restaurant stays open until 2:00AM.  If we switched over to a new day
//  at midnight each day, then the last two hours of the Monday night shift would be accumulated
//  as Tuesday's data.  When the restaurant opened on Tuesday morning, the statistics would already
//  indicate two hours worth of cooking, filtering, etc.  While this is absolutely correct in reality,
//  I think that most store managers would like to see the late-night hours accumulate with the previous
//  day.  In the example above, I think they would like to see operation from 12:00AM to 2:00AM on
//  Tuesday morning tallied in with the Monday statistics.
//
//  These variables, then, indicate the present logical date and day of the week, indicating "Monday" 
//  for the late night hours that extend into Tuesday morning.

extern uint8_t  stats_day_of_the_week __attribute__((section(".battBup_noinit"))); //  0 = Sunday, 6 = Saturday




//  S a v e   d e l a y   t i m e r 
//  This timer is used to postpone writing the stats records to eeprom, in order to avoid
//  "wearing out" the eeprom, which has limited write cycles.
//
//  In normal operation, we continually update the stats records in RAM, but we only
//  write them to eeprom about once every 2 hours.  With a 100,000 write cycle lifetime,
//  we could expect to do this 24 hours a day for 22 years before hitting 100,000 cycles.
//
//  The Stats rd/wr mgr works a little differently than the Sys and Prod rd/wr mgrs.
//  As data in the various stats records are updated, each altered stats record gets its
//  status set to "OK/UNSAVED".  This indicates that this record holds new data that has
//  not yet been saved to eeprom.
//
//  The "stats save delay tmr" normally counts down a 2-hour auto-save period.  Whenever
//  the delay timer counts down to 0, all stats records marked as "OK/UNSAVED" have their
//  status set to "NEED TO SAVE".  Once set to "need to save", the stats rd/wr mgr saves
//  each record as soon as possible, with no further delay.
//
//  The "stats save delay tmr" can also be used to perform short delays.  IE if values
//  are changed that should be saved promptly, but we don't want to save immediately 
//  (because more changes are likely), the status values will be set to OK/UNSAVED, but
//  the stats delay timer may be set to a very short delay -- perhaps just a few seconds.
//  As long as more changes are made, the save is repeatedly postponed by reloading the
//  delay timer before it can reach 0.  When the changes stop, the delay timer eventually
//  is allowed to decrement to 0, then all "unsaved" stats records finally are saved.

extern uint16_t  stats_save_delay_tmr_1hz __attribute__((section(".battBup_noinit")));     //  1 Hz countdown timer, stops at 0.
                                           //  Writes to EE held off while timer > 0.

#define STATS_AUTOSAVE_SECS (120*60)    //  Auto-save every 2 hours (120 minutes)



//  R e a l   T i m e   S t a t s   A c c u m u l a t o r s
//  The "run-time" values are updated in real-time.  Periodically, these real-time values
//  are used to update the check-sum protected stats records.  That is, the real-time
//  values are kept as small as practical, and data is periodically (every second or every
//  couple seconds) shifted from the un-protected real-time values to the checksum-
//  protected stats record.
//
//  By keeping the real-time accumulators small, they can be validated by checking them
//  for reasonable values (ie couldn't have 10 power-ups in a few seconds time, high tmp
//  shouldn't be much higher than current tmp, etc) and even if bad values occur the
//  damage they do to the long-term stats is generally limited (ie one-byte 10ths 
//  accumulators can at most hold 25 seconds of on-time: even if the value is completely
//  trashed, it can only introduce an error of 25 seconds to the long-term checksum-
//  protected stats record).

//  Real-time Event counts
extern uint8_t  rt_pwr_up_cnt __attribute__((section(".battBup_noinit")));     

extern uint8_t  rt_sys_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
extern uint8_t  rt_cook_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
extern uint8_t  rt_stats_ram_fade_cnt __attribute__((section(".battBup_noinit")));     
extern uint8_t  rt_prod_ram_fade_cnt __attribute__((section(".battBup_noinit")));     

extern uint8_t  rt_ram_data_trashed_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_data_total_loss_cnt __attribute__((section(".battBup_noinit")));

extern uint8_t  rt_user_init_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_auto_init_cnt __attribute__((section(".battBup_noinit")));


//  " L a s t   L o a d " :   This is the record (one for each timer) that is kept updated 
//  in real time by the cook mode routines.  When the cook cycle is stopped, the 
//  "st_update_cook_cycle_stats()" copies this data into the stats2.last_load[x] record.
//  These arrays are indexed by Timer Position: 0..3 (LTmr1=0, LTrm2=1, RTmr1=2, RTmr2=3)
extern last_load_type  rt_last_load[4] __attribute__((section(".battBup_noinit")));      

//  These variables indicate the TIMER INDEX of the last load cooked overall,
//  the index of the last load cooked on the left side, and the index of the
//  last load cooked on the right side.  These variables are always updated at
//  the start of a cook cycle, whether operating in SplitVat or FullVat mode.
//  (ie Full Vat still cooks left side and right side)
extern uint8_t rt_last_load_overall_index __attribute__((section(".battBup_noinit"))); //  Which cook timer (0..3) was started most recently
extern uint8_t rt_last_load_left_index __attribute__((section(".battBup_noinit")));    //  Which timer was started most recently on left side
extern uint8_t rt_last_load_right_index __attribute__((section(".battBup_noinit")));   //  Which timer was started most recently on right side


//  We will keep a running average of temperatures during cook cycles...
extern uint8_t  rt_need_to_update_avg_tmp[4] __attribute__((section(".battBup_noinit")));   //  Update once per second -- interrupt driven
extern int32_t  rt_avg_tmp_accumulator[4] __attribute__((section(".battBup_noinit")));      //  Accumulator for temperature sum
extern uint16_t  rt_avg_tmp_samples[4] __attribute__((section(".battBup_noinit")));          //  Number of samples in the accumulator

//  Also track how long cycle beeps "DONE" before being acknowledged
//  (Reset to 0 by cook routines at EOC, incr by 16hz interrupt)
extern uint16_t  rt_eoc_clk_16hz[4] __attribute__((section(".battBup_noinit")));


//  Run-time Record temperatures
extern int16_t   rt_highest_left_oil_tmp_f __attribute__((section(".battBup_noinit")));
extern int16_t   rt_highest_right_oil_tmp_f __attribute__((section(".battBup_noinit")));
extern int16_t   rt_highest_cpu_tmp_f __attribute__((section(".battBup_noinit")));

//  "Delayed" high tmps -- we'll wait one extra sampling period before entering high tmps into the record book
//  -- just to see if the probe we're monitoring is on its way to an error condition... 
extern int16_t   d_rt_highest_left_oil_tmp_f __attribute__((section(".battBup_noinit")));
extern int16_t   d_rt_highest_right_oil_tmp_f __attribute__((section(".battBup_noinit")));
extern int16_t   d_rt_highest_cpu_tmp_f __attribute__((section(".battBup_noinit")));


//  Run-time 10Hz accumulators -- updated each time output driver updated
extern uint8_t  rt_pwr_live_10ths_accum __attribute__((section(".battBup_noinit")));        //  CPU running hours

extern uint8_t  rt_left_melt_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_cook_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_idle_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_filter_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_heat_10ths_accum __attribute__((section(".battBup_noinit")));

extern uint8_t  rt_right_melt_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_cook_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_idle_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_filter_time_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_heat_10ths_accum __attribute__((section(".battBup_noinit")));

extern uint8_t  rt_left_auto_add_oil_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_auto_add_oil_cnt __attribute__((section(".battBup_noinit")));

// LVG: fan and ignition stats.
extern uint8_t	rt_fan_on_10ths_accum __attribute__((section(".battBup_noinit")));

extern uint8_t	rt_left_ign_mod_on_10ths_accum __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_right_ign_mod_on_10ths_accum __attribute__((section(".battBup_noinit")));

extern uint8_t	rt_left_pilot_try_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_left_fan_dropout_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_left_pilot_success_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_left_ign_mod_dropout_cnt  __attribute__((section(".battBup_noinit")));

extern uint8_t	rt_right_pilot_try_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_right_fan_dropout_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_right_pilot_success_cnt __attribute__((section(".battBup_noinit")));
extern uint8_t	rt_right_ign_mod_dropout_cnt  __attribute__((section(".battBup_noinit")));

//  Day stats 
extern uint16_t  rt_day_left_pwr_on_10ths_accum __attribute__((section(".battBup_noinit"))); //  WORD size (incr to 3000 = 1 minute) -- used to incr day minutes
extern uint16_t  rt_day_right_pwr_on_10ths_accum __attribute__((section(".battBup_noinit"))); 

extern uint8_t  rt_left_vat_filtered_event_yn __attribute__((section(".battBup_noinit")));      //  Set to YES to signal user has filtered the oil
extern uint8_t  rt_right_vat_filtered_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has filtered the oil

extern uint8_t  rt_left_vat_filter_declined_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has declined "Filter Now" prompt
extern uint8_t  rt_right_vat_filter_declined_event_yn __attribute__((section(".battBup_noinit")));    //  Set to YES to signal user has declined "Filter Now" prompt

extern uint8_t  rt_left_vat_disposed_event_yn __attribute__((section(".battBup_noinit")));      //  Set to YES to signal user has disposed the oil
extern uint8_t  rt_right_vat_disposed_event_yn __attribute__((section(".battBup_noinit")));     //  Set to YES to signal user has disposed the oil
//  Note: set to "NO" at start of disposed.  If "NO", set to "YES" when drained to shuttle or pumped to
//  bulk dispose tank.  Stats code sets to "ACKD" (not "NO") when counted.  This avoids multiple counts
//  for the same dispose operation -- ie pump for a while, check pan, pump some more should count as 1.

extern uint8_t  rt_left_vat_recovery_test_event_yn __attribute__((section(".battBup_noinit")));       //  Set YES when we complete a recovery test.
extern uint8_t  rt_right_vat_recovery_test_event_yn __attribute__((section(".battBup_noinit")));      //  Stats routine will record time into daily stats.


//  R u n - T i m e   E r r o r   L o g g i n g 
//  Error conditions are logged via these real-time variables.
extern uint8_t  rt_left_err_event_yn __attribute__((section(".battBup_noinit")));           //  Set to YES to signal we have a new error to log
extern uint8_t  rt_left_err_event_code __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_err_event_letter __attribute__((section(".battBup_noinit")));
extern int16_t  rt_left_err_event_data __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_left_err_event_global __attribute__((section(".battBup_noinit")));

extern uint8_t  rt_right_err_event_yn __attribute__((section(".battBup_noinit"))); 
extern uint8_t  rt_right_err_event_code __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_err_event_letter __attribute__((section(".battBup_noinit")));
extern int16_t  rt_right_err_event_data __attribute__((section(".battBup_noinit")));
extern uint8_t  rt_right_err_event_global __attribute__((section(".battBup_noinit")));

/* ++++++++++  e n d   o f   S t a t s N V R a m   d a t a s e g  +++++++++++ */




//  F u n c t i o n   P r o t o t y p e s

// #pragma function=banked

void st_pu_init0_stats_manager( void );

// void st_add_item_to_error_log( uint8_t left_right_vat, uint8_t e_code, uint8_t e_subcode );

void st_update_cook_cycle_stats( const uint8_t prod_btn_num, const uint8_t stop_code,
                                 const uint8_t left_right_vat, const uint8_t tmr_posn );

void st_reset_usage_data( void );

void st_reset_all_stats_and_save( void );

void st_finish_stats_updates_and_save( int16_t save_delay_secs );

void st_call_stats_manager( void );


// #pragma function=default

#endif // STATS_H

/* end of file */


