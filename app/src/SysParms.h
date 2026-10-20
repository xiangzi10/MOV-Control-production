/* *********************************************************************** */
/*                                                                         */
/*                          S y s P a r m s . H                            */
/*                                                                         */
/*  This file also declares all "checksum protected" system settings --    */
/*  like DegC/DegF preference, programmed volume and tone settings,        */
/*  calibration data, etc., and provides routines for their management     */
/*  (fetch from and save into eeprom, validate checksum, etc).             */
/* *********************************************************************** */

#ifndef SYSPARMS_H
#define SYSPARMS_H

#include "Analog.h"
#include "dataLog.h"

/* ************************************************************************* */
/* ******************   S Y S T E M   S E T T I N G S   ******************** */
/* ************************************************************************* */

// This value will change if any variable is added to the sys1,2,3 structs.
// It will be stored in sys1.sys_version.
#define CURRENT_SYS_VERSION 2 // last update:  misc_options, misc_LOW_TMP_LOCKOUT bit added.

//  C h e c k v a l u e   P r o t e c t e d   S y s t e m   S e t t i n g s 
//  The variables in this block represent programmable "system" settings,
//  which are protected by a checkvalue and are managed and periodically
//  validated so as to assure their integrity.


// -------------- Start of checksum-protected data area --------------------

// - - - - - - - -  S Y S 1 :  Calibration, Fryer Type, Serial Number - - - - - - - - 

#define FRYER_SERIAL_NUMBER_CHARS 9

#ifdef COOK_INTERVALS_SUPPORTED
#pragma pack(1)
#endif

typedef struct
{
     uint16_t  checkvalue;        //  Checkvalue for this data block

     //  ----- S e r i a l   N u m b e r -----

#define FRYER_SERIAL_NUMBER_CHARS 9

     char /*uint8_t*/  fryer_serial_num[FRYER_SERIAL_NUMBER_CHARS];    //  Fryer serial number: BHyymm999 for LVE, BUyymm999 for LVG

     uint8_t  sys_version;       //  Identifies version of this "sys" block. (a software upgrade might
                              //  need to init new fields in sys block of existing unit, etc)

     //  -----  F r y e r   T y p e  -----
     uint8_t  fryer_type;             //  Bit mapped features of the fryer

#define ft_GAS                0x02      //  1 = Gas, 0 = Electric
#define ft_SPLIT_VAT          0x01      //  1 = Split vat, 0 = Full vat

#define ft_DEFINED_BITS       0x03      //  Mask to zero out unused bits.


     //  ----- C a l i b r a t i o n -----
     //  These two-point calibrations are used to correct gain and offset errors in the circuits.  
     //  Calibrated reference resistors are applied to the rtd inputs, letting us characterize the
     //  gain & offset errors in the RTD divider and amplifier circuits by a "y=mx+b" formula.  
     uint8_t           rtd_calib_yn[NUM_RTDS];    //  = YN_YES ==> has been calibrated 
                                        //  Else probably at brand new board "default" value...
     int_mx_b_type  rtd_calib_mx_b[NUM_RTDS];


     //  ----- User-adjustable Calibration information -----
     //  These simple offset corrections may be used to correct offset errors in the RTD sensors, 
     //  or to adjust temperature inputs so as to estimate temperatures elsewhere in the equipment.
     //  For example, if the temperature in the middle of the pot is typically 10�F higher than the
     //  temperature at the rtd location, then these offsets can be used to make that adjustment.

// >>> eliminate these:
     uint8_t  rtd_user_offset_yn[NUM_RTDS];   //  = YN_YES ==> has been adjusted;  Else probably at "default" value...

// >>> change these to signed char (one byte offsets)
     int16_t  rtd_user_offset[NUM_RTDS];      //  +/- user-adjustable offset


// >>> eliminate this:
     uint8_t  cpu_tmp_user_offset_yn;  //  = YN_YES ==> has been adjusted;  Else probably at "default" value...

// >>> change this to signed char (one byte offset)
     int16_t  cpu_tmp_user_offset;     //  +/- user-adjustable offset

       // ----- ^^^ Values above this line we try to preserve through an initialize operation... -------


} sys1_type;


// - - - - - - - -  S Y S 2 :  H P Parameters, Filter Parameters, etc.  - - - - - - - - 

typedef struct
{
     uint16_t  checkvalue;        //  Checkvalue for this data block

     //  ----- M i s c   O p t i o n s -----
     uint16_t  misc_options;           //  16-bit Bit mapped option flags

#define misc_DDMMYY_DATE                     0x8000 //  1: Show date as Euro DD-MM-YY.  0: US MM-DD-YY.

#define misc_24HR_CLOCK                      0x4000 //  1: Time-of-day in 24-hour format. 0: Time-of-day in AM/PM format.

#define misc_USER_POLISH_ENABLED             0x2000

#define misc_HEAT_ERR_ENABLED                0x1000 //  1: Normal -- continually monitor heat working yes/no
                                                    //  0: DON'T monitor for E-22 "No Heat" error

#define misc_LOW_TMP_LOCKOUT                 0x0800 //  1: Low temperature lockout is enabled (for cook start).
                                                    //  0: Low temperature lockout is disabled (for cook start).
/*	
#define misc_HEAT_DURING_FILL_ENABLED	0x0400	//  1: AutoFilter: Turn heat on when filling, if above probe
                                                  //  0: Heat stays off until filter completed

#define misc_PILOT_DURING_FILTER_OK		0x0200	//  1: Ok to leave pilot on during drain, wash, fill
                                                  //  0: Fan and pilot turned off during drain, wash, fill
*/

#define misc_ENERGY_SAVE_ENABLED			0x0100	//  1: Energy Save Mode is enabled (Gas Fryers)
                                                //  0: Energy Save Mode is disabled


//  Zone setting always appears in Setup mode -- no longer a conditional item
//#define misc_NEED_TO_DO_ZONE            0x0080    //  1: Zone has not been set yet
                                                    //  0: Zone has been set - hide it in Setup mode
#define misc_ALARM_AUTO_CANCEL			0x0080	//  1: Auto Cancel - uses the alarm_max_active_secs parameter
                                                                                                        //  0: Manual - must press button to stop the alarm

#define misc_NEED_TO_DO_SETUP                0x0040	//  1: (new fryer) Activate "Set-up" (install) mode on power up

#define misc_IDLE_MODE_ENABLED               0x0020	//  1: Idle Mode is enabled   // IDLE ADDED: 1/10/2013 JLD   */
                                                //  0: Idle Mode is disabled   // IDLE ADDED: 1/10/2013 JLD

#define misc_IDLE_BTN_ENABLED                0x0010	//  1: Btn 0 (last prod btn) is manual Idle button   // IDLE ADDED: 1/10/2013 JLD
                                                //  0: Btn 0 is a normal product button            // IDLE ADDED: 1/10/2013 JLD

#define misc_OK_TO_SKIP_SKIM				0x0008	//  1: User can skip ahead on the "SKIM VAT" prompt.
                                                                                                        //  0: User has to wait out the "SKIM VAT" prompt.

#define misc_DISPOSE_REQUIRES_PWD  0x0004	//  1: User must enter USG password to access dispose
                                                  //  Since we don't have RTI keyswitch to lock out unauthorized
                                                  //  oil disposals, we'll have a password option.

#define misc_MODBUS_COM_ENABLED			0x0002	//  1: A modbus comm system such as LONWorks is running.

#define misc_AUTO_MONDAY_REPORT			0x0001	//  1: Automatically print a report Monday mornings
                                                       //  if datalogging is enabled

     // ----- Heat Control settings ----- 
     uint8_t  hc_not_cooking_pc_factor;    //  Heat Control:  Proportional Control factor

     uint8_t  hc_not_cooking_rise_adj;     //  Degrees of tmp that we'll credit for 1�F/sec rate of rise.
                                        //  ie if credit setting = 20, rate of rise = 1�F/sec,
                                        //   and pot tmp = 340, we'll use working tmp of 340+20 = 360...

     uint8_t  hc_at_setpt_pcnt;       //  Fixed duty percent to apply when exactly on setpoint

     uint8_t  hc_not_cooking_pulse_cycle_secs;    //  Seconds total cycle time of heat pulses (ON part + OFF part)

     uint8_t  hc_cooking_pulse_cycle_secs;    //  Seconds total cycle time of heat pulses (ON part + OFF part)

     // ----- Melt Mode ----- 
     //  NOTE: melt cycle = "none" is NOT an option anymore.  
     uint8_t  melt_cycle_option;      //  Type of melt -- 0 = SOLID?   Etc.


#define  MCO_SOLID       0         //  SOLID shortening -- more conservative melt cycle
#define  MCO_LIQUID      1         //  LIQUID shortening -- more aggressive melt cycle
#define  MCO_MAX_VALUE   1

     //  ----- D a t e   T i m e   O p t i o n s -----
     uint8_t  auto_dst_adj;			// Automatic Adjustment for Daylight Saving Time?
#define DST_OFF     			0			// No DST adjustments made automatically
#define DST_USA     			1			// USA, Canada: Second Sunday in March to first Sunday in November
#define DST_EUROPE  			2			// Europe: Last Sunday in March to last Sunday in October
#define DST_MEXICO  			3			// Mexico: First Sunday in April to last Sunday in October
#define DST_AUSTRALIA     	4			// Australia: First Sunday in October to first Sunday in April
#define DST_NEW_ZEALAND   	5			// New Zealand and Samoa: Last Sunday in Sept to first Sunday in Apr
#define DST_CHILE  			6			// Chile: First Sunday in September to first Sunday in April

#define NUM_DST_OPTIONS		7
#define DST_MAX_VALUE (NUM_DST_OPTIONS - 1)

     //  Start of a new day for Statistics accumulators.  A restaurant that stays open until 2:00AM 
     //  might want fryer operation (cook cycles, filters, etc.) from 12:00AM to 2:00AM to be tallied
     //  into the previous day.  I.E. 12:00AM to 2:00AM Tuesday would be tallied into Monday's data.
     uint16_t  begin_new_day_ctime;    //  Time of day that stats accums should switch over to a new day.
     

   // DATA LOGGING
     uint8_t  dataLoggingEnabled;			// TRUE ==> data logging feature is enabled
     DataLogOutputTo  dataLogOutputTo;	// What communications system is normally enabled?
                                                                 //  RS232, USB File, (see dataLog.h)
     DataLogContent  dataLogContent;		// What type of data are we logging?
                                                                 //  Activity Log, Lab data, Summary, (see dataLog.h)
     uint8_t  dataLogPeriodSeconds;  		// Logging Period in seconds, for auto timed logging


     //  ----- M o d b u s   /   L o n W o r k s   /   C o m m -----

     uint8_t my_ctrl_posn_id;        //  For internal gateway, my ctrl posn.  Usually is connection # from AIF board,
                                                           //  but we need to store here so we can communicate even if AIF board fails.

     uint8_t my_alt_device_id;       //  For external modbus with both fryers connected, unique device address.
                                                           //  Default 11, 12, 13 for Full Vat, 21, 22, 23 for Split Vat.


     //  A u t o F i l t e r ,   M a i n t e n a n c e   F i l t e r
     //  Parameters that control the filtering sequences
     uint8_t  oil_drain_secs;				// How long it takes for oil to drain from frypot.

     uint8_t  oil_wash_secs;					// How long to "wash" (filter) the oil.

     uint8_t  oil_fill_secs;					// How long it takes for oil to refill the frypot.


     uint8_t	alarm_max_active_secs;		// How long to beep alarm before auto-cancel.

     int16_t deep_clean_setpt_tmp_f; 			//Set point temp for deep clean (water clean-out)
     // SPARE BYTES for future use.  Will initialize to 0's.
     uint8_t	spare[8];						// Can add items in the future using these spare bytes.

} sys2_type;


// - - - - - - - -  S Y S 3 :  McDonald's Parameters, Operation Parameters  - - - - - - - - 

typedef struct
     {
     uint16_t  checkvalue;        //  Checkvalue for this data block

     //  P a s s w o r d s   (note: Usage Password is declared below...)
     //  Programmable passwords -- Not a null-terminated string!
     //  [0] = nbr of key strokes, [1]..[n] = key number values 1, 2, 3, etc.

     //  McDonald's passwords are (always?) 4 digits long, programmed using McD's password mode
     char  setup_password4[5];     //  Used for Fryer Setup mode
     char  usage_password4[5];     //  Used for "Reset Usage Data" in Info Mode
     char  level1_password4[5];    //  Used for Level 1 Prog Mode
     char  level2_password4[5];    //  Used for Level 1 Prog Mode
     char  get_mgr_password4[5];   //  Used for filter "Get Mgr" feature

     //  Henny Penny password up to 8 digits long (variable), programmed using Henny Penny password prog
     char  level3_password8[9];    //  Used for Henny Penny / Tech Mode and Stats Mode.

     // ----- ^^^ Values above this line we try to preserve through an initialize operation... -------

     // ----- User preferences -----
     uint8_t  world_zone;             //  Zone, Locale, Region: US, Non-US, Europe, Asia, etc.
     #define  wz_US       0        //  United States (& Canada, etc.)
     #define  wz_EUROPE   1        //  Europe
     #define  wz_CHINA    2        //  China
     #define  wz_OTHER    3        //  Previous name was wz_NON_US.  Everybody else.
     #define  wz_MAX_VALUE 3

     uint8_t  language_code;          //  languages defined in MyDefs.h

     uint8_t  second_language_code;   //  alternate display language -- Not part of official McD spec
                                   //  (0xFF means 2nd language feature disabled)

     uint8_t  deg_c_pref;             //  TRUE ==> user has set for CELSIUS operation

     uint8_t  user_defined_spkr_vol;  //  User-specified volume setting for speaker

     uint8_t  user_defined_spkr_tone; //  User-specified frequency setting

     uint8_t  second_spkr_vol;        //  Alternate volume setting for speaker (0..SPKR_MAX_VOL)
     #define SECOND_SPKR_VOL_NONE 0xFF   //  (0xFF means 2nd volume feature disabled)

     // ----- R e c o v e r y   T e s t -----
     //  (Automatically time each heatup, 250-300�F)
     uint8_t  recovery_test_limit_secs;    //  If recovery time > this value, generate an error
                                              
     // ----- P r o d u c t   B u t t o n   A s s i g n m e n t s -----
     //  What quick_config record was last used to configure button assignments
     uint8_t  quick_config_num;       

     uint8_t  buttonToProductIdx[NUM_PROD_BTNS];    //  For each button: (array indexed by "keycode-1")
                                   //   what product number (0..39) is assigned to this button? (0xFF = none)
                                   //  (key "1" is keycode 1, uses buttonToProductIdx[0], etc.)

     // ----- C o o k   T e m p s ,   T i m e r   M o d e s -----
     //  When operating in multi-cook mode, the fryer regulates to the setpt specified here,
     //  and only allows selection of compatible products.  When operating in Dedicated mode,
     //  the dedicated product's temperature is copied here.
     int16_t  left_vat_cook_tmp_setpt_f;
     int16_t  right_vat_cook_tmp_setpt_f;

     //  Each side of the control can be set independently for Dedicated or MultiCook operation
     //  NOTE: We dedicate to PROD BTN, not to a particular product!  If the buttonToProductIdx
     //  array changes, the vat will be (re)dedicated to the new product on the same button.
     uint8_t  left_side_tmr_mode;                //  TM_MULTI or TM_DEDICATED
     uint8_t  left_side_dedicated_prod_btn_idx;  //  Product button index, 0..9

     uint8_t  right_side_tmr_mode;     
     uint8_t  right_side_dedicated_prod_btn_idx;

     // ----- Filter Tracking ----- 
     uint8_t  global_filter_cycles;        //  How many cook cycles allowed before lockout
                                        //  Set to 0 to disable automatic filter prompts

     uint16_t  global_filter_time;          //  If fryer is idle for this long, generate a
                                        //  "Filter Now?" "YES NO" even if we haven't reached
                                        //  the "filter cycles" cnt yet (if we at least
                                        //  have one non-exempt cook cycle)

     //  "AIF BLOCKED" Clock Settings -- Times that automatic AIF prompts are disabled
     #define  ablk_NUM_PERIODS 4
     #define  ablk_MAX_PERIOD (ablk_NUM_PERIODS-1)

     uint8_t  DoNotDisturbEnabled;      //  True - feature enabled.  False: disabled
     uint16_t DoNotDisturbCTime[3][ablk_NUM_PERIODS];       //  Time-of-day to start the blocking period
     uint8_t  DoNotDisturbDuration[3][ablk_NUM_PERIODS];     //  Duration of the blocking period

     #define  ablk_M_F     0         //  4 start times & durations for Monday-Friday
     #define  ablk_SAT     1         //  4 start times & durations for Saturday
     #define  ablk_SUN     2         //  4 start times & durations for Sunday
     
     #define  DUR_IS_HRS_LMT 12      //  CAUTION:  Value larger than 12 could cause rollover in
                                     //  end_ctime calculation in om_OilMgmt.c, do_oil_mgmt_1hz_stuff.
      
     //  I d l e   M o d e   O p t i o n s

     uint8_t  auto_idle_minutes;           //  1..N ==> Automatically activate Idle after N minutes
                                           //  0 ==> AutoIdle feature is disabled
     int16_t  idle_tmp_setpt_f;            //  Setback Idle regulating temperature

     //  P r o g r a m m a b l e   P o l i s h   T i m e
     uint16_t  polish_secs;                 //  Program up to 10 minutes (600 seconds)


     } sys3_type;

#ifdef COOK_INTERVALS_SUPPORTED
#pragma pack()
#endif

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

//  s y s 1 ,   s y s 2 ,   s y s 3
//  These are the data structures that hold the system calibration and configuration
//  settings, passwords, operating language, temp units, filter parameters, etc.

extern uint8_t sys_settings_available;     //  Set FALSE at pwr up.  Set TRUE during pwr up
                                        //  sequence after we've loaded sys records into RAM
extern sys1_type  sys1 __attribute__((section(".battBup_noinit")));
extern sys2_type  sys2 __attribute__((section(".battBup_noinit")));
extern sys3_type  sys3 __attribute__((section(".battBup_noinit")));


//  s y s _ r e c o r d _ v a t _ c o n f i g _ i t e m _ c h a n g e d
//  This flag is set whenever we update the sys record with a new parameter value
//  and that parameter is one of the things included in the LonWorks/ModBus "Vat Config"
//  records (Deg F/C, Language, Dedicate/Multi-Prod mode, Split/Full, Gas/Elec, etc.)
extern uint8_t sys_record_vat_config_item_changed __attribute__((section(".battBup_noinit")));


//  s y s _ s a v e _ d e l a y _ t m r
//  In many situations, we expect multiple, successive changes to system parameters.
//  By implementing a "delay before save", we might avoid some extra eeprom writes.
//  This delay was much more important on controls that used Incr/Decr programming,
//  since it avoided saving on every key-repeat incr or decr, for example.  This
//  delay probably doesn't serve much purpose on controls with calculator style entry,
//  since the delay generally isn't long enough for a user to advance to another item
//  and enter another value there before the save is performed for the first parameter.
//  (Note: one delay timer is shared by all three sys data blocks.)

extern uint8_t  sys_save_delay_tmr_16hz __attribute__((section(".battBup_noinit")));   //  16 Hz countdown timer, stops at 0.
                                        //  Writes to EE held off while timer > 0.


//  s y s _ v a l i d i t y _ c h e c k _ t m r
//  This timer is used to trigger periodic checks of the validity of the "sys" record.
extern uint8_t  sys_validity_check_tmr_16hz;    //  16 hz countdown, stops at 0




//  s y s _ d a t a _ t o t a l _ l o s s _ y n
//  This "latched flag" indicates to the error reporting routines that both the ram copy
//  and the eeprom copy of the "sys" record data have been corrupted, and the "sys" record
//  had to be re-initialized to default values.  By the time this flag gets set, the sys
//  mgr code (below) has already initialized the sys record, so the error has already been
//  corrected as best we can.  This flag is simply a means of notifying the error display
//  routine so it can report what happened to the user.
//
//  When the sys mgr determines both copies of the sys record are trashed, it re-inits sys
//  and sets this "sys_data_total_loss_yn" = YN_YES.  When the error routine sees this
//  flag set, it should report the error to the user, and can reset this flag when the
//  user acknowledges the error.
//  (Note: one "total loss" flag shared by all three sys data blocks.)

extern uint8_t  sys_data_total_loss_yn __attribute__((section(".battBup_noinit")));    //  YN_YES ==>  Totally lost both copies of sys record.
                                        //  Sys gets auto-init, flag is just for error reporting.


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */



extern const char sys_world_zone_text8[wz_MAX_VALUE+1][9];


/* --------------  F U N C T I O N   P R O T O T Y P E S  ------------------- */

const char * getAutoDstText(uint8_t dstCode);

void pu_init1_load_sys_settings( void );

void call_sys_settings_manager( void );

uint16_t calcd_sys1_checkvalue( sys1_type *sys1_record_ptr );
uint16_t calcd_sys2_checkvalue( sys2_type *sys2_record_ptr );
uint16_t calcd_sys3_checkvalue( sys3_type *sys3_record_ptr );

void finish_sys1_edit_and_save( uint8_t save_delay_16ths );
void finish_sys2_edit_and_save( uint8_t save_delay_16ths );
void finish_sys3_edit_and_save( uint8_t save_delay_16ths );
void sys_set_USA_defaults_and_save( void );
void sys_set_NON_USA_defaults_and_save( void );
void init_quick_config_settings( uint8_t q );     //  Index into Quick Config array
void init_gas_fryer_settings( void );
void init_elec_fryer_settings( void );
void init_split_vat_settings( void );
void init_full_vat_settings( void );
void init_sys_settings_and_save( void );
void upgrade_sys_settings_and_save( void );


#endif // SYSPARMS_H


/* end of file */
