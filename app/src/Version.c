
//  C o p y r i g h t   N o t i c e :
//  Copyright 2022 Henny Penny Corporation,  Eaton, OH 45320, USA

const char copyright[] = "(c)2006-2022 Henny Penny Corp.";


/*   V A R I A B L E   D E C L A R A T I O N S    */

/*  C o n t r o l l e r   I D   S t r i n g   */
/*  This controller string is 8-characters long, and identifies the Controller.  */
/*  This string is hardcoded as part of the software (ie it is a rom constant).  */
/*  The controller id stored with the system settings is compared against this   */
/*  rom constant.  If they do not match, either the system settings have never   */
/*  been initialized, or they were initialized for a different controller or     */
/*  different software version, etc.                                             */
#ifdef McDONALDS_MOV
const char controller_id_text8[9] = "McD MOV ";
#elif defined (KFC_MOV)
const char controller_id_text8[9] = "KFC MOV ";
#else
const char controller_id_text8[9] = "        ";
#endif

//  S O F T W A R E   I D E N T I F I C A T I O N
                                    //  xxxxxxxx
											   // Final release of the test firmware was 'c'
const char software_release_text8[9] = "1.29    ";

//  ^^^ NOTE: DO NOT USE LAST 2 CHARACTERS IN THE text8 ABOVE!!!
//  We now display "SV" in last two characters if fryer is Selector Valve version.
//  See the PuInitDisplay and the full and split "fake pwr up" displays.



// *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE ***
//
//   AS OF 2020.08.28 ALL FURTHER DEVELOPMENT COMMENTS ARE IN A FILE "AppHistory.txt",
//   which is found in the app base folder (where the project files are stored).
//
// *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE *** NOTICE ***



// NO MORE DEVELOPMENT COMMENTS HERE!  Use AppHistory.txt.

// DS 09-Feb-2021
// Fixed a bug that caused the right temperature display to be overwritten with "--- ---" after exiting
// melt mode but while temperature was still low.
// do_numeric_data_entry() now accepts data submission buttons only from the side data entry is displayed
// on (plus the up and down arrows). Previously, it assumed data entry was done on the right display and
// ignored where the data were actually being displayed.
// Added #define for data submission LEDs on the LEFT side. Previously only the right side data
// submission LEDs were #defined.

// DS 08-Feb-2021
// Copy Quantity Input Required from default product data to dynamic product data at initialization time.

// DS 04-Feb-2021
// When Quantity Input Required value (Yes/No) changes, set the flag to copy product configuration to
// persistant storage.  Harmonize Quantity Input Required navigation button checking code with other menu
// items in the product configuration menu.

// DS 01-Feb-2021
// Add warning comment about use of cm_cook_side global variable.
// Fix Left Side/Right Side detection.
// Grab side and timer data from cm_start_cook_cycle() for use in sv_enter_cook_quantity().

// GJS 17-Jan-2021
// Updated product set points, per Max Chen 15-Jan-2021, from document "HP KVE cook seetings YUM
// China2021.doc".

// rlh 06.21.2018
// Added a third timer for NON-McDonalds builds
// Changed set points in the KVC China def file Def170696.C


// *** Hardware changes needed:
// 1.  Protect microSD card.
// 2.	 Change backup cap to larger cap.

// >>> Check out stats power up area since eeprom state machine was moved out of interrupt area.
// >>> Does code need to call ee_do_eeprom_rd_wr_state_10hz from within the stats power up area?

// >>> to do:
// >>> battery backed ram.
// >>> Boot loader.
// >>> RTC (Init still needs work).
// >>> EEsave.
// >>> Clean up and timing.
// >>> Hardware testing:  LOV + new IO board, LOV + old IO board.
// >>> Add left/right vat to file name.
// >>> Soft power ups and hard resets.
// >>> Timing through power down.

// >>> Setting I bit in CPSR.  __disable_interrupts,  __disable_irq,  ___ATTRIBUTES, for Atollic.
// >>> 24290 - Universal IO board for Comp projects.

// >>> Need time out in ADC.c: (BSP) CPU adc channel reading code.

// >>> Evaluation of day light saving once per minute.
// >>> Needs rethought so that when time is programmed it doesn't jump forward or backward an hour.

// >>> target.c:  The NVIC_PriorityGroupConfig is part of target_init().  Does it need called somewhere else?
// >>> If so, might be able to remove target.c from project?

// >>> Add back in enable and disable interrupts.
// >>> Use the CMSIS version:  __enable_irq();  __disable_irq();
// >>> OutpCtrl.c, perform_outp_ctrl:  Added back in code that enables and disables interrupts.
// >>> This needs thought out.  Greg recommended a mutex and to take advantage of the RTOS.
// >>> Using the enabling and disabling of interrupts violates the seperation of the app and the bsp.
// >>> core_cmFunc.h includes cmsis_iar.h which includes intrinsics.h.

// >>> Circuits to test (in order):
// >>> EEProm (there is a physical EEProm on the LOV board, currently disabled and using the Micro SD card),

// >>> dow - day of week not currently being saved in RTC (based on Tiger code).

// >>> Bootloader can pass hardware assembly # to control.
// >>> Value will be stored at a variable that application can access.

// ----------------------------------------------------------------------------------------------------------
// HC11 changes and new McDonald's requests:
// ----------------------------------------------------------------------------------------------------------
// >>> Ignore high pressure on dispose for LVG 200 (encoder selector valve + pressure sensor).
// >>> Need to add in Idle stats in level 3.
// >>> Need to ask Tim about filter lockout on LOV.  Also, is filter lockout mislabeled on the LOV?  Does
// >>> this stat really report the amount of time in the filtering area and the wrong message (lockout) was
// >>> used???
// >>> Lonworks:  Add IDLE and when DISPOSING.
// >>> McD might want to track the number of times a clean out has occurred.  This would be added to stats.

// ----------------------------------------------------------------------------------------------------------
// Norm requests:
// ----------------------------------------------------------------------------------------------------------
// >>> Show norm how test mode in EA or Mfg mode can test outputs on IO board.
// >>> Install leds on Norm's IO board for debugging.
// >>> Test Norm's output driver.
// >>> Show norman hook up for his adc channels.  Make sure he has needed hardware (cable).
// >>> How does probe calibration on C8000 work?  What's the asterisk indicating.


// >>> mfg_do_language_select_step calls set_all_prods_lcoded_name_and_abbrev_and_save without a delay
// >>> so that it is repeatable running in the background on every choice (which may not be the final choice).
// >>> finish_sys3_edit_and_save is being held off by a 3 second delay,
// >>> set_all_prods_lcoded_name_and_abbrev_and_save should do the same.



// >>> Understand why alog_call_activity_log_manager checks for ee_rd_wr_state == EE_IDLE; but, the following
// >>> functions do not check for EE_IDLE:  al_pu_init1_activity_log, show_activity_log_info,
// >>> writeActivityLogItem.



// >>> Some AIF variables need battery backed up.






//                               DO THIS !!!

// >>> If battery backed RAM dies and time is junk then call up SET TIME function.
// >>> tk_TimeKeeper.c already supports this feature.  Need checking of bit, triggering of time set in main.








// >>> Use "need to do setup" flag to trigger reinit of battery backed RAM variables.
// >>> This would protect the control from a RAM fade while in storage.

// >>> Code currently does not handle the over pressure condition when the RTI takes over the AIF and the
// >>> oil management code is not in a filter area (dispose, fill from pan, clean out, etc.).
// >>> This could be fixed on the AIF or the control or both.
// >>> The oil in pan flag could be used.
// >>> The AIF used to signal a E-83 when an over pressure condition happened with the RTI switch.
// >>> Now it allows the dispose to continue.
// >>> Need some handling on the control side to display "IS OIL IN PAN ... YES NO" on overpressure.

// >>> Tim uses the tod_check_tod_date_and_time function to check if the time is accurate after a hard
// >>> power up when the system is stable.  Lov could use this as well.

// >>> stm32_reg.h is not included in my project.  Why aren't all the HCC files included in my project???

// >>> Need USB status mode for EA-26, FT-45, and PT-25.  DC-11.

// >>> Check into initialization of 24 hour internal RTC mode.  RTC->CR &= ~RTC_CR_FMT;

// >>> If I plug in a USB card it takes 30 seconds before "PRINT" is displayed.

// >>>>>>>>>>>>>>>>>>>>>>>>>>>>> Change back defaults on release <<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<<

/*8/3/2021 MJK. MVE
 * Added SpProg that allows you to change the temperature of deep clean.
 * Also restructured so SpProg are in enum now for easier conditional compiles.
 */


//6/8/2021 MJK. KFC
//Added Russian translations
//Drain pan ready â€“ Ð¿Ð¾Ð´Ð´Ð¾Ð½ Ñ� Ñ„Ð¸Ð»ÑŒÑ‚Ñ€Ð¾Ð¼ Ð½Ð° Ð¼ÐµÑ�Ñ‚Ðµ?
//Open Yellow return valve â€“ Ð¶ÐµÐ»Ñ‚Ñ‹Ð¹ ÐºÑ€Ð°Ð½ Ñ�Ð»Ð¸Ð²Ð° Ð³Ð¾Ñ€Ð¸Ð·Ð¾Ð½Ñ‚Ð°Ð»ÑŒÐ½Ð¾
//Close Yellow return valve â€“Ð¶ÐµÐ»Ñ‚Ñ‹Ð¹ ÐºÑ€Ð°Ð½ Ñ�Ð»Ð¸Ð²Ð° Ð²ÐµÑ€Ñ‚Ð¸ÐºÐ°Ð»ÑŒÐ½Ð¾
//Open Yellow return valve to wash vat - Ð¶ÐµÐ»Ñ‚Ñ‹Ð¹ ÐºÑ€Ð°Ð½ Ñ�Ð»Ð¸Ð²Ð° Ð³Ð¾Ñ€Ð¸Ð·Ð¾Ð½Ñ‚Ð°Ð»ÑŒÐ½Ð¾ - Ð¼Ð¾Ð¹ÐºÐ°
//Open Yellow return valve to polish - Ð¶ÐµÐ»Ñ‚Ñ‹Ð¹ ÐºÑ€Ð°Ð½ Ñ�Ð»Ð¸Ð²Ð° Ð³Ð¾Ñ€Ð¸Ð·Ð¾Ð½Ñ‚Ð°Ð»ÑŒÐ½Ð¾ - Ð¿Ð¾Ð»Ð¸Ñ€Ð¾Ð²ÐºÐ°

// rlh 12.21.2018
// Created the DICOS build. PN 173904A

// rlh 06.21.2018
// Added a third timer for NON-McDonalds builds
// Changed set points in the KVC China def file Def170696.C


// 7.02.2018: RLH KFC MOV 170696A SRL 1.13
// 1. Added 2 items to products
// 2. Updated QuickConfig to add new items


// >>> USB freezing control
// >>> Oil in pan flag on power up.

// 5/8/2018: CJV.  KFC MOV 170696A, SRL 1.10.
// 2 day hurry up software imposed upon me by Gordon Thomas interrupting work on communications for Phoenix MCD
// holding cabinet.
// Requested by Sam Bailey, Eric Raderer, and Max Chen for KFC MOV China.
// Changes:
// 1. Change the drop band to -2F (under set point) to +10F (over set point).
// 2. Below drop band actual temperature is displayed instead of previous "LOW" "TEMP".
// 3. Start a cook cycle at any time regardless of temperature.

// 7/6-13/2016: CJV. hp83829c, SRL 3.02.  Updated US chicken products (nuggets, crispy, McChicken) to 360 Â°F.
// Questioned Kimberly and Paul Parsons about leaving strips and breakfast chicken at 345.  Paul said to leave
// these products as is for now.
// Copied demo mode and display driver discrete led strobing (DDrvr.c) over from OQ project.
// Copied sd memory card handling over from EEx project.
// Left Jr. Chicken settings as is also.

// Discovered that an auto init does not initialize products.
// Tested on Gas fryer.  Hi limit tripped at 343 Â°F on way to 360 Â°F set point, used manual reset.
// Turned on Idle and it worked @ 200 Â°F.
// Nuggets, Crispy, and McChicken all cooked at desired set point.


// 11/17/14: GJS - Compiled changes CJV had been working on.  Below is my brief (and mostly uneducated)
// synopsis of the changes.  CJV may want to add more detail.
// Fixed a bug in repReport.c that would not correctly report the cook cycle stop info.
// Added some text in Task_Menus.c to let the user know that a file is actively verifying.
// Made some changes for an E47 error in the ActivityLogIo.c, analog.c, and Errors.c.
// Changed the range of SP-22 (default wash time) from 255 to 254 in SpProg.c.
// Changed the CPU high limit trip setting from 160 to 180 Â°F in DefCommon.c.
// Updated a state in om_OilMgmt.c to reset the substate when exiting RTI dispose under a special
// circumstance where an overpressure event occurred, but oil was not drained from the vat.


// 7/28/14:  Installed 2 controls into McDonald's Eaton and 2 controls into McDonald's Richmond.

// 7/24/14:  Performed various successful tests on the boot loader:  Flash, Restore, Export.
// Part numbers:  96971 - ARM LOV Assembly, 83829 - app software, 96967 - boot loader.

// 7/23/14:  Modified two sections of code in the boot loader in Task_Menus.c.  This fixed two bugs:
// 1. Bug1:  If already had a valid application, bootloader would instantly exit.  FIX:  The app check didn't
// need to be done all the time, only after a reflash had occurred.
// 2. Bug2:  RestoreMenu(), // if(ch == F_NO_ERROR).  This line of code was removed.  ch was used as a return
// value from f_chdir on line 616 in UpdateControlSoftware().  Then copied into RestoreMenu which was using
// ch as a return from a get key function.

// 7/18/14:  Implimenting Tim's shutdown handling for exit to the bootloader as outlined below:
// NOTE:  Since my ocPerformOutpCtrl is called at 16 Hz I changed some constant values for the periods needed.
// Original code in Tiger was called at 10 Hz.

//  S y s t e m   S h u t d o w n   P e n d i n g
//  Implemented a basic "shutdown warning" system, so that routines that read or write files will
//  be warned to not begin any new reads or writes because the system is about to be shut down.
//  Right now, this new system is only tied into a scheme where a software routine (like the USB
//  reflash routine) wants to issue a shutdown warning.  The system is not tied into any hardware
//  warning of a pending power loss.
//
//  FOR NOW.. This warning system is implemented in the Output Control module.
//  ocPerformOutpCtrl16hz() gets called 16 times per second from the main loop -- whether the
//  fryer is on or not -- and it will take care of managing and updating the "system shutdown
//  pending" flag.
//
//  outpCtrl.c & .h:  Added variables ocSystemShutdownPending and ocSystemShutdownTmr10Hz, and
//  functions ocActivateSystemShutdownPending() and ocCancelSystemShutdownPending().  When a
//  routine is aware of a need to shut down the system -- as when preparing to reboot it -- it can
//  call the ocActivateSystemShutdownPending() to activate the warning.  It must continue to
//  repeatedly call that routine to keep the shutdown warning alive.  If the routine decides the
//  shutdown is no longer needed -- false alarm, or user canceled it -- the caller can call the
//  ocCancelSystemShutdownPending() routine to cancel the warning.  Otherwise, if the caller
//  simply stops calling the "activate" routine, the warning flag will expire within half a second.
//
//  All routines that write files, or read files to fill critical data structures (like sys
//  settings, product settings, etc.) should monitor the "ocSystemShutdownPending" flag and
//  avoid any new reads or writes while the flag is TRUE.
//
//  Likewise, the datalogging system should begin shutting down as soon as it sees the "system
//  shutdown pending" flag is TRUE.  This is especially important when datalogging is set to
//  write to a USB file, but shutting down is a proper response even when sending data to the
//  RS-232 port or the RS-485 port.
//
//  products.c, stats.c, sysParms.c:  All of these modules have
//  "manager" routines that take care of writing products, sys settings, stats, etc. to the
//  eeprom.dat file when any of those parameters have been changed.  These systems are implemented
//  as "read/write state machines".  All have been modified to assure they stay in their "Idle"
//  states and don't initiate a new read or write if the "shutdown pending" flag is TRUE.
//
//  N O T E : As long as we avoid starting a read or write operation when we are about to be reset,
//  we decrease the chances of having a corrupted file as a result of halting or losing power in
//  the middle of a read or write.  Unsaved data will likely be ok still in RAM when we power up
//  again, and still can be saved to the file at that time.
//
//  H O W E V E R . . .  If we are reflashing the control with new software, the RAM variable
//  locations are certain to move about in memory, so when we power up the next time, with the
//  new software, the RAM will certainly be trashed out and we will need to re-read settings from
//  eeprom.dat.  The best solution would be to let all pending saves be completed first before
//  activating the shutdown pending.  This assures that all unsaved data gets saved before we
//  reflash the control -- i.e. all products, sysparms, and stats records that have been edited
//  would be up-to-date in the file, so they can be retrieved from the file at power up.
//
//  dataLog.c: Updated the software so that the "summarize status" routine will take action to
//  shut down the datalogging system if the "shutdown pending" flag is TRUE.

// 4/16/14:  Installed 2 controls at McDonald's Eaton.  These controls did NOT have the bootloader software.

// 4/7/14 - 4/11/14:  Norm was in.  Fixed 232 bug, application and interrupt were both calling the same
// bsp function causing conflict (and hangups).

// 3/28/14:  Added in USB testing to MFG mode:  EA and FRYER test modes.
// FIXED BUG:  Msgs.c, disp_msg:  Last substitution character value was not being accepted as a valid
// character.  Line 10548 was changed from
// if ( next_char < MAX_MSG_SUB_DIGIT ) to
// if ( next_char <= MAX_MSG_SUB_DIGIT ).

// 3/20/2014:  P:\ElEng\code\CJV\LOV\STM32F205\CVagedes\sys\hcc\src\psp\target\include\stm32_reg.h.
// This file is not currently included in my project; however, if it was needed by the hcc routines then
// it was necessary to make the following configuration change:
/******************************* USB OTG FS ******************************/
// >>>CONFIG 3/20/2014 cjv
// #define HCC_OTG_FS_BASE        0x40040000	// USB OTG HS.
//#define HCC_OTG_FS_BASE        0x50000000		// USB OTG FS.  <---THIS LINE NOW USED.
// >>>CONFIG END

// 3/13/2014:  EA was using a checksum of 0 when sending the wink command (0x57) with their test program.
// Control 1 now must use the command string "hexadecimal 01 57 41 DE".  LowCRC = 41, HiCRC = DE.
// Used this code to generate CRC:

// uint16_t CraigCRC;
// modbus.packet.data[0] = 0x01;
//	modbus.packet.data[1] = 0x57;
//
//	CraigCRC = crc16fast( &(modbus.packet.data[0]), 2 );
//	modbus.packet.data[2] = LOW_BYTE(CraigCRC); // Low byte of checksum.
//	modbus.packet.data[3] = HIGH_BYTE(CraigCRC); // High byte of checksum.

// EA verified that new command string worked.

// Datalogging:  Added timer (dataLog.dontLogTmr1Hz) to hold off data logging in manufacturing mode (EA,
// FRYER, and PANEL tests).

// 3/11-12/2014:  TechMfg.c, TestUSBPort and testUSBDrive wrote and tested.

// 3/10/2014:  Adding USB testing to EA mode in TechMfg.c.

// 3/7/2014:  Succesfully ran a LOV control test on the LVE and LVG lines as well as a panel test in EA.

// 3/6/2014:  Added in USB Print Report and USB Remove to HP Info Mode.
// Talked with Terry Hunsucker and he agreed to do MFG ELEC LOV Line test on ARM LOV control.

// 3/5/2014:  BUG FIX:  SpProg.c, do_quick_config_step:  qnum is unsigned, so can't check for negative.
// OLD CODE:  if ( q_num <= 0  )
// NEW CODE:  if ( (q_num == 0) || (q_num > MAX_QUICk_CONFIG) )  // Check for rollover or out of range.

// >>>

// 3/4/2014:  One of the ARM controls on the fryer had the drain setting as Right Manual (R-MANUAL).  It
// should have been set to NORMAL which is the auto-drain setting.

// >>>

// 2/27/2014:  mbModbusCom.c, mbProcessModbusPacket:  Removed allowing a checksum of 0, for valid packet.

// 2/26-27/2014:  BUG FIX, missing check on LVG's:  om_OilMgmt.c - Added checking for always ask "is pot full"
// option to LOV gas fryers on auto filtering when transitioning out of the fill by pressure step.

// 2/25/2014:  Fixed bug in tk_TimeKeeper.c, tk_prog_sys_begin_new_day_ctime.  Values > 12:59 AM would produce
// a "TOO HIGH" message from data entry and tk_prog_sys_begin_new_day_ctime would write over that message with
// the ":" and "AM".  This would produce a "T:OO HAMH" message.

// Copied Harold on location of ARM LOV project.
// Gave him the quick reference guides for LOV and EEX.

// 2/24/2014:  Backed up project to old trial StarTeam server and then created a copy and new version of the
// project in the StarTeam Polaris area complete with Production, Intergration, and Sandbox views.

// 2/21/2014:  Fixed selector valve status based on previous sys reading at power up.
// Watchdog is now enabled.
// Some defaults were returned to production values (need check, might have handled all of them).

// 2/20/2014:  Plugged in a USB drive and it froze the control.  Watchdog is not currently enabled.
// Selector valve status is not remembered on hard power off (add to back up ram).

// 2/19/2014:  LONworks - modbus code was hard coded to respond to slave address 1 (on every control) or
// MODBUS_MY_DEVICE_ADDR.
// Changed this to look for my address and alternate address.  (sys2.my_ctrl_posn_id, sys2.my_alt_device_id).

// 2/3/2014 - 2/14/2014:  Completed port of hc11 changes over to ARM project.

// 2/3/2014 - 2/7/2014:  Norm was in.  Supplied him with RS232 hardware.
// Fixed display driver.  Explained 232 and MMC tie ins.

// 1/29/2014:
// Fixed bug in LOV hc11 code.  Added reset of the rt_left/right_vat_disposed_event_yna to YN_NO in the init
// areas of states:  DISPOSE, CLEAN_OUT, and DRAIN_POT_TO_PAN.

// 1/28/2014:
// Cleaned up dispose code in oil management.

// 1/23/2014:
// HC11 changes:  Errors.c:  Added in bulk dispose "software" over pressure error.
// OilMgmt.c:  Added in the saving of the oil management mode when an RTI dispose over pressure occurs.
// The RTI switch can be activated in any oil management mode; so, the software must be able to return to
// that mode when done with over pressure handling.

// 1/14-15/2014:
// HC11 changes:  OilMgmt.c:
// Incorporated all the over pressure handling when disposing changes.

// 1/14/2014:
// DEBUG: Set up pins on the P10 connector as gp outputs for testing.
// Incorrect P10 connector labels: PF1 on pin1 and PF6 on pin2.
// Actual pins: PF6 on pin1 and PF8 on pin2.
// These outputs go through a translator chip with direction control on PC2.

// Over pressure checking goes to states based on whether it has an encoder (200) or not (100).
// Also there must be a pressure sensor in place.

// C8000:  Norm's BSP display buffer is called "disp".

// Test out appending of activity log files when report is done.
// So, activity log occuring then interrupted by report then new data is appended to old file.
// The routine dlPrintReportToUsb must be used if the programmer wants to generate a report file.
// Otherwise, dlPrintReportToCurrentOutput keeps the report in the same file that is being logged.

// Report:  Added DC-12 LonWorks Enabled/Disabled status.

// 1/13/2014:
// The priority settings are stored in the 4 most significant bits of the associated interrupts priority
// register IPx: b7,b6,b5,b4.  The lower bits are don't cares.  The CMSIS NVIC_SetPriority function takes the
// values below as a parameter and shifts that value up into the top 4 bits of the IP register.

// Interrupt priority settings:
// 0 	- SysTick_IRQn		RTOS <-- still checking on priority on this one.
// 2 	- SPI2_IRQn			Display driver SPI (dedicated)
// 10	- TIM3_IRQn			300 Hz
// 10	- TIM5_IRQn			16 Hz
// 12 - TIM2_IRQn			General purpose timers
// 14	- USART3_IRQn		RS485
// 14	- USART6_IRQn		RS232
// 14	- TIM7_IRQn			Modbus (Lonworks)
// 15 - OTG_FS_IRQn		HCC:USB

// The 300 Hz interrupt code when sampled on the digital scope executes in under 128.5 usec.

// There could be either 18 or 19 300 Hz interrupts inbetween 16 Hz interrupts.
// The data logging routine is called at 10 Hz.
// The output ctrl routine (which includes heat ctrl) is called at 16 Hz.

// Dave's second round of temperature testing on the ARM LOV control is looking great.  The melt pulses lined
// up perfectly with the hc11 pulses.  There is a little difference in the cook heat control - cause to be
// determined.

// 1/10/2014:  Function and variable used for debugging interrupts:
//static volatile uint32_t OTGFSIntPriority;
// Find out the priority level of the OTG Full Speed interrupt:
//	OTGFSIntPriority = NVIC_GetPriority( OTG_FS_IRQn );
// This is not necessary for debugging.  IAR has register watch window.  The IP values can be looked at there.
// Discovered that the 300 Hz's PSC value was incorrectly set to 100.  Correct value is 99.
// Once this value was changed the 300 Hz routine was running correctly at 3.333 msec. instead of 3.366.
// Also, the melt pulses fell back in line at 15 secounds a piece verses 15.1 seconds a piece as seen on the
// "longer" 300 Hz interrupt with the wrong prescaler.

// 1/9-10/2014:
// Cranked up the speed of SPI2 for the display from 2.25 MHz to 4.5 MHz.
// Display chips are in spec. one up to 5 MHz the other up to 30 MHz.
// Transmission of display driver buffer data now takes 24.89 usec (7x16/4.5M).  time < 1% of 300 Hz period.

// 1/7/2014:
// alog_end_rec_num must be masked with 0xFFFF when doing compares with its compliment.
// This is necessary because bit wise compares are done in 32 bit registers.  So the code must clear out
// the top 16 bits to do the compare.

// Made a version for Dave for lab testing.
// Changed defaults to volume = 3, default_dataLogContent = dlc_LAB_DATA, and
// default_oil_auto_fill_enabled = FALSE

// 1/6/2014:
// OilMgmt.c:  Dropped in Rich's overpressure handling code and Norm's Front Dispose code.
// Testing is needed.
// Making a version for David Winter; so, that he can compare regulation of HC11 control verses ARM control.

// 1/3/2014:
// Comparing P:\ElEng\code\CJV\HC11 LOV J 2.25\Source Files with P:\ElEng\code\GJS\LOV\SVN\73658\trunk\Source Files.
// Files changed:  SetupProg.c,
// MyDefs.h:  Added RTI_DisposeError and prev_RTI_DisposeError.  Added DISPOSE_FILL_POT_FROM_PAN oil_mgmt_mode.



// 1/2/2014:
// Sent email to Norman:
// What's the status of the C8000 code on the P drive at HP (did you get the interrupt structure in place)?
// I plan to take that code and put in the test software for UL.
// Rob is working on getting the necessary controls and IO boards together for the testing.
//
// What I need from you:
// 1.	Modify your bsp_vKEYS_init routine in the BSP to enable pull downs on all the key inputs.
// 2.	Read in the cpu temperature with the other analog inputs.
//
// I'm attaching the C8000 key input summary.  Use the "As Read" column for the key input port bit locations.
// You can look at the schematic as well to get the necessary keys on the different ports.

// LOV:  Adding new features from LOV HC11 project.

// Comparing P:\ElEng\code\CJV\HC11 LOV J 2.25\Source Files with P:\ElEng\code\GJS\LOV\SVN\73658\trunk\Source Files.
// Files changed:  text.c, SysParms.h,

// 12/20/13:
// C8000 BOARD TEST SOFTWARE:
// The following files in the BSP and application can be changed to test out LOV software on a C8000 board:
// app/KeyInp.c - replace LOV with C8000 KEYS_USED_ON_THIS_PROJECT and KeyCodeMask.
// bsp/KeyInput.c - add (uncomment) port inits.
// bsp/KeyInput.h - replace LOV with C8000 port switch masks.
// bsp/KeyInput_public.h - replace LOV with C8000 switch masks.

// 12/16-20/13:
// Norm is in this week.

// 12/12/13:  Started porting HC11 changes (since I started this conversion) over to the ARM project.
// Files changed:  ActivityLogIo.c, aif_FilterCtrlBd.h, HPInfoMode.c&.h, repReport.c.

// 12/11/2013:  Made all uppercase file extensions (*.H,*.C) lowercase (*.h, *.c).
// Updated all files in Star team.

// 12/10/2013:  mbModbusPacketHandler.c, processModbusCommand:  Commented out debug 'command' buffer.

// 12/9/2013:  Set up LOV project on new Star team server.
// SafetyCircuit.c:  Created initSafetyCircuits for setting up left/right safety circuit monitoring inputs.
// Added call of initSafetyCircuits to System.c, HardwareInits();

// 12/6/2013:  Fixed dispose count bug found on 12/4.

// 12/5/2013:  Star team training.

// 12/4/2013:  Fixed bugs found on 12/2 and 12/3.

// BUG:  Dispose count.
// LOV is missing reset of rt_right/left_vat_disposed_event_yna to NO at several filter mgmt places.
// EE code resets rt_right/left_vat_disposed_event_yna to NO at the beginning of DISPOSE, CLEAN OUT, and
// DRAIN POT TO PAN.  Symptoms:  additonal disposes are not counted after the first dispose.

// FIXED BUG:
// om_OilMgmt.c, do_oil_mgmt_state_machine
// Added resets of rt_right/left_vat_disposed_event_yna to NO at the beginning of DISPOSE, CLEAN
// OUT, and DRAIN POT TO PAN.

// 12/3/2013:
// Worked on cleaning up reported values for SP-26, 27, 28, 31, 32.

// BUG: Even though sys2.level_rtd_oil_surround is not used by the code it is defaulted to a positive value.
// Everywhere else in the code the value is handled as a negative value.  Should default be negative?
// If variable is resurrected later want to make sure it is handled correctly.

// FIXED BUG:  sys2.level_rtd_oil_surround is a positive value.  Changed prog_sys_deg_f_per_sec_value to
// handle this value as positive instead of negative.

// 12/2/2013:
// SpProg.c:  Cleaned up SP-9 step.

// BUG:  When a value of 0 is chosen for quick config the value doesn't make it into sys3.quick_config_num.
// The bug actually occurs in SysParms.c, init_quick_config_settings.
// The quick config choice of 0 causes all product assigns to be set to 0xFF (empty product).
// The pnum (product number) is then calculated from the product (0xFF) in the first product btn. assignment.
// Then the vat temperature is set to the temperature of an out of bounds product. <-- First bug.
// sys3.left_vat_cook_tmp_setpt_f = prod[pnum].oil_tmp_setpt_f;
// This could produce any random vat temperature.  If 0 is the vat temperature then the next bug could occur.
// The code uses the prod_default_data_ptr when looking for the empty product.
// So a value of 0xFF is used with this ptr which only accepts a value of 0-39 for the products.  <-- 2nd bug.
// This crashes on the ARM processor.
// The HC11 version actually goes out and gets the left vat temperature from the out of bounds RAM location,
// which could be holding any value.

// FIXED BUG:
// SysParms.c, init_quick_config_settings:
// Range checked pnum, if out of range (0-39) set to 0 (product 0).
// The range checking takes in acount the invalid values from 40-254 and an empty product 0xFF.
// Create a new const:  const int16_t  overrideVatCookSetPointF = 325;
// Use this value if setpoint is out of range.

// 11/27/2013:
// My nephew Luke Oaks dropped by for the day.
// Tested out CS-5: Begin new day.
// mbModbusPacketContent.c,setRegisters:  Code now ignores any requests to change register 4.  This used to
// change the sys2.begin_new_day_ctime value which was assigned to register 4.  The result is that the HP
// default setting of 3AM stays intact (it is not written over by the gateway value of 0).

// 11/25-26/2013:
// Discovered that gateway was sending a value of 0:00 or 12AM for the start of day time through the write
// multiple registers command of 0x10.  The default time for this value in our controls is 3AM.  Fix suggested
// by Rex was to ignore the gateway setting and keep the internal control setting of 3AM.  So, developed an
// additional routine, tk_prog_sys_begin_new_day_ctime, to set the start of day time in case the value needs
// to be changed.  Rick suggested we ask what the correct method of solving this issue is to John Corliss.

// 11/20-22/2013:  Dealt with gateway issues, understanding how it works, and testing of our Lonworks code.
// 11/19/2013:  Sent email to Rex Wilson at Logisync detailing various failings in their gateway mgmt tool:
// Rex,
//
// I've been using the Logisync gateway management tool to test out my new software on our new LOV control.
// I've noticed a few inconsistencies in how I believe the tool should work and how it is actually performing.
// I've verified that it works the same for a new or old LOV control.
//
// 1.	We send the left and right vat temperatures to the gateway through the Get Vat Runtime Data packet
//    (command 0x51).  These temperatures are always integer values, values like 340.  We never send a value
//		of 340.5 for example.  However, the management tool will display values like 339.98.  I'm fine with a
//		value like that if that was what was sent; but, it looks as if the management tool is doing a weighted
//		average of the value that never resolves to 340 (over time).
//
// Explanation:  Temperature is stored to the nearest 0.1 Â°C in the gateway.  So 340 translatted to Celcius
// is 171.11111111 Â°C but the value is truncated to 171.1 Â°C.  Translating 171.1 Â°C to Â°F is then 339.98 Â°F.
//
// 2.	The Event area works except for the TimeRemaining field which is never updated.
//
// Explanation:  CookTimeRemaining was removed from the VatObject in the Functional Profile Rev 4.1.
//
// 3.	The State area works except a state value of 1 produces "Vat is idle".  A 1 to our code means that the
//		Vat is on.  We're currently checking on the latest specification from John Corliss to resolve what a "1"
//		should be.
//
// Explanation:  On going, we're checking with John and Mike Gibson.  Mike is responsible for the reference
// file that Rex (Logisync) uses for development.  Mike plans to bring this up at the next AFS task group
// meeting.
//
// 4.	The Statistics area never updates any of its fields (in VatStats or RunTime).  All of the information
//		needed is sent from our control in the Get Vat Runtime Data packet.
//
// Explanation:  The statistics are updated; however, since the setting for reporting stats was every 8 hours,
// it took that long before the stats were reported and the timer update rate was adjusted to the new setting
// on the gateway management tool.  After letting the system run overnight the stats values showed up.
// Cook cycle counts, filter counts, and recovery times were displayed.
// Daily counts was removed from the VatObject in the Functional Profile Rev 4.1.
//
// 5.	The Config Properties area does not work.  None of the values written to the gatway ever make it to the
//		control.  I can watch what commands come from the gateway.  After using the gateway tool to write values
//		the control never sees a new command from the gateway like a 0x53 - set vat menu configuration or a 0x56
//		- set fryer configuration.  Instead the gateway just continues to send 0x51 (get vat runtime data)
//		commands every 5 or 6 seconds.
//
// Explanation:  Waiting on results of testing by Rex.
//
// We have version 1.1.0.3 of the gateway management tool.
// Is there a newer version available that would have the fixes above?
// Thanks in advance for your help.

// Decided to create an array that chronologically captures the commands from the gateway on a power up of the
// gateway.

// 11/18/2013:  Logisync tool reports ON mode as "Vat is Idle".
// Removed every reference to check_critical_interrupts.

// 11/14/2013:  Reset the datalogging system when both vats are off and either one or both vats are turned on.
// LegacyMain.c:  Added bothVatsAreOff and prevBothVatsAreOff variables.
// Analog.c,h:  Removed two unused variables ad_left_dsc_a_to_d_bits and ad_right_dsc_a_to_d_bits.
// Removed test for MFG_MODE when looking for highest cpu temp at end of upd_right_analog_user_values_4hz.
// Originally the code cleared the cpu temperature in mfg mode, I believe this was there to protect against
// bad circuits on first production of board.  However, the cpu temperature is now measured internally on the
//	ARM part and should be accurate at all times.  So, capturing the highest cpu temperature at any time is ok.
//

// 11/13/2013:  Data logging - made Tim's changes.
// 1. Removed alog_unreported_events_cnt and replaced with alogUnreportedEventsCount.
// 2. Added alogUnloggedEventsCount.
// The original code would decrement the unreported events count in either case of reporting or writing
// to a file.  Activity log entries would be written to a report OR written into the log file.  Now these two
// functions have their own counts (unreported, unlogged); so, that while printing a report the activity log
// entries are not lost.  So, code can now print a report and then still have the activity log entries to
// write into the log file.
// Products type, MyDefs.h:  Removed the unused_word variable in prod_type that was previously the
// "filter_time" setting.  The code was running out of back up Ram space.  Since the products are in back up
// ram, this change freed 40x2 = 80 bytes.
// Def83829.c:  Once unused word was removed from prod_type it was necessary to remove from prod_init_type.
// Changed product records to reflect removed variables.

// 11/12/2013:  Finished up initial 485/Modbus/Lonworks code.
// Minor adjustments (using sizeof on structs caused packet size errors) and the code appeared to be working.

// 10/28/2013 - 11/11/2013:
// Started separating the application functions from the bsp functions for the 485/Modbus/Lonworks(data
// packet content).
// mbModbusPacketContent.c - new file in application area that does all the data handling.  Code was
// originally separated into set and get functions that where used when looking at the packet data content.
// Later on the whole data piece of the packet handling was moved into the application area.  So, once the
// modbus handler got a good packet, it now passes that good packet up to the application, which either
// gets data or sets ram based on data coming from the packet.
// Originally the CRC that is appended to the end of a packet was handled in all the various funtions that
// return packets to be transmitted back to the gateway.  Now the CRC is handled in one function, finishPacket
// which is called after the rest of the packet is assembled by the other various routines.

// 10/25/2013:
// mbModbusCom.h:  mb_err_replies_cnt is now replaced by modbus.stats.errorRepliesCount.
// Replaced mb_good_replies_cnt with modbus.stats.goodRepliesCount.

// 10/22-24/2013:
// Norm was in for 3 days.  We worked on the adc.
// There was a lid switch feature in the adc routine that had been removed in the application area.
// Removed all unused lid switch application code and reading of lid switch input in adc code.
// The hc11 design read the analog inputs in two groups.  Each group was read on a different 16 Hz interrupt.
// We changed this design to read in one analog input channel per 300 Hz interrupt and repeat this process
// every 18 steps (300 / 18 = 16.667).
// In both cases all adc channels are updated at a 16 Hz rate for the a_to_d_bits_4f value.
// The newer design spreads out the reading of the adc channels over several interrupts while the old design
// did the updates in two larger blocks.  The hc11 design wasted more time in the two blocks because the code
// had several conversion requests and busy waits for replies.  The ARM design asks for a conversion and
// then gets the reply on the next interrupt while asking for the next adc channel.
// Added 4 hz flags in 16 Hz interrupt to trigger updating of temperatures in main line.
// Rick, Norm, and myself met to discuss progress of C8000 project.
//
// Tried out the various display tests in EA mode.
// The decimal point test needs display driver support.
// The leds test needs work.
// There is a noticeable lag in the ALL ON test between the alphanumeric displays and the leds.

// 10/16/2013:
// DataLog.c, updateDataLogPublicInfo:  This function originally was called anytime the data logging
// variable values were needed.  So, this function would update a structure with a copy of the latest values
// of the data logging variables.  This function has been moved inside of dlRunDataLogStateMachine10Hz so
// that a copy of the data logging variables are updated at 10Hz automatically by the data logging state
// machine.  The file name was originally updated with every call of updateDataLogPublicInfo.  This is not
// necessary and was changed as described in these comments from the code:
//  	Note: "dataLogInfo.fileName" is updated directly by tryToOpenDlFile() when we open (or try to open)
//  	the datalog file.  Once the file is opened, the name won't change, so no need to keep copying
//  	the same filename text from the dataLog struct to the the public dataLogInfo struct, over and over.
//			memcpy( dataLogInfo.fileName, dlFile.name, sizeof(dataLogInfo.fileName) );
//
// ActivityLog.c, add_ee_rec_x_to_wr_cache:  Uncommented code to reset 5 minute temperature report timers at
// bottom of function.
// ActivityLog.c, log_other_items:  Uncommented code to log main and level probes more often during auto
// filter state (normal 5 seconds between log, changes to 2 seconds during auto filter).
// These two activity log changes were able to be fixed once data logging was fully in place.
// DcProg.c, SpProg.c:  Added Enable LonWorks as a programming option (YES, NO).

// Working on adding modbus/Lonworks.

// 10/15/2013:
// ActivityLog.c:  Added references to dataLogInfo.  These references check if code is logging Activity log
// data and replace the checks to see if MMC card is present.  Now need a new way to update dataLogInfo.
// Code was calling dlUpdateDataLogPublicInfo when it needed refreshed values.  However, if the code calls
// this function in the ActivityLog state machine it would happen in main loop passes which is a poor
// design (too often).  Tim is looking into a method to update the dataLogInfo at a more reasonable rate.

// 10/14/2013:
// Removed/added the following includes from LegacyMain.c:
// Removed #include "rp_ReportIo.h", "rs_Rs232Io.h", "DDrvr.h", "mc_MemoryCard.h".
// Added #include "Rs232_public.h".
// Removed #include "mc_MemoryCard.h" in all other c files that had it.
// LegacyMain.c:  Added rs232PowerUpInit() and dlDataLogPowerUpInit().

// 10/11/2013:
// HPInfoMode.c:  Changed name of show_lonworks_or_mmc_info to show_lonworks_info.  Removed any steps and
// references to the mmc card.  5 variables came up as not in the project: _queue_gateway_event,
// modbus_send_unsolicited_test_packet, mb_rcvd_good_packet, mb_last_good_rcvd_cmd_code,
// mb_time_since_good_packet_16hz.
// Added a shell of a function called showUSBInfo.  Will develop this function to do USB user functions such
// as remove USB and print a report to USB.

// Started adding in modbus and Lonworks to bsp.

// 10/10/2013:
// dataLog.c/h, DcProg.c:  Changed shapshotText12 to shapshotText16.
// Cleaning up comm. stats in DcProg area.
// DcProg.c:  Added RS232 stats.

// 10/7-9/2013:
// Added in unmount USB functionality into DCProg.

// 10/4/2013:  Found Interrupt priority and sub priority bit definitions, printed them out.
// Add in the following to protect against mod function returning a negative which looks like a large number
// when converted to a byte:
// ActivityLog.c, add_ee_rec_x_to_wr_cache:  Changed i type from signed to unsigned, index > 0.
// ActivityLog.c, save_wr_cache_into_eeprom: Changed i type from signed to unsigned, index > 0.

// 10/3/2013:  Department meeting.
// Moved ee_do_eeprom_rd_wr_state_100hz out of 300 Hz interrupt.
// Renamed ee_do_eeprom_rd_wr_state_100hz to ee_do_eeprom_rd_wr_state_10hz because it is now called after
// checking the eeState10HzFlag (which is set by the 300 Hz interrupt) = TRUE within LegacyMain.
// DCProg.c:  	RS232 - If done with printing a report return to the "print" offer step.
//					USB - If done with printing a report, step forward to the remove USB step.

// 10/1-2/2013:  Researching interrupt priorities.
// TechMfg.c, mfg_do_language_select_step:  Instead of waiting until the language is chosen for sure like the
// finish_sys3_edit_and_save routine which sets a delay timer, the
// set_all_prods_lcoded_name_and_abbrev_and_save function is called with every key press.
// So, 40 product records and checksums are calculated with every key press up or down.
// This issue highlighted another problem with the micro SD writes which were occurring within the 300 Hz
// interrupt.  Originally these occurred within the interrupt because we were writting to the EEProm on the
// same SPI bus that was shared with other devices.  So, the code forced the devices to be read/written in
// a precise order.  The code would also group the data and write out a certain size block within the
// interrupt function.  Since the micro SD read/write takes the place of the EEProm read/write and the SD card
// is communicated to using the SDIO port it is now possible to move the SD read/write functionality out of
// the interrupt area and into the main line code.  This is also necessary because the micro SD read/write
// takes longer than 1/300 of a second; so, the display update was suffering.

// 9/30/2013:  ActivityLog.c:  save_wr_cache_into_eeprom, working on adding alog_total_events_cnt.
// The function of alog_total_events_cnt is to hold the total number of activity log events.  Then if
// a report is requested to "print" 10,000 events; but, there are only x amount of events to report, x
// amount of events will be reported instead of 10,000.
// The tiger code rearranges the al_alog_wr_cache at the end of the alog array to line up with rec[0].
// In other words, if the next data block would wrap around from end of alog.dat to beginning, write the end
// of the alog.dat file, [0] align the al_alog_wr_cache to .rec[0].  On next pass the second block is written
// to the beginning of the file.  The LOV does not follow this scheme because of the structure
// (alog_wr_cache_t) of the alog_wr_cache which houses three arrays that are all aligned using mod 8.
// alog_total_events_cnt is now being updated.  It is cleared in al_reset_activity_log.
// Prog.c, do_sys_or_total_init_step:  Added al_reset_activity_log for MFG mode, previously only
// alog_unreported_events_cnt was cleared in do_sys_or_total_init_step.  Added an ALOG entry to record
// this new step.

// 9/27/2013:  Activity Log is stored on the micro SD card in the file Activity.dat.  Four "word" sized
// variables are stored at the start of the file (address 0-7).  The variables stored in order are:
// alog_end_rec_num, alog_end_rec_num_complement, alog_total_events_cnt, and alog_unreported_events_cnt.
// alog_total_events_cnt is a new variable to this project.
// Started adding alog_total_events_cnt functionality to project.

// 9/26/2013:  Changed variable types for alog_end_rec_num and alog_end_rec_num_complement from
// int16_t to uint16_t.  This fixed the bug located in add_ee_rec_x_to_wr_cache explained below on 9/25.
// ActivityLog.c:  Discovered that save_alog_end_rec_num_into_eeprom and fetch_alog_end_rec_num_from_eeprom
// were both counting on alog_end_rec_num and alog_end_rec_num_complement to be next to each other in the
// address space.  The IAR/ARM compiler puts variables in the address space wherever it wants; so, variables
// declared right next to one another in code could be placed anywhere in the address space.
// Found bug in save_wr_cache_into_eeprom which was verified/fixed by Tim.
// The following line with comment "Else calculate "distance" from end_rec to prev even multiple of N" was
// wrong:
// if ( (alog_end_rec_num - (alog_end_rec_num & END_REC_NUM_WR_MASK)) < wr_rec_cnt )
//               need_to_save_end_rec_num = TRUE;
// and was changed to:
//	if ( wr_rec_cnt > (alog_end_rec_num & END_REC_NUM_WR_MASK) ) need_to_save_end_rec_num = TRUE;
// The value of END_REC_NUM_WR_MASK is 0x000F.  The code was written as if the compliment of this mask or
// 0xFFF0 was being used.

// 9/25/2013:  Harold suggested a pause feature for data logging; so, I added it.
// Added the following Activity Log variables to ALOG_BKP_SRAM:
// alog_end_rec_num, alog_end_rec_num_complement, alog_unreported_events_cnt, alog_wr_cache,
// need_to_save_end_rec_num, alog_mgr_cdate, alog_mgr_ctime, alog_mgr_ctime_lsb, alog_prog_mode_active,
// alog_aif_inp_status, alog_aif_info_rotary_valve_status, and alog_aif_rotary_valve_req_sent.
// Changed the starting back up ram address for the Activity Log variables from .
// LOV has more data to cache then the Tiger control.
// Found a bug in add_ee_rec_x_to_wr_cache which could produce a large negative value for i
// which could produce a large number for the index c.  This in turn could cause an out of bounds
// condition on an array that was being accessed.


// 9/24/2013:  Helped Norman with ADC design on C8000 project.
// DcProg.c:  added activityLogEventsCount variable for # of alog events to print in a report.
// This value can be made programmable as well.  >>> not done yet.
// Reset reportType variable to Normal report when entering DCProg area.
// reportType was initialized on entrance to the print step; but, now moved higher upon entrance to DCProg.
// So, reportType will now stay at the chosen value within DCProg when moving around to different steps
// within DCProg.

// 9/23/2013:  RS232 datalogging test.  Put on the P1 connector upside down on my LOV board by mistake.  So,
// made a special cable to hook up to a MMC card reader board that has the 232 driver on it.
// Used terminal.exe to send/receive data to/from the LOV board successfully.

// 9/19-20/2013:  Debugging datalogging software with Tim.  Improved printing of report by
// adding a status variable (datalog.reportStatus) that tracked the report printing status.

// 9/18/2013:  Linux Training @ Arrow with Steve Preissig from TI - full day.

// 9/16-17/2013:  Cleaning up user interface for report printing, usb remove, etc.

// 9/11-13/2013:  Needed a break from data logging; so, decided to add in the Idle mode.
// om_OilMgmt.c:  Bug Fix, set vat variable recovering_after_filter to FALSE when in Idle mode.
// This was necessary so that the control would not get stuck as the filter user and
// hold off the other controls from asking for a filter.  The recovering_after_filter
// flag is normally cleared after filtering when the vat temperature gets up to the
// product set point ready range.  Since Idle regulates at a lower set point temperature, the
// clearing of the flag at the product ready range never occurs.
// Found a few missing Idle statistics and clearing of variables.
// stats.c, reset_stats_rt_accums:  Added clearing of rt_left/right_idle_time_10ths_accum(s).
// CookMode.c/h:  Replaced cm_prod_select_pending_clk_16hz - an up counter, with
// cm_select_pending_tmr_16hz a down counter.  This timer was then shared by both the idle
// and product select pending pop up menus.
// sv_splitvatuserio.c:  do_normal_user_io - removed old comments, added code to support
// the clearing of pop up idle/product pending menus when cm_select_pending_tmr_16hz times out (=0).
// HeatCtrl.c, do_standby_heat_ctrl:  Added a check in the STANDBY_TSTAT_OFF_HEAT_SHUTDOWN state
// for gas or electric.  Gas needs the heat system shutdown, electric can leave the heat system enabled.
// So, change was to leave the heat system enabled on electrics so that the safety contactor is not needlessly cycled.

// 9/10/2013:  Added misc_AUTO_MONDAY_REPORT bit to sys2.misc_options.
// If this bit is set a Monday morning report will be generated.  If not set, the Monday morning report
// will not be generated.
// DcProg.c:  Added programming of "Monday" bit.  Enable or Disable.
// dataLog.c:  Added monitoring of bits to checkAutomaticReportActivation.
// Currently the automatic Monday report is generated only if data log is outputting the Activity Log.
// A report will not be automatically filed if data log is outputting Lab data.
// repReport.c:  Added step to show setting of "Monday" bit in writeNextDataCommProgramItem.
// Def73658.c:  Default - Monday report is automatically filed.

// 9/9/2013:
// dlDataLogContent.c:  writeLabDataLabels - Added "Mode" column.
// writeOperatingStatusAbbrev - Added and called function writeOperatingStatusAbbrev for Mode data.

// 9/6/2013:  Cleaning up data logging and activity log files.
// dlDataLogContent.c:  Added function resetActivityLogTrackingInfo.  This function was originally
// called csv_reset_tracking_variables in the HC11 LOV code.  It was called resetAlrTrackingInfo in
// the Tiger project.
// The purpose of the tracking variables is to continue logging a state of a variable until that
// state changes.  For instance if the drain is opened, the code gets the message that the drain
// has been opened once.  The data logging routine continues to show that the drain is open until
// it receives the message that the drain has been closed.
// dataLog.c:  The resetActivityLogTrackingInfo function is called on an init of the datalogging function.

// 9/5/13:
// Removed all references to:
// sys_comm_interface_text8, sys_datalog_format_text8, and sys_datalog_trigger_text8.
// sys2.comm_interface - Off, 232, MMC card, & Modbus (Lonworks).
// sys2.datalog_format_code - Off, HACCP, temperature, time+temperature, display, lab, & activity.
// sys2.datalog_trigger_code - polled, timed, heat toggled.
// Replaced with:
// sys2.dataLoggingEnabled - Off or On.
// sys2.dataLogOutputTo - USB, 232.
// sys2.dataLogContent - Activity, Lab.
// Modbus (Lonworks) now has dedicated USART with a 485 connection (no software at this point).
//
// dlDataLogContent.c:  checkLabSpecialTrigger - fixed this routine to return TRUE
// when a change in the heat output occurs on either vat dependent on full/split vat setting.
// This function is watched by the data logging routine and will trigger a line of data to be
// logged at the instant a TRUE is returned.
//
// Prog.c:  Added range checking for elements within structs for sys1, sys2, and sys3.
// HC11 code could count on the sys record addresses to be placed in numerical order
// (i.e. &sys1 = 0x5000, &sys2 = 0x6000, &sys3 = 0x7000 - made up addresses).
// So, in HC11 code the address of a variable was checked against > &sys3 then &sys2 then &sys1.
// Since the addresses can be in any order in ARM land, range checking must be put in place.

// 9/4/13:
// sos.c:  This file has calls to 2 functions that don't exist anywhere.
// The functions are called demo_putchar and demo_getkey.
// The Atollic compiler objects to these 2 missing functions.  IAR does not.
// datalog.c:  Put the datalog timers into a function called dlDataLogTimerInterrupt10Hz which
// is called by the interrupt routine.
// Tim and Dave found that this needed to be done for correct time measurement.
// Previously timers where being incremented only in the data log function.
// Since the datalog function was being called from the main line, errors in timing because
// of delays of higher priority tasks could occur.
// repReport.c:  Added left/right vat designators to errors.

// 8/26/13-8/30/13:
// Norm was here working on the C8000 Arm conversion.
// He had most of the files included in the project compiling and linking.
// Functions were turned off and we started adding timers to the interrupts to enable different functions,
// such as key press timers and power up timers.
// We took my Eeprom.c code and dropped it in his project with his addresses.
// We also dropped in my Eeprom.h file into his project as well.
// Commented out much of the Activity log to get things going.
// The microSD card hardware on his board had a measurement of approx. 1500 ohms across R10.
// The normal measurement is around 47 KOhms.  My guess at this point is that there is a
// barely shorted component on the board such as a capacitor across to the 3.3 V.
// The measurement was take across the pins MICROSD3 and 3.3V with the 47.5 K resistor not populated.
// The MICROSD3 pin is directly attached to PC11 or 112 on the ARM processor.
// It is pulled high to 3.3 V by the R10 resistor.
// I gave Norm a new board and the control was able to create the eeprom.dat and activity.dat files.
// The files were created with all 0xFF's as the content.
// We were able to (barely - keys need work) get into MFG Fryer test mode and do an initialization.
// However, the SysParms manager is not currently running so it did not trigger the write to the
// microSD card and thus the eeprom.dat file was not updated with the system settings.
// So, the goal on 8/30 is to get the SysParms manager up and running.
// Norm was working on adding the LED handling (passing) to his BSP routine.
// LED handling was accomplished.  Some modifications of speaker frequency (PWM) for accuracy were completed.
// We were able to get the three managers working:  sys, products, and stats.
// Once working correct files were generated and written to the microSD card.
// The IO board was attached, we dropped in a bsp file for reading digital IO, and a power switch
// was proven to work.  This also provided reading of the high limit, drain, fan, etc.
// A reset or fake power up is needed when the power switch is turned from off to on (control is always live).

// LOV conversion:  Continued to add content to repReport.c:  Products, clock set mode, heat control,
// stats, last load stats, error log, and daily and usage stats.

// repReport.c:  Example of get going code for Items.

/*
static void writeNextDailyAndUsageStatsItem( void )
{
	// --------------------------------------------------------------------------
	put_text( "----- Daily Stats and Accumulated Usage -----" );
	report.extraCrLfCount = 1;
	report.subState = rss_THIS_STATE_DONE;
	// --------------------------------------------------------------------------
}
*/

// 8/20/13:
// DcProg.c:  Increased time for alternating displays in report area.
// Since there are now more settings to choose from, gave user more time to see the display.

// 8/16/13:  Removed ExtCom.h from project.  Still in folder in case needed for other reasons.

// 8/15/13:
// Copy over Tiger's repReport.c and *.h.
// Take content from LOV's rp_ReportIo. and add to repReport.c.

// 8/14-15/13:
// Working on data logging and RS232 comms.
// Created dlDataLogContent.c; so, that each project can drop in data log and then support
// what it wants to log by modifying it's own data log content.
// Removed oil quality columns in data log content.
// Replaced dl_DataLogIo.c with dlDataLogContent.c.

// 8/13/13:
// Removed the following variable references in ee_Eeprom.h:
// ee_quick_mem_ptr, ee_quick_eeprom_start_addr, ee_quick_num_bytes, and ee_quick_success.
// xfer_mem_ptr, xfer_ee_addr, xfer_bytes_rem, xfer_compare_only, xfer_temp_cnt, xfer_temp_data,
// save_ee_rd_wr_state, save_ee_rd_wr_substate, save_ee_rd_wr_mem_ptr,
// save_ee_rd_wr_eeprom_start_addr, save_ee_rd_wr_num_bytes, save_ee_wr_fail_cnt,
// save_xfer_mem_ptr, save_xfer_ee_addr, save_xfer_bytes_rem, save_xfer_compare_only.


// 8/7-8/13:
// Continued work on datalogging.
// Added in sys2. parameters: dataLoggingEnabled, dataLogOutputTo, dataLogContent, dataLogPeriodSeconds.
// This version of data logging does not currently support polling mode, only timed mode.

// 8/6/13:
// BSP:  Removed USART6.c replaced with Usart6_rs232.c.
// Commented out any references to MON functions (debug monitor).

// 8/5/13:
// Use USART6 for RS232 data comms.
// Hardware:  Gary needs to remove USART3 connections from P5 and replaced them with USART6 connections.

// 7/18/13:
// BSP\RTC.c:  Changed RTC reset date from 1/1/2011 (Saturday) to 1/1/2013 (Tuesday).
// Harold's code had a bug on the reset value of RTC->DR = (uint32_t) 0x00110000;
// This will be changed to RTC->DR = (uint32_t) 0x00134101;

// 7/13-17/13:
// Worked on UL version of control.
// Helped Norman work on ARM conversion (here from 7/15 - 7/19).

// 7/12/13:  Tim's code uses structs called tod_date and tod_time.
// Harold's code uses a combined date and time struct of date_time type.
// Tim's code uses a base year for compressed dates of 1/1/2000.
// Harold's code uses a reset date of 1/1/2011.

// Backed up project and created framework project based on this code at this date.

// 7/10/13:
// Removed Task_ReFlash.c from BSP area for now (previously file was not included in build).
// Some time needs to be spent fixing this file to work in a true BSP structured project.

// Tiger project - bspGetTodVarsFromHardware:  This function was named GetDateAndTime in the LOV project.

// 7/9/13:
// RTCDAT typedef was replaced with Date typedef.
// Task_Parse.c:  Renamed GetRTC() to GetAndDisplayRTC()

// 7/8/13:
// DDrvr.c:  Removed 5891 STROBE DELAY comments (HC11 method of delay).

// 7/5/13:
// The version of system_stm32f2xx.c that this project is currently using has a prescaler of 2 (value in
// RCC_CFGR, PPRE2 is b'100').  This produces a 36 Mhz clock for the internal ADC clock (PCLK2).
// This is derived from the HSE Clock of 25MHz which is divided down by M (25) to get 1 MHz then PLL'd up
// by N to 288 MHz then divided by 4 (P) to get 72 MHz then divided by 2 (PPRE2 setting) to ultimately derive a
// PCLK2 value of 36 MHz which feeds the ADC.

// 7/3/13:

// stm32f2xx.h:  Fixed incorrect defines for SYSCFG_EXTICR4 register, bits 12, 13, 14, and 15 selections from
// Port H.  Although it should be noted that the 144 pin part we are using does not have "extra" Port H pins.
// The only PortH pins available (b0,b1) on the 144 pin part are used for the HSE oscillator.

// Set up skeleton project for ARM projects.

// BSP\DeafSupport.c:  Fixed init routines with correct port pin initializations.
// BSP\System.c:  called InitStrobeLight to initialize strobe light port.

// 7/2/13:
// Backed up the project in Star Team.

// Pulled these lines out of the Gpio.c file:
// I wanted to keep them as an example for using the EXTI interrupts.

  /* TIGER encoder.  cjv

  // PORTH bits 13 and 14 are inputs that monitors encoder signals
  // Channel A and Index. All port pins come out of reset as inputs.

  // PORTH Bit 13 is the Encoder Channel A signal and will be set up
  // here to generate an interrupt on both rising and falling edges

  // clear the configuration bits fir the EXTI13 line
  SYSCFG->EXTICR[3] &= ~SYSCFG_EXTICR4_EXTI13;

  // assign the EXTI13 line to PORTH
  SYSCFG->EXTICR[3] |= SYSCFG_EXTICR4_EXTI13_PH;

  EXTI->RTSR |= EXTI_RTSR_TR13; // rising edge trigger enable
  EXTI->FTSR |= EXTI_FTSR_TR13; // falling edge trigger enable

  // ensure that the line 13 pending bit is cleared
  EXTI->PR |= EXTI_PR_PR13;

  // unmask the EXTI line 13 interrupt request at the EXTI module
  EXTI->IMR |= EXTI_IMR_MR13;

  // prioritize and enable the interrupt at the NVIC
  NVIC_SetPriority(EXTI15_10_IRQn, 0x03); // set interrupt priority
  NVIC_EnableIRQ(EXTI15_10_IRQn);         // and enable it
  */


// 7/1/13:
// The trace (debug) port is enabled by the DBG register.
// The trace port resides on PortE on the ARM part.
// If PortE is reset then the debug settings for that Port are reset (mode and speed)
// The DBG registers are unchanged.
// The mode on MODER2-6 (PortE) should be 2 (alternate function).
// The speed on OSPEEDR2-6 (PortE) should be 3 (highest speed, 100 MHz).
// The alternate function on PE2-PE6 should be set to 0 (AF0).

// Fixed disabling order of TXE in SPI2.
// Put in conditional compile for system timers.
// System timers use gp timer 2 for a 100 usecond resolution timer.

// Tim explained data logging files.
// This project will need to take those files and break them up into bsp and application pieces.

// 6/27/13:

// Removed GPTimer7-Modbus.c, mbModbusCom.c, and mbModbusPacketHandler.c from project.
// Some version of these files will be used when LonWorks is added back to the project.
// Will need to BSPize these files.

// 6/26/13:

// Test 485 with Zigbee Modbus software from Tim (tiger).
// 485 received from radio module.
// Need to test out if data from control is being sent to radio.

// Amp sensors work.

// USB is now working.  Configuration of Full Speed port address was needed to get code working.
// hcc_stm32f20x_regs.h:  LINE 846
// #define HCC_OTG_FS_BASE         0x40040000  (This was the old setting and is for USB OTG HS.)
// >>>CONFIG 6/26/2013 cjv.
// #define HCC_OTG_FS_BASE         0x50000000  (This is the new setting for USB OTG FS.)
// >>>CONFIG END

// Task_MainLoop.c:  Added one function for debugging.
// Added for viewing this queue in the IAR workbench IDE.
//	vQueueAddToRegistry( usbh_pmgr_event, "USB_PMGR_EVENT" );

// FwLib\SPD\src\inc\stm32f2xx_conf.h
// Uncommented this line (72) to use parameter checking for the standard peripheral library:
// #define USE_FULL_ASSERT    1
// User has to then make a assert_failed function (explained in next paragraph).

// BSP\System.c:  Added two functions for debugging.
// assert_failed - range checks values passed to functions in standard peripheral library.
// vApplicationStackOverflowHook - returns the task whose stack has overflowed.

// 6/25/13:
// USB debugging:
// Checked out tiger code.  It had SCSI_MAX_UNITS = 1 and SCSI_MAX_LUN = 2.
// This was the same settings as are in the LOV code.
// These settings produce a lun_id with 2 entries or lun_id[2].
// lun - logical unit number.
// lun[x] values are set to 0 out of power up and then initialized to 0xFFFF by scsi_init.
// lun[0] was used for detecting the USB card.  It changed to x when the card was detected.
// lun[0] stayed at x if the card was removed.
// The tiger board measured 3.08 V on the USB D+ pin when the card was plugged in.
// The first attempt at checking the USB volume failed on the tiger (Result = 16), just
// like it does on the LOV.


// 6/24/13:
// USB power can be toggled on/off.
// Power on ramps up quickly (without USB card in place).
// Power off drains down slowly (without USB card in place).

// 6/21/13:  Fixing board issues for UL.  So, checking out hardware on board to make sure
// all circuits are functioning correctly.
// FPS probes, USB, Trace, 485, 232, EEProm, Amp sensors, Output driver.
// FPS probes read correctly.

// ee_Eeprom.c - remapped prods, sys settings, and stats.

// Set up the first 64 bytes as a product descriptor (Henny Penny, copyright, serial number, etc.).
// >>> Tim already has this area set up, refer to his setup.

// ee_EEProm.c has address constants for "EEProm" locations in uSD file.

// 7/11/13:
// Renamed ADCInit to InitADC to mimic other initialization routines.

// 6/20/13:  Gary swapped the PF0 and PF1 pins on the LOV design verses the C8000 design.
// So, changes were necessary in the BSP\SPI1.c file.
// Set up some #defines for the two pins (code swapped pins).
// Gary plans to switch the PF0 and PF1 pins back to their original functions.
// The VRef pin on the MUX was still tied to +5.  Should be tied to ground.
// LED28 was missing +5V.
// Resistor was missing for safety circuit, board was right but part was not stuffed.
// Rob rewired voltage translator leads.
// Gary attached line for MISO.

// 6/19/2013:
// target.c:  removed SystemInit() from target_init().
// Verified that the clock initialization is handled by the startup code in my version of CMSIS.
// Put target_init() back in project because not sure if NVIC_PriorityGroupConfig is called anywhere else yet.
// Misc.c - location of NVIC_PriorityGroupConfig();

// SCB - system control block.
// Several registers are in this block.  The registers are in a struct called SCB_Type.

// Added in EEProm chip select (PortF, b9).  Inited as output, set high (not selected).

// SPI1.c, InitSPI1:  The output enable line (PF0) and output data strobe (PF1) are fed into a
// translator chip.  The direction of that translator chip is controlled by PD3.  Configure PD3
// as an output and set the line high on a SPI1 init. so that the translator pins are outputs.

// 6/18/2013:
// Finally got the new LOV ARM board.  Ported over the LOV code from the C8000 board.
// Code working:  Alphanumeric displays, leds, switches (needed to init the port and
// enable the pull down on the switches), Micro SD card, RTC, time stamping on files.
// Hardware issues:  4 voltage translators were incorrectly designed onto board.  So
// rework was needed to get these 4 translators working.  They are responsible for
// signals to the ADC, MUX, IO, SPI1.

// Agreed on use of "End" to show the end of a configuration or library fix.
// i.e. (>>>CONFIG ... >>>CONFIG End.

// 6/14/2013:
// HCC file psp_rtc.c:  Harold Ritter supplied the library fix for the HCC library which
// returns the correct date/time from the RTC.

// Working on getting the low level RTC functions working.

// System.c:  Harold recommended and I did remove target_init().
// He said that the clock initialization is handled by the startup code in my version of CMSIS.

// 6/13/2013:
// Made fixes to the hcc library file psp_usbh_stm32f20x_hw.c.
// This is the file that initializes the USB port.
// Changes were made to the FS-OTG section.
// >>> NOTE:  The HS-OTG port init. section needs changed if HS is used.

// Made fixes to the hcc library file .c.
// Enabled pull up on Micro SD Detect line.

// Removed #define  EE_WR_DISABLE   4 state from ee_rd_wr_state.
// This step is only necessary when writing to a real EEProm; not necessary for writing to Micro SD card.
// Removed #define  EE_WR_VERIFYING 5 state from ee_rd_wr_state.
// Other removed states:  EE_PWR_UP_DELAY, EE_PWR_UP_SREG_INIT, and EE_PWR_UP_SREG_WAITING.
// These state were needed for an EEProm, since using Micro SD they are no longer necessary.
// Micro SD is ready to go by the time the code reaches the "EEProm" routines.

// The variable ee_wr_fail_cnt was set to 0 while writing.  This variable was previously used
// while verifying writes to the EEProm.  The code is currently not verifying writes to the Micro SD card.
// So nothing is needed to track write failures at this point.

// The eeprom.dat file was written to the micro SD card and values looked reasonable.
// Still needs bench tested.

// 6/12/2013:
// Original C8000 board I was using for development had faulty hardware for the micro SD port.
// Switched to another C8000 board and was able to talk to micro SD port.
// USB port worked on both boards.

// 6/11/2013:
// Agreed to use ">>>CONFIG" when we set up or configure third party software for our needs.

// 6/7/2013:
// Found bug in hcc code.  They were not setting up some variables in the struct that is passed to the
// ST library routine, GPIO_Init.  This caused incorrect setting up of the micro SD port.
// Used the symbol ">>>LIBFIX" to show where code was changed in the library.
// The bug was found in psp_usbh_stm32f20x_hw.c at line 60.
// Hardware fix:  We need to disable the pull up on the USB filter (pin 5).  This allows the host
// to detect if the device is removed/inserted.

// 6/6/2013:
// hcc\src\config\config_fat.h - changed the following defines per Tim:
// F_MAXFILES from 3 to 6. - this is the number of files allowed open @ any one time.
// FN_MAXTASK from 4 to 8.
// Task_MainLoop.c:  Added back in the init of the USB and SDIO drives (microSD).
// hcc\src\psp\board\init\target.c - removed any reference to the evaluation target board led.

// 6/5/2013:
// Battery backed RAM variables:
// om_OilMgmt.c: om_filter_pad_hrs_since_changed, om_filter_pad_changed_cdate, om_filter_pad_changed_ctime

// 6/4/2013:
// Stats.c:  Added rt_left_standby_idle_time_10ths_accum and rt_right_standby_idle_time_10ths_accum.
// These variables are not used yet but will be once idle mode code is added.
// Added rt_left_reset_ign_mod_cnt, rt_right_reset_ign_mod_cnt, rt_left_esave_fan_off_10ths_accum, and
// rt_right_esave_fan_off_10ths_accum.   >>> currently commented out, add in if room in bb Ram.  cjv.


// 6/3/2013:
// DigInp.c:  Changed IGN_MV_CNT_MAX from 15 to 30.  This was done so that a fan loss was
// detected before an ignition loss.  Ignition loss counts previously only took a half second to detect.
// Now ignition loss counts take 1.25 seconds to detect.  The fan loss takes 1 second; so, it is now detected before an ignition loss.
// The fan proceeds the ignition in the interlock chain so must be detected first for dropout detection of fan or module.

// >>> Will need to add in the new ignition stats values to the rp_ReportIO.c file. >>> cjv.

// 5/31/2013:
// Stats.h, Added variables to stats1 structure:   draft_fan_on_secs,
// left_ign_mod_on_secs, left_pilot_try_cnt, left_fan_dropout_cnt, left_pilot_success_cnt, left_ign_mod_dropout_cnt,
// right_ign_mod_on_secs, right_pilot_try_cnt, right_fan_dropout_cnt, right_pilot_success_cnt, right_ign_mod_dropout_cnt.
// StatMode.c:  Added viewing of ignition variables.

// 5/30/2013:
// Added real time fan and ignition stats values to stats.c, stats.h, and OutpCtrl.c:
// rt_fan_on_10ths_accum, rt_left_ign_mod_on_10ths_accum, rt_right_ign_mod_on_10ths_accum,
// rt_left_pilot_try_cnt, rt_left_fan_dropout_cnt, rt_left_pilot_success_cnt, rt_left_ign_mod_dropout_cnt,
// rt_right_pilot_try_cnt, rt_right_fan_dropout_cnt, rt_right_pilot_success_cnt, rt_right_ign_mod_dropout_cnt.

// 5/22/2013:
// Battery backed RAM variables:
// DigInp.c:  pwr_fail_warning_cnt, pwr_fail_warning

// 5/15/2013:
// Work on cook mode bb ram variables.
// Battery backed RAM variables:
// FryrMode.c:  left_vat, right_vat, left_side, right_side.

// 5/13/2013:
// Backed up the project in Star Team.
// Continue work on battery backed SRAM variables.
// Battery backed RAM variables:
// Products.c:  prod[NUM_PRODS], prod_status[NUM_PRODS], prod_save_delay_tmr_16hz, prod_save_delay_prod_num, and prod_data_total_loss_yn.
// Stats.c:  Put all the stats, stats status, and rt_* variables in bb RAM.

// 5/10/2013:
// Jim Dalley assigned the integration of the timekeeper into the LOV project.
// Battery backed RAM variables:
// SysParms.c:  sys1, sys2, sys3, sys1_status, sys2_status, sys3_status, sys_save_delay_tmr_16hz, and sys_data_total_loss_yn.


// 5/8/2013:
// Reading ADC internal CPU channel on ARM and converting to a usable value for application.
// >>> Init ARM internal ADC with proper ALIGNment.  Currently using default Right alignment.

// 4/26/2013:
// System.c, HardwareInits():  Fixed void pointer bug.  p_RCC_CSR_reg was used before it was initialized.
// Tim/Harold placed variables in the backup ram space with the use of:
// __attribute__((section("aLogBattBup_noinit")))
// __attribute__((section(".battBup_noinit")))


// 4/24/2013:
// Removed DispLine array (from Tiger project display) from files:  sysApi.h, System.c, System.h.
// Removed extern dmDotMatrixPwrUpInit0 from Task_Display.h.
// Cleaned up SoftwareInits in System.c.

// 4/16/2013:
// CR was changed to cCR because the definition interfered with a constant used by the hardware inits function in system.c.
// CR is used as the carriage return it is defined in MyDefs.h.

// 4/10/2013:
// Removed #define  extern from: ActivityLogIo.c, StatMode.c, dl_DataLogIo.c, SysParms.c, Products.c, rp_ReportIO.c,
//
// aif_FilterCtrlBd.c:  Changed rotary_valve_status from signed char to uint8t.  This was done because rvs_UNKNOWN was changed from -1 to 0xFF.
// This change was necessary because rvs_UNKNOWN was being compared to an unsigned variable in another file and was producing a warning.
// Included Analog.h in SysParms.h.

// 4/9/2013:
// Bob and I helped Jim get set up with Atollic.
// Helped Norm figure out differences in GM EE software for release.
// Removed #define  extern from: Prog.c, HPInfoMode.c, Msgs.c, om_OilMgmt.c

// 4/8/2013:
// Assigned Jim reading of CPU temperature from ARM.
// Norm back in town.
// Removed #define  extern from: ActivityLog.c, OutpCtrl.c, Put.c.
// Changed USB settings in config_usbh_stm32uh.h in sys HCC area.
// #define STM32UH_ON_HS_PORT 0 (was 1).
// #define FORCE_FSLS_ON_HS   1 (was 0).

// 4/5/2013:
// Rob added safety circuit resistor (R76, 28.7Kohm) to remaining 5 Computron boards.
// Supplied Jim and Norm with IO comm. cables.
// Wrote and sent out heater safety
// Change clock tree rates (P,Q,M, etc.)
// Moved around backup domain and init app pointer.

// 4/4/2013:
// Removing #define  extern from:
// Filter.c, FryrMode.c, HeatCtrl.c, PwrOnOff.c, misc.c, pw_Passwords.c.
// Gary added missing R76 safety circuit resistor on Computron boards.
// Successfully tested safety circuit.
// Put out RTOS documentation email.
// Got power connection cable for Jim and Norm.

// 4/3/2013:
// Working on sorting out adc channels with probe readings.  Indexing could be off because some
// temperature values don't match up with their ADC bit readings.
// Issue was sys record size.  All probe readings counted on 6 probes.
// I have 8 probes in my test software.  So, was overwriting boundaries in sys record.  Now us RTD_NUM.

// 4/1-2/2013:
// While testing out the MUX/Gain amp we found that the Vref pin was attached to the supply.
// The documentation was fuzzy on how the Vref should be hooked up.
// Ultimately it was discovered that it should be attached to ground.  So, the original 6
// prototype C8000 boards were modified with Vref attached to ground.
// ADC and Mux channels were tested and appeared stable with 1-2 bit resolution.
// Speaker was fixed by setting AudioFrequency = 0 in SetAudioParameters in GPTimer4.c.

// 3/27/2013:
// SUCCESS:
// RTOS works, keys work, display works, IO board and AIF comm work, basic app works.
// BSP library can be debugged.
// Used the Pack() function on the display driver buffer routines to make the memory
// addresses line up correctly in the DDriver union (DDrvr.c).
// Speaker needs work.
// ADC and gain amp w/ mux needs work.

/* CMSIS:  Several lines were changed in system_stm32f2xx.c.

// PLL_VCO = (HSE_VALUE or HSI_VALUE / PLL_M) * PLL_N
#define PLL_M      25		// 25MHz clock is the input so divide by M(25MHz) to get 1Mhz clock.
#define PLL_N      144		// Mulitply by 144 to get 144Mhz clock.

// SYSCLK = PLL_VCO / PLL_P
#define PLL_P      2			// Divide 144/2 to get 72 Mhz operating frequency.

// USB OTG FS, SDIO and RNG Clock =  PLL_VCO / PLLQ
#define PLL_Q      3			// Divide 144/3 to get 48 Mhz USB frequency.

uint32_t SystemCoreClock = 72000000; // Changed from 120M.

*/

/* CMSIS:  The starup_stm32f2xx.s file needed updated for the RTOS.

OLD:
		EXTERN  __iar_program_start
      EXTERN  SystemInit
      PUBLIC  __vector_table

NEW:
      EXTERN  __iar_program_start
      EXTERN  SystemInit
      EXTERN vPortSVCHandler
      EXTERN xPortPendSVHandler
      EXTERN xPortSysTickHandler
      PUBLIC  __vector_table

OLD:
		__initial_spTop EQU    0x20000400                 ; stack used for SystemInit & SystemInit_ExtMemCtl
		DCD     __initial_spTop           ; Use internal RAM for stack for calling SystemInit

NEW:
		DCD     sfe(CSTACK)

OLD:
		DCD     SVC_Handler               ; SVCall Handler
      DCD     DebugMon_Handler          ; Debug Monitor Handler
      DCD     0                         ; Reserved
      DCD     PendSV_Handler            ; PendSV Handler
      DCD     SysTick_Handler           ; SysTick Handler

NEW:
      DCD     vPortSVCHandler           ; SVCall Handler
      DCD     DebugMon_Handler          ; Debug Monitor Handler
      DCD     0                         ; Reserved
      DCD     xPortPendSVHandler        ; PendSV Handler
      DCD     xPortSysTickHandler       ; SysTick Handler

*/


// The following lines were commented out in Task_MainLoop.c because one of these functions
// was taking over the SPI2 port as an alternate function:
/*
	// >>> REALLY NEED TO EXAMINE ALL OF THIS -- HANDLE ERRORS, RETRY, ETC.

	// this is where the HCC FAT, USB and SDIO drivers are initialised
	// After these initializations the usb and sdio volumes (disk drives)
	// are initialised (below)
	sos_init();

	Result = hcc_mem_init();
	Result = usbh_init();									// init USB host
	Result = usbh_hc_init(0, usbh_stm32uh_hc, 0);	// init USB host control
	Result = usbh_mst_init();								// init USB mass storage
	Result = scsi_init();
	Result = scsi_start();
	scsi_register_cb(scsi_state_cb);
	Result = usbh_mst_start();		// start USB mass storage
	Result = usbh_start();			// start USB host
	Result = usbh_hc_start(0);		// start USB host controller
*/



// 3/20/2013:
// Moved in new eeFileIo.c and h from Tiger project.
// Changing time keeper code.
// Tiger tk_TimeKeeper.H is the same as LOV tk_TimeKeeper.H with
// the exception of 4 function prototypes:
// void tk_prog_tod_date_value( void );
// void tk_prog_tod_24hr_time_value( void );
// void tk_prog_tod_am_pm_time_value( void );
// void tk_prog_sys_auto_dst_adj( void );

// 3/18-19/2013:
// Making changes to analog.c, h files.
// >>> Need to read internal cpu temperature.
// >>> Need code to look at 3 version port bits to determine board version.
// >>> Board version is currently hard coded as "H" in analog.c.
// Changed Analog.H to Analog.h for atollic compiler.
// Committing project for version control.
// Will see how Jim's project responds in Atollic.

// 3/14/2013:
// Working on changing analog files with include guards and moving variables (#define extern).
// The amplifier circuit for the A/D channels is now inside of a MUX chip.
// The pins of the amplifier are no longer exposed.
// Therefore it is no longer necessary to compare the amplified and unamplified channels.
// Because of this the following variables and constants can be removed:
// RTD_LEFT_DIVIDER_CHANNEL, RTD_LEFT_DIVIDER_AD_COMMAND,
// RTD_RIGHT_DIVIDER_CHANNEL,RTD_RIGHT_DIVIDER_AD_COMMAND,
// TMP_CIRCUIT_FAULT_CNT_MAX, TMP_CIRCUIT_FAULT_ASSERT_NO, TMP_CIRCUIT_FAULT_ASSERT_YES
// ad_left_divider_a_to_d_bits, ad_right_divider_a_to_d_bits
// ad_left_tmp_circuit_fault_cnt, ad_right_tmp_circuit_fault_cnt
// left_vat.oil_tmp_circuit_fault_yn, right_vat.oil_tmp_circuit_fault_yn
// E54_CIRCUIT_ERROR, E54C_TMP_CIRCUIT
// Removed two steps from scan_next_analog_inp_300hz that read in the left and right divider channels.

// >>> Removed cpu step from scan_next_analog_inp_300hz.  So, cpu_tmp.a_to_d_bits_4f is no longer
// being updated.  Will need to set up ARM (internal to part) CPU temperature reading.

// >>> Removed the left and right DSC A/D readings.  Will now be read into ARM port pins as dig. inputs.
// Will need to use the following equations:
// ad_left_dsc_a_to_d_bits = (ad_left_dsc_a_to_d_bits + new reading) / 2; @ 16.667 Hz
// ad_right_dsc_a_to_d_bits = (ad_right_dsc_a_to_d_bits + new reading) / 2; @ 16.667 Hz

// >>> CPU Version on ARM is handled by 3 inputs into 3 GPIO bits.
// So, the following constants can be removed:
// CPU_VER_A_MIN_BITS, CPU_VER_A, CPU_VER_B_OR_LATER.


// 3/13/2013:
// Removed #define extern from ee_Eeprom.c and cleaned up variable declarations in c and h files.
// Removed #define extern from help.c and cleaned up variable declarations in c and h files.
// >>> Can help.c and .h and associated varialbles be removed???
// >>> This looks like an unimplimented function with globals.
// Removed #define extern from sv_splitvatuserio.c and cleaned up variable declarations in c and h files.
// Removed #define extern from McDInfoMode.c and cleaned up variable declarations in c and h files.

// 3/12/2013:
// Removed #define extern from DataEntr.c and cleaned up variable declarations in c and h files.
// Removed #define extern from DigInp.c and cleaned up variable declarations in c and h files.
// Removed #define extern from Display.c and cleaned up variable declarations in c and h files.
// Removed #define extern from Errors.c and cleaned up variable declarations in c and h files.
// Removed #define extern from ProgMenu.c and cleaned up variable declarations in c and h files.
// Removed #define extern from PuIntro.c and cleaned up variable declarations in c and h files.

// 3/11/2013:  Working on update to project schedule.
// Removed #define extern from aif_FilterCtrlBd.c and cleaned up variable declarations in c and h files.
// Removed #define extern from CookMode.c and cleaned up variable declarations in c and h files.

// 3/8/2013:


// 3/6/2013:
// Ask Harold about MAX_IO_BUFS, should it be 2 or 5???

// 3/1/2013:  The outputs driver is on the board for the C8000 and CFA C8000.
// So, these projects will take different software for driving the ouputs then
// the LOV and EE code.  The ouputs driver is on the I/O board for the LOV and EE.
// SPI2 - Used Harold's SPI2PutString to send a stream of bytes to the display
// drivers and bank driver.
// Cleaned up SPI1&2 init routines for the LOV.
// The on control board outputs driver pin needs to be removed from the LOV
// SPI1 init. routine.  Left it in there for the other projects as a reference.

// 2/27 Submitted project update.  Started on inputs reading from I/O board.
// 2/25-26 Finished output communications to I/O board.
// 2/14-15 I/O board communication work.

// 2/1/2013:  Plan to read in switches.
// Removed force_system_reset.
// Removed outp_test_step from TechMfg.c.
// Removed ExtCom.c from project.
// Removed intrpts.c from project.

// 1/31/2013:  Added watchdog.  Removed some memory card code.
// Changed EOF to cEOF in MyDefs.h.  This definition was already being used by stdio.h.

// 1/25/2013:  Replaced TOC4_300hz_alive with TIM3_300hz_alive.
// Replaced TOC4_isr_counter with TIM3_isr_counter.
// Removed TOC4_TICKS from 300hz interrupt.  ARR of counter automatically resets interrupt period.
// Renamed TOC4_300hz_interrupt to TIM3_IRQHandler (named to ARM spec.).

// Set the following values in TIM3_Enable900HzTimerInterrupts:
// TIM3->CNT = 29;
// TIM3->ARR = 29;

// 1/24/2012:  Removed do_ddrvr1_and_sh_reg_SPI_xfer and do_ddrvr2_SPI_xfer and
// replaced with SPI2_SendData.
// shift_regs_abnormal_cnt's status was set in do_ddrvr1_and_sh_reg_SPI_xfer.
// 																																		>>> ??? will need to update shift_regs_abnormal_cnt with remaining dig. inputs shift regs. ???

// 1/22/2013:  Removed void upd_ddrvr_bufs( uint8_t interrupt_ctrl_allowed ) from DDrvr.c.
// Replaced with UpdateDisplayDriverBuffers.

// 1/8/2013:  Use 73658G SRL 2.19 (3/20/12) for comparison of changes such as front dispose and
// Idle mode.  Greg added AIF tolerance setpoint as well.

// 12/18-19:
// Working on display driver.
// Got schematic from Harold.
// Mapping out hardware pins to segments/leds.
// Leds have their own driver with no banking.
// There are 8 banks for the alpha-numeric displays.

// 12/17/12:
// Paused work on EEProm.
// Waiting on info. from Tim on how the FileIO routines work.
// In particular how does the write to the micro SD card do a verify.
// Currently the EEProm routines do a write/verify operation.
// If the micro SD card write does the verify then the verify code in
// the EEProm area can be removed.

// Removed: do_ee_1_byte_SPI_xfer, do_ee_2_byte_SPI_xfer, do_ee_write_seq_SPI_xfer, do_ee_read_seq_SPI_xfer.
// Replaced where appropriate with eeReadFile_EepromDat, eeWriteFile_EepromDat.

// 12/12/2012:
// Started modifying EEProm (now micro SD read/write functions).
// Got eeFileIo.c&.h from Tim's tiger project.
// The h file handles the remapping of the "eeprom" record onto the SD card memory.
// Replaced ee_do_quick_eeprom_rd (2x) with eeReadFile_ActivityDat in ActivityLog.c.
// Replaced ee_do_quick_eeprom_wr (2x) with eeWriteFile_ActivityDat in ActivityLog.c.

// 11/26/2012-11/27/2012:
// Modified EEProm.c,.h with new data types.
// Removed HC11Io.h, PsdIo.h and IoAssign.h files.
// Removed HC11Io.h, PsdIo.h include from Analog.c, DDrvr.c, DigInp.c, dl_DataLogIo.c, ee_Eeprom.c,
// ExtCom.c, Intrpts.c, KeyInp.c, main.c, mb_ModBusIo.c, mc_MemoryCard.c, mu_ModBusUart.c, om_OilMgmt.c,
// OutpCtrl.c, rs_Rs232Io.c, SpkrCtrl.c.
// Removed PsdIo.h include from Filter.c and tk_TimeKeeper.c.
// Removed IoAssign.h include from Analog.c, DDrvr.c, dl_DataLogIo.c, ee_Eeprom.c, Errors.c,
// ExtCom.c, Filter.c, HeatCtrl.c, HPInfoMode.c, Intrpts.c, main.c, mb_ModBusIo.c, mc_MemoryCard.c,
// mu_ModBusUart.c, om_OilMgmt.c, OutpCtrl.c, rs_Rs232Io.c, SpkrCtrl.c, sv_splitvatuserio.c, TechMfg.c, tk_TimeKeeper.c.

// 11/12/2012-11/23/2012:
// Modified application speaker routines and bsp speaker frequency and volume routines.

// Low limit in frequency gen routine was changed from 20 to 31 Hz.
// Values less than 31 produced overflow in the freq. to period calculation.
// Timer 4 was used for pwm generation.  Timer 4 is clocked at 2 MHz.

// PWM mode 1:
// Setting the CCR1 register to 0 without killing the timer produces a low output on the PWM pin.
// Setting the CCR1 register to period+1 without killing the timer produces a high output on the PWM pin.
// Could change the period register (ARR) to a smaller value once the pwm wave is done to facilitate
// quicker response on new frequency when pwm is off.  In this case CCR1 would be 0.
// Or do some sort of shutdown / restart of the timer.
// Still have an interrupt associated with the PWM period.  Is this needed???  No - removed.

// 10/16/2012:
// rp_ReportIo.c/h, rs_rs232Io.c/h, SetupProg.c/h, SpkrCtrl.c/h, SpProg.c/h, StatMode.c/h, stats.c/h, sv_SplitVatUserIo.c/h, SysParms.c/h,
// TechMfg.c/h, text.c, tk_TimeKeeper.c/h.
// ---------------------
// Replaced byte, word, int, and long with appropriate type.
// Verified mem routines had correct size variable.
// ---------------------

// 10/12/2012:
// Filter.c/h, FryrMode.c/h, hcprog.c/h, HeatCtrl.c/h, help.c/h, HPInfomode.c/h, Intrpts.c/h, KeyInp.c/h.
// Main.c, mb_ModBusIo.c/h, mc_MemoryCard.c/h, McDInfoMode.c/h, misc.c/h, msgs.c/h, mu_ModBusUart.c/h, MyDefs.h, om_OilMgmt.c/h.
// Outpctrl.c/h, ProdProg.c/h, products.c/h, prog.c/h, ProgMenu.c/h, PuIntro.c/h, Put.c/h, pw_Passwords.c/h, PwrOnOff.c/h.
// ---------------------
// Replaced byte, word, int, and long with appropriate type.
// Verified mem routines had correct size variable.
// ---------------------

// 10/11/2012:
// CookMode.c/h, DataEntr.c/h, DcProg.c/h, DDrvr.c/h, misc.c.
// Def73658.c, DefCommon.c, DefXxxxx.h, DigInp.c/h, display.c/h, dl_DataLogIo.c/h, Errors.c/h, ExtCom.c/h.
// ---------------------
// Replaced byte, word, int, and long with appropriate type.
// Used sizeof in "mem" functions where found.
// Replaced assembler checksum routine in Misc.c with new "C" checksum from Tiger project.
// ---------------------

// Replaced temp_int with TempInt16.
// Replaced temp_long with TempInt32.

// Did a global replace on all project files for #pragma with // #pragma and
// for zpage with blank.


// 10/10/2012:
// Removed 68HC11 pseudo assembly file:  Assy.h.
// Will need to write/get checksum function for misc.c written in C.

// 10/9/2012:
// aif_FilterCtrlBd.c, Line 500:
// Changed the following equation:
//          aif_info.pressure_psi_2d =
//               (long)(100*SENSOR_FS_PSI)          //  NOTE: min-scale = 0 PSI
//                         * (signed)((signed)aif_info.pressure_a_to_d_bits - (signed)SENSOR_MS_BITS)
//                                         / (SENSOR_FS_BITS - SENSOR_MS_BITS);
//
// Previous method was typecasting the defs for SENSOR_FS_BITS and SENSOR_MS_BITS as word (unsigned int).
// They are now typecast as int16_t.
//
// To:
//				aif_info.pressure_psi_2d = (int32_t)(100*SENSOR_FS_PSI)
//													* ((int16_t)aif_info.pressure_a_to_d_bits - SENSOR_MS_BITS)
//													/ (SENSOR_FS_BITS - SENSOR_MS_BITS);
//
//	aif_info.pressure_a_to_d_bits is of type uint16_t.  Type cast here so that
//	the rest of the equation is not demoted to unsigned values.
//
// analog.c/h,
// ---------------------
// Replaced byte, word, int, and long with appropriate type.
// Used sizeof in "mem" functions where found.
// Removed zpage, commented out pragmas.
// ---------------------

// 10/8/2012:
// New Arm types: old/new.
// byte = uint8_t
// word = uint16_t
// int = int16_t
// long = int32_t

// ActivityLog.c/h, ActivityLogIO.c/h, aif_FilterCtrlBd.c
// ---------------------
// Replaced byte, word, int, and long with appropriate type.
// Used sizeof in "mem" functions where found.
// Removed zpage, commented out pragmas.
// ---------------------

// 10/5/2012:  Start of LOV ARM conversion with main loop task.
// This version will be using very little of the RTOS capabilities.
// The idea is to get a control running to replace existing controls
// which are running on parts which will soon be obsolete.

// msgs.c
// ---------------------
// Possible improvements:
// 1. Assign a scroll token into messages.  Then code can automatically
// 	insert preceeding and trailing spaces between messages.  This will
//		also eliminate all the extra spaces in current messages.
// 2. Create automatic pausing with override (works the same as before) for
//    blocked messages (i.e. "SEE" pause "SPOT" pause "RUN").  Would need
//    a block message token.
//
// END_MSG token is not needed on messages that repeat.  So, END_MSG was
// removed from repeating messages.
// The blink_ref structure variable was never used for any desicion making.
// It was set and cleared but did nothing.  So it has been removed.
// The original design was to use this variable for blinking a word in a
// scrolling message.
// Removed the function select_msg_mgr which was never used.
// Reformatted all messages and code to new standard.
// Data type fixes:  byte is now uint8_t.
// ---------------------





