/* *********************************************************************** */
/*                                                                         */
/*                          D e f C o m m o n . C                          */
/*                                                                         */
/*  This file contains COMMON defines, which generally do not differ from  */
/*  one customer to another.  ALL targets will include this DefCommon.C.   */
/* *********************************************************************** */

#include "MyDefs.h"

#include "CookMode.h"     /*  Default "cook mode operation" #defines.  */
#include "dataLog.h"
#include "Display.h"
#include "FryrMode.h"
#include "KeyInp.h"
#include "Products.h"     /*  Product record and interval definitions  */
#include "SpkrCtrl.h"
#include "SysParms.h"     /*  Definitions for Language Code, Oven Type, etc  */


/*   V A R I A B L E   D E C L A R A T I O N S    */

//  P a s s w o r d s
//  NOTE: byte[0] is the number of key codes in the password.
//  The remaining bytes are numbers corresponding to password digits.

const uint8_t mfg_mode_password8[] = { 8,   1, 1, 2, 2, 1, 1, 2, 2 };

//  This password will ALWAYS work IF THE MAIN TEMP PROBE IS UNPLUGGED.
//  To disable this backdoor feature, set the "number of keystrokes" (first char)
//  to a number bigger than the user is allowed to enter for a password -- 
//  i.e. 100 or so.  (Can't enter 100 chars, so can't match.)

const uint8_t backdoor_password8[] =  { 7,   5, 5, 5, 1, 2, 1, 2 };




/*  Speaker Volume and Tone  */

#ifdef DEBUG_VOLUME
const uint8_t  default_spkr_vol = 3;	// >>> DEBUG VOLUME.  cjv.
#else
const uint8_t  default_spkr_vol = 8;	// Production volume value.
#endif

const uint8_t  default_spkr_tone = TONE(1300);

const uint8_t  default_second_spkr_vol = SECOND_SPKR_VOL_NONE;  //  0xFF ==> 2nd volume feature disabled


//  Heat control settings -- default values depend on fryer type



//  L O V   --   E l e c t r i c
const uint8_t  default_elec_hc_not_cooking_pc_factor = 9;

const uint8_t  default_elec_hc_at_setpt_pcnt = 9;          //  Pcnt duty cycle to apply when we are right on setpoint

const uint8_t  default_elec_hc_not_cooking_rise_adj = 30;  //  At 1�F/sec rate of rise, we expect 25 deg overshoot

const uint8_t  default_elec_hc_not_cooking_pulse_cycle_secs = 60;   //  Use 60-second heat cycle while idle

const uint8_t  default_split_elec_hc_cooking_pulse_cycle_secs = 60; //  Split: 60-second heat cycle while cooking
const uint8_t  default_full_elec_hc_cooking_pulse_cycle_secs = 30;  //  Full: 30-second heat cycle while cooking



//  L O V   --   G a s
const uint8_t  default_gas_hc_not_cooking_pc_factor = 9;

const uint8_t  default_gas_hc_at_setpt_pcnt = 9;          //  Pcnt duty cycle to apply when we are right on setpoint

const uint8_t  default_gas_hc_not_cooking_rise_adj = 30;  //  At 1�F/sec rate of rise, we expect xx deg overshoot

const uint8_t  default_gas_hc_not_cooking_pulse_cycle_secs = 60;   //  Use 60-second heat cycle while idle

const uint8_t  default_split_gas_hc_cooking_pulse_cycle_secs = 60; //  Split: 60-second heat cycle while cooking
const uint8_t  default_full_gas_hc_cooking_pulse_cycle_secs = 60;  //  Full: 60-second heat cycle while cooking

const uint8_t  default_EUROPE_full_gas_hc_cooking_pulse_cycle_secs = 30;  //  Full: 30-second heat cycle while cooking


/* =============================  M E L T   C O N T R O L  ================================ */
/*  Resources to perform melt/pulsed control of heat output.                                */

//  Two types of melt cycles -- SOLID shortening or LIQUID shortening.
//  SOLID parameters will be used anytime sys.melt_cycle_option != MCO_LIQUID,
//  including when melt_cycle option = NONE, SOLID, or "invalid" values.

//  OFE Electric melt pulses (for solid shortening)
const uint16_t melt_elec_solid_on_pulse_10ths = (2*10);
const uint16_t melt_elec_solid_off_pulse_10ths = (18*10);
                   
//  OFG Gas melt pulses (for solid shortening) 
const uint16_t melt_gas_solid_on_pulse_10ths = (5*10);
const uint16_t melt_gas_solid_off_pulse_10ths = (25*10);

const int16_t melt_solid_exit_tmp_f = (180);

//  LIQUID shortening (gas & electric both the same)
//  NOTE: Solid shortening automatically switches over to liquid pulse rates once we reach 175�F.
const uint16_t melt_liquid_on_pulse_10ths = (15*10);
const uint16_t melt_liquid_off_pulse_10ths = (15*10);
const int16_t	melt_liquid_exit_tmp_f = (180);


//  C l e a n - o u t  (fryer boil-out mode)
const uint8_t  max_clean_out_minutes = 60;      //  How long to run the cleaning function

const int16_t  max_clean_out_tmp_f = 195;       //  Phil Deacon requested clean-out tmp limited to 195�F
const int16_t  min_clean_out_tmp_f = 100;       //  (Previously we allowed prog to 212�F)

const int16_t  max_clean_out_tmp_c = 90;        //  (90C = 194F)
const int16_t  min_clean_out_tmp_c = 40;




//  D a t a   L o g   O p t i o n s
const uint8_t  default_dataLoggingEnabled = TRUE;
const DataLogOutputTo  default_dataLogOutputTo = dlout_USB_FILE;	// Choices:  USB or RS232.
const DataLogContent  default_dataLogContent = dlc_ACTIVITY_LOG;  // Choices:  Activity or Lab.
const uint8_t  default_dataLogPeriodSeconds = 1;     //  Logging Period in seconds, for "LAB"-type logging

// NOTE:  Monday morning report (enabled) and Lonworks (enabled) are bits in sys2.misc_options.
// They are configured as on/off in default_misc_options located in Def83829.c.



//  Recovery test (timed heatup 250-300�F)
const uint8_t  default_full_elec_recovery_test_limit_secs = 100;    // 1 min 40 sec
const uint8_t  default_split_elec_recovery_test_limit_secs = 100;
const uint8_t  default_full_gas_recovery_test_limit_secs = 145;     // 2 min 25 sec
const uint8_t  default_split_gas_recovery_test_limit_secs = 145;

//  O i l   M a n a g e m e n t

//  Programmable polish
#ifdef	McDONALDS_MOV // was McDONALDS (now McDONALDS_MOV) which was never defined before.
const uint16_t  default_polish_secs = (5*60);    //  Default to 5 minutes
#else
const uint16_t  default_polish_secs = (15*60);    //  Default to 15 minutes
#endif


/* ------------- P R O G R A M M I N G   L I M I T S ,  E T C . ------------- */

/*  R e f e r e n c e   T a b l e   o f   T e m p e r a t u r e   E q u i v a l e n t s
 *
 *   80c = 176f     85c = 185f     90c = 194f     95c = 203f    100c = 212f    105c = 221f
 *
 *  180c = 356f    185c = 365f    190c = 374f    195c = 383f    200c = 392f    205c = 401f   */
 
// Override vat setpoint - use this value as a substitutioin for an out of range setpoint (i.e. 450F) 
const int16_t  overrideVatCookSetPointF = 325;

const int16_t max_setpt_tmp_f = 375;
const int16_t min_setpt_tmp_f = 190;

const int16_t max_setpt_tmp_c = 191;      /* 190C = 374F  */
const int16_t min_setpt_tmp_c =  90;      /*  90C = 194F  */

#ifdef COOK_INTERVALS_SUPPORTED
const uint16_t max_intvl_secs = ( (59 * 60) + 59);
#endif

const uint16_t  max_cook_secs = ((60*60)+0);

const uint16_t  max_quality_secs = ((99*60)+0);

const uint8_t  min_load_comp = 0;          //  Min programmable Load Compensation setting
const uint8_t  max_load_comp = 20;         //  Max programmable Load Compensation setting
const uint8_t  default_load_comp = 10;     //  Default programmable Load Compensation setting

const uint8_t  min_load_comp_ofs_f = 0;    //  Min programmable Load Comp Offset setting (as Offset below setpt)
const uint8_t  max_load_comp_ofs_f = 50;   //  Max programmable Load Compensation setting (as Offset below setpt)
const uint8_t  default_load_comp_ofs_f = 0;

const uint8_t  min_load_comp_ofs_c = 0;
const uint8_t  max_load_comp_ofs_c = 25;
const uint8_t  default_load_comp_ofs_c = 0;

const uint8_t  min_load_anticip_secs = 0;
const uint8_t  max_load_anticip_secs = 90;
const uint8_t  default_load_anticip_secs = 20;

const uint8_t  min_cooking_pc_factor = 0;
const uint8_t  max_cooking_pc_factor = 50;
const uint8_t  default_cooking_pc_factor = 0;



/*  Product filter cycles -- number of LOADS that can be cooked  */
const uint8_t  max_filter_cycles = 99;     //  Max filter cycles setting 
const uint8_t  min_filter_cycles = 0;      //  Min filter cycles setting 



//  S P E C I A L   E R R O R   L I M I T S
//  The "pot temperature software high limit" value is defined here in the
//  "custom values" file so that it can be lowered for special production
//  low-temperature units (ie prog temperatures limited to 250�F, etc.).
//  The cpu tmp high limit is defined here just for the convenience of
//  keeping it with the oil tmp high tmp limit.

const int16_t oil_tmp_high_limit_f = 405;

const int16_t cpu_tmp_high_limit_f = 180;	// original value was 160.  Raised to 180 because ARM data sheet
														// only promised linearity not offset.  cjv.



/*  O U T P U T   C O N T R O L   L I M I T S  */
/*  These constants are used as a safety check by the "perform_normal_outp_ctrl"  */
/*  routines.  By consulting these limits directly and keeping the heaters off    */
/*  when the current temperature exceeds these hardcoded limits, we protect       */
/*  ourselves from runaway or invalid setpoint requests.  (Without these guard    */
/*  values, the heat control routines would continue heating if they were given   */
/*  an invalid setpt temp of 900�F, for example.)                                 */

const int16_t heat_on_tmp_limit_f = 375;      /*  Heat kept off if tmp > limit */



/*  D E F A U L T   C O O K   P A R A M E T E R S   */

const uint8_t  cook_alarm_autocancel_16ths = (6*16);
const uint8_t  cook_alarm_autocancel_8ths = (6*8);

//  EOC auto-cancel only used if auto-lift is enabled
const uint8_t  cook_eoc_autocancel_16ths = (5*16);
const uint8_t  cook_eoc_autocancel_8ths = (5*8);


/*  This constant lets user cancel a cook cycle in the last few seconds with a simple
 *  key press instead of a press-and-hold.  Cycles stopped in the last few seconds --
 *  as defined here -- will be recorded in the stats the same as if they'd actually
 *  hit the end-of-cycle "*DONE*" indication (ie stop count 'd').  */
const uint8_t  close_enough_to_consider_done_secs = (5);


/*DEEP CLEAN TEMPERATURE SETPOINTS
 * These constants will be used for deep cleaning cycle. */
const int16_t min_deep_clean_setpt_tmp_f = 100;
const int16_t max_deep_clean_setpt_tmp_f = 195;
const int16_t default_deep_clean_setpt_tmp_f = 195;

/* end of file */
