// **************************************************************************************
//
//                               A c t i v i t y L o g . H
//
// **************************************************************************************

//  This "define" can be used for conditional compilation
// #define FILE_Activitylog_H

#ifndef ACTIVITYLOG_H
#define ACTIVITYLOG_H

//  =====================  A c t i v i t y   L o g   ( A - L O G )  =====================
//  The A-LOG (Activity Log) is similar to the E-LOG (Error Log) except that all kinds
//  of normal activity is logged -- not just errors.  For example, we log each power up 
//  and power down, the start and stop of each cook cycle, activation of program modes,
//  etc.
//
//  The Activity Log data is stored in the serial eeprom chip.  Data to be written into
//  the Activity Log is sent first to a RAM-based "write cache".  Data to be retrieved
//  from the Activity Log (i.e. for display or for printing, etc.) is requested via a
//  "read cache".  Transfers between the cache's and the EEPROM are handled automatically
//  by a "mgr" routine called from the main loop.
//
//  Note that this data is recorded in simple "circular file" format, continually
//  overwriting the oldest data in the log each time a new item is recorded.
//
//  log_codes 1 through 99 are Error Codes, matching the normal Error Code definitions.  
//  log_codes 100 through 199 are "event" codes, recording the specific activities listed
//  below.  log_codes 200 and above are "prompts" -- like the "is pot filled?" prompt.
//  The subcode1 and subcode2 values record additional info related to the specific 
//  activity being logged.  A dedicated temperature field records the oil temperature
//  when the event was logged.



#pragma pack(1)				//  +++ Pack these structures -- don't let compiler pad w/blanks to align 16-bits

// A c t i v i t y   L o g   I n f o   R e c o r d s
// In contrast to older versions of Activity Log, the new Activity Log records are no longer minimal
// sized records with compressed data.  We read and write these big, complete records to the file.
// No need to extract compressed data from file records and convert to easy-to-use data for the program.
typedef struct
{
	uint16_t ee_rec_num;   // Which record number (0..nnnnn) from the activity log circular file?

	uint8_t  l_r_vat;      // 'L' = Left Vat, 'R' = Right Vat, 'X' = not vat specific

	uint16_t cdate;        // Normal compressed date -- 2008 to 2030
	uint16_t ctime;        // Seconds since midnight, divided by 2 (to nearest 2 seconds)

	year_month_date_t  date;  // date.year, .month, .date   (year is 0..99)
	hour_min_sec_t     time;  // HMS Time of day: to the nearest second

	int16_t  code;         // Error code or Activity code: 6 = E-6, 31 = E-31, 100 = Pwr Up, etc.

	int16_t  subcode1;     // Additional info, specific to the code value above
	int16_t  subcode2;     // Subcodes 1 and 2 may include Time Rem, temp values, Err subcode, etc.

	uint8_t	prog_mode;		// What programming mode are we currently in?
	uint8_t 	filter_user_vat_id;	// Vat ID: 1..10.   1 = 1L, 2 = 1R, 3 = 2L, 4 = 2R, etc.
	uint8_t	mov_comm_failed;		//	mvcCommFailed: TRUE = if long time w/ no valid packet rcvd.

	int16_t 	left_vat_oil_tmp_f;
	uint8_t	left_vat_oil_mgmt_mode;
	uint8_t 	left_vat_sys_err_code;
	char	  	left_vat_sys_err_letter;
	uint8_t 	left_vat_io_status;		// Inputs and Outputs.  See vio_XXX definitions below

	int16_t 	right_vat_oil_tmp_f;
	uint8_t	right_vat_oil_mgmt_mode;
	uint8_t 	right_vat_sys_err_code;
	char	  	right_vat_sys_err_letter;
	uint8_t 	right_vat_io_status;		// Inputs and Outputs.  See vio_XXX definitions below

	uint8_t 	left_tmr_1;			//  Cook timers: 0 if not cooking, else log button #1..10
	uint8_t 	left_tmr_2;			//  Routine that writes to MMC will write blank for tmr = 0.
	uint8_t 	right_tmr_1;
	uint8_t 	right_tmr_2;

	int16_t cpu_tmp_f;			// Cpu temperature.

	// SPARE BYTES for future use.  Will initialize to 0's.
	uint8_t	spare[10];						// Can add items in the future using these spare bytes.
} alog_info_type;

#pragma pack()


// cdate value > 100 years is obviously a junk data value.  We work with a two-digit year 0..99.
#define ALOG_INFO_INVALID_CDATE ((uint16_t)(100 * 365.25))

// Ctime is number of seconds since midnight, divide by 2 to fit into uint16_t.
// If value is larger than or equal to 43200, it didn't come from a real time-of-day-seconds / 2.
#define ALOG_INFO_INVALID_CTIME ((uint16_t)((24 * 60 * 60)/2))



// +++++++++++++++++++++++  A c t i v i t y L o g _ N V R a m   D a t a S e g   +++++++++++++++++++++++
//  We allocate memory for the Activity Log in its own segment so we can locate it at an
//  absolute  memory address, so it survives intact when software is updated and new RAM
//  variables are added.

//  A c t i v i t y   L o g   R e c o r d s 
//  The activity log is stored as an array in EEPROM.  Each record is identified by a
//  record number (rec_num) from 0 to N-1.  Records may be *written* only at the end of
//  the log array, overwriting the older records occupying those same positions.  Records
//  may be *read* from any part of the array (random access, via rec_num).

#define ALOG_NUM_EE_RECS 10000     //  <== NOTE!  VERY IMPORTANT!
                                   //  To ease roll-over testing for both the cache
                                   //  and the actual eeprom Activity Log, the size
                                   //  of the eeprom log MUST be an even multiple
                                   //  of the size of the cache.  (i.e. 1000 = 8 x 125)
#define ALOG_MAX_EE_REC (ALOG_NUM_EE_RECS-1)


//  a l o g _ e n d _ r e c _ n u m
//  This identifies the record num (array index) of the last item entered into the
//  Activity Log -- i.e. actually written into the EEPROM array.  This rec_num is NOT
//  incremented as items are added to the wr_cache -- only when actually saved to EE.
extern uint16_t alog_end_rec_num;	// __attribute__((section("aLogBattBup_noinit")));        //  Record num of most recently logged event

//  We also maintain a "bit complement" copy of the alog end rec num.  At pwr up, if the
//  alog_end_rec_num != ~alog_end_rec_num_complement, we can see that the end rec num 
//  value has faded or has been corrupted, so the "end rec index recovery" process is
//  performed (read ee.end_rec_num from eeprom, add "N" to it, save into ram.end_rec_num)
//extern uint16_t alog_end_rec_num_complement;  // bit complement of end rec, for validation

//  NOTE: end_rec_num_complement must immediately follow end_rec_num.  Both are 
//  periodically written to eeprom, using a pointer to end_rec_num, and size of both.


//  R e p o r t i n g   t o   U S B :   alogUnloggedEventsCount, alogUnreportedEventsCount
//  We send activity log info to the USB flash drive in two different ways: in a "log" file or in a
//  manually generated "report" file.  Each time we add a new event to the Activity Log, the activity log
//  routine increment these counts.  Each time such an event is retrieved from the Activity Log and written
//  to a "log" file or a "report" file, the data log routine decrements the appropriate count.
//
//  These count values should never exceed the number of slots in the Activity Log itself.
//  A count value of "N" (> 0) implicitly means that the most recently entered event, plus
//  the N-1 events logged directly before it, have not yet been reported to the USB drive.

extern uint16_t  alogTotalEventsCount;	 // __attribute__((section("aLogBattBup_noinit")));

extern uint16_t  alogUnloggedEventsCount;	// __attribute__((section("aLogBattBup_noinit")));

extern uint16_t  alogUnreportedEventsCount;	// __attribute__((section("aLogBattBup_noinit")));

// Times how long it has been since anything was logged.  Periodic logging if nothing going on.
extern uint16_t  alog_since_anything_logged_16hz; 	// 16hz upcount, time since tmps logged

//  A c t i v i t y   L o g   I / O   M o n i t o r i n g
//  These variables are used to track and report changes in the inputs and outputs
//  We will keep these updated each time the Activity Log Mgr is called.  When a change
//  if value is detected, we *might* log it into the activity log.  It will be up to
//  the display routine to analyze the current and previous status values and then
//  create a message that describes what changed.


// Each vat has the following inputs and outputs.  Log event when a change occurs.
// Note that these bits represent positive "signal present" indications, so the logic 1/0 status
// of these bits might be the opposite of how the inputs are handled internally in the program.
#define vio_HIGH_LIMIT_GOOD   			0x80	// 1 = High Limit good, 0 = High Limit tripped
#define vio_DRAIN_VALVE_CLOSED  			0x40	// 1 = drain valve closed, 0 = drain valve open
#define vio_FAN_OR_ELEMENT_SW_CLOSED 	0x20	// 1 = fan airflow detect (gas) or elements down (elec), 0 = not
#define vio_GAS_IGN_MV_INP    			0x10	// 1 = MV detected from Ign Mod, 0 = not

#define vio_GAS_FAN_OUTP_ON   			0x08	// 1 = Gas fryer: induction fan output is on, 0 = not on


/*  NOT USED FOR MOV?
//extern uint8_t  alog_bulk_io_status;         //  "bulk" oil -- i.e. RTI system
//extern uint8_t  alog_prev_bulk_io_status;

#define bio_BULK_SYS_DETECT         0x80     //  1 = RTI/Bulk system detected, 0 = not
#define bio_NEW_OIL_PUMP_ON         0x40     //  1 = bulk new oil pump is on, 0 = not
#define bio_DISCARD_SWITCH_PRESSED  0x20     //  1 = discard rocker switch is pressed, 0 = not
#define bio_JIB_FILL_SWITCH_PRESSED 0x10     //  1 = JIB fill rocker switch is pressed, 0 = not
#define bio_DISCARD_VALVE_OPEN      0x08     //  1 = Discard valve open, 0 = not
#define bio_JIB_FILL_VALVE_OPEN     0x04     //  1 = JIB Fill valve open, 0 = not
#define bio_DISCARD_TANK_FULL       0x02     //  1 = discard tank is full, 0 = not
*/


//  W r i t e   C a c h e   (for activity log records...)
//  We need to be able to log multiple records right at power up, before interrupts and
//  the eeprom are even accessible, so we need a RAM cache to hold activity log events
//  until they can be written to the eeprom.
//
//  Activity Log records are *always* written first into this RAM cache (not just at 
//  pwr up), and then are copied from this cache to the eeprom when the eeprom is
//  available (eeprom could be in use by prod settings rd/wr, sys rd/wr, etc.).
//
//  Note: At pwr up, we could have all of these things -- and maybe more -- to log into
//  the activity log before we even get the Main Loop running:
//    PWR LOST, PWR RESUME, STATS FADED, PRODS FADED, A-LOG RECOVRY, SYS FADED, etc

#define  WR_CACHE_NUM_RECS  (8)    //  <== NOTE!  VERY IMPORTANT!
                                   //  To ease roll-over testing for both the cache
                                   //  and the actual eeprom Activity Log, the size
                                   //  of the eeprom log MUST be an EVEN MULTIPLE
                                   //  of the size of the cache.  (i.e. 1000 = 8 x 125)

typedef struct 
{
	//  How many records in this cache have not yet been written to eeprom?
	uint8_t					unsaved_rec_cnt;
	uint8_t					unsaved_rec_cnt_complement;    //  Validation at pwr up to test for fade

	//  Activity Log event number (0..1000)
	//  This index shows what eeprom slot each cache record belongs to
	int16_t					rec_num[WR_CACHE_NUM_RECS];   //  ie cache[3] = eeprom[803]

	//  RAM Cache of Activity Log records (exact format as saved to EEPROM).
	//  The record that will eventually be written to eeprom slot [i] will
	//  always be written here to cache slot [i mod 8] (i.e. cache[i & 0x07])
	alog_info_type			rec[WR_CACHE_NUM_RECS];
} alog_wr_cache_t;

extern alog_wr_cache_t alog_wr_cache;	// __attribute__((section("aLogBattBup_noinit")));





//  A c t i v i t y   C o d e s

//  CODES 0..99 are related to error conditions.  Codes 1 to 99 record when a new error code is activated.
//  A log code of '0' is recorded when we previously had an Error Code and then the error code is cleared.
//  (i.e. log_code == 0 means the previous error is now gone)
//  CODES 100 to 199 are used to log specific events.



//  C o o k   T m r   E v e n t s
//  Start/Stop cook cycles, etc.

#define  bTMR_SIDE  0x80      //  Cook Timer items identify Left or Right *Side* using b7 of subcode1
                              //  b7 = 0 ==> Left Vat,  b7 = 1 == Right Vat

#define  bTMR_INDEX 0x40      //  Cook Timer items identify Tmr1 or Tmr2 using b6 of subcode1.
                              //  b6 = 0 ==> Timer1,    b6 = 1 ==> Timer2

#define  bBTN_NUM   0x0F      //  Some items use low 4 bits of subcode1 to id product button index 0..9



//  E r r o r   C o d e   L o g g i n g
//  NOTE: ERROR CODES ARE LOGGED INTO "log[x].code".  
//        ERROR SUBCODES ARE NOW LOGGED INTO "log[x].subcode2".    <-- Note: subcode *2*
//        log[x].subcode1 is left empty, except for the LR bit in the msb
//
//  This is because the msb of the log[x].subcode1 is used to indicate Left or Right 
//  for log items that are left vat / right vat specific.  This would only leave a value 
//  of 0..127 available in the subcode1 variable.  This is fine for many errors, but some
//  errors store a temp-div-by-2 variable in the subcode, and need the full 0..255 range
//  to be available.



//  E v e n t   C o d e   L o g g i n g
//  CODES 100..199 are "event" codes -- record the occurrence of a certain event.

//  Pwr On or Off -- global for control
#define  log_HARD_PWR_ON           100       //  Subcode1 = unused         Subcode2 = *p_RCC_CSR_reg
#define  log_HARD_PWR_OFF          101       //  Subcode1 = left tmp/2     Subcode2 = right tmp/2

//  Soft Pwr Switch ON or OFF (L/R)
#define  log_SOFT_PWR_ON           102       //  Subcode1 = msb:L/R        Subcode2 = Reg Tmp**
#define  log_SOFT_PWR_OFF          103       //  Subcode1 = msb:L/R        Subcode2 = unused.
                                             //  **Regulating Tmp stored as "offset 150" -- ie store (RegTmp-150)

//  - - - - - - - - - - - - - -  C o o k   T i m e r   E v e n t s  - - - - - - - - - - - - - - 
//  N O T E : 
//  These log items are related to Cook Timers: starting and stopping timers, changing product
//  dedication, etc.  These items are NOT logged as specific to left VAT or right VAT!
//  The Left/Right bit is used to indicate Left SIDE or Right SIDE!  On a split vat fryer,
//  this bit WOULD correspond to left vat or right vat, but on a full vat fryer -- which uses
//  only right vat resources -- we will still have left side timers and right side timers.
//  (In particular, the bLR_SPECIFIC bit in the top bit of the date is kept at 0.)

#define  log_FIRST_CK_TMR_ITEM     104       //  <== KEEP UPDATED TO MATCH ITEMS BELOW
#define  log_LAST_CK_TMR_ITEM      111


//  Start/Stop Cook Cycles:
//  b7 indicates Left SIDE / Right SIDE.  b6 of Subcode 1 indicates "Tmr 1" or "Tmr 2".
//  Cook Time Remaining values are logged using the 2 bits of Subcode1 and all 8 bits of subcode2.
//  ((subcode1 & 0x30)<<xxx)+subcode2 = 10 bits = 1023 max = 17 minutes 3 seconds max remaining cook time. 

#define  log_START_CK              104       //  Subcode1 = [1:LR*][1:Tmr][2:unused][4:ProdNum] Subcode2 = unused

#define  log_STOP_CK_A             105       //  Subcode1 = [1:LR*][1:Tmr][2:Rem][4:ProdNum]  Subcode2* = Time Rem
#define  log_STOP_CK_B             106       //  Subcode1 = [1:LR*][1:Tmr][2:Rem][4:ProdNum]  Subcode2* = Time Rem
#define  log_STOP_CK_C             107       //  Subcode1 = [1:LR*][1:Tmr][2:Rem][4:ProdNum]  Subcode2* = Time Rem
#define  log_STOP_CK_D             108       //  Subcode1 = [1:LR*][1:Tmr][2:Rem][4:ProdNum]  Subcode2* = RtSecs beeping "done"
                                             //  *LR -- Left / Right *SIDE* -- not L/R VAT!

//  The "STOP" codes match the other stop code A, B, C, D values:
//  "A" = stopped in the first X real time seconds of the cook cycle
//  "B" = stopped after first X real time seconds, but with more than 30 secs remaining on cook timer.
//  "C" = stopped in the last 30 seconds of the cook cycle
//  "D" = stopped when beeping "DONE" (subcode = how long "DONE" before canceled).  

//  User changed products while cook cycle was in progress
#define  log_PROD_CHANGED_COOKING  109       //  Subcode1 = [1:LR*][1:Tmr][2:Rem][4:ProdNum]  Subcode2* = Time Rem


//  Quality Timer (L/R) -- Only log when quality timer reaches EOC (expiration).
#define  log_QTMR_EXPIRED          110       //  Subcode1 = [1:LR*][1:Tmr][2:xxx][4:ProdNum]


//  Product Dedicated Mode (L/R):  Logged when changing Dedicated Product.  ProdNum = 0x0F for Non-Dedicated.
#define  log_DEDICATED_PROD        111       //  Subcode1 = [1:LR*][1:xxx][2:xxx][4:ProdNum]  Subcode2 = Reg Tmp**
                                             //  *LR -- Left side / Right side (not vat specific)
                                             //  **Regulating Tmp stored as "offset 150" -- ie store (RegTmp-150)

//  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 


//  USB Flash Drive
#define  LOG_USB_DRIVE     		112   //  Change in status of the USB drive

   #define  usb_LOST_IT    		0     // *Subcode1 = 0 ==> Had a drive, then lost communications to it
   #define  usb_FOUND_IT   		1     // *Subcode1 = 1 ==> Did not have a drive, then discovered one
   #define  usb_UNMOUNT_REQ   	2     //  Subcode1 = 2 ==> User activated the "unmount" feature
   #define  usb_UNMOUNT_CANCELED 3     //  Subcode1 = 3 ==> User canceled the "unmount" feature

													// * ==> Subcode2 stores the HCC Status return code


//  uSD Memory Card -- on CPU board -- should *always* be present
#define  LOG_SD_MEMORY_CARD  		113   //  Change in status of the uSD memory card (internal memory)

   #define  sdmc_LOST_IT    		0     // *Subcode1 = 0 ==> Had a card, then lost communications to it
   #define  sdmc_FOUND_IT   		1     // *Subcode1 = 1 ==> Did not have card, then discovered one

													// * ==> Subcode2 stores the HCC Status return code


//  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 

//  - -  I n p u t s   &   O u t p u t s  - -

// MOV doesn't have an AIF board.
// #define  log_AIF_IO             115       //  Subcode1: new aif io status  Subcode2: prev aif io status
#ifdef COOK_INTERVALS_SUPPORTED
// Taking over this logging code for cook intervals if conditionally compiled into project.
#define  log_NEW_INTVL             115       // Subcode1 = Intvl Index    Subcode2 = Setpoint Tmp F
#endif

//  Vat IO events are always vat specific and should always be noted as left vat or right vat
#define  log_VAT_IO                116       //  Subcode1: new vat io status  Subcode2: prev vat io status


//  ??? Bulk Oil IO events can be global or can be vat specific.
//  ??? For example, if we are filtering, we will log filter pump on/off as vat specific.
//  ??? If the drain pan is removed or is re-installed, we will log as a global event.
#define  log_BULK_IO               117       //  Subcode1: new bulk io status  Subcode2: prev bulk io status



//  - -  A I F   B o a r d  - -

//  Log Rotary Valve "calibration data" each time we receive new values

#define  log_ROTARY_VALVE_STATUS   120       //  subcode1 = [....xxxx] - rotary valve status
                                             //  subcode2 = [........] -- unused


#define  log_ROTARY_VALVE_INFO1    121       //  INFO 1: Same format as rcvd from AIF bd: 
                                             //  subcode1 = [bbbbrrrr]   subcode2 = [rrrrrrrr]
                                             //     bbbb = number of posns, 
                                             //     rrrrrrrrrrrr = revolution time (150ths)
                                             
#define  log_ROTARY_VALVE_INFO2    122       //  INFO 2: Same format as rcvd from AIF bd:
                                             //  subcode1 = [xxxxxxxx]   subcode2 = [yyyyyyyy]
                                             //     xxxxxxxx = home sw dwell time (600ths) 
                                             //     yyyyyyyy = posn sw dwell time (600ths)
                                             

#define  log_ROTARY_VALVE_REQ      123       //  subcode1 = [....xxxx] - request sent to rotary valve
                                             //  subcode2 = [........] -- unused, but could be status or posn???


#define  log_ROTARY_VALVE_POSITION_STATUS   124       //  subcode1 = [ccccffff] - position switch/motor failure reason rcvd from AIF board
                                                      //    cccc = position switch count if low (ffff=3); zero otherwise
                                                      //    ffff = failure reason
                                                      //  subcode2 = [........] -- unused

#define  log_ROTARY_VALVE_ENCODER_STATUS    125       //  subcode1 = [eeeeeeee] - encoder status rcvd from AIF board
                                                      //  subcode2 = [........] -- unused

#define  log_ROTARY_VALVE_MOTOR_CURRENT     126       //  subcode1 = [.aaaaaaa] - rotary valve motor's running amps, as provided by H-bridge driver on AIF board.
                                                      //  subcode2 = [.aaaaaaa] - rotary valve motor's peak amps, as provided by H-bridge driver on AIF board.

//  - -  A I F   B o a r d  - -
// #define  log_AIF_COMM              140       //  Subcode1: 0=Comm Normal, 1=Comm Lost (for > 4 seconds)
                                             //  Subcode2: if Normal -- [4:MyPosn][4:MaxPosn]

#define  log_MOV_COM_BAD_PACKET   		141       //  Subcode1:
                                             //  Subcode2:

// #define  log_FILTER_USER           142       //  Subcode1: current filter user
                                             //  (Logged on changes?)


//  - -  F r y e r   M o d e  - -

//  Operating Mode (L/R) -- Melt, Cook, etc. (logged on transitions)
#define  log_FRYER_MODE            150       //  Subcode1 = [1:LR*][7:fm_fryer_mode]

#define  log_EXIT_MELT_MAN         151       //  Subcode1 = [1:LR*][7:unused]

//  Filtering Info (log changes in filter status)
//  #define  log_FILTER_STATUS         152       //  Subcode1 = [1:LR*][7:OFF/OK/SUGGESTED]

//  Program Mode Activations
#define  log_PROG_MODE             153       //  Subcode1 = "prog_mode_active" code.
#define  log_PROG_EXIT             154       //  Subcode1 = "prog_mode_active" code exited.
#define  log_PWD_REJECT            155       //  Subcode1 = attempted prog_mode_active code

//  Initialization
#define  log_USER_INIT             156       //  Subcode1 = prog_mode_active (i.e. tech mode, sp prog, mfg)
#define  log_AUTO_INIT             157       //  Subcode1 = RAM and MicroSD failure type, Subcode2 = which sys record failed.
// Subcode 1:
#define	RAM_FADED	1
#define	RAM_BAD_WHILE_RUNNING 2
// Subcode 2:
#define  SYS_RECORD_1	1
#define	SYS_RECORD_2	2
#define	SYS_RECORD_3	3

#define  log_STATS_RESET           158       //  Stats record totaly reset Subcode = 
#define  log_STATS_EE_BAD          159       //  Stats from EEPROM: RAM bad, EE bad, can't restore -- 
                                             //     we'll keep bad ee data and calc new sum
//  Usage Reset
#define  log_USAGE_RESET           160

#define  log_SYS_FADE              161       //  Sys record was faded out at power up

#define  log_PROD_FADES            162       //  Number of product records faded at pwr up
                                             //  SubCode 1 = Number of products faded

// MOV/LOV do not have autodetect of fryer type.  Fryer type is programmed as an option on the control.  cjv.
// Fryer Type AutoDetect -- Generally logged only when CHANGING from Gas to Elec, or Elec to Gas
// #define  log_FRYER_TYPE            163       //  Subcode1: sys.fryer_type  Subcode2: sys.split_vat_fryer

//  Stats record faded at pwr up 
#define  log_STATS_FADE            164

//  MMC Memory Card 
#define  log_MMC_MEMORY_CARD       165       //  Change in status of the MMC memory card... (Only if MMC enabled)
     #define  log_MMC_LOST_IT    0           //  Subcode1 = 0 ==> Had a card, then lost communications to it
     #define  log_MMC_FOUND_IT   1           //  Subcode1 = 1 ==> Did not have a card, then discovered one
              
//  Activity Log: "end rec" index bad at pwr up (RAM fade?), had to recover from EEPROM
#define  log_ALOG_INDEX_RECOVERY   166       //  


//  - -  U s e r   I n t e r f a c e  - -
//  Various prompts (L/R) (like "IS POT FILLED") -- user responds "YES" or "NO", or time-out and cancel, etc
//  Also logs other miscellaneous events
#define  log_MISC_EVENT           167       //  Subcode1 = [8:MiscCode]
     #define  log_IS_POT_FILLED         0
     #define  log_FILTER_NOW_YES_NO     1   //  Auto-actived after "X" cook cycles
     #define  log_CHECK_JIB             2   //  Did max add oil pulses without hitting levels -- *CHECK* *JIB*
     #define  log_FILTER_MENU           3   //  User activated *FILTER* *MENU*.
     #define  log_FILTER_MENU_EXIT      4   //  User exited from the Filter Menu
     #define  log_FILTER_IN_USE         5   //  User tried to activate menu, but filter already in use

     #define  log_DRAINED_BELOW_PROBE   6 
     #define  log_FILLED_ABOVE_PROBE    7
     #define  log_REACHED_LEVEL_PROBES  8
     #define  log_INVALID_DETECT_AT_PROBE 9  //  Detect at tmp probe too early ==> Invalid detect
     #define  log_IS_VAT_EMPTY_PROMPT  10    //  Did not detect "drained below probe" ==> "Vat Empty?"

     #define  log_RECOVERY_FAULT_REMINDER 11

     #define  log_ENTER_LOW_TMP        12    //  Dropped into Low Temp condition
     #define  log_EXIT_LOW_TMP         13    //  Out of (above) Low Temp condition

     #define  log_USER_PRESSED_PWR_BTN 14    //  User pressed the soft power button

     #define  log_PAD_CLOGGED_DETECT   15    //  Pumping routines determined filter is clogged.
                                             //  sub2 = 0 ==> during Wash step, 1 ==> during Fill step

     #define  log_CHANGE_PAD_PROMPT    16    //  Control prompted the user to change filter pad 
                                             //  sub2 = cause: 0 ==> clogged, 1..255 ==> X hours since changed

     #define  log_IS_THERE_OIL_IN_PAN  17    //  User wants to drain vat when we think oil already in pan

     #define  log_OIL_IN_PAN_STATUS    18    //  Change in AIF-reported "oil in pan" status
                                             //  sub2 = 0 ==> No oil in pan now, = 1 ==> there IS oil in pan now

     #define  log_FILTER_STOPPED       19    //  Filter operation interrupted and resumed
     #define  log_FILTER_RESUMED       20    //  (incl any oil mgmt function, like dispose, fill, etc.)
     #define  log_FILTER_QUIT          21    //  User chose "QUIT" to abandon the filter operation

     #define  log_ENTER_ESAVE_HEAT     22    //  Gas fryer -- starting energy save mode
     #define  log_EXIT_ESAVE_HEAT      23    //  Gas fryer -- leaving energy save mode

     #define  log_X_TO_EXIT_FILTER     24    //  User pressed the "X" button to exit out of filter

     #define  log_ASK_CONFIRM          25    //  AutoFilter: Confirm? YES NO
     #define  log_ASK_CONTINUE         26    //  User tries to cancel filter: CONTINUE? YES NO
     #define  log_ASK_QUIT             27    //  User tries to cancel filter: QUIT? YES NO

     #define  log_BEGIN_DRAIN          28    //  Start of the draining step
     #define  log_BEGIN_WASH           29    //  Start of the wash step 
     #define  log_BEGIN_RINSE          30    //  Start of the rinse step (in daily filter)
     #define  log_BEGIN_POLISH         31    //  Start of the polish step (in daily filter)
     #define  log_BEGIN_FILL           32    //  Start of the fill step (even if drain is open still)

     //  McD: slow pump-up ==> CHANGE PAD or SERVICE REQUIRED (block filters until handled)
     #define  log_MCD_CHANGE_PAD_PROMPT 33   //  Prompt every 15 minutes
     #define  log_MCD_SERVICE_REQD_PROMPT 34 //  Prompt every 15 minutes

     #define  log_PWR_BTN_IGNORED      35    //  User pressed pwr btn during cook alarm or EOC: we ignored it
     
     #define  log_RECOVERY_TEST_START   36   //  Start of the timed heat-up from 250 to 300 deg.
     #define  log_RECOVERY_TEST_END     37   //  End of the timed heat-up from 250 to 300 (hit 300)
     #define  log_RECOVERY_TEST_QUIT    38   //  Quit the test without reaching 300 deg.

     #define  log_OPENED_PURGE_VALVE    39   // User confirmed that he opened purge valve.
     #define  log_CLOSED_PURGE_VALVE    40   // User was prompted to close the purge valve.

	  #define  log_DAYLIGHT_SAVING_ADJ	 41	// Auto-adj for Daylight Saving Time. Subcode2: TRUE = now DST.


#define  log_USER_RESPONSE         168       //  Subcode1 = [1:LR*][7:MiscCode] (above, or 0xFF for none)
                                             //  Subcode2 = reply code (below)
     #define  log_NO     0         //  User responded "NO"
     #define  log_YES    1         //  User responded "YES"
     #define  log_OK     2         //  User responded to clear a prompt like "CHECK JIB"
     #define  log_TIMEOUT 3        //  No response -- time-out -- prompt canceled


// - - -  O i l   M g m t  S t a t e s  - - -
//  filter_state identifies what we are doing with oil mgmt functions, including "add oil"
//  pulses, activation of Filter Menu, Auto Filter, Manual Filter, etc.

//  We define a special logging code for "Add Oil" so that we can store delta
//  values for both level sense probes in subcode1 and subcode2.

#define  log_OIL_MGMT              169       //  Subcode1 = [8:FilterState]

#define  log_OIL_ADD_PULSE         170       //  Subcode1 = [8:signed left delta] [8:signed right delta]
                                             //  We store left, right level sensor delta values as
                                             //  signed 8-bit numbers, ranging from -128 to +127

#define  log_GET_MGR               171       //  Oil Mgmt/AutoFilter "GET MGR" substates
                                             //  Subcode1 = [8:FilterSubState]


//  T e m p e r a t u r e   L o g
//  We can log all three vat temperatures.  Oil Tmp is tmp-div-2, like normal.
//  Level Sensors use a special coding that give 1� resolution in "normal" working range.
#define  log_VAT_TMPS              172       //  subcode1 left lvl sensor tmp*, subcode 2 = right

//  NOTE: During filtering, our main area of interest for level probes is 230�F - 329�F.
//  The level sensor temperatures will be specially encoded (i.e. NOT just tmp-div-by-2)
//  so that we can get 1�F precision in the range 230-329�F, and 2�F precision in the
//  ranges 0�F to 229�F, and 330�F to 410�F.  410�F will be the highest temperature
//  we can store in the 8-bit subcode variable.  The oil temperature logged with these
//  events will still use the normal "oil-tmp-div-by-2" function, which can store a tmp
//  from 0 to 510�F, to the nearest 2�F.


#if 0
// rlh
//  P r e s s u r e   L o g
//  While filtering, we'll also log the current pressure sensor reading (every other second?)
//  as well as log a one-bit heat on/off value, plus reserve a bit for future use (logged as 0 now).
//  We'll log a 13-bit value for pressure, using the low 13 bits of the SIGNED pressure_2d value.
//  This will give us a value range of -4096 to +4095, which will basically let us log pressure
//  readings up to +/- 40 PSI (the transducer is a max of 30 PSI).  To unpack the 13-bit
//  pressure value, we simply need to sign-extend the value back to 16-bits.

#define  log_PRESSURE_RDG          174       //  Subcode1 = [1:PLmtSet][1:PLmtClr][1:Ht][5:pressure]  Subcode2 = [8:pressure]
                                             //  Pressure bits = 13 bits signed integer: 123 = 1.23 PSI
                                             //  To unpack, sign-extend the 13-bit value back to 16 bits.
                                             
#endif

//  2 4   V D C   S u p p l y   T r i p p e d
//  AIF board monitors its 24 DC supply (used for selector valve & drain valve motors)
//  and sends us a bit that shows whether supply PTC is tripped out or not.

#define  log_24_VDC_SUPPLY         174		//175       //  Subcode1 = 1 ==> Tripped; 0 ==> Good.


//  D i s p o s e   ( O i l   C h a n g e )   C o u n t e d
//  We see that users often don't use the official "Dispose" function when
//  changing oil, so we try to detect unofficial oil changes -- like "Drain to Pan"
//  that isn't followed up by a "Fill from Pan".  If user drains oil, doesn't pump
//  it back up, and magically is ready to cook again (with low oil tmp), we'll assume
//  he dumped old oil and refilled vat with new.  Regardless, we'll log each
//  "dispose" event we count, so we can monitor whether we're doing it correctly.

#define log_OIL_DISPOSED_CNT      	175	//176      //  Subcode1 & Subcode2 unused

#define log_MENU_EXIT_TO_BOOTLOADER 176	// 177		//  Subcodes not used.

// -----------------------------------------------------------------------------------------------------
//  F u n c t i o n   P r o t o t y p e s
// -----------------------------------------------------------------------------------------------------

void al_pu_init0_activity_log( void );     //  Called BEFORE timer interrupts enabled (ASAP)
void al_pu_init1_activity_log( void );     //  Called AFTER timer interrupts enabled

// -----------------------------------------------------------------------------------------------------
// alog_fetch_event_from_file()
//
// This routine initiates the read operation to fetch the indicated alog (activity log) event record
// from the file on the memory card, then busy-waits on the completion of the read operation.
//
// Activity Log records do not have any associated checksums, so whatever we read on
// the first successful read attempt is returned.  (No way to validate good data.)
// -----------------------------------------------------------------------------------------------------
void alog_fetch_event_from_file( alog_info_type *ee_rec_ptr, uint16_t rec_num );


// -----------------------------------------------------------------------------------------------------
//  a l _ a d d _ t o _ a c t i v i t y _ l o g
//
// This routine accepts the code, subcode1, and subcode2 values passed here, adds global data like
// current date, time, temperatures, etc., and writes the log record to the next slot in the activity
// log event "cache" array.  The cache events are automatically written to Activity.dat file as soon
// as possible.
//
// Caller must identify left_vat or right_vat, or must pass a 0 in place of the pointer if the event
// is not vat-specific.
// -----------------------------------------------------------------------------------------------------
void alog_add_to_activity_log( vat_data_type *left_right_vat,   // <-- or 0 if not vat specific
                               int16_t code, int16_t subcode1, int16_t subcode2 );


// -----------------------------------------------------------------------------------------------------
//  a l o g _ a d d _ t o _ a c t i v i t y _ l o g _ c o o k _ t m r _ e v e n t
//
// Cook timer events store Timer Index in the top half of subcode1, and button index in the
// bottom half of subcode1, and additional data -- like time remaining in cook cycle -- in subcode2.
// This functions handles some of the data details to make it easier on the cook application.
// -----------------------------------------------------------------------------------------------------
void alog_add_to_activity_log_cook_tmr_event( cook_group_type *left_right_side, int16_t code,
															uint8_t tmr_index, uint8_t btn_num, int16_t  extra_info );


// --------------------------------------------------------------------------------------
//  a l o g _ r e s e t _ a c t i v i t y _ l o g
//
//  This routine resets with Activity Log variables without actually resetting the entire
//  activity_log array to "empty" values.  In an uninitialized eeprom, the $FF bytes will
//  cause the records to be shown as "empty" records anyway, since $FFFF > 
//  TK_MAX_VALID_CDATE.  Routines that actually reset each record to empty values take
//  about 10 seconds or so to clear out 1000 Activity Log records.
// --------------------------------------------------------------------------------------
void al_reset_activity_log( void );


// --------------------------------------------------------------------------------------
//  a l o g _ c a l l _ a c t i v i t y _ l o g _ m a n a g e r
//
//  This routine monitors the values of many different status variables and automatically
//  logs status changes into the Activity Log.  It also monitors the read/write caches
//  and interfaces with the eeprom routines, as necessary.
// --------------------------------------------------------------------------------------
void alog_call_activity_log_manager( void );


#endif // ACTIVITYLOG_H

/* end of file */


