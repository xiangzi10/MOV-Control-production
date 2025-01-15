/* *********************************************************************** */
/*                                                                         */
/*                          D e f x x x x x . H                            */
/*                                                                         */
/*  This file simply declares "extern" statements for all the constants    */
/*  defined in the customer-specific DefXXXXX.C file (ie Def12345.C, etc). */
/* *********************************************************************** */

#define FILE_DefXXXXX_H

#include "dataLog.h"


/*  These constants are actually declared in the VERSION.C file  */
extern const char  controller_id_text8[9];
extern const char  software_release_text8[9];
extern const char  aif_software_release_text5[6];



/*  These constants are declared in the customer-specific DefXXXXX.C file.  */
extern const char  software_hp_part_num_text7[8];
extern const char  software_id_text8[9];

extern const uint8_t  show_henny_penny_for_intro;

extern const uint8_t  thisSoftwareGetsProdProgAllAccess;


/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily...                             */
// #pragma warnings=off 

extern const uint8_t default_setup_password4[];
extern const uint8_t default_usage_password4[];
extern const uint8_t default_level1_password4[];
extern const uint8_t default_level2_password4[];
extern const uint8_t default_get_mgr_password4[];

extern const uint8_t default_level3_password8[];

extern const char backdoor_password8[];
extern const char mfg_mode_password8[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */
                                   
                                   

//  This array defines keys for a 10-digit keypad (i.e. keys on right side are 7, 8, 9, 0)
extern const uint8_t key_10key_numeric_value[21];

//  These constants help define what keys can be used for keypad entry (password entry, etc.)
extern const uint8_t  first_keypad_key;
extern const uint8_t  last_keypad_key;
extern const uint16_t  keypad_number_leds;

//  What keys can be used to select products?
extern const uint8_t  first_prod_key;
extern const uint8_t  last_prod_key;

/*  Internally, products are indexed as 0..11  */
extern const uint8_t  first_prod_num;
extern const uint8_t  last_prod_num;


/*  This tables returns the "prod_leds" bit masks for use with number_btn_leds.  */
/*  This table is indexed by product INDEX #0..#11.                              */
extern const uint16_t prod_leds_tbl[10];

extern const char prod_btn_id_text3[10][4];  //  Three-character id's: -1-, -2-, -6-, -0-, etc.
                                             //  These identify product *buttons* 1, 2, 3, etc.
                                           

// extern const char  default_fryer_type;


/*  Two sets of default heat control settings, depending on fryer type  */
extern const uint8_t  default_elec_hc_at_setpt_pcnt;
extern const uint8_t  default_elec_hc_not_cooking_pc_factor;
extern const uint8_t  default_elec_hc_not_cooking_rise_adj;
extern const uint8_t  default_elec_hc_not_cooking_pulse_cycle_secs;
extern const uint8_t  default_split_elec_hc_cooking_pulse_cycle_secs;
extern const uint8_t  default_full_elec_hc_cooking_pulse_cycle_secs;

extern const uint8_t  default_gas_hc_at_setpt_pcnt;
extern const uint8_t  default_gas_hc_not_cooking_pc_factor;
extern const uint8_t  default_gas_hc_not_cooking_rise_adj;
extern const uint8_t  default_gas_hc_not_cooking_pulse_cycle_secs;
extern const uint8_t  default_split_gas_hc_cooking_pulse_cycle_secs;
extern const uint8_t  default_full_gas_hc_cooking_pulse_cycle_secs;
extern const uint8_t  default_EUROPE_full_gas_hc_cooking_pulse_cycle_secs;

/*  other settings...  */
extern const uint8_t  default_autolift_mode;

extern const uint8_t  default_cook_disp_option;

extern const uint8_t  default_quality_disp_option;

extern const uint8_t  default_prod_btns_option;

extern const uint8_t  default_melt_cycle_option;



/* =============================  M E L T   C O N T R O L  ================================ */
/*  Resources to perform melt/pulsed control of heat output.                                */

/*  Two types of melt cycles -- SOLID shortening or LIQUID shortening.
 *  SOLID parameters will be used anytime sys.melt_cycle_option != MCO_LIQUID,
 *  including when melt_cycle option = NONE, SOLID, or "invalid" values.  */

extern const uint16_t melt_elec_solid_on_pulse_10ths;
extern const uint16_t melt_elec_solid_off_pulse_10ths;
extern const uint16_t melt_gas_solid_on_pulse_10ths;
extern const uint16_t melt_gas_solid_off_pulse_10ths;

extern const int16_t melt_solid_exit_tmp_f;

extern const uint16_t melt_liquid_on_pulse_10ths;
extern const uint16_t melt_liquid_off_pulse_10ths;
extern const int16_t  melt_liquid_exit_tmp_f;



extern const uint8_t  default_deg_c_pref;
extern const uint8_t  default_fryer_type;
extern const uint8_t  default_world_zone;
extern const uint8_t  default_language_code;
extern const uint8_t  default_second_language_code;
extern const uint8_t  default_spkr_vol;
extern const uint8_t  default_spkr_tone;
extern const uint8_t  default_second_spkr_vol;


//  M u l t i - C o o k  /  T i m e r  M o d e s
extern const int16_t  default_full_vat_cook_setpt_f;
extern const uint8_t  default_full_vat_tmr_mode;
extern const uint8_t  default_full_vat_dedicated_prod_btn_num;

extern const int16_t  default_split_vat_cook_setpt_f;
extern const uint8_t  default_split_vat_tmr_mode;
extern const uint8_t  default_split_vat_dedicated_prod_btn_num;

extern const int16_t  default_split_vat_last_vat_cook_setpt_f;
extern const uint8_t  default_split_vat_last_vat_tmr_mode;
extern const uint8_t  default_split_vat_last_vat_dedicated_prod_btn_num;


//  O i l   M a n a g e m e n t

#if 0 	// >>> NO LONGER USED IN MOV -- CAN DELETE
//extern const uint8_t  default_oil_auto_fill_enabled;
//extern const uint8_t  default_oil_auto_fill_cycle_secs;
//extern const uint8_t  default_oil_auto_fill_check_jib_cnt;
extern const uint8_t  default_rtd_delta_assert_full;
extern const uint8_t  default_rtd_delta_assert_low;

extern const int16_t  default_rtd_air_cool_deg_f_per_sec_8f;
//extern const int16_t  default_level_rtd_air_cool_deg_f_per_sec_8f;

extern const int16_t  default_full_rtd_cold_oil_surround_deg_f_per_sec_8f;
extern const int16_t  default_full_rtd_hot_oil_surround_deg_f_per_sec_8f;

//extern const int16_t  default_full_level_rtd_oil_surround_deg_f_per_sec_8f;

extern const int16_t  default_split_rtd_cold_oil_surround_deg_f_per_sec_8f;
extern const int16_t  default_split_rtd_hot_oil_surround_deg_f_per_sec_8f;

//extern const int16_t  default_split_level_rtd_oil_surround_deg_f_per_sec_8f;

extern const uint8_t  default_full_max_new_pad_fill_secs;
extern const uint8_t  default_full_max_old_pad_fill_secs;
extern const uint8_t  default_full_fill_to_empty_pan_secs;
extern const uint8_t  default_full_max_fill_to_top_secs;

extern const uint8_t  default_split_max_new_pad_fill_secs;
extern const uint8_t  default_split_max_old_pad_fill_secs;
extern const uint8_t  default_split_fill_to_empty_pan_secs;
extern const uint8_t  default_split_max_fill_to_top_secs;
extern const uint8_t  default_split_new_pad_oil_replenish_secs;

extern const uint8_t  default_pan_out_changed_pad_secs;
extern const uint8_t  default_change_filter_pad_reminder_hrs;


//  Filter by Manifold Pressure:
extern const uint8_t  default_gas_refill_detect_method;
extern const uint8_t  default_gas_low_heat_on_secs;
extern const uint8_t  default_gas_low_heat_off_secs;

extern const uint8_t  default_elec_refill_detect_method;
extern const uint8_t  default_elec_low_heat_on_secs;
extern const uint8_t  default_elec_low_heat_off_secs;

extern const uint16_t  default_valve_auto_cycle_minutes;

#endif

//  Programmable polish
extern const uint16_t  default_polish_secs;


//  C l e a n - o u t  (fryer boil-out mode)
extern const uint8_t  max_clean_out_minutes;
extern const uint8_t  default_clean_out_minutes;
extern const int16_t  max_clean_out_tmp_f;
extern const int16_t  min_clean_out_tmp_f;
extern const int16_t  default_clean_out_tmp_f;
extern const int16_t  max_clean_out_tmp_c;
extern const int16_t  min_clean_out_tmp_c;
extern const int16_t  default_clean_out_tmp_c;

//  Filter defaults may depend on full vat or split vat
extern const uint8_t  default_split_vat_global_filter_cycles;
extern const uint8_t  default_full_vat_global_filter_cycles;
extern const uint16_t  default_global_filter_time;

//  Recovery test (timed heatup 250-300�F)
extern const uint8_t  default_full_elec_recovery_test_limit_secs;
extern const uint8_t  default_full_gas_recovery_test_limit_secs;
extern const uint8_t  default_split_elec_recovery_test_limit_secs;
extern const uint8_t  default_split_gas_recovery_test_limit_secs;

//  Data logging
extern const uint8_t  default_data_logging_on_yn;
extern const uint8_t  default_data_log_format_code;
extern const uint8_t  default_data_log_trigger_mode;
extern const uint8_t  default_data_log_auto_period_secs;

extern const uint16_t  default_change_oil_cook_cnt;
extern const uint16_t  default_change_oil_hrs;

//  M i s c e l l a n e o u s
extern const uint16_t  default_misc_options;

extern const uint8_t  default_auto_dst_adj;

extern const uint16_t  default_begin_new_day_ctime;

//  I d l e       // IDLE ADDED: 1/10/2013 JLD
extern const uint8_t	 default_auto_idle_minutes;
extern const int16_t  default_idle_tmp_setpt_f;
extern const int16_t  default_idle_tmp_setpt_c;


//  C o m m u n i c a t i o n s
//extern const uint8_t  default_comm_interface;
//extern const uint8_t  default_datalog_format_code;
//extern const uint8_t  default_datalog_trigger_code;
//extern const uint8_t  default_datalog_auto_period_secs;

extern const uint8_t  default_dataLoggingEnabled;
extern const DataLogOutputTo  default_dataLogOutputTo;
extern const DataLogContent  default_dataLogContent;   			//  Selects data content.
extern const uint8_t  default_dataLogPeriodSeconds;    //  Logging Period in seconds, for "LAB"-type logging


// Override vat setpoint - use this value as a substitutioin for an out of range setpoint (i.e. 450F) 
extern const int16_t  overrideVatCookSetPointF;

/*  MIN / MAX Limits are specified here, since they may change from one version to another  */

extern const int16_t  max_setpt_tmp_f;
extern const int16_t  min_setpt_tmp_f;
extern const int16_t  max_setpt_tmp_c;
extern const int16_t  min_setpt_tmp_c;

extern const uint16_t  max_cook_secs;

extern const uint16_t  max_quality_secs;

extern const uint8_t  min_load_comp;		/*  Min programmable Load Compensation setting  */
extern const uint8_t  max_load_comp;        /*  Max programmable Load Compensation setting  */
extern const uint8_t  default_load_comp;    /*  default Load Compensation setting  */

extern const uint8_t  min_load_comp_ofs_f;  /*  Min programmable Load Comp Offset setting (as Offset below setpt) */
extern const uint8_t  max_load_comp_ofs_f;  /*  Max programmable Load Compensation setting (as Offset below setpt) */
extern const uint8_t  default_load_comp_ofs_f;

extern const uint8_t  min_load_comp_ofs_c;
extern const uint8_t  max_load_comp_ofs_c;
extern const uint8_t  default_load_comp_ofs_c;

extern const uint8_t  min_load_anticip_secs;
extern const uint8_t  max_load_anticip_secs;
extern const uint8_t  default_load_anticip_secs;

extern const uint8_t  min_cooking_pc_factor;
extern const uint8_t  max_cooking_pc_factor;
extern const uint8_t  default_cooking_pc_factor;


extern const uint8_t  max_filter_suggested_pcnt;
extern const uint8_t  min_filter_suggested_pcnt;
// extern const byte  max_filter_lockout_pcnt;  // REMOVE FILTER LOCKOUT   2/14/2013 JLD
// extern const byte  min_filter_lockout_pcnt;  // REMOVE FILTER LOCKOUT   2/14/2013 JLD

extern const uint8_t  max_filter_cycles;    /*  Max filter cycles setting -- 100 = force filter after cooking 100 times  */
extern const uint8_t  min_filter_cycles;    /*  Min filter cycles setting -- 0 = no forced filter  */


extern const int16_t  oil_tmp_high_limit_f;
extern const int16_t  cpu_tmp_high_limit_f;


extern const uint8_t  cook_alarm_autocancel_16ths;
extern const uint8_t  cook_alarm_autocancel_8ths;

extern const uint8_t  cook_eoc_autocancel_16ths;
extern const uint8_t  cook_eoc_autocancel_8ths;

extern const uint8_t  close_enough_to_consider_done_secs;

extern const int16_t  heat_on_tmp_limit_f;    /*  Heat output kept off if tmp > limit */


extern const uint8_t  default_cook_prod_num;
extern const int16_t  default_cook_setpt_f;
extern const int16_t  default_cook_setpt_c;

// Deep Clean Setpoint values
extern const int16_t min_deep_clean_setpt_tmp_f;
extern const int16_t max_deep_clean_setpt_tmp_f;
extern const int16_t default_deep_clean_setpt_tmp_f;

/* -------- E m p t y   I n t e r v a l s ,   E m p t y   A l a r m s --------
*  Note: the DEFxxxxx.C file also declares the following init constants,
*  which can't be described here unless the .C file we are currently compiling
*  has already #included the "PRODUCTS.h" file -- so it understands the 
*  "interval_type" and "alarm_type" data structures...  Some modules that 
*  need to #include the DEFxxxxx.H file have no idea what product records 
*  look like... and would consequently choke on the following definitions.
*  */

//#ifdef FILE_Products_H
// >>> The LOV has products.c and h so include these externs.

	extern const prod_type   empty_prod;
  	extern const alarm_type  empty_alarm;

  	extern const prod_init_type* const prod_default_data_ptr[NUM_PRODS];

//#endif


extern const quick_config_type quick_config[];

extern const uint8_t numQuickConfigs;

extern const uint8_t default_full_vat_quick_config;

extern const uint8_t default_split_vat_quick_config;



/*  end of file  */

