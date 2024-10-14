// -----------------------------------------------------------------------------
// GPTimer5-16Hz.c
// -----------------------------------------------------------------------------

#include "MyDefs.h"

#include <stdint.h>

#include "ActivityLog.h"
#include "LegacyMain.h"
#include "CookMode.h"
#include "FryrMode.h"
#include "ProgMenu.h"
#include "Prog.h"
#include "Products.h"
#include "SysParms.h"
#include "SetPoints.h"
#include "Display.h"
#include "Misc.h"
#include "SpkrCtrl.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

//#include "mb_ModBusIo.h"
#include "OutpCtrl.h"
#include "Stats.h"
#include "Analog.h"
#include "tk_TimeKeeper.h"
#include "Errors.h"
#include "Filter.h"
#include "KeyInp.h"
#include "om_OilMgmt.h"
#include "dlDataLogContent.h"
#include "DataEntr.h"

#include "GPTimer5_public.h"
#include "eeFileIo.h"

//  The main loop will monitor the TIM3_alive and TIM5_alive flags  
//  to assure that TIM3 / TIM5 timer interrupts do not somehow get 
//  disabled.  These flags are SET byte ISR routines, and may  	  
//  be cleared by main loop or other validation monitoring code.    
uint8_t TIM5_16hz_alive;

uint8_t TIM5_isr_counter;     /* Utility variable to count interrupts for "div by x" rates */



void TIM5_CallBack(void)
{
	// Increment the ISR counter
   TIM5_isr_counter++;

   //  Inform the main loop that we are alive!  The main loop will monitor the
   //  TIM5_16hz_alive flag to assure that TIM5 interrupt does not somehow get disabled.
   TIM5_16hz_alive = TRUE;

   // 16 Hz timers -- every interrupt
	if ( cm_select_pending_tmr_16hz > 0 ) cm_select_pending_tmr_16hz--;
   if ( cm_new_dedication_tmr_16hz > 0 ) cm_new_dedication_tmr_16hz--;
   
   if ( left_vat.p_h_function_tmr_16hz != 0 ) left_vat.p_h_function_tmr_16hz--;
   if ( right_vat.p_h_function_tmr_16hz != 0 ) right_vat.p_h_function_tmr_16hz--;

   if ( prog_p_h_tmr != 0 ) prog_p_h_tmr--;

   if ( data_entry_tmr_16hz != 0 ) data_entry_tmr_16hz--;

   if ( prog_tmr != 0 ) prog_tmr--;

   if ( prog_id_msg_tmr != 0 ) prog_id_msg_tmr--;

   if ( prod_validity_check_tmr_16hz != 0 ) prod_validity_check_tmr_16hz--;
   if ( prod_save_delay_tmr_16hz != 0 ) prod_save_delay_tmr_16hz--;
   
   if ( sys_validity_check_tmr_16hz != 0 ) sys_validity_check_tmr_16hz--;
   if ( sys_save_delay_tmr_16hz != 0 ) sys_save_delay_tmr_16hz--;

   if ( left_vat.pwr_on_off_tmr_16hz > 0 ) left_vat.pwr_on_off_tmr_16hz--;
   if ( right_vat.pwr_on_off_tmr_16hz > 0 ) right_vat.pwr_on_off_tmr_16hz--;

   if ( pwr_up_delay_tmr_16hz > 0 ) pwr_up_delay_tmr_16hz--;

   if ( global_disp_tmr != 0 ) global_disp_tmr--;
   if ( left_vat.disp_tmr != 0 ) left_vat.disp_tmr--;
   if ( right_vat.disp_tmr != 0 ) right_vat.disp_tmr--;
   
   if ( tmp_info_disp_tmr != 0 ) tmp_info_disp_tmr--;

	 // User Polish mode timer
	 if ( user_polish_confirm_timer != 0) user_polish_confirm_timer--;
	 	
   if ( song_repeat_tmr_16hz > 0 ) song_repeat_tmr_16hz--;

//   if ( mc_autosave_tmr_16hz > 0 ) mc_autosave_tmr_16hz--;  >>> memory card removed for time being.  cjv.

   /* ----------- UP-COUNT clocks ------------ */
   if ( left_vat.fryer_mode_clk_16hz < 0xFFFF ) left_vat.fryer_mode_clk_16hz++;
   if ( right_vat.fryer_mode_clk_16hz < 0xFFFF ) right_vat.fryer_mode_clk_16hz++;

   //  These clocks are free-running -- no check for rollover!
   left_vat.misc_clk_16hz_real_time++;
   right_vat.misc_clk_16hz_real_time++;

   //  We'll freeze some clocks if filter state is "stopped"
   //  by panic stop, soft off/on, hard off/on, pressure limit exceeded, etc.
   if  ( left_vat.oil_mgmt_stop_code == 0 )
        {
        //  Filter State clock
        if ( left_vat.oil_mgmt_clk_16hz < 0xFFFF )
             left_vat.oil_mgmt_clk_16hz++;
        }

   if ( right_vat.oil_mgmt_stop_code == 0 )
        {
        //  Filter State clock
        if ( right_vat.oil_mgmt_clk_16hz < 0xFFFF )
             right_vat.oil_mgmt_clk_16hz++;
        }

   //  Cooking elapsed real-time clocks
   left_side.cook_tmr[0].cooking_clk_16hz_real_time++;
   left_side.cook_tmr[1].cooking_clk_16hz_real_time++;
   right_side.cook_tmr[0].cooking_clk_16hz_real_time++;
   right_side.cook_tmr[1].cooking_clk_16hz_real_time++;

   //  Timer button push-and-hold clocks
   left_side.cook_tmr[0].push_and_hold_clk_16hz++;
   left_side.cook_tmr[1].push_and_hold_clk_16hz++;
   right_side.cook_tmr[0].push_and_hold_clk_16hz++;
   right_side.cook_tmr[1].push_and_hold_clk_16hz++;

   //  Filter button push-and-hold clocks
   left_vat.filter_btn_push_and_hold_clk_16hz++;
   right_vat.filter_btn_push_and_hold_clk_16hz++;

   //  Set the "time to ctrl outps" flag TRUE every 16th of a second.
   //  This instructs the main loop to call the perform_outp_ctrl() routine again.
   oc_time_to_ctrl_outps = TRUE;      //  Call Outp/Heat control 16 times per second
   
   // ----------------- H e a t   C o n t r o l --------------------
   //  The "heat_ctrl_tmr" is used by the heat ctrl algorithm.
   if ( left_vat.heat_ctrl_tmr > 0 ) left_vat.heat_ctrl_tmr--;
   if ( right_vat.heat_ctrl_tmr > 0 ) right_vat.heat_ctrl_tmr--;

   //  G a s   C o n t r o l
   //  The "gas_ctrl_state_clk" is used by the gas control state machine.
   if ( oc_left_fan_sw_unavailable_tmr_16hz > 0 ) oc_left_fan_sw_unavailable_tmr_16hz--;
   if ( oc_right_fan_sw_unavailable_tmr_16hz > 0 ) oc_right_fan_sw_unavailable_tmr_16hz--;

   if ( left_vat.gas_ctrl_clk_16hz < 0xFFFF ) left_vat.gas_ctrl_clk_16hz++;
   if ( right_vat.gas_ctrl_clk_16hz < 0xFFFF ) right_vat.gas_ctrl_clk_16hz++;


   /* -----------------  1 6  H Z :  Every 16Hz interrupt  -------------------- */
   //  These timers are used with "last load" tracking to time 
   //  how long the control beeps "DONE" before user acknowledges.
   rt_eoc_clk_16hz[0]++;
   rt_eoc_clk_16hz[1]++;    //  16-bit -- can time 68 minutes
   rt_eoc_clk_16hz[2]++;    //  Don't bother with rollover check
   rt_eoc_clk_16hz[3]++;

   //  This clock helps us periodically log general info if nothing else is going on.
   alog_since_anything_logged_16hz++;

   // Update MOV Comm. time between packets and valid packets timers.
   if (mvcReceivedPacketClk16Hz < 0xFFFF) mvcReceivedPacketClk16Hz++;
   if (mvcReceivedValidPacketClk16Hz < 0xFFFF) mvcReceivedValidPacketClk16Hz++;
   if (mvcPacketRestartClk16Hz < 0xFFFF) mvcPacketRestartClk16Hz++;


     // USB info message timer.
     if (msgTmr16ths)
     {
         msgTmr16ths--;
     }
   //  ---------------  8   H z ,   4   H z ,   2   H z ,   1   H z  ---------------
   //  16 different slots sequenced through at 16 hz.  Each slot repeats once per second.
   //  To trigger an event once per second (1 hz), put it into exactly one slot.
   //  To trigger an event twice per second (2 hz) put the same thing into two slots.
   //  To trigger an event four times per second (4 hz) put the same thing into four slots.
   
   //  These are trigger variables monitored by the main loop (generally) that cause
   //  some routine or event to trigger at a specified rate.  We distribute the events
   //  evenly in the time slots below to try to balance out the loading so that we don't
   //  end up with a lot of events firing in the same pass through the main loop.
   //  For example, all the even slots cause the "update displays" activities to fire,
   //  so we avoid putting anything else in those same slots (same pass of main loop).
   
   //  -A- Update display content (8 Hz)  -- do this in every even-numbered slot below --
   //  -B- Update left analogs (4 Hz)
   //  -C- Update right analogs (4 Hz)
   //  -D- Read date/time from the TimeKeeper chip (2 hz)
   //  -E- Monitor cook timer "average temperature" (1 hz)
   //  -F- Check for system errors once per second (1 hz)
   //  -G- Monitor the filter cycles status: need to filter, etc. (1 hz)
   //  -H- Periodic monitoring of filter pan status, filter in use, pump time, etc. (1 hz)
   //  -I- Data log timestamp: incr each second -- might trigger next datalog line (1 hz)

   //  Other items below are simple 1hz timer updates and are distributed somewhat evenly
   //  just to ease the loading here in this interrupt routine.  Those items do not 
   //  (generally) result in triggering other code to execute.

   //  NEW SLOT EVERY 1/16TH OF A SECOND.  EACH SLOT EXECUTES/REPEATS ONCE PER SECOND.  
   switch ( TIM5_isr_counter & 0x0F )
        {
        case 0:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

				 eeFilesMonitor1HzFlag = TRUE;
				 
             //  Main Loop -- Loops per second
             main_loops_per_sec = main_loop_cnt;
             main_loop_cnt = 0;
             break;

        case 1:
             //  -B- Recalc left analogs 4 times per second (4 hz)
             need_to_recalc_left_analogs = TRUE;

             //  -D- Read date/time from the TimeKeeper chip (2 hz)
             tod_time_to_upd_tod_vars = TRUE;
             break;

        case 2:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

// >>> no comm or memory card routines yet.  cjv.

             //  Seconds since byte has been received by communications routine
//             if ( comm_secs_since_byte_rcvd < 255 )
//                  comm_secs_since_byte_rcvd++;       //  byte var, times up to 4+ minutes

             //  If MMC auto-detect active, decrement the opportunity timer.
             //  When timer back to 0: if MMC not detected, go back to trying LonWorks.
//             if ( co_try_memory_card_detect_secs > 0 )
//                  co_try_memory_card_detect_secs--;
             break;

        case 3:
             //  -C- Recalc right analogs 4 times per second (4 hz)
             need_to_recalc_right_analogs = TRUE;

             //  -E- Accumulate cook mode "average temperature" data once each second 
             //  (We have a dedicated "last load" record for each of the four timers)
             rt_need_to_update_avg_tmp[0] = TRUE;
             rt_need_to_update_avg_tmp[1] = TRUE;
             rt_need_to_update_avg_tmp[2] = TRUE;
             rt_need_to_update_avg_tmp[3] = TRUE;
             break;

        case 4:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

             //  Cook-idle clock -- always running, up to max value 
             if ( left_vat.cook_idle_secs < 0xFFFF )
                  left_vat.cook_idle_secs++;

             if ( right_vat.cook_idle_secs < 0xFFFF )
                  right_vat.cook_idle_secs++;

             //  Time to check "Ready" status again
             left_vat.ready_status_1hz_tick = 1;
             right_vat.ready_status_1hz_tick = 1;
             break;

        case 5:
             //  -B- Recalc left analogs 4 times per second (4 hz)
             need_to_recalc_left_analogs = TRUE;

             //  -F- Check for system errors once per second
             need_to_check_sys_errs_1hz = TRUE;

             //  These clocks used to try to correlate (or not) a high limit trip
             //  that might have resulted within X minutes of user saying YES
             //  to Is Pot Filled prompt, or control auto-detecting oil refill.
             if ( left_vat.possible_high_limit_cause_secs < 0xFFFF )
                  left_vat.possible_high_limit_cause_secs++;

             if ( right_vat.possible_high_limit_cause_secs < 0xFFFF )
                  right_vat.possible_high_limit_cause_secs++;

             break;

        case 6:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

             //  R e c o v e r y   T e s t 
             //  We automatically time heat-up from 250�F to 300�F
             if ( (left_vat.recovery_test_state == rts_TIMING) 
                                           && (left_vat.recovery_test_secs < 0xFFFF) )
                  left_vat.recovery_test_secs++;

             if ( (right_vat.recovery_test_state == rts_TIMING) 
                                           && (right_vat.recovery_test_secs < 0xFFFF) )
                  right_vat.recovery_test_secs++;

             if ( left_vat.recovery_fault_msg_delay_secs > 0 )
                  left_vat.recovery_fault_msg_delay_secs--;

             if ( right_vat.recovery_fault_msg_delay_secs > 0 )
                  right_vat.recovery_fault_msg_delay_secs--;
             break;

        case 7:
             //  -C- Recalc right analogs 4 times per second (4 hz)
             need_to_recalc_right_analogs = TRUE;

             //  -G- Monitor the filter cycles status: need to filter, etc.
             fl_time_to_monitor_filter_1hz = TRUE;
             break;

        case 8:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

             //  Other 1-Hz timers and activations
             if (stats_save_delay_tmr_1hz!= 0) stats_save_delay_tmr_1hz--;

             //  keys "idle" timer counts up at 1 Hz (stops at 0xFF) 
             if ( key_inputs_idle_secs < 0xFF ) key_inputs_idle_secs++;
        
             if ( left_vat.disp_reminder_tmr_1hz > 0 ) left_vat.disp_reminder_tmr_1hz--;

             if ( right_vat.disp_reminder_tmr_1hz > 0 ) right_vat.disp_reminder_tmr_1hz--;
             break;

        case 9:
             //  -B- Recalc left analogs 4 times per second (4 hz)
             need_to_recalc_left_analogs = TRUE;

             //  -D- Read date/time from the TimeKeeper chip (2 hz)
             tod_time_to_upd_tod_vars = TRUE;
             break;

        case 10:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;

             //  Q u a l i t y   T i m e r s
             //  The quality timers decrement at a 1 hz rate (no load comp, etc.)
             //  For efficiency, we'll use a common timebase for all timers.
             //  Also, these are SIGNED INTEGERS, and we let them decrement well below 0:00.
             //  If we power up with Q Tmrs below -30 minutes (30 min past EOC), we'll discard them.
             if ( left_side.cook_tmr[0].quality_tmr_secs > QT_NEG_STOP_SECS )  //  (Can decrement to 60 min past EOC)
                  left_side.cook_tmr[0].quality_tmr_secs--;

             if ( left_side.cook_tmr[1].quality_tmr_secs > QT_NEG_STOP_SECS )  //  (Can decrement to 60 min past EOC)
                  left_side.cook_tmr[1].quality_tmr_secs--;
        
             if ( right_side.cook_tmr[0].quality_tmr_secs > QT_NEG_STOP_SECS )  //  (Can decrement to 60 min past EOC)
                  right_side.cook_tmr[0].quality_tmr_secs--;

             if ( right_side.cook_tmr[1].quality_tmr_secs > QT_NEG_STOP_SECS )  //  (Can decrement to 60 min past EOC)
                  right_side.cook_tmr[1].quality_tmr_secs--;
             break;

        case 11:
             //  -C- Recalc right analogs 4 times per second (4 hz)
             need_to_recalc_right_analogs = TRUE;
             break;

        case 12:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;
             break;

        case 13:
             //  -B- Recalc left analogs 4 times per second (4 hz)
             need_to_recalc_left_analogs = TRUE;

             //  -I- Data log timestamp: incr each second (might trigger next datalog line)  (1 hz)
             // datalog_time_ref_secs++;
             break;

        case 14:
             //  -A- Update displays 8 times per second (8 hz)
             disp_update_tmr--;
             break;

        case 15:
             //  -C- Recalc right analogs 4 times per second (4 hz)
             need_to_recalc_right_analogs = TRUE;
				 break;
        }
}  

