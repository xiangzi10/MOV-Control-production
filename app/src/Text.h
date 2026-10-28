// File for all the text used by c modules.

#ifndef TEXT_H_
#define TEXT_H_

extern const char ainp_status_text5[][6];
extern const char lcode_key_text8[MAX_LCODE+1][9];     /*  "1=ENGL", "2=FREN", etc  */
extern const char lcoded_12hr_text6[MAX_LCODE+1][7];
extern const char lcoded_24hr_text6[MAX_LCODE+1][7];
extern const char lcoded_alarm_text4[MAX_LCODE+1][5];
extern const char lcoded_bulk_text8[MAX_LCODE+1][9];
extern const char lcoded_caution_text8[MAX_LCODE+1][9];
extern const char lcoded_clean_out_text8[MAX_LCODE+1][9];
extern const char lcoded_cook_eoc_text4[MAX_LCODE+1][5];
extern const char lcoded_drain_text8[MAX_LCODE+1][9];
extern const char lcoded_day_of_the_week_text3[MAX_LCODE+1][8][4];   //  Last slot used for "Mon-Fri" abbrev
extern const char lcoded_ddmmyy_text8[MAX_LCODE+1][9];
extern const char lcoded_disabled_text8[MAX_LCODE+1][9];
extern const char lcoded_dispose_text8[MAX_LCODE+1][9];
extern const char lcoded_edit_text4[MAX_LCODE+1][5];
extern const char lcoded_elec_text7[MAX_LCODE+1][8];
extern const char lcoded_enabled_text8[MAX_LCODE+1][9];
extern const char lcoded_fill_text8[MAX_LCODE+1][9];
extern const char lcoded_filter_text8[MAX_LCODE+1][9];
extern const char lcoded_full_text6[MAX_LCODE+1][7];
extern const char lcoded_gas_text3[MAX_LCODE+1][4];
extern const char lcoded_hours_text3[MAX_LCODE+1][4];
extern const char lcoded_jib_text8[MAX_LCODE+1][9];
extern const char lcoded_left_text2[MAX_LCODE+1][3];
extern const char lcoded_mmddyy_text8[MAX_LCODE+1][9];
extern const char lcoded_no_text4[MAX_LCODE+1][5];     /*  "NO  ", "NON ", "NEIN", etc  */
extern const char lcoded_off_text4[MAX_LCODE+1][5];    /*  " OFF", " xx ", " xx ", etc  */
extern const char lcoded_on_text4[MAX_LCODE+1][5];     /*  " ON ", " xx ", " xx ", etc  */
extern const char lcoded_polish_done_text4[MAX_LCODE+1][5];
extern const char lcoded_qt_eoc_text4[MAX_LCODE+1][5];
extern const char lcoded_recovery_text4[MAX_LCODE+1][5];
extern const char lcoded_right_text2[MAX_LCODE+1][3];
extern const char lcoded_seconds_text3[MAX_LCODE+1][4];
extern const char lcoded_split_text8[MAX_LCODE+1][9];
extern const char lcoded_too_high_text8[MAX_LCODE+1][9];
extern const char lcoded_too_low_text8[MAX_LCODE+1][9];
extern const char lcoded_user_polish_text8[MAX_LCODE+1][9];
extern const char lcoded_vat_is_off_text8[MAX_LCODE+1][9];
extern const char lcoded_yes_text4[MAX_LCODE+1][5];    /*  "YES ", "OUI ", "YA  ", etc  */
extern const char melt_cycle_options_text8[MCO_MAX_VALUE+1][9];
// Currently not used but retain for future use.
// extern const char ready_msg_text8[MAX_LCODE+1][9];
extern const char short_ready_msg_text4[MAX_LCODE+1][5];
extern const char sys_world_zone_text8[wz_MAX_VALUE+1][9];


#ifndef KFC_MOV
extern const char lcoded_low_temp_1_text8[MAX_LCODE+1][9];
extern const char lcoded_low_temp_2_text8[MAX_LCODE+1][9];
#endif

#endif // TEXT_H_
