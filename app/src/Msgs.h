/* ***************************************************************************
*
*                              M s g s . H
*
*  This file contains the type definitions, constants, function prototypes, 
*  etc, for the Display Updating, Message displays, etc.
*
*
***************************************************************************** */

#ifndef MSGS_H
#define MSGS_H



/* ========================================================================== */
/*                                                                            */
/*               M E S S A G E   D I S P L A Y   S Y S T E M                  */
/*                                                                            */
/* ========================================================================== */


/*  M E S S A G E   S U B S T I T U T I O N   C H A R A C T E R S   */

/*  F o r   " M e s s a g e "  d e f i n i t i o n s   o n l y :
*
*  ASCII Codes 0..0x0F are the "substitution" characters, allowing
*  one level of character indirection/substitution.  If the message
*  display update code encounters an ASCII code 0-15, it fetches the
*  corresponding byte from the substitution array, and uses that
*  value for next displayed message character.
*
*  This feature allows "run-time" information to be coded into 
*  the predefined messages (scrolling or sequenced messages).
*
*  For example, we might design an error message to scroll:
*        "IT'S TOO HOT -- CURRENT TEMP. IS xxxxx...".  
*  We can substitute the current temperature into the "xxxxx" part
*  of the message by actually coding sSUB_0 to sSUB_4 in the x's of
*  the hardcoded (constant) message definition.  This tells the
*  message display routine to get the corresponding ascii characters
*  from the msg_sub_digit's array.  At run-time, then, we simply need
*  to put the appropriate temperature ("123°F") into the 
*  msg_sub_digit[0]..[4] characters.  If we continue to update the
*  temperature value there, it will even change appropriately as the
*  message scrolls across the displays.
*
*  */

#define  NUM_MSG_SUB_DIGITS  16
#define  MAX_MSG_SUB_DIGIT  (NUM_MSG_SUB_DIGITS-1)

extern char  msg_sub_digit[NUM_MSG_SUB_DIGITS];  



/*  m s g _ b l i n k _ r e f
*  This variable operates like a blink reference except that it is tied
*  specifically to the message display routines, and is designed to let
*  user-io routine synchronize other display activity (LED blinking, etc)
*  to the message display activity.
*
*  The message display routine resets this reference to all 1's at the
*  start of a message, then decrements the reference at each call.
*  This gives use the same time-base as the normal bln_tmr_ref, but
*  synchronized to the message display.
*  */

// extern uint8_t  msg_blink_ref;


/*  m s g _ s i g n a l _ c o d e
*  This variable is used to let the user-io routine synchronize other 
*  display (LED blinking, etc) or audio activity to the message display 
*  activity.  "Signal" values can be embedded in the message definition 
*  itself, and the value of "msg_signal_code" will be updated as the
*  embedded assignments are encountered.
*
*  The message display routine resets this signal_code to 0 at the
*  start of a message (first time through or when repeating msg).
*  The value of msg_signal_code will change ONLY if the message itself
*  makes assignments via the "SET_SIGNAL" command codes.
*
*  EXAMPLE:  A scrolling help message:
*
*    "Press START to begin cooking or STOP to cancel preheat..."
*
*  If we want to blink the leds above the START and STOP buttons in
*  synchronization with the scrolling message, we can embed signals
*  in the message definition:
*
*         "Press ",
*         SET_SIGNAL 1,  "START to begin cooking or ",
*         SET_SIGNAL 2,  "STOP to cancel preheat...",
*         SET_SIGNAL 0,  END
*
*  The application code can then coordinate the LED activity:
*
*         display_msg( help_msg, main_display, 6 );
*         if ( msg_signal_code == 1 )
*              blink_the_start_led;
*         else if ( msg_signal_code == 2 )
*              blink_the_stop_led;
*
*  This makes it easy to change messages without having to go back and
*  alter fixed-time led activity in the application code, and can let
*  us display message variations (ie different languages, etc) which 
*  alter the timing and duration of the messages without having to
*  perform any special handling in the display.  Also, variations in
*  scroll rates are automatically taken care of.
*  
*  */

// extern uint8_t  msg_signal_code;


/*  m s g _ d i s p l a y e d _ c n t
 *  This count is zeroed out automatically every time we start a new message (either by "reset_msg_disp"
 *  or by auto-detection of displaying a new message).  Each time we hit the end of the message, the
 *  count is incremented (whether we repeat the message or not).
 *
 *  This count may be reset directly, as desired, by any routine.  This count is mainly useful for 
 *  song synchronization with repeating messages (like error messages, user prompts, etc.).  Typically,
 *  the user-io routine will watch for the desired number of message cycles to pass, then will play
 *  the song again and reset the msg_displayed_cnt back to 0.
 * 
 *  For example, assume we want to sound the "error siren" at the start of every fourth repetition
 *  of the current error message.  As we init error io mode, reset_msg_display and play the first error siren.
 *  Then we display our "repeating" error message.  When we see the msg_displayed_cnt hit 4, we know that
 *  the message has display has cycled through four times, so we reset it to 0 and again play the error siren.
 *  This helps synchronize the siren to the start of the message display sequence, rather than just popping
 *  up anytime as it would with a fixed delay.  */

// extern uint8_t msg_displayed_cnt;




//  M e s s a g e   M a n a g e r   D a t a   S t r u c t u r e 
//  This data structure is used to manage the scrolling message in a virtual display.
//  The results from the virtual display are then copied into the real display area. 

typedef struct
{
	uint8_t 	state;              //  Current state of this messaging data structure
	const char	*msg_start_ptr;    //  Pointer to the start of the message we are doing
	const char	*msg_ptr;          //  Our current position within the message
	uint8_t	ticker;             //  Countdown "ticker" for pause/scroll delays
	uint8_t	cursor;             //  Current cursor position -- 0 = at first char
	uint8_t	scroll_ticks;       //  Number of "ticks" to delay for each scroll character

	char	digit[16];          //  The "virtual display line" -- working area
	
	uint8_t	signal_code;        //  Can be controlled by msg script to coordinate beeps, etc.
	uint8_t	displayed_cnt;      //  Incremented each time msg hits end
	
	uint8_t	exe_indent;         //  Used for parsing "IF" statements and nesting
	uint8_t	if_token_indent;    //  Used for parsing "IF" statements and nesting

} msg_mgr_type;
     


//  We need structures to support independent message displays on the
//  left and right sides.  We'll also set up a message manager that is
//  used for "global" messages -- ie program modes, etc., that use full display.

//  NOTE: Msg routine automatically selects left or right msg mgr based on the value
//  of the dest_ptr (destination pointer).  For "global" routines like prog mode,
//  could be using either left or right, depending on where message starts.
//  Can use left_msg_mgr and have message spill over into the right half of display.

extern msg_mgr_type left_msg_mgr;

extern msg_mgr_type right_msg_mgr;



//  L e f t   S i d e   o r   R i g h t   S i d e ?
//  The message display system now supports two simultaneous message displays, 
//  which may operate independently on the left side and the right side.
//  The message display routine examines the destination address (display digits)
//  and uses the right_msg_mgr if dest_addr >= &main_disp.digit[8]; otherwise, it
//  uses the left_msg_mgr.  Note that either display could be used for "global"
//  message displays, such as those used in programming mode, etc.  If a displayed
//  message starts in the left side of the display, the left_msg_mgr will be used
//  to execute the display, but the message itself may extend into the right half
//  of the display without any problems.
//
//  Note: For convenience and efficiency, some routines (like "msg_is_done()")
//  do not require a parameter.  Instead, they always work with the msg mgr
//  pointed to by msg_mgr_ptr.  In the normal course of operation, the routine
//  would call "disp_msg( xyz_msg, &main_disp.digit[10], 6 )", which then
//  sets msg_mgr_ptr to the left_ or right_msg_mgr (depending on destination).
//  Then, a subsequent call to "if ( msg_is_done() )" will refer to the message
//  that was just processed by the disp_msg() routine.
//
//  Also, routines can access msg_mgr_ptr.signal_code, msg_mgr_ptr.displayed_cnt,
//  etc., as long as these references appear just after a call to disp_msg().

extern msg_mgr_type *msg_mgr_ptr;      //  set left or right by disp_msg();
     



/* ----------------  M e s s a g i n g   R o u t i n e s  ---------------- */

void pu_init0_msg_sys( void );

void reset_all_msg_disp( void );


//  These routines all set msg_mgr_ptr to left_msg_mgr or right_msg_mgr,
//  based on the destination pointer (display digit where msg will start).
void select_msg_mgr( const char *dest_ptr );

void reset_msg_disp( const char *dest_ptr );

void disp_msg( const char *msg_start_ptr, char *dest_ptr, uint8_t dest_width );


//  This routine works with msg mgr currently pointed to by msg_mgr_ptr
uint8_t msg_is_done( void );

/*   M e s s a g e s   */

extern const char a_to_d_failure_error_msg[];
extern const char activate_idle_yes_no_msg[];
extern const char aif_blocked_disabled_exit_msg[];
extern const char aif_blocked_enable_disable_msg[];
extern const char alert_tone_prog_mode_intro_msg[];
extern const char ask_clean_complete_msg[];
extern const char ask_drain_pan_ready_msg[];
//extern const char ask_fill_vat_msg[];
extern const char ask_filter_now_yes_no_msg[];
extern const char ask_rinse_again_msg[];
extern const char ask_scrub_complete_msg[];
extern const char ask_shuttle_in_place_msg[];
extern const char ask_vat_dry_msg[];
extern const char ask_vat_empty_msg[];

extern const char canceled_msg[];
extern const char checking_for_permission_msg[];
extern const char clean_out_ask_quit_msg[];
extern const char clean_out_ask_rinse_complete_msg[];
extern const char clean_out_ask_solution_added_msg[];
extern const char clean_out_ask_start_clean_msg[];
extern const char clean_out_cleaning_done_msg[];
extern const char clean_out_cleaning_msg[];
extern const char clean_out_must_drain_oil_first_msg[];
extern const char clean_out_remove_solution_msg[];
extern const char clean_out_rinse_msg[];
extern const char clean_out_oil_removed_yes_no_msg[];
extern const char close_manual_drain_msg[];
extern const char close_manual_drain_yes_msg[];
extern const char close_purge_valve_msg[];
extern const char close_return_valve_msg[];
extern const char commInterface_msg[];
extern const char comm_failed_error_msg[];
extern const char cook_eoc_msg[];
extern const char cooking_msg[];
extern const char cpu_too_hot_error_msg[];
extern const char cs_auto_dst_adj_msg[];
extern const char cs_begin_new_day_twosec_msg[];
extern const char cs_date_msg[];
extern const char cs_hour_msg[];
extern const char cs_minute_msg[];
extern const char cs_misc_24hr_clock_msg[];
extern const char cs_month_msg[];
extern const char cs_set_date_and_time_intro_msg[];
extern const char cs_year_msg[];

extern const char dc_autoMondayReport_msg[];
extern const char dc_com_stats_msg[];
extern const char dc_dataLoggingEnabled_msg[];
extern const char dc_datalog_content_msg[];
//extern const char dc_datalog_trigger_msg[];
extern const char dc_datalog_period_msg[];
extern const char dc_dataLogOutput_msg[];
extern const char dc_enableLonWorks_msg[];
extern const char dc_my_alt_device_id_msg[];
extern const char dc_my_ctrl_posn_id_msg[];
extern const char dc_ok_to_remove_usb_msg[];
extern const char dc_prog_password_msg[];
extern const char dc_prog_mode_intro_msg[];
extern const char dc_removeUSB_msg[];
//extern const char dc_using_rs485_msg[];
extern const char deep_clean_cant_activate_msg[];
extern const char deep_clean_left_right_msg[];
extern const char deep_clean_msg[];
extern const char dispose_manual_fill_msg[];
extern const char dispose_yes_no_msg[];
extern const char drain_is_open_msg[];
extern const char drain_jumper_missing_error_msg[];
extern const char drain_open_error_msg[];
//extern const char drain_pan_missing_quit_msg[];
extern const char drain_to_pan_yes_no_msg[];
extern const char draining_msg[];

extern const char E46W_eepromWriteErrorMsg[];
extern const char E46C_memoryCardMissingErrorMsg[];
extern const char E46_eepromErrorMsg[];					// Non specific microsd error.
extern const char eeprom_write_error_msg[];
extern const char elec_heat_failure_error_msg[];
extern const char elements_are_up_error_msg[];
extern const char enter_quantity_msg[];

extern const char fan_sw_stuck_closed_error_msg[];
extern const char fill_from_pan_yes_no_msg[];
extern const char filling_msg[];
extern const char filling_stop_msg[];
extern const char filter_in_use_msg[];
extern const char filter_menu_title_msg[];
extern const char finished_filling_msg[];

extern const char gas_heat_failure_error_msg[];

extern const char hc_at_setpt_pcnt_msg[];
extern const char hc_cooking_cycle_time_msg[];
extern const char hc_energy_save_enabled_msg[];
extern const char hc_not_cooking_cycle_time_msg[];
extern const char hc_not_cooking_pc_factor_msg[];
extern const char hc_not_cooking_rise_adj_msg[];
extern const char hc_prog_mode_intro_msg[];
extern const char henny_penny_faster_intro_msg[];
extern const char henny_penny_slower_intro_msg[];

extern const char idle_mode_msg[];
extern const char ignition_failure_error_msg[];
extern const char info_filter_rem_msg[];
extern const char inputs_failure_error_msg[];
extern const char insert_shuttle_msg[];
extern const char is_pot_filled_yes_no_with_beeps_msg[];
extern const char is_pot_filled_yes_no_without_beeps_msg[];
extern const char is_there_oil_in_pan_yes_no_msg[];

extern const char keep_off_until_filled_msg[];

extern const char level1_menu_aif_clock_msg[];
extern const char level1_menu_deep_clean_msg[];
extern const char level1_menu_fryer_setup_msg[];
extern const char level1_menu_prod_prog_msg[];
extern const char level2_menu_alert_tone_msg[];
extern const char level2_menu_e_log_msg[];
extern const char level2_menu_filter_after_msg[];
extern const char level2_menu_filter_time_msg[];
extern const char level2_menu_passwords_msg[];
extern const char level2_menu_prod_comp_msg[];
extern const char level_x_pending_msg[];
extern const char level_x_prog_intro_msg[];
extern const char level_x_pwd_msg[];

extern const char mcinfo_e_log_intro_msg[];
extern const char mcinfo_filter_average_msg[];
extern const char mcinfo_filter_bypassed_msg[];
extern const char mcinfo_filtered_msg[];
extern const char mcinfo_filter_stats_intro_msg[];
extern const char mcinfo_filter_stats_msg[];
extern const char mcinfo_intro_msg[];
extern const char mcinfo_last_load_x_msg[];
extern const char mcinfo_last_load_xx_intro_msg[];
extern const char mcinfo_last_load_product_msg[];
extern const char mcinfo_last_load_started_msg[];
extern const char mcinfo_last_load_actual_time_msg[];
extern const char mcinfo_last_load_prog_time_msg[];
extern const char mcinfo_last_load_max_temp_msg[];
extern const char mcinfo_last_load_min_temp_msg[];
extern const char mcinfo_last_load_average_temp_msg[];
extern const char mcinfo_last_load_heat_on_msg[];
extern const char mcinfo_last_load_ready_msg[];
extern const char mcinfo_on_hours_msg[];
extern const char mcinfo_quit_cooks_msg[];
extern const char mcinfo_reset_usage_yes_no_msg[];
extern const char mcinfo_reset_usage_enter_code_msg[];
extern const char mcinfo_review_usage_intro_msg[];
extern const char mcinfo_review_usage_msg[];
extern const char mcinfo_total_cooks_msg[];
extern const char mcinfo_usage_since_msg[];
//extern const char mcinfo_volume_label_msg[];
extern const char mech_high_limit_error_elec_s100_msg[];
//extern const char mech_high_limit_error_elec_s200_msg[];
extern const char mech_high_limit_error_gas_msg[];
extern const char melt_confirm_exit_yes_no_msg[];
extern const char melt_exit_at_xxx_msg[];
extern const char melt_mode_msg[];
extern const char menu_exiting_msg[];
extern const char menu_item_dispose_msg[];
extern const char menu_item_drain_to_pan_msg[];
extern const char menu_item_fill_from_pan_msg[];
extern const char menu_item_maintenance_filter_msg[];
extern const char menu_item_quick_filter_msg[];
extern const char menu_item_quit_msg[];
extern const char menu_item_usr_polish_msg[];
extern const char mf_confirm_yes_no_msg[];
extern const char mfg_audio_test_msg[];
extern const char mfg_calibrate_all_six_probes_msg[];
//extern const char mfg_drain_and_return_valves_msg[];
//extern const char mfg_drain_vats_msg[];
//extern const char mfg_fryer_run_test_msg[];
//extern const char mfg_left_oil_tmp_2pt_cal_msg[];
extern const char mfg_mode_intro_msg[];
extern const char mfg_pwd_msg[];
extern const char misc_heat_err_enabled_msg[];
extern const char misc_usr_polish_enabled_msg[];

extern const char msg999_cantReflashStandaloneApp[];
extern const char msg999_cantReflashWhileCooking[];
extern const char msg999_cantReflashWhileFiltering[];

extern const char no_draft_error_msg[];

extern const char oil_level_sensor_error_msg[];
extern const char oil_tmp_sensor_error_msg[];
extern const char oil_tmp_too_hot_error_msg[];
extern const char om_ask_continue_xxxxxxxx_msg[];
extern const char om_ask_quit_xxxxxxxx_msg[];
extern const char om_filter_stopped_msg[];
extern const char open_manual_drain_msg[];
extern const char open_manual_drain_yes_msg[];
extern const char open_purge_valve_msg[];
extern const char open_return_valve_msg[];
extern const char open_return_valve_to_polish_msg[];
extern const char open_return_valve_to_wash_msg[];

extern const char password_prog_mode_confirm_msg[];
extern const char password_prog_mode_intro_msg[];
extern const char password_prog_mode_modify_yes_no_msg[];
extern const char password_prog_mode_new_password_msg[];
extern const char please_wait_msg[];
extern const char polish_done_msg[];
extern const char posn_failed_home_ok_warning_msg[];
extern const char prod_0_msg[];
extern const char prod_data_total_loss_error_msg[];
extern const char prod_i_msg[];
extern const char prod_prog_intro_msg[];
extern const char prod_select_start_now_msg[];
extern const char prog_abbrev_msg[];
extern const char prog_aif_disable_yes_no_msg[];
extern const char prog_assign_btn_msg[];
extern const char prog_cooking_pc_factor_msg[];
extern const char prog_fryer_serial_num_msg[];
extern const char prog_load_anticip_secs_msg[];
extern const char prog_load_comp_msg[];
extern const char prog_load_comp_ref_msg[];
extern const char prog_modify_yes_no_msg[];
extern const char prog_name_msg[];
extern const char prog_prod_i_msg[];
extern const char prog_quality_secs_msg[];
#if COOK_QUANTITY_ENABLED
extern const char prog_quantity_input_required_msg[];
#endif
extern const char prog_spkr_tone_msg[];
extern const char prog_spkr_vol_msg[];
extern const char prog_usage_pwd_msg[];

#ifdef COOK_INTERVALS_SUPPORTED // Multiple intervals possible.
extern const char prog_first_intvl_time_msg[];
extern const char prog_chained_intvl_time_msg[];
extern const char prog_intvl_tmp_msg[];
#else // only 1 interval ever.
extern const char prog_cook_secs_msg[];
extern const char prog_cook_tmp_msg[];
#endif

extern const char pw_accept_new_code_msg[];
extern const char pw_cancel_new_code_msg[];
extern const char pw_change_mgr_code_msg[];
extern const char pw_change_tech_code_msg[];
extern const char pw_change_usage_code_msg[];
extern const char pw_checkmark_done_x_quit_msg[];
extern const char pw_enter_code_msg[];
extern const char pw_enter_new_code_msg[];
extern const char pw_invalid_pwd_8_msg[];
extern const char pw_invalid_pwd_16_msg[];
extern const char pw_reject_new_code_msg[];
extern const char pw_repeat_new_code_msg[];

extern const char qf_confirm_yes_no_msg[];
extern const char qf_skim_reminder_msg[];

extern const char recovery_fault_call_service_error_msg[];
extern const char recovery_fault_error_msg[];
extern const char recovery_fault_reminder_msg[];
extern const char reset_passwords_msg[];
extern const char reset_recovery_fault_msg[];
extern const char rinse_fill_msg[];
extern const char rinsing_msg[];

extern const char scrub_vat_msg[];
extern const char select_prog_prod_msg[];
extern const char setup_complete_msg[];
extern const char setup_deg_f_c_msg[];
//extern const char setup_fryer_bulk_dispose_msg[];
//extern const char setup_fryer_bulk_supply_msg[];
extern const char setup_fryer_gas_elec_msg[];
extern const char setup_fryer_split_full_msg[];
extern const char setup_global_filter_cycles_msg[];
extern const char setup_language_msg[];
extern const char setup_misc_24hr_clock_msg[];
extern const char setup_misc_ddmmyy_date_msg[];
extern const char setup_mode_intro_msg[];
extern const char setup_pwd_msg[];
extern const char setup_world_zone_msg[];
extern const char show_lonworks_info_msg[];
extern const char sp_alarm_auto_cancel_enabled_msg[];
extern const char sp_alarm_auto_cancel_seconds_msg[];
extern const char sp_auto_idle_minutes_msg[];
extern const char sp_deep_clean_tmp_setpt_f_msg[];
extern const char sp_deg_f_c_msg[];
//extern const char sp_dispose_requires_pwd_msg[];
extern const char sp_filter_sched_msg[];
extern const char sp_filter_sched_skip_if_less_than_msg[];
extern const char sp_has_add_oil_port_msg[];
extern const char sp_idle_btn_enabled_msg[];
extern const char sp_idle_mode_enabled_msg[];
extern const char sp_idle_tmp_setpt_f_msg[];
extern const char sp_language_msg[];
//extern const char sp_low_heat_off_secs_msg[];
//extern const char sp_low_heat_on_secs_msg[];
extern const char sp_manual_drain_valve_msg[];
extern const char sp_melt_cycle_option_msg[];
extern const char sp_oil_drain_secs_msg[];
extern const char sp_oil_fill_secs_msg[];
extern const char sp_oil_wash_secs_msg[];
extern const char sp_ok_to_skip_skim_msg[];
extern const char sp_old_down_up_layout_msg[];
//extern const char sp_pilot_during_filter_ok_msg[];
extern const char sp_polish_secs_msg[];
extern const char sp_prog_mode_intro_msg[];
extern const char sp_quick_config_done_msg[];
extern const char sp_quick_config_msg[];

#if LOW_TMP_LOCKOUT_FEATURE
extern const char sp_low_tmp_lockout_enabled_msg[];
#endif // LOW_TMP_LOCKOUT_FEATURE

extern const char sp_recovery_test_limit_secs_msg[];
//extern const char sp_rtd_delta_assert_full_msg[];
//extern const char sp_rtd_delta_assert_low_msg[];
extern const char sp_second_language_code_msg[];
extern const char sp_second_spkr_vol_msg[];
extern const char sp_split_vat_fryer_msg[];
extern const char sp_sys_init_msg[];
//extern const char sp_valve_auto_cycle_minutes_msg[];
extern const char static_yes_no_msg[];

extern const char stats_activity_log_msg[];
extern const char stats_auto_init_cnt_msg[];
extern const char stats_cook_hours_msg[];
extern const char stats_cook_start_cnts_msg[];
extern const char stats_cook_stop_cnts_msg[];
extern const char stats_daily_stats_msg[];
extern const char stats_data_total_loss_cnt_msg[];
extern const char stats_draft_fan_on_hours_msg[];
extern const char stats_error_cnt_msg[];
extern const char stats_error_log_msg[];
//extern const char stats_esave_hours_msg[];
extern const char stats_filter_hours_msg[];
extern const char stats_gas_modules_on_hours_msg[];
extern const char stats_heat_on_hours_msg[];
extern const char stats_highest_cpu_tmp_msg[];
extern const char stats_highest_left_oil_tmp_msg[];
extern const char stats_highest_right_oil_tmp_msg[];
extern const char stats_idle_hours_msg[];
extern const char stats_last_load_msg[];
extern const char stats_last_reset_msg[];
extern const char stats_melt_hours_msg[];
extern const char stats_mode_intro_msg[];
extern const char stats_pilot_success_cnt_msg[];
extern const char stats_pilot_try_cnt_msg[];
extern const char stats_prod_usage_cnts_msg[];
extern const char stats_pwr_live_hours_msg[];
extern const char stats_pwr_up_cnt_msg[];
extern const char stats_ram_data_trashed_cnt_msg[];
extern const char stats_reset_all_stats_id_msg[];
//extern const char stats_reset_ign_mod_cnt_msg[];
extern const char stats_reset_usage_pwd_msg[];
extern const char stats_review_usage_msg[];
extern const char stats_total_init_id_msg[];
extern const char stats_usage_was_reset_msg[];
extern const char stats_user_init_cnt_msg[];
extern const char stats_xxxx_dropout_cnt_msg[];
extern const char stats_xxxx_ram_fade_cnt_msg[];
extern const char stop_polish_msg[];
extern const char sys_data_total_loss_error_msg[];
extern const char sys_init_msg[];

extern const char tech_ad_ch_x_msg[];
extern const char tech_all_on_test_msg[];
extern const char tech_auto_init_cnt_msg[];
extern const char tech_cook_hours_msg[];
extern const char tech_cook_start_cnts_msg[];
extern const char tech_cook_stop_cnts_msg[];
extern const char tech_cpu_tmp_coh_msg[];
extern const char tech_data_total_loss_cnt_msg[];
extern const char tech_dec_pt_test_msg[];
extern const char tech_dig_inputs_msg[];
extern const char tech_digit_test_msg[];
extern const char tech_draft_fan_on_hours_msg[];
extern const char tech_drain_sensor_msg[];
extern const char tech_error_cnt_msg[];
extern const char tech_error_log_msg[];
extern const char tech_filter_hours_msg[];
extern const char tech_fryer_type_msg[];
extern const char tech_gas_modules_on_hours_msg[];
extern const char tech_heat_on_hours_msg[];
extern const char tech_heat_outputs_test_msg[];
//extern const char tech_left_oil_tmp_coh_msg[];
extern const char tech_left_safety_circuit_msg[];
extern const char tech_led_test_msg[];
extern const char tech_melt_hours_msg[];
extern const char tech_mode_intro_msg[];
extern const char tech_movcom_info_msg[];
extern const char tech_oil_mgmt_outputs_msg[];
extern const char tech_pilot_success_cnt_msg[];
extern const char tech_pilot_try_cnt_msg[];
extern const char tech_prod_usage_cnts_msg[];
extern const char tech_pushbutton_test_msg[];
extern const char tech_pwr_on_hours_msg[];
extern const char tech_pwr_up_cnt_msg[];
extern const char tech_pwr_up_log_msg[];
extern const char tech_ram_data_trashed_cnt_msg[];
extern const char tech_reset_all_stats_id_msg[];
extern const char tech_reset_ign_mod_cnt_msg[];
extern const char tech_resets_mode_intro_msg[];
//extern const char tech_right_oil_tmp_coh_msg[];
extern const char tech_right_safety_circuit_msg[];
//extern const char tech_rtd_i_2pt_cal_msg[];
extern const char tech_rtd_i_ofs_cal_msg[];
extern const char tech_seg_test_msg[];
extern const char tech_software_id_msg[];
extern const char tech_standby_idle_hours_msg[];
extern const char tech_total_init_id_msg[];
extern const char tech_user_init_cnt_msg[];
extern const char tech_xxxx_dropout_cnt_msg[];
extern const char tech_xxxx_ram_fade_cnt_msg[];
extern const char tk_set_date_xx_xx_xx_msg[];
extern const char tk_set_time_msg[];
extern const char turn_on_filter_pump_msg[];

extern const char unknown_error_msg[];
extern const char USB_test_msg[];
extern const char use_panel_lights_msg[];    //  Selector valve diagnostic mode

//extern const char warming_return_line_msg[];
extern const char washing_msg[];
//extern const char yes_no_then_blanks_msg[];
//extern const char yes_no_then_blanks_short_msg[];
extern const char you_must_empty_pan_msg[];

#endif // MSGS_H

/*  end of file  */


