// ------------------------------------------------------------------------------------------------
//
//
//                         m b M o d b u s P a c k e t H a n d l e r . c
//
//  This module implements the high-level Modbus packet handling routines.  The low-level UART
//  routines take care of receiving a Modbus packet and notifying the high-level routines when a
//  packet has been received.  These routines validate and analyze the received packet, construct
//  a reply packet, if necessary, and finish by setting the modbus.state to "READY TO SEND" or to
//  "NO REPLY", as appropriate.
//
// ------------------------------------------------------------------------------------------------

#include <stdint.h>

#include "MyDefs.h"

#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"

#include "CookMode.h"
#include "DefXxxxx.h"
#include "FryrMode.h"
#include "GatewayDataCollector.h"	// TT code.
#include "misc.h"
#include "mvcMovCom.h"
#include "Products.h"
#include "ProdProg.h"
#include "Put.h"
#include "PwrOnOff.h"
#include "SpkrCtrl.h"
#include "Stats.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"


//  The _data_ptr points to the source or destination bytes in the packet.
//  The _data_size (number of bytes) is 2 for MODBUS register values, or is some
//  value 1..n for byte array values (i.e. text strings).
// uint8_t *_data_ptr;         //  Pointer into packet data bytes array


// Alarms
#define NO_ALARM 0

// Vat State
#define VS_OFF 0
#define VS_ON 1 
// #define VS_WARM_WAIT 2
// #define VS_COOKING 3
// #define VS_MELT 4
// #define VS_CLEAN 5
#define VS_FILTER 6
// #define VS_DRAIN 7
#define VS_BOIL_OUT 8
#define VS_IDLE	9
#define VS_NUL -1

//*************************************************************************************************
//
//						R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

// Function Prototypes:
void getRFryerMode( uint8_t * destPtr );
void getLFryerMode( uint8_t * destPtr );
uint8_t getRErrorCode( void );
uint8_t getLErrorCode( void );
void getROilTmp(uint8_t * destPtr);
void getLOilTmp(uint8_t * destPtr);
uint8_t getRFryingProductIndex(uint8_t index);
uint8_t getLFryingProductIndex(uint8_t index);
void getRCookingTmr(uint8_t * destPtr, uint8_t index );
void getLCookingTmr(uint8_t * destPtr, uint8_t index );
void getRVatCookCnt(uint8_t * destPtr);
void getLVatCookCnt(uint8_t * destPtr);
void getUsageRVatFltrCnt(uint8_t * destPtr);
void getUsageLVatFltrCnt(uint8_t * destPtr);
void getRVatDailyCookCnt(uint8_t * destPtr);
void getLVatDailyCookCnt(uint8_t * destPtr);
void getRVatDailyFltrCnt(uint8_t * destPtr);
void getLVatDailyFltrCnt(uint8_t * destPtr);
void getRVatRecoveryTime(uint8_t * destPtr);
void getLVatRecoveryTime(uint8_t * destPtr);
uint8_t getRVatOilLevelStatus(void);
uint8_t getLVatOilLevelStatus(void);
uint8_t getJIBOilLevelStatus(void);
void getLivePowerTime(uint8_t * destPtr);

uint8_t getLanguage( void );
uint8_t getDegCPreference( void );
uint8_t getSpeakerVolume( void );
void getProductButtonAssignments(uint8_t * destPtr);
uint8_t getRightSideTimerPair( void );
uint8_t getLeftSideTimerPair( void );
uint8_t getFryerType( void );
uint8_t getTmrUpdateThreshold( void );
uint8_t getFryerSerialNumberSize( void );	
void getFryerSerialNumberText(uint8_t * destPtr);
uint8_t getFryerSerialNumberSize( void );
void getFryerSerialNumberText(uint8_t * destPtr);
void getControlSoftwareVersion(uint8_t * destPtr);	
uint8_t getAIFFirmwareVersionSize( void );
void getAIFFirmwareVersion(uint8_t * destPtr);
void getAIFSoftwareVersion(uint8_t * destPtr);

// Range checking functions:
uint8_t valueOutOfRange	(uint8_t * valuePtr, uint8_t paramType);
uint8_t byteValueOutOfRange (uint8_t value, uint8_t paramType);
uint8_t tmpOutOfRange (uint8_t * valuePtr);
uint8_t loadCompRefTmpOutOfRange (uint8_t * vatTmpPtr, uint8_t * loadCompRefTmpPtr );

//  PUBLIC ROUTINES

uint8_t mbSendUnsolicitedPacket( uint8_t testPacketCode );


//*************************************************************************************************
//
//				   						P U B L I C   R O U T I N E S
//
//*************************************************************************************************

// ------------------------------------------------------------------------------------------------
// getRegisterData
// startPtr - Beginning address of packet (packet.data[0])
// Return - packet size without checksum.
// ------------------------------------------------------------------------------------------------

uint8_t getRegisterData( uint8_t * startPtr, uint16_t _reg_id, uint8_t _num_regs )
{
	uint8_t * dataPtr;
	uint16_t TempUInt16;
	uint8_t	prodIndex;
	uint8_t	needDOWCalc;	// Need Day Of Week Calculation.

	year_month_date_t temp_ymd;	
	hour_min_sec_t    temp_hms;
	
	//  These items are static for efficiency only...
	static uint8_t day_index;   //  Day of the week: 0 = Sunday, 6 = Saturday
	static uint16_t day_offset; //  Reg_id start for this day: 100, 200, 300, etc.
	static uint8_t item_id;     //  Reg_id 113 ==> day 0, offset 100, item_id 13	
	
	// Data is written sequentially in bytes starting at packet.data[3].
	dataPtr = startPtr+3;
	
	needDOWCalc = TRUE;	// First time through the day of the week will need to be calculated.

	//  Date efficiency
	//  If we are returning a year and a month/date value in the same packet 
	//  (two different registers), we'd like to do the "convert cdate to yy-mm-dd"
	//  calculation just once.  We'll init the temp_date.year to 0xFF here.  If we
	//  do the conversion to get the year value (for whatever date we need), when
	//  we need to fetch the month/date value we will see that the conversion is
	//  already ready for us.  (The cdate-to-ymd conversion is very compute intensive.)
	temp_ymd.year = 0xFF;

	//  Fetch the requested register values and copy into the packet
	//  Any "packet error" encountered terminates the loop.

	while ( _num_regs > 0 )
	{ 
		//  ----------  1 .. 4 :  DATE, TIME, etc.  ----------
		if ( (_reg_id >= 1) && (_reg_id <= 4) )
		{ 
			switch ( _reg_id )
			{
				//  Note: These registers are 1-based, like normal Modbus documentation.
				//  (i.e. reg_id in packet was 0-based, and we added 1 to it already)
				case 1:
					 *(dataPtr) = tod_date.year;
					 *(dataPtr+1) = tod_date.month;
					 break;

				case 2:
					 *(dataPtr) = tod_date.date;
					 *(dataPtr+1) = tod_time.hour;
					 break;

				case 3:
					 *(dataPtr) = tod_time.min;
					 *(dataPtr+1) = tod_time.sec;
					 break;               

				case 4:
					 //  "Start of new day" info
					 conv_ctime_to_hms( sys2.begin_new_day_ctime, &temp_hms );
					 *(dataPtr) = temp_hms.hour;
					 *(dataPtr+1) = temp_hms.min;
					 break;               

				default:
					 //  Undefined register -- we'll simply report 0's
					 *(dataPtr) = 0;
					 *(dataPtr+1) = 0;
			}
		}

		/* TT code */
		else if ( (_reg_id >= 10) && (_reg_id <= 60) )
		{
			switch ( _reg_id )
			{

			/* Data that periodically polling by ESP32: 10 - 20 */

			case 11: // 0x0A: Actual Oil Temp (Left Vat), 2 bytes
				*dataPtr = (rtd[0].user_value & 0xFF00) >> 8;
				*(dataPtr+1) = rtd[0].user_value & 0x00FF;
				break;

			case 12: // 0x0B: Actual Oil Temp (Right Vat), 2 bytes
				*dataPtr = (rtd[1].user_value & 0xFF00) >> 8;
				*(dataPtr+1) = rtd[1].user_value & 0x00FF;
				break;

			case 13: // 0x0C: Left timer1 cook remain time
				*dataPtr = (left_side.cook_tmr[0].cooking_tmr.secs & 0xFF00) >> 8;
				*(dataPtr+1) = left_side.cook_tmr[0].cooking_tmr.secs & 0x00FF;
				break;

			case 14: // 0x0D: Left timer2 cook remain time
				*dataPtr =  (left_side.cook_tmr[1].cooking_tmr.secs & 0xFF00) >> 8;
				*(dataPtr+1) = left_side.cook_tmr[1].cooking_tmr.secs & 0x00FF;
				break;

			case 15: // 0x0E: Right timer1 cook remain time
				*dataPtr = (right_side.cook_tmr[0].cooking_tmr.secs & 0xFF00) >> 8;
				*(dataPtr+1) =  right_side.cook_tmr[0].cooking_tmr.secs & 0x00FF;
				break;

			case 16: // 0x0F: Right timer2 cook remain time
				*dataPtr = (right_side.cook_tmr[1].cooking_tmr.secs & 0xFF00) >> 8;
				*(dataPtr+1) = right_side.cook_tmr[1].cooking_tmr.secs & 0x00FF;
				break;

			case 17:// 0x10: left and right VAT status
				*dataPtr = left_vat.fryer_on_off_mode;
				*(dataPtr+1) = right_vat.fryer_on_off_mode;
				break;

			// following is polling data, if any data varied, will need to report to backend.

			case 20: // 0x13:Cook Signal (Left Side), 2 bytes
				*dataPtr = (ck_signal.left_timer << 4) + (ck_signal.left_side_signal);
				*(dataPtr+1) = ck_signal.left_prod_num;
				break;

			case 21: // 0x14:Cook Signal (Right Side), 2 bytes
				*dataPtr = (ck_signal.right_timer << 4) + (ck_signal.right_side_signal);
				*(dataPtr+1) = ck_signal.right_prod_num;
				break;

			case 22: // 0x15: Recovery test status
				*dataPtr = recovery_test.right_complete_alarm;
				*(dataPtr+1) = recovery_test.left_complete_alarm;
				break;

			case 23: // 0x16: left recovery test result
				*dataPtr = (recovery_test.left_result & 0xFF00) >> 8;
				*(dataPtr+1) = recovery_test.left_result & 0x00FF;
				break;

			case 24: // 0x17: right recovery test result
				*dataPtr = (recovery_test.right_result & 0xFF00) >> 8;
				*(dataPtr+1) =  recovery_test.right_result & 0x00FF;
				gateway_data_clean();
				break;

			case 25: // 0x18: Fryer status cooking/idle mode
				*dataPtr = right_vat.fryer_mode;
				*(dataPtr+1) = left_vat.fryer_mode;
				break;

			case 26: // 0x19: System error status
				*dataPtr = right_vat.sys_err_code;
				*(dataPtr+1) = left_vat.sys_err_code;
				break;

			case 27: // 0x1A: System error details
				*dataPtr = right_vat.sys_err_letter;
				*(dataPtr+1) = left_vat.sys_err_letter;
				break;

			case 28: //0x1B: Quantity input
				if (qtt_input.flag == 1)
				{
				     qtt_input.flag = 0;
				     *dataPtr = qtt_input.value;
				     *(dataPtr+1) = (qtt_input.which_side << 4) +
							qtt_input.tmr_num;
				}
				else
				{
				     *dataPtr = 0xFF;
				     *(dataPtr+1) = 0xFF;
				}
				break;


			/* use magic number for test */
			/*case 11: // 0x0A: Actual Oil Temp (Left Vat), 2 bytes
				*dataPtr = 0xE1;
				*(dataPtr+1) = 0xE2;
				break;

			case 12: // 0x0B: Actual Oil Temp (Right Vat), 2 bytes
				*dataPtr = 0xE3;
				*(dataPtr+1) = 0xE4;
				break;

			case 17: // 0x10:Cook Signal (Left Side), 1 byte
				*dataPtr = 0x11;
				*(dataPtr+1) = 0x03;
				break;

			case 18: // 0x11:Cook Signal (Right Side), 1 byte
				*dataPtr = 0x20 ;
				*(dataPtr+1) = 0x04;
				break;

			case 19: // 0x12: Recovery test status
				*dataPtr =  0x00;
				*(dataPtr+1) = 0x00;
				break;

			case 20: // 0x13: left Recovery test result
				*dataPtr =  0xAB;
				*(dataPtr+1) = 0xCD;
				break;

			case 21: // 0x14: right Recovery test result
				*dataPtr =  0x12;
				*(dataPtr+1) = 0x34;
				break;

			case 22: // 0x15: Fryer status cooking/idle mode
				*dataPtr =  0x05;
				*(dataPtr+1) = 0x06;
				break;

			case 23: // 0x16: System error status
				*dataPtr =  0;
				*(dataPtr+1) = 0;
				break;

			case 24: // 0x17: System error details
				*dataPtr =  0;
				*(dataPtr+1) = 0;
				break;

			case 25: //0x18: Quantity input

				     *dataPtr = 0xEA;
				     *(dataPtr+1) = 0xEB;
				break;
				*/

			/* method_request or method_command from YUM backend */

			case 30:  // 0x1D: Fryer Serial Number, 9 bytes
				*dataPtr     = sys1.fryer_serial_num[0];
				*(dataPtr+1) = sys1.fryer_serial_num[1];
				break;
			case 31:
				*dataPtr     = sys1.fryer_serial_num[2];
				*(dataPtr+1) = sys1.fryer_serial_num[3];
				break;
			case 32:
				*dataPtr     = sys1.fryer_serial_num[4];
				*(dataPtr+1) = sys1.fryer_serial_num[5];
				break;
			case 33:
				*dataPtr     = sys1.fryer_serial_num[6];
				*(dataPtr+1) = sys1.fryer_serial_num[7];
				break;

			case 34:
				*dataPtr     = sys1.fryer_serial_num[8];
				*(dataPtr+1) = 0;
				break;

			case 35:  // 0x22: Fryer Model Number, 8 bytes
				*dataPtr = software_id_text8[0];
				*(dataPtr+1) = software_id_text8[1];
				break;

			case 36:
				*dataPtr = software_id_text8[2];
				*(dataPtr+1) = software_id_text8[3];
				break;

			case 37:
				*dataPtr = software_id_text8[4];
				*(dataPtr+1) = software_id_text8[5];
				break;

			case 38:
				*dataPtr = software_id_text8[6];
				*(dataPtr+1) = software_id_text8[7];
				break;

			case 39: // 0x26:Product Button Assignment, 10 bytes
				*dataPtr =  sys3.buttonToProductIdx[0];
				*(dataPtr+1) =  sys3.buttonToProductIdx[1];
				break;

			case 40:
				*dataPtr =  sys3.buttonToProductIdx[2];
				*(dataPtr+1) =  sys3.buttonToProductIdx[3];
				break;

			case 41:
				*dataPtr =  sys3.buttonToProductIdx[4];
				*(dataPtr+1) =  sys3.buttonToProductIdx[5];
				break;

			case 42:
				*dataPtr =  sys3.buttonToProductIdx[6];
				*(dataPtr+1) =  sys3.buttonToProductIdx[7];
				break;

			case 43:
				*dataPtr =  sys3.buttonToProductIdx[8];
				*(dataPtr+1) =  sys3.buttonToProductIdx[9];
				break;

			case 44: // 0x28: Oil filtration check, where [0] ---> Sunday, total 7 * 2 bytes
				*dataPtr =  stats3.day_left_vat_filtered_cnt[0];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[0];
				break;

			case 45:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[1];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[1];
				break;

			case 46:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[2];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[2];
				break;

			case 47:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[3];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[3];
				break;

			case 48:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[4];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[4];
				break;

			case 49:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[5];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[5];
				break;

			case 50:
				*dataPtr =  stats3.day_left_vat_filtered_cnt[6];
				*(dataPtr+1) =  stats3.day_right_vat_filtered_cnt[6];
				break;

			default:

				break;

			}

		}
		/* TT code */

		//  ----------  100..799: DAILY OPERATION INFO (100=Sun, 200=Mon, etc.) ----------
		else if ( (_reg_id >= 100) && (_reg_id <= 799) )  
		{
			//  Daily Stats -- 100-199 = Sunday, 200-299 = Monday, etc.

			//  If first time here ... 
			if (needDOWCalc)
			{	
				//  D a i l y   S t a t s   O p t i m i z a t i o n
				//  For efficiency, we'd like to calculate the "day of the week" index just once
				//  for the entire packet, rather than having to recalc for each individual
				//  register each time we pass through the loop.  Therefore we will NOT ALLOW
				//  the user to request a range of values so long that it encompasses two different
				//  days of the week.  For example, if user asks for last "Monday" item (#227) 
				//  and requests 75 registers, we really should return the last item for Monday,
				//  73 double-byte 0's (undefined regs), and then the first item for "Tuesday" 
				//  (#301).  But this would result in a packet with 146 wasted bytes.  So all 
				//  Daily Operations requests are only allowed to cover ONE particular day of
				//  the week.  Requests may start and stop on any register within that day's range.
				if ( _reg_id <= 199 )  
				{    
					day_index = 0;                               //  0 ==> Sunday
					day_offset = 100;                            //  (regs in the 100..199 range)
				}
				else if ( _reg_id <= 299 )  
				{    
					day_index = 1;                               //  1 ==> Monday
					day_offset = 200;                            //  (regs in the 200..299 range)
				}
				else if ( _reg_id <= 399 )  
				{    
					day_index = 2;                               //  2 ==> Tuesday
					day_offset = 300;                            //  (regs in the 300..399 range)
				}
				else if ( _reg_id <= 499 )  
				{    
					day_index = 3;                               //  3 ==> Wednesday
					day_offset = 400;                            //  (regs in the 400..499 range)
				}
				else if ( _reg_id <= 599 )  
				{    
					day_index = 4;                               //  4 ==> Thursday
					day_offset = 500;                            //  (regs in the 500..599 range)
				}
				else if ( _reg_id <= 699 )  
				{    
					day_index = 5;                               //  5 ==> Friday
					day_offset = 600;                            //  (regs in the 600..699 range)
				}
				else 
				{    
					day_index = 6;                               //  6 ==> Saturday
					day_offset = 700;                            //  (regs in the 700..799 range)
				}
			
				needDOWCalc = FALSE;
			}	
				
			//  We already have day of the week in "day_index" (0, 1, 2, etc.), 
			//  and have the base offset (100, 200, 300, etc.) in "day_offset".

			//  Grab reg_id last two digits as an "item id" (reg_id 113 ==> item_id 13)
			item_id = _reg_id - day_offset;
			
			switch ( item_id )
			{
				//  --- START OF ACCUMULATION ---
				case 1:             //  101 = Start of Accum - Year (2008)
					 //  Need to convert date from cdate to year-month-date
					 conv_cdate_to_ymd( stats3.day_cdate[day_index], &temp_ymd );
					 
					 TempUInt16 = temp_ymd.year + 2000;
					 *(dataPtr) = HIGH_BYTE(TempUInt16);
					 *(dataPtr+1) = LOW_BYTE(TempUInt16);
					 
					 break;

				case 2:             //  102 = Start of Accum - Month,Date (11,23)
					 //  If year == 0xFF, haven't done conversion yet.
					 //  Else use existing results already in temp_ymd.
					 if ( temp_ymd.year == 0xFF )
							conv_cdate_to_ymd( stats3.day_cdate[day_index], &temp_ymd );
					 *(dataPtr) = temp_ymd.month;
					 *(dataPtr+1) = temp_ymd.date;
					 break;

				case 3:             //  103 = Start of Accum - Hour,Minute (3,00)
					 conv_ctime_to_hms( sys2.begin_new_day_ctime, &temp_hms );
					 *(dataPtr) = temp_hms.hour;
					 *(dataPtr+1) = temp_hms.min;
					 break;

				//  --- LEFT VAT INFO ---
				case 4:             //  104 = LeftVat.RunTimeHrs, RunTimeMin
					 TempUInt16 = stats1.day_left_pwr_on_minutes[day_index];
					 *(dataPtr) = TempUInt16 / 60;     //  Hours
					 *(dataPtr+1) = TempUInt16 % 60;   //  Minutes
					 break;

				case 5:             //  105 = LeftVat.FilteredCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_left_vat_filtered_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_left_vat_filtered_cnt[day_index]);
					 break;
					 
				case 6:             //  106 = LeftVat.FilterBypassedCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_left_vat_filter_declined_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_left_vat_filter_declined_cnt[day_index]);
					 break;
                         
				case 7:             //  107 = LeftVat.AddOilCnt
					 *(dataPtr) = HIGH_BYTE(stats1.day_left_auto_add_oil_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats1.day_left_auto_add_oil_cnt[day_index]);
					 break;
					 
				case 8:             //  108 = LeftVat.DisposedCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_left_vat_disposed_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_left_vat_disposed_cnt[day_index]);
					 break;
					 
				case 9:             //  109 = LeftVat.RecoveryMin & Secs
					 TempUInt16 = stats3.day_left_recovery_test_secs[day_index];
					 *(dataPtr) = TempUInt16 / 60;     //  Minutes
					 *(dataPtr+1) = TempUInt16 % 60;   //  Seconds
					 break;
					 
				case 10:            //  110 = LeftVat.TotalCookCnt
					 *(dataPtr) = HIGH_BYTE(stats2.day_left_vat_cook_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats2.day_left_vat_cook_cnt[day_index]);
					 break;

				//  --- RIGHT VAT INFO ---
				case 11:             //  111 = RightVat.RunTimeHrs, RunTimeMin
					 TempUInt16 = stats1.day_right_pwr_on_minutes[day_index];
					 *(dataPtr) = TempUInt16 / 60;     //  Hours
					 *(dataPtr+1) = TempUInt16 % 60;   //  Minutes
					 break;

				case 12:             //  112 = RightVat.FilteredCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_right_vat_filtered_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_right_vat_filtered_cnt[day_index]);
					 break;
					 
				case 13:             //  113 = RightVat.FilterBypassedCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_right_vat_filter_declined_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_right_vat_filter_declined_cnt[day_index]);
					 break;
					 
				case 14:             //  114 = RightVat.AddOilCnt
					 *(dataPtr) = HIGH_BYTE(stats1.day_right_auto_add_oil_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats1.day_right_auto_add_oil_cnt[day_index]);
					 break;
					 
				case 15:             //  115 = RightVat.DisposedCnt
					 *(dataPtr) = HIGH_BYTE(stats3.day_right_vat_disposed_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats3.day_right_vat_disposed_cnt[day_index]);
					 break;
					 
				case 16:             //  116 = RightVat.RecoveryMin & Secs
					 TempUInt16 = stats3.day_right_recovery_test_secs[day_index];
					 *(dataPtr) = TempUInt16 / 60;     //  Minutes
					 *(dataPtr+1) = TempUInt16 % 60;   //  Seconds
					 break;
                         
				case 17:             //  117 = RightVat.TotalCookCnt
					 *(dataPtr) = HIGH_BYTE(stats2.day_right_vat_cook_cnt[day_index]);
					 *(dataPtr+1) = LOW_BYTE(stats2.day_right_vat_cook_cnt[day_index]);
					 break;
					 
				default:
					if ( (item_id >= 18) && (item_id <= 27) )
					{
						// --- COOK COUNTS ---
						//  118..127 = cook counts for product[0]..product[9]
						*(dataPtr) = HIGH_BYTE(stats2.day_cook_cnt[day_index][item_id-18]);
						*(dataPtr+1) = LOW_BYTE(stats2.day_cook_cnt[day_index][item_id-18]);
					}
					else 
					{
						//  --- UNDEFINED ---
						//  Else undefined register -- return 0's
						*(dataPtr) = 0;
						*(dataPtr+1) = 0;
					}
         }
      }
		//  ----------  801..827: ACCUMULATED OPERATION INFO (Usage data) ----------
		else if ( (_reg_id >= 801) && (_reg_id <= 827) )  
		{
			switch ( _reg_id )
			{
				//  --- START OF ACCUMULATION ---
				case 801:             //  801 = Start of Accum - Year (2008)
					//  Need to convert date from cdate to year-month-date
					conv_cdate_to_ymd( stats3.usage_since_cdate, &temp_ymd );
					TempUInt16 = temp_ymd.year + 2000;
					*(dataPtr) = HIGH_BYTE(TempUInt16);
					*(dataPtr+1) = LOW_BYTE(TempUInt16);
					break;

				case 802:             //  802 = Start of Accum - Month,Date (11,23)
					//  If year == 0xFF, haven't done conversion yet.
					//  Else use existing results already in temp_ymd.
					if ( temp_ymd.year == 0xFF )
						conv_cdate_to_ymd( stats3.usage_since_cdate, &temp_ymd );
					*(dataPtr) = temp_ymd.month;
					*(dataPtr+1) = temp_ymd.date;
					break;

				case 803:             //  803 = Start of Accum - Hour,Minute (3,00)
					conv_ctime_to_hms( stats3.usage_since_ctime, &temp_hms );
					*(dataPtr) = temp_hms.hour;
					*(dataPtr+1) = temp_hms.min;
					break;

				//  --- LEFT VAT INFO ---
				case 804:             //  804 = LeftVat.RunTimeHrs, RunTimeMin
					*(dataPtr) = HIGH_BYTE(stats1.usage_left_pwr_on_hours);
					*(dataPtr+1) = LOW_BYTE(stats1.usage_left_pwr_on_hours);
					break;

				case 805:             //  805 = LeftVat.FilteredCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_left_vat_filtered_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_left_vat_filtered_cnt);
					break;

				case 806:             //  806 = LeftVat.FilterBypassedCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_left_vat_filter_declined_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_left_vat_filter_declined_cnt);
					break;

				case 807:             //  807 = LeftVat.AddOilCnt
					*(dataPtr) = HIGH_BYTE(stats1.usage_left_auto_add_oil_cnt);
					*(dataPtr+1) = LOW_BYTE(stats1.usage_left_auto_add_oil_cnt);
					break;

				case 808:             //  808 = LeftVat.DisposedCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_left_vat_disposed_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_left_vat_disposed_cnt);
					break;

				case 809:             //  809 = LeftVat.RecoveryMin & Secs
					TempUInt16 = left_vat.last_recovery_test_secs;
					*(dataPtr) = TempUInt16 / 60;     //  Minutes
					*(dataPtr+1) = TempUInt16 % 60;   //  Seconds
					break;

				case 810:             //  810 = LeftVat.TotalCookCnt
					*(dataPtr) = HIGH_BYTE(stats2.usage_left_vat_cook_cnt);
					*(dataPtr+1) = LOW_BYTE(stats2.usage_left_vat_cook_cnt);
					break;

				//  --- RIGHT VAT INFO ---
				case 811:             //  811 = RightVat.RunTimeHrs, RunTimeMin
					*(dataPtr) = HIGH_BYTE(stats1.usage_right_pwr_on_hours);
					*(dataPtr+1) = LOW_BYTE(stats1.usage_right_pwr_on_hours);
					break;

				case 812:             //  812 = RightVat.FilteredCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_right_vat_filtered_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_right_vat_filtered_cnt);
					break;

				case 813:             //  813 = RightVat.FilterBypassedCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_right_vat_filter_declined_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_right_vat_filter_declined_cnt);
					break;

				case 814:             //  814 = RightVat.AddOilCnt
					*(dataPtr) = HIGH_BYTE(stats1.usage_right_auto_add_oil_cnt);
					*(dataPtr+1) = LOW_BYTE(stats1.usage_right_auto_add_oil_cnt);
					break;

				case 815:             //  815 = RightVat.DisposedCnt
					*(dataPtr) = HIGH_BYTE(stats3.usage_right_vat_disposed_cnt);
					*(dataPtr+1) = LOW_BYTE(stats3.usage_right_vat_disposed_cnt);
					break;

				case 816:             //  816 = RightVat.RecoveryMin & Secs
					TempUInt16 = right_vat.last_recovery_test_secs;
					*(dataPtr) = TempUInt16 / 60;     //  Minutes
					*(dataPtr+1) = TempUInt16 % 60;   //  Seconds
					break;

				case 817:             //  817 = RightVat.TotalCookCnt
					*(dataPtr) = HIGH_BYTE(stats2.usage_right_vat_cook_cnt);
					*(dataPtr+1) = LOW_BYTE(stats2.usage_right_vat_cook_cnt);
					break;

				default:
					if ( (_reg_id >= 818) && (_reg_id <= 827) )
					{
						// --- COOK COUNTS ---
						//  118..127 = cook counts for product[0]..product[9]
						*(dataPtr) = HIGH_BYTE(stats2.usage_cook_cnt[_reg_id-818]);
						*(dataPtr+1) = LOW_BYTE(stats2.usage_cook_cnt[_reg_id-818]);
					}
					else 
					{
						//  --- UNDEFINED ---
						//  Else undefined register -- return 0's
						*(dataPtr) = 0;
						*(dataPtr+1) = 0;
					}
			}
		}
               

		//  ----------  1001..1021: FRYER CONFIGURATION INFO  ----------
		else if ( (_reg_id >= 1001) && (_reg_id <= 1023) )  
		{
			switch ( _reg_id )
			{
				//  --- FRYER TYPE ---
				case 1001:
					*(dataPtr) = controller_id_text8[0];
					*(dataPtr+1) = controller_id_text8[1];
					break;
				case 1002:
					*(dataPtr) = controller_id_text8[2];
					*(dataPtr+1) = controller_id_text8[3];
					break;
				case 1003:
					*(dataPtr) = controller_id_text8[4];
					*(dataPtr+1) = controller_id_text8[5];
					break;
				case 1004:
					*(dataPtr) = controller_id_text8[6];
					*(dataPtr+1) = controller_id_text8[7];
					break;

				//  --- FRYER SERIAL NUMBER ---
				case 1005:
					*(dataPtr) = sys1.fryer_serial_num[0];
					*(dataPtr+1) = sys1.fryer_serial_num[1];
					break;
				case 1006:
					*(dataPtr) = sys1.fryer_serial_num[2];
					*(dataPtr+1) = sys1.fryer_serial_num[3];
					break;
				case 1007:
					*(dataPtr) = sys1.fryer_serial_num[4];
					*(dataPtr+1) = sys1.fryer_serial_num[5];
					break;
				case 1008:
					*(dataPtr) = sys1.fryer_serial_num[6];
					*(dataPtr+1) = sys1.fryer_serial_num[7];
					break;
				case 1009:
					*(dataPtr) = sys1.fryer_serial_num[8];
					*(dataPtr+1) = ' ';
					break;

				//  --- SOFTWARE VERSION ---
				case 1010:
					*(dataPtr) = software_release_text8[0];
					*(dataPtr+1) = software_release_text8[1];
					break;
				case 1011:
					*(dataPtr) = software_release_text8[2];
					*(dataPtr+1) = software_release_text8[3];
					break;
				case 1012:
					*(dataPtr) = software_release_text8[4];
					*(dataPtr+1) = software_release_text8[5];
					break;

				//  --- Gas/Elec, Split/Full, Bulk/JIB ---
				case 1013:
					*(dataPtr) = 0;
					if ( sys1.fryer_type & ft_GAS )
					{			
						*(dataPtr+1) = 'G';
					}
					else
					{
						*(dataPtr+1) = 'E';
					}
					break;

				case 1014:
					*(dataPtr) = 0;
					if ( sys1.fryer_type & ft_SPLIT_VAT )
					{		
						*(dataPtr+1) = 'S';
					}
					else 
					{
						*(dataPtr+1) = 'F';
					}	
					break;

				//  NOTE: For McDonalds, we only have one setting for Bulk Supply.
				//  Fryer either has supply & dispose both, or has neither.
				//  (But this should probably be changed to make them independent)

				case 1015:     //  HAS BULK OIL SUPPLY
					*(dataPtr) = 0;
						*(dataPtr+1) = 'N';    //  Bulk Supply - NO
					break;

				case 1016:     //  HAS DIRECT DISPOSE CAPABILITY
					*(dataPtr) = 0;
						*(dataPtr+1) = 'N';    //  Bulk Dispose - NO.
					break;

				//  --- Control Position, Device ID ---
				case 1017:
					*(dataPtr) = 0; 								//HIGH_BYTE(sys2.my_ctrl_posn_id);
					*(dataPtr+1) = sys2.my_ctrl_posn_id;	//LOW_BYTE(sys2.my_ctrl_posn_id);
					break;

				case 1018:
					*(dataPtr) = 0;								//HIGH_BYTE(sys2.my_alt_device_id);
					*(dataPtr+1) = sys2.my_alt_device_id;	//LOW_BYTE(sys2.my_alt_device_id);
					break;

				case 1019:
//					*(dataPtr) = 0;											//HIGH_BYTE(aif_info.aif_software_version);
//					*(dataPtr+1) = aif_info.aif_software_version;	//LOW_BYTE(aif_info.aif_software_version);
					break;

#if 0
					// rlh
					case 1020:
					*(dataPtr) = 0;
					if ( aif_info.pressure_status == PS_NO_SENSOR )
					{		
						*(dataPtr+1) = 'N';
					}
					else
					{
						*(dataPtr+1) = 'Y';
					}
					break;
#endif
				case 1021:     //  Global filter cycles -- Left Vat
					*(dataPtr) = 0;									//HIGH_BYTE(sys3.global_filter_cycles);
					*(dataPtr+1) = sys3.global_filter_cycles;	//LOW_BYTE(sys3.global_filter_cycles);
					break;

				case 1022:     //  Global filter cycles -- Right Vat
					*(dataPtr) = 0;									//HIGH_BYTE(sys3.global_filter_cycles);
					*(dataPtr+1) = sys3.global_filter_cycles;	//LOW_BYTE(sys3.global_filter_cycles);
					break;

				case 1023:
					conv_ctime_to_hms( sys2.begin_new_day_ctime, &temp_hms );
					*(dataPtr) = temp_hms.hour;
					*(dataPtr+1) = temp_hms.min;
					break;

				default:
					*(dataPtr) = 0;
					*(dataPtr+1) = 0;
			}
		}

		//  ----------  1051..1070: PRODUCT CONFIGURATION INFO  ----------
		//  1051 = prod[0].abbrev[0],[1]
		//  1052 = prod[0].abbrev[2],[3]   (if we only have 3-char abbrevs, then [3] = ' ')
		//  1053 = prod[1].abbrev[0],[1]
		//  1054 = prod[1].abbrev[2],[3]
		//    :
		//  1069 = prod[9].abbrev[0],[1]
		//  1070 = prod[9].abbrev[2],[3]

		else if ( (_reg_id >= 1051) && (_reg_id <= 1070) )  
		{
			//  Calculate product index 0..9 (get it from prod button assign array)
			prodIndex = sys3.buttonToProductIdx[ (_reg_id - 1051) / 2 ];

			//  buttonToProductIdx[i] == 0xFF ==> no product assigned to this button
			if ( prodIndex > MAX_PROD_INDEX )
			{
				*(dataPtr) = ' ';      // BLANKS -- no product assigned
				*(dataPtr+1) = ' ';
			}
			//  Odd registers are first two bytes of abbrev id
			else if ( _reg_id & 0x01 )
			{
				*(dataPtr) = prod[prodIndex].abbrev[0];
				*(dataPtr+1) = prod[prodIndex].abbrev[1];
			}
			//  Even registers are last two bytes of abbrev id
			else 
			{
				*(dataPtr) = prod[prodIndex].abbrev[2];
				  //  (if we only have 3-character ID's, 4th char = ' ')
				#if ( PROD_ABBREV_NUM_CHARS == 3 )
				  *(dataPtr+1) = ' ';
				#else
				  *(dataPtr+1) = prod[prodIndex].abbrev[3];
				#endif
			}
		}

		//  ----------  1101..1107: REAL-TIME INFO  ----------
		else if ( (_reg_id >= 1101) && (_reg_id <= 1107) )  
		{
			switch ( _reg_id )
			{
				//  --- CURRENT DATE AND TIME ---
				case 1101:             //  1101 = Year (2008)
					//  Need to convert date from cdate to year-month-date
					TempUInt16 = tod_date.year + 2000;
					*(dataPtr) = HIGH_BYTE(TempUInt16);
					*(dataPtr+1) = LOW_BYTE(TempUInt16);
					break;

				case 1102:             //  1102 = Month,Date (11,23)
					*(dataPtr) = tod_date.month;
					*(dataPtr+1) = tod_date.date;
					break;

				case 1103:             //  1103 = Hour,Minute (15,39)
					*(dataPtr) = tod_time.hour;
					*(dataPtr+1) = tod_time.min;
					break;

				case 1104:             //  1104 = Left Vat Mode
					*(dataPtr) = 0;
					if ( left_vat.fryer_mode == fm_CLEAN_OUT_MODE )
					{	
						*(dataPtr+1) = 4;	//  Boil-out
					}
					else if ( (left_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
								 (left_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
					{	
						*(dataPtr+1) = 3;   //  Filter
					}	
					else if ( left_vat.fryer_on_off_mode == fm_FRYER_OFF )
					{		
						*(dataPtr+1) = 0;   //  Off
					}
					else if ( left_vat.fryer_mode == fm_MELT_MODE )
					{	
						*(dataPtr+1) = 1;   //  Melt
					}
					else 
					{
						*(dataPtr+1) = 2;   //  Cook
					}
					break;

				case 1105:             //  1105 = Left Vat Oil Temperature
					*(dataPtr) = HIGH_BYTE(left_vat.oil_tmp_f);
					*(dataPtr+1) = LOW_BYTE(left_vat.oil_tmp_f);
					break;

				case 1106:             //  1106 = Right Vat Mode
					*(dataPtr) = 0;
					if ( right_vat.fryer_mode == fm_CLEAN_OUT_MODE )
					{		
						*(dataPtr+1) = 4;   //  Boil-out
					}
					else if ( (right_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
								 (right_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
					{	
						*(dataPtr+1) = 3;   //  Filter
					}
					else if ( right_vat.fryer_on_off_mode == fm_FRYER_OFF )
					{		
						*(dataPtr+1) = 0;   //  Off
					}
					else if ( right_vat.fryer_mode == fm_MELT_MODE )
					{	
						*(dataPtr+1) = 1;   //  Melt
					}
					else 
					{
						*(dataPtr+1) = 2;   //  Cook
					}
					break;

				case 1107:             //  1107 = Right Vat Oil Temperature
					*(dataPtr) = HIGH_BYTE(right_vat.oil_tmp_f);
					*(dataPtr+1) = LOW_BYTE(right_vat.oil_tmp_f);
					break;

				default:
					*(dataPtr) = 0;
					*(dataPtr+1) = 0;
			}
		}

		//  ----------  1151..1162: REAL-TIME COOK TIMER INFO  ----------
		else if ( (_reg_id >= 1151) && (_reg_id <= 1162) )  
		{
			switch ( _reg_id )
			{
				// ----- LEFT SIDE COOK TIMER #1 -----
				//  Left Side Cook Timer 1  (vat depends on Split or Full)
				case 1151: 
					if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
							  && (left_side.cook_tmr[0].cook_state == CS_COOKING) )
					{
						//  Cook Time remaining (min:sec)
						TempUInt16 = left_side.cook_tmr[0].cooking_tmr.secs;
						*(dataPtr) = TempUInt16 / 60;
						*(dataPtr+1) = TempUInt16 % 60;
					}
					//  If not cooking, report as 0
					else 
					{
						*(dataPtr) = 0;
						*(dataPtr+1) = 0;
					}
					break;
				case 1152: 
					 if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
								  && (left_side.cook_tmr[0].cook_state == CS_COOKING) )
							{
							//  Product short name -- first two characters
							*(dataPtr) = prod[left_side.cook_tmr[0].prod_idx].abbrev[0];
							*(dataPtr+1) = prod[left_side.cook_tmr[0].prod_idx].abbrev[1];
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;
				case 1153: 
					 if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
								  && (left_side.cook_tmr[0].cook_state == CS_COOKING) )
							{
							//  Product short name -- last two characters
							*(dataPtr) = prod[left_side.cook_tmr[0].prod_idx].abbrev[2];
						 #if ( PROD_ABBREV_NUM_CHARS == 3 )
							*(dataPtr+1) = ' ';  // (if we only have 3-character ID's, 4th char = ' ')
						 #else
							*(dataPtr+1) = prod[left_side.cook_tmr[0].prod_idx].abbrev[3];
						 #endif
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;

				// ----- LEFT SIDE COOK TIMER #2 -----
				//  Left Side Cook Timer 2  (vat depends on Split or Full)
				case 1154: 
					 if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
								  && (left_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Cook Time remaining (min:sec)
							TempUInt16 = left_side.cook_tmr[1].cooking_tmr.secs;
							*(dataPtr) = TempUInt16 / 60;
							*(dataPtr+1) = TempUInt16 % 60;
							}
					 //  If not cooking, report as 0
					 else 
					{
						*(dataPtr) = 0;
						*(dataPtr+1) = 0;
					}
					 break;
				case 1155: 
					 if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
								  && (left_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Product short name -- first two characters
							*(dataPtr) = prod[left_side.cook_tmr[1].prod_idx].abbrev[0];
							*(dataPtr+1) = prod[left_side.cook_tmr[1].prod_idx].abbrev[1];
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;
				case 1156: 
					 if ( ((*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE)
								  && (left_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Product short name -- last two characters
							*(dataPtr) = prod[left_side.cook_tmr[1].prod_idx].abbrev[2];
						 #if ( PROD_ABBREV_NUM_CHARS == 3 )
							*(dataPtr+1) = ' ';  // (if we only have 3-character ID's, 4th char = ' ')
						 #else
							*(dataPtr+1) = prod[left_side.cook_tmr[1].prod_idx].abbrev[3];
						 #endif
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;

				// ----- RIGHT SIDE COOK TIMER #1 -----
				//  Right Side Cook Timer 1 (always belongs to right vat)
				case 1157: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[0].cook_state == CS_COOKING) )
							{
							//  Cook Time remaining (min:sec)
							TempUInt16 = right_side.cook_tmr[0].cooking_tmr.secs;
							*(dataPtr) = TempUInt16 / 60;
							*(dataPtr+1) = TempUInt16 % 60;
							}
					 //  If not cooking, report as 0
					 else {
							*(dataPtr) = 0;
							*(dataPtr+1) = 0;
							}
					 break;
				case 1158: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[0].cook_state == CS_COOKING) )
							{
							//  Product short name -- first two characters
							*(dataPtr) = prod[right_side.cook_tmr[0].prod_idx].abbrev[0];
							*(dataPtr+1) = prod[right_side.cook_tmr[0].prod_idx].abbrev[1];
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;
				case 1159: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[0].cook_state == CS_COOKING) )
							{
							//  Product short name -- last two characters
							*(dataPtr) = prod[right_side.cook_tmr[0].prod_idx].abbrev[2];
						 #if ( PROD_ABBREV_NUM_CHARS == 3 )
							*(dataPtr+1) = ' ';  // (if we only have 3-character ID's, 4th char = ' ')
						 #else
							*(dataPtr+1) = prod[right_side.cook_tmr[0].prod_idx].abbrev[3];
						 #endif
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;

				// ----- RIGHT SIDE COOK TIMER #2 -----
				//  Right Side Cook Timer 2 (always belongs to right vat)
				case 1160: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Cook Time remaining (min:sec)
							TempUInt16 = right_side.cook_tmr[1].cooking_tmr.secs;
							*(dataPtr) = TempUInt16 / 60;
							*(dataPtr+1) = TempUInt16 % 60;
							}
					 //  If not cooking, report as 0
					 else {
							*(dataPtr) = 0;
							*(dataPtr+1) = 0;
							}
					 break;
				case 1161: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Product short name -- first two characters
							*(dataPtr) = prod[right_side.cook_tmr[1].prod_idx].abbrev[0];
							*(dataPtr+1) = prod[right_side.cook_tmr[1].prod_idx].abbrev[1];
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;
				case 1162: 
					 if ( (right_vat.fryer_mode == fm_COOK_MODE)
								  && (right_side.cook_tmr[1].cook_state == CS_COOKING) )
							{
							//  Product short name -- last two characters
							*(dataPtr) = prod[right_side.cook_tmr[1].prod_idx].abbrev[2];
						 #if ( PROD_ABBREV_NUM_CHARS == 3 )
							*(dataPtr+1) = ' ';  // (if we only have 3-character ID's, 4th char = ' ')
						 #else
							*(dataPtr+1) = prod[right_side.cook_tmr[1].prod_idx].abbrev[3];
						 #endif
							}
					 //  If not cooking, report as blanks
					 else {     
							*(dataPtr) = ' ';
							*(dataPtr+1) = ' ';
							}
					 break;

				default:
					*(dataPtr) = 0;
					*(dataPtr+1) = 0;
			
			}
		}


		//  ----------  ELSE UNDEFINED  ----------
		else 
		{
			*(dataPtr) = 0;
			*(dataPtr+1) = 0;
		}
		
		//  Advance to next register ID
		_reg_id++;
		_num_regs--;
		dataPtr += 2;

   }
	
	return (dataPtr - startPtr);	
}	


// 
//  Locate the requested objects and copy packet data into them
//  Any "packet error" encountered terminates the loop.
// 

uint8_t setRegisters(uint8_t * firstAddressInPacketPtr, uint16_t _reg_id, uint8_t _num_regs)
{
	uint8_t * dataPtr;	
	uint8_t packetError;
	uint8_t rcvd_tod_info;

	/* TT code */
	uint8_t prod_index;
	// Fetch the current "prod_index" record from the ram array.
	// Most of this data will be overwritten by the packet data below.
	// However, any fields that are not handled will have the current data from the RAM area.
	// NOTE:  This statement could be improved by changing it to an init product record to defaults.  >>> cjv.
	// mb_prod = prod[prod_index];
	//  Programming product record for prods received via modbus com
	prod_type mb_prod;


	//  ----- R e c e i v e d   P a c k e t -----
	//  packet.data[0] = slave address (my address)
	//  packet.data[1] = command -- 16 (decimal) is "Write Multiple Registers"
	//  packet.data[2],[3] = starting register ID (hi,lo order)
	//  packet.data[4],[5] = number of registers (hi,lo order);  Must be < 125 max
	//                     protocol capacity, & small enough to fit into our packet sz)
	//
	//  packet.data[6] = number of bytes of register data being sent to us (2*num_regs)
	//
	//  packet.data[7],[8] = first register's data
	//  packet.data[9],[10] = second register's data
	//     :         :          :        :
	//  packet.data[n],[n+1] = last register's data
	//
	//  packet.data[n+2],[n+3] = CRClo, CRChi	
	
	dataPtr = firstAddressInPacketPtr+7;
	packetError = 0;
	rcvd_tod_info = FALSE;

	while ( (_num_regs > 0) && (packetError == 0) )
	{
		switch ( _reg_id )
		{
			//  Note: These registers are 1-based, like normal Modbus documentation.
			//  (i.e. reg_id in packet was 0-based, and we added 1 to it already)
		case 1:        //  Year, Month
			rcvd_tod_info = TRUE;

			if ( *(dataPtr) <= 99 )  
				tod_date.year = *(dataPtr);
			else packetError = dataPtr - firstAddressInPacketPtr;

			if ( *(dataPtr+1) <= 12 )
				tod_date.month = *(dataPtr+1);
			else packetError = (dataPtr+1) - firstAddressInPacketPtr;

			break;
			
		case 2:        //  Date, Hour
			rcvd_tod_info = TRUE;

			if ( *(dataPtr) <= 31 )  
				tod_date.date = *(dataPtr);
			else packetError = dataPtr - firstAddressInPacketPtr;

			if ( *(dataPtr+1) <= 23 ) 
				tod_time.hour = *(dataPtr+1);
			else packetError = (dataPtr+1) - firstAddressInPacketPtr;

			break;
			
		case 3:        //  Minutes, Seconds
			rcvd_tod_info = TRUE;

			if ( *(dataPtr) <= 59 )  
				tod_time.min = *(dataPtr);
			else packetError = dataPtr - firstAddressInPacketPtr;

			if ( *(dataPtr+1) <= 59 ) 
				tod_time.sec = *(dataPtr+1);
			else packetError = (dataPtr+1) - firstAddressInPacketPtr;
			break;               
			
		case 4:
			// 11/22/13:  BEGIN A NEW DAY TIME  			
			// HP sets this value to 3:00 am by default.  Logisync gateway always sets this value to 0.
			// So, ignore Logisync setting for now.
			// Will need to check with John Corliss on what value is appropriate.
			
			// >>> cjv.  
			// HP sets this value to 3:00 am.  Logisync gateway always sets this value to 0.
			// change code here to ignore gateway change request.
			// Add programming of begin_new_day_ctime to clock set mode.
			// Change reporting of clock set modes in repReport.c
			// >>> cjv.
			
/* 			
			//  "Start of new day" info -- should be 8:00 AM or earlier...
			if ( *(dataPtr) > 8 )
				packetError = dataPtr - firstAddressInPacketPtr;
			else if ( *(dataPtr+1) > 59 )
				packetError = (dataPtr+1) - firstAddressInPacketPtr;
			else 
			{
				sys2.begin_new_day_ctime = ( ( *(dataPtr) * 60 ) + *(dataPtr+1) ) * 30;
				finish_sys2_edit_and_save( 0 );
			}
*/
			break;
		case 6:
			//  ----- R e c e i v e d   P a c k e t -----
			//  dataPtr[0-7] = product name
			//  dataPtr[8-10] = Abbreviated Name
			//  dataPtr[11-12] = Cook Time
			//  dataPtr[13-14] = Vat Set Temperature
			//  dataPtr[15-16] = Duty Time 1 (seconds)
			//  dataPtr[17-18] = Duty Time 2 (seconds)
			//  dataPtr[19] = AIF Enable
			//  dataPtr[20-21] = Quality Time (seconds)
			//  dataPtr[22-23] = product index and button number
			//  dataPtr[24] = Stretch Time (Load Compensation)
			//  dataPtr[25-26] = Load Compensation Ref Temp
			//  dataPtr[27] = Load Anticipation Time
			//  dataPtr[28] = Proportional Control Factor
			//  dataPtr[29] = quantity_input_required

			prod_index = *(dataPtr + 22); // Get current product index.
			mb_prod = *(getProductAddress(prod_index));
			// Display Name first
			if ( *dataPtr  == 0 ) mb_prod.name[0] = ' ';
			else mb_prod.name[0] = *dataPtr;
			if ( *(dataPtr + 1) == 0) mb_prod.name[1] = ' ';
			else mb_prod.name[1] = *(dataPtr + 1);
			if ( *(dataPtr + 2) == 0) mb_prod.name[2] = ' ';
			else mb_prod.name[2] = *(dataPtr + 2);
			if ( *(dataPtr + 3) == 0) mb_prod.name[3] = ' ';
			else mb_prod.name[3] = *(dataPtr + 3);
			if ( *(dataPtr + 4) == 0) mb_prod.name[4] = ' ';
			else mb_prod.name[4] = *(dataPtr + 4);
			if ( *(dataPtr + 5)== 0) mb_prod.name[5] = ' ';
			else mb_prod.name[5] = *(dataPtr + 5);
			if ( *(dataPtr + 6) == 0) mb_prod.name[6] = ' ';
			else mb_prod.name[6] = *(dataPtr + 6);
			if ( *(dataPtr + 7) == 0) mb_prod.name[7] = ' ';
			else mb_prod.name[7] = *(dataPtr + 7);

			// Abbreviated Name
			if ( *(dataPtr + 8) == 0) mb_prod.abbrev[0] = ' ';
			else mb_prod.abbrev[0] = *(dataPtr + 8);
			if ( *(dataPtr + 9) == 0) mb_prod.abbrev[1] = ' ';
			else mb_prod.abbrev[1] = *(dataPtr + 9);
			if ( *(dataPtr + 10) == 0) mb_prod.abbrev[2] = ' ';
			else mb_prod.abbrev[2] = *(dataPtr + 10);

#ifdef COOK_INTERVALS_SUPPORTED
			// Add in product interval (cook time and cook set point) values.
			// Cook Time
			mb_prod.intvl[0].secs = (uint16_t)((*(dataPtr + 11)<<8) + *(dataPtr + 12));
			// Vat Set Temperature
			mb_prod.intvl[0].oil_tmp_setpt_f = ((uint16_t)(*(dataPtr + 13)<<8) + *(dataPtr + 14));
#else
			// Cook Time
			mb_prod.cook_secs = (uint16_t)((*(dataPtr + 11)<<8) + *(dataPtr + 12));
			// Vat Set Temperature
			mb_prod.oil_tmp_setpt_f = ((uint16_t)(*(dataPtr + 13)<<8) + *(dataPtr + 14));
#endif

			// Duty Time 1 (seconds)
			mb_prod.alarm[0].secs = (uint16_t)(*(dataPtr + 15)<<8) + *(dataPtr + 16);

			// Duty Time 2 (seconds)
			mb_prod.alarm[1].secs = (uint16_t)(*(dataPtr + 17)<<8) + *(dataPtr + 18);

			// AIF Enable
			if (*(dataPtr + 19))
			{
				mb_prod.product_flags |= PRODUCT_FLAG_AIF_DISABLE;
			}
			else
			{
				mb_prod.product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
			}

			// Quality Time (seconds)
			mb_prod.quality_secs = (uint16_t)(*(dataPtr + 20)<<8) + *(dataPtr + 21);

			// Stretch Time (Load Compensation)
			mb_prod.load_comp = *(dataPtr + 24);

#ifdef COOK_INTERVALS_SUPPORTED
			// Add in load comp. reference based on interval 1 set point.
			// Load Compensation Ref Temp: SetPt 360, LCref 350  ==>  offset = -10   (350-360)
			mb_prod.load_comp_ofs_f = ( ((uint16_t)(*(dataPtr + 25)<<8) + *(dataPtr + 26)))
												- (int)mb_prod.intvl[0].oil_tmp_setpt_f;
#else
			// Load Compensation Ref Temp: SetPt 360, LCref 350  ==>  offset = -10   (350-360)
			mb_prod.load_comp_ofs_f = ( ((uint16_t)(*(dataPtr + 25)<<8) + *(dataPtr + 26)))
												- (int)mb_prod.oil_tmp_setpt_f;
#endif

			// Load Anticipation Time
			mb_prod.load_anticip_secs = *(dataPtr + 27);

			// Proportional Control Factor
			mb_prod.cooking_pc_factor = *(dataPtr + 28);

			// Quantity Input Required?
			if ( *(dataPtr + 29) )
			{
				mb_prod.product_flags |= PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
			}
			else
			{
				mb_prod.product_flags &= ~PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
			}

			// Copy new product record data (mb_prod) over to selected product record in RAM.
			setProductRecord(&mb_prod, prod_index);
			_num_regs = 1;
			
			/* Set button assignment to this product index */
			remote_assign_btn_step(*(dataPtr + 22), *(dataPtr + 23) );
			break;

		case 7:
			if(*dataPtr == 1)
				left_vat.virtual_on_off_switch = VIRTUAL_SW_OFF;

			if (*(dataPtr + 1) == 1)
				right_vat.virtual_on_off_switch = VIRTUAL_SW_OFF;

			_num_regs = 1;
			break;
		}

		//  Advance to next register ID
		_reg_id++;
		_num_regs--;
		dataPtr += 2;
	}

	//  Did we just receive clock/calendar info?
	//  If so, and no errors in packet, request update to clock-calendar chip.
	if ((rcvd_tod_info) && (packetError == 0))
	{
		tod_need_to_upd_timekeeper_yn = YN_YES;	
	}	

	return (packetError);
}	



// Print a line of data at the pointed to RAM location.  Return the size of the data printed.
uint8_t getTestPacketContent( char * dataPtr ) // pointer to modbus packet 3 &modbus.packet.data[3] )
{
	put_ptr = dataPtr;  //(char *)&mb_packet.data[3];
	put_text( "-- TEST MSG FROM DEV #" );
	put_3dig( sys2.my_alt_device_id, ZBLANK_NO );
	put_text( " --" );

	return (put_ptr - dataPtr);
}	

uint8_t getVatType( void )
{
	if (sys1.fryer_type & ft_SPLIT_VAT) return(TRUE);
	else return(FALSE);
}	



// -------------------------------------------------------------------------------------------
// getFryerParameters
//
// destPtr - Initially passed in as pointer to modbus data packet [0].
//
//  ----- G o o d   R e p l y   P a c k e t -----
//  packet.data[0] = slave address (my address)
//  packet.data[1] = command -- same as received
//  packet.data[2] = byte count to be sent = GET_VAT_RUNTIME_DATA_BYTE_COUNT
//  packet.data[3],[4] = Event Flags:b0 (0x0001) shows controller has powered on/restarted since last scan. 
//  packet.data[5] = Event Count (number of Events presently in the Event Queue 0-16?)
//  packet.data[6] = Split Vat (1 = TRUE, 0 = FALSE)
//  packet.data[7] = Vat State Right (see enumerated vat_state_t)
//  packet.data[8] = Vat State Left
//  packet.data[9] = Alarm State Right (See Table 3 in B/L spec)
//  packet.data[10] = Alarm Value Right 1
//  packet.data[11] = Alarm Value Right 2
//  packet.data[12] = Alarm Value Right 3
//  packet.data[13] = Alarm Value Right 4
//  packet.data[14] = Alarm State Left (See Table 3 in B/L spec)
//  packet.data[15] = Alarm Value Left 1
//  packet.data[16] = Alarm Value Left 2
//  packet.data[17] = Alarm Value Left 3
//  packet.data[18] = Alarm Value Left 4
//  packet.data[19],[20] = Vat Temp Right (ex. 0x1770 = 6000 dec., 6000/16 = 375.0°F)
//  packet.data[21],[22] = Vat Temp Left (0000 if full vat)
//  packet.data[23] = Frying Product Right Position 1 (product index being cooked in Right 1) [range 0-39]
//  packet.data[24] = Frying Product Right Position 2 (product index being cooked in Right 2) [range 0-39]
//  packet.data[25] = Frying Product Left Position 1 (product index being cooked in Left 1) [range 0-39]
//  packet.data[26] = Frying Product Left Position 2 (product index being cooked in Left 2) [range 0-39]
//  NOTE:  40 products max (value of -1 indicates not cooking product)
//  packet.data[27],[28] = Vat Time Remaining Right Pos. 1 (secs remaining in hex, i.e. 0x0125 = 293 secs)
//  packet.data[29],[30] = Vat Time Remaining Right Position 2 
//  packet.data[31],[32] = Vat Time Remaining Left Position 1  (0x0000 = not cooking, no timer running)
//  packet.data[33],[34] = Vat Time Remaining Left Position 2
//  packet.data[35],[36] = Cycle Count Right Vat
//  packet.data[37],[38] = Cycle Count Left Vat 
//  packet.data[39],[40] = Filter Count Right Vat
//  packet.data[41],[42] = Filter Count Left Vat
//  packet.data[43],[44] = Daily Cycle Count Right Vat
//  packet.data[45],[46] = Daily Cycle Count Left Vat
//  packet.data[47],[48] = Daily Filter Count Right Vat
//  packet.data[49],[50] = Daily Filter Count Left Vat
//  packet.data[51],[52] = Last Recovery Time Right Vat  (hex seconds...ex. 0x0069 = 105 seconds)
//  packet.data[53],[54] = Last Recovery Time Left Vat
//  packet.data[55],[56],[57],[58] = Accumulated Runtime Total 
//  packet.data[59] = Oil Low Right (0 = normal, non-zero = Oil Low) 
//  packet.data[60] = Oil Low Left (0 = normal, non-zero = Oil Low) 
//  packet.data[61] = Oil Reserve Alarm State (0 = Not in alarm [Not Low], non-zero = In alarm [Low])
//  packet.data[62],[63] = CRClo, CRChi
// -------------------------------------------------------------------------------------------

void getRunTimeParameters( uint8_t * destPtr )
{
uint8_t splitVat;
	
	// Split Vat [6]
	splitVat = *(destPtr+6) = getVatType(); // True = split, False = full.
	
	// Right Vat State [7]
	getRFryerMode(destPtr+7);
	
	// Left Vat State [8]
	if (!splitVat) *(destPtr+8) = VS_NUL;  // Fryer is a Full Vat, no left side state
	else getLFryerMode(destPtr+8);
	
	// Alarm State Right [9]
	*(destPtr+9) = getRErrorCode();

	// For now, lets just throw in all 00's for the Alarm Values [10-13]
	*(destPtr+10) = *(destPtr+11) = *(destPtr+12) = *(destPtr+13) = 0;
	
	// Alarm State Left [14]
	if (!splitVat)  *(destPtr+14) = NO_ALARM;  // if Full Vat, no left side errors to report
	else *(destPtr+14) = getLErrorCode();;
	
	// For now, lets just throw in all 00's for the Alarm Values [15-18]
	*(destPtr+15) = *(destPtr+16) = *(destPtr+17) = *(destPtr+18) = 0;
	
	// Right Vat Temp, data [19-20].
	getROilTmp(destPtr+19);
	
	// Left Vat Temp, data [21-22].                                         
	if (splitVat) getLOilTmp(destPtr+21); 
	else
	{
		*(destPtr+21) = *(destPtr+22) = 0;
	}
		
	// Frying Product Index Right Position 1 [23]
	*(destPtr+23) = getRFryingProductIndex(0);
	
	// Frying Product Index Right Position 2 [24]
	*(destPtr+24) = getRFryingProductIndex(1);

	// Frying Product Index Left Position 1 & 2 [25]
	*(destPtr+25) = getLFryingProductIndex(0);
	
	// Frying Product Index Left Position 2 [26]
	*(destPtr+26) = getLFryingProductIndex(1);
	
	// Vat Timer Right Position 1 & 2. [27-30]
	getRCookingTmr((destPtr+27), 0);	
	getRCookingTmr((destPtr+29), 1);	
	
	// Vat Timer Left Position 1 & 2. [31-34]
	getLCookingTmr((destPtr+31), 0);	
	getLCookingTmr((destPtr+33), 1);	

	// Cycle Count Right Vat, data [35-36].
	getRVatCookCnt(destPtr+35);	

	// Cycle Count Left Vat, data [37-38].
	if (splitVat) getLVatCookCnt(destPtr+37);	
	else *(destPtr+37) = *(destPtr+38) = 0; // if full, no left count

	// Filter Cycle Count Right Vat [39-40]
	getUsageRVatFltrCnt(destPtr+39);	
	
	// Filter Cycle Count Left Vat [41-42]
	if (splitVat) getUsageLVatFltrCnt(destPtr+41);	
	else *(destPtr+41) = *(destPtr+42) = 0; // if full, no left count
	
	// Daily Cycle Count Right Vat [43-44]
	getRVatDailyCookCnt(destPtr+43);
	
	// Daily Cycle Count Left Vat [45-46]
	if (splitVat) getLVatDailyCookCnt(destPtr+45);
	else *(destPtr+45) = *(destPtr+46) = 0; // if full, no left count
	
	// Daily Filter Cycle Count Right Vat [47-48]
	getRVatDailyFltrCnt(destPtr+47);
	
	// Daily Filter Cycle Count Left Vat [49-50]
	if (splitVat) getLVatDailyFltrCnt(destPtr+49);
	else *(destPtr+49) = *(destPtr+50) = 0; // if full, no left count

	// Last Right Vat, Left Vat Recovery Times [51-54]
	//  NOTE: MSB = 1 ==> Recovery Test was quit early -- before we hit 300°F
	//  We need to mask that bit off before we send the value to the gateway.
	getRVatRecoveryTime(destPtr+51);
	getLVatRecoveryTime(destPtr+53);

	// Accumulated runtime (Power On Time) [55-58]
	getLivePowerTime(destPtr+55);

	//  Oil Low Right Vat [59]
	//*(destPtr+59) = getRVatOilLevelStatus();

	//  Oil Low Left Vat [60]
	//if (splitVat) *(destPtr+60) = getLVatOilLevelStatus();
	//else *(destPtr+60) = 0;   // not a split vat?  Just show it normal.
	*(destPtr+60) = 0;   // not a split vat?  Just show it normal.
	
	//  Oil reserve alarm state [61]
	//*(destPtr+61) = getJIBOilLevelStatus();
}

// -------------------------------------------------------------------------------------------
// getFryerConfigParameters
//
// destPtr - Pointer to modbus data packet [3].
//
//  ----- G o o d   R e p l y   P a c k e t -----
//  packet.data[0] = slave address (my address)
//  packet.data[1] = command -- same as received
//  packet.data[2] = byte count = 19 bytes (up to Equipment type)
//  packet.data[3] = Display Language (0-6)
//  packet.data[4] = Display Units (0=UU_ENGLISH, 1=UU_METRIC)
//  packet.data[5] = Audible Level 
//  packet.data[6] = Button 1 Product Index (0-39, FF= Not assigned)
//  packet.data[7] = Button 2 Product Index (0-39, FF= Not assigned)
//  packet.data[8] = Button 3 Product Index (0-39, FF= Not assigned)
//  packet.data[9] = Button 4 Product Index (0-39, FF= Not assigned)
//  packet.data[10] = Button 5 Product Index (0-39, FF= Not assigned)
//  packet.data[11] = Button 6 Product Index (0-39, FF= Not assigned)
//  packet.data[12] = Button 7 Product Index (0-39, FF= Not assigned)
//  packet.data[13] = Button 8 Product Index (0-39, FF= Not assigned)
//  packet.data[14] = Button 9 Product Index (0-39, FF= Not assigned)
//  packet.data[15] = Button 10 Product Index (0-39, FF= Not assigned)
//  packet.data[16] = Dedicated Product Index Right 1(0-39, 0xFF = Not dedicated)
//  packet.data[17] = Dedicated Product Index Right 2(0-39, 0xFF = Not dedicated)
//  packet.data[18] = Dedicated Product Index Left 1(0-39, 0xFF = Not dedicated)
//  packet.data[19] = Dedicated Product Index Left 2(0-39, 0xFF = Not dedicated)
//  packet.data[20] = Split Vat (1= True(split), 0 = False(full))
//  packet.data[21] = Equipment type (0= Gas, 1= Electric, 2 = Propane)
//  packet.data[22] = Timer Updata Threshold (0 - 255 secs)
//  packet.data[23] = Device Part Number Length [4]
//  packet.data[24]...[27] = "LOV1"
//  packet.data[28] = Device Serial Number Length [9]
//  packet.data[29]...[37] = Device Serial Number (ex. "BH0710123")
//  packet.data[38] = Control Firmware Version Length [6]
//  packet.data[39]...[44] = Control Firmware Version String  (ex. "  P.51")
//  packet.data[45] = AIF Firmware Version Length [6]
//  packet.data[46]...[51] = AIF Firmware Version String  (ex. "  P.03")
//  packet.data[52],[53] = CRClo, CRChi
// -------------------------------------------------------------------------------------------

void getFryerConfigParameters( uint8_t * destPtr )
{
	// Display Language [3] - modbus packet location.
	*(destPtr+3) = getLanguage();
	
	// Display Units [4]
	*(destPtr+4) = getDegCPreference();
	
	// Audible Level [5]
	*(destPtr+5) = getSpeakerVolume();

	//  Button/product assignments go in packet data[6-15].
	getProductButtonAssignments(destPtr+6);	
	
	// Dedicated Product Index for Right side Tmr1 and Tmr2 [16-17]
	//  NOTE: Timer PAIRS are either both dedicated mode or both multi-prod mode
	//  Also: Internally, we dedicate to a BUTTON index (0..9), not a prod_idx.
	//        But the Lonworks gateway keeps track by Prod_num.
	*(destPtr+16) = *(destPtr+17) = getRightSideTimerPair(); 
	
	// Dedicated Product Index for Left side Tmr1 and Tmr2 [18-19]
	*(destPtr+18) = *(destPtr+19) = getLeftSideTimerPair(); 

	// Split Vat ? [20]
	*(destPtr+20) = getVatType(); 

	// Equipment Type [21]
	*(destPtr+21) = getFryerType();

	// Timer Update Threshold [22]
	*(destPtr+22) = getTmrUpdateThreshold();
	
	// Device Part Number Length [23] 
	*(destPtr+23) = 4;
	
	// Device Part Number String
	*(destPtr+24) = 'M'; //[24]
	*(destPtr+25) = 'O'; //[25]
	*(destPtr+26) = 'V'; //[26] 
	*(destPtr+27) = '1'; //[27]

	// Device Serial Number Length [28]
	*(destPtr+28) = getFryerSerialNumberSize();
	
	// Fryer Serial Number String [29-37] 9 characters.
	getFryerSerialNumberText(destPtr+29);
	
	//  >>> Software release text is now 8 chars + NUL, but we'll only send first 5 chars plus NUL
	//  (Not sure if Gateway would accept 8 chars or not -- originally was only 5 chars)
	//  mb_packet.data[38] = sizeof(software_release_text5); 
	*(destPtr+38) = 6; // [38]
	
	//  Control's Software Version [39-44] 6 characters.
	getControlSoftwareVersion(destPtr+39);
}	


void getRFryerMode( uint8_t * destPtr )
{
//  Summarize as one of four states: Filter, Boil-out, Off, or On     

	//  NOTE: Must test "Clean Out" first, since it is an oil_mgmt state in range first..last_action_state!
	if (right_vat.fryer_mode == fm_CLEAN_OUT_MODE) *destPtr = VS_BOIL_OUT;
	else if ((right_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
			(right_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) *destPtr = VS_FILTER;
	else if (right_vat.fryer_mode == fm_IDLE_MODE) *destPtr = VS_IDLE;	
	else if (right_vat.fryer_on_off_mode == fm_FRYER_OFF)  *destPtr = VS_OFF;  
	else *destPtr = VS_ON;	
}

void getLFryerMode( uint8_t * destPtr )
{
//  Summarize as one of four states: Filter, Boil-out, Off, or On     

	//  NOTE: Must test "Clean Out" first, since it is an oil_mgmt state in range first..last_action_state!
	if (left_vat.fryer_mode == fm_CLEAN_OUT_MODE) *destPtr = VS_BOIL_OUT;
	else if ((left_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
			(left_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) *destPtr = VS_FILTER;
	else if (left_vat.fryer_mode == fm_IDLE_MODE) *destPtr = VS_IDLE;	
	else if (left_vat.fryer_on_off_mode == fm_FRYER_OFF)  *destPtr = VS_OFF;  
	else *destPtr = VS_ON;	
}

uint8_t getRErrorCode( void )
{
	if ((right_vat.sys_err_code == 0) || (right_vat.sys_err_code > 99 )) return (0);
	else return (right_vat.sys_err_code);
}

uint8_t getLErrorCode( void )
{
	if ((left_vat.sys_err_code == 0) || (left_vat.sys_err_code > 99 )) return (0);
	else return (left_vat.sys_err_code);
}

void getROilTmp(uint8_t * destPtr)
{
uint16_t TempUInt16;
	
	TempUInt16 = right_vat.oil_tmp_f * 16;
	*destPtr = HIGH_BYTE(TempUInt16);
	*(destPtr+1) = LOW_BYTE(TempUInt16);
}

void getLOilTmp(uint8_t * destPtr)
{
uint16_t TempUInt16;
	
	TempUInt16 = left_vat.oil_tmp_f * 16;
	*destPtr = HIGH_BYTE(TempUInt16);
	*(destPtr+1) = LOW_BYTE(TempUInt16);
}

uint8_t getRFryingProductIndex(uint8_t index)
{
	if (right_side.cook_tmr[index].cook_state == CS_COOKING) return(right_side.cook_tmr[index].prod_idx);
	else return(0xFF);	
}	

uint8_t getLFryingProductIndex(uint8_t index)
{
	if (left_side.cook_tmr[index].cook_state == CS_COOKING) return(left_side.cook_tmr[index].prod_idx);
	else return(0xFF);	
}

void getRCookingTmr(uint8_t * destPtr, uint8_t index )
{
	if (right_side.cook_tmr[index].cook_state == CS_COOKING) 
	{
		*destPtr = HIGH_BYTE(right_side.cook_tmr[index].cooking_tmr.secs);
		*(destPtr+1) = LOW_BYTE(right_side.cook_tmr[index].cooking_tmr.secs);
	}
	else
	{
		*destPtr = *(destPtr+1) = 0;	
	}
}	

void getLCookingTmr(uint8_t * destPtr, uint8_t index )
{
	if (left_side.cook_tmr[index].cook_state == CS_COOKING) 
	{
		*destPtr = HIGH_BYTE(left_side.cook_tmr[index].cooking_tmr.secs);
		*(destPtr+1) = LOW_BYTE(left_side.cook_tmr[index].cooking_tmr.secs);
	}
	else
	{
		*destPtr = *(destPtr+1) = 0;	
	}
}

void getRVatCookCnt(uint8_t * destPtr)
{
	*destPtr = HIGH_BYTE(stats2.right_vat_cook_cnt);
	*(destPtr+1) = LOW_BYTE(stats2.right_vat_cook_cnt);
}	

void getLVatCookCnt(uint8_t * destPtr)
{
	*destPtr = HIGH_BYTE(stats2.left_vat_cook_cnt);
	*(destPtr+1) = LOW_BYTE(stats2.left_vat_cook_cnt);
}

void getUsageRVatFltrCnt(uint8_t * destPtr)
{	
	*destPtr = HIGH_BYTE(stats3.usage_right_vat_filtered_cnt);
	*(destPtr+1) = LOW_BYTE(stats3.usage_right_vat_filtered_cnt);
}	

void getUsageLVatFltrCnt(uint8_t * destPtr)
{	
	*destPtr = HIGH_BYTE(stats3.usage_left_vat_filtered_cnt);
	*(destPtr+1) = LOW_BYTE(stats3.usage_left_vat_filtered_cnt);
}

void getRVatDailyCookCnt(uint8_t * destPtr)
{
	*destPtr = HIGH_BYTE(stats2.day_right_vat_cook_cnt[tod_day_of_the_week]);
   *(destPtr+1) = LOW_BYTE(stats2.day_right_vat_cook_cnt[tod_day_of_the_week]);
}	

void getLVatDailyCookCnt(uint8_t * destPtr)
{
	*destPtr = HIGH_BYTE(stats2.day_left_vat_cook_cnt[tod_day_of_the_week]);
   *(destPtr+1) = LOW_BYTE(stats2.day_left_vat_cook_cnt[tod_day_of_the_week]);
}		
	
void getRVatDailyFltrCnt(uint8_t * destPtr)
{	
	*destPtr = HIGH_BYTE(stats3.day_right_vat_filtered_cnt[tod_day_of_the_week]);
	*(destPtr+1) = LOW_BYTE(stats3.day_right_vat_filtered_cnt[tod_day_of_the_week]);
}

void getLVatDailyFltrCnt(uint8_t * destPtr)
{	
	*destPtr = HIGH_BYTE(stats3.day_left_vat_filtered_cnt[tod_day_of_the_week]);
	*(destPtr+1) = LOW_BYTE(stats3.day_left_vat_filtered_cnt[tod_day_of_the_week]);
}	

void getRVatRecoveryTime(uint8_t * destPtr)
{
uint16_t TempUInt16;

	TempUInt16 = right_vat.last_recovery_test_secs & 0x7FFF;
	*destPtr = HIGH_BYTE(TempUInt16);	
	*(destPtr+1) = LOW_BYTE(TempUInt16);
}

void getLVatRecoveryTime(uint8_t * destPtr)
{
uint16_t TempUInt16;

	TempUInt16 = left_vat.last_recovery_test_secs & 0x7FFF;
	*destPtr = HIGH_BYTE(TempUInt16);	
	*(destPtr+1) = LOW_BYTE(TempUInt16);
}	

/*
uint8_t getRVatOilLevelStatus(void)
{
	if (right_vat.oil_level_status == ols_LOW) return (1); // non zero shows LOW
	else return(0);       // (else full or indeterminate)	
}	

uint8_t getLVatOilLevelStatus(void)
{
	if (left_vat.oil_level_status == ols_LOW) return (1); // non zero shows LOW
	else return(0);       // (else full or indeterminate)	
}

uint8_t getJIBOilLevelStatus(void)
{	
	if ( (aif_info.inp_status & aif_JIB_OIL_LOW) || (left_vat.jib_auto_fill_timeout) || 
		  (right_vat.jib_auto_fill_timeout) )
		return (1);  //non zero shows JIB Low
	else return(0);  //Normal (not low) 
}
*/
void getLivePowerTime(uint8_t * destPtr)
{
	// Stuff MSB to LSB into 4 successive bytes.
	*destPtr = (uint8_t)(stats1.pwr_live_secs>>24 & 0x000000FF); 			// MSB
	*(destPtr+1) = (uint8_t)(stats1.pwr_live_secs>>16 & 0x000000FF); 
	*(destPtr+2) = (uint8_t)(stats1.pwr_live_secs>>8 & 0x000000FF);
	*(destPtr+3) = (uint8_t)(stats1.pwr_live_secs & 0x000000FF);			// LSB
}	

uint8_t getLanguage( void )
{
	if      (sys3.language_code == LCODE_ENGLISH)         return (LA_ENGLISH);
	else if (sys3.language_code == LCODE_FRENCH)          return (LA_FRENCH);
	else if (sys3.language_code == LCODE_CANADIAN_FRENCH) return (LA_CANADIAN_FRENCH);
	else if (sys3.language_code == LCODE_SPANISH)         return (LA_SPANISH);
	else if (sys3.language_code == LCODE_PORTUGUESE)      return (LA_PORTUGUESE);
	else if (sys3.language_code == LCODE_GERMAN)          return (LA_GERMAN);
	else if (sys3.language_code == LCODE_SWEDISH)         return (LA_SWEDISH_UNOFFICIAL);
	else if (sys3.language_code == LCODE_RUSSIAN)         return (LA_RUSSIAN_UNOFFICIAL);
	else return (LA_ENGLISH);
}	

uint8_t getDegCPreference( void )
{
	if (sys3.deg_c_pref) return(UU_METRIC);
	else return(UU_ENGLISH);
}	

uint8_t getSpeakerVolume( void )
{
	if      (sys3.user_defined_spkr_vol == 0) return(AL_OFF);
	else if (sys3.user_defined_spkr_vol <= 2) return(AL_LOW);
	else if (sys3.user_defined_spkr_vol <= 4) return(AL_MED_LOW);
	else if (sys3.user_defined_spkr_vol <= 6) return(AL_MED);
	else if (sys3.user_defined_spkr_vol <= 8) return(AL_MED_HIGH);
	else return(AL_HIGH);	
}	

void getProductButtonAssignments(uint8_t * destPtr)
{
	*destPtr =  sys3.buttonToProductIdx[0];
	*(destPtr+1) =  sys3.buttonToProductIdx[1];
	*(destPtr+2) =  sys3.buttonToProductIdx[2];
	*(destPtr+3) =  sys3.buttonToProductIdx[3];
	*(destPtr+4) = sys3.buttonToProductIdx[4];
	*(destPtr+5) = sys3.buttonToProductIdx[5];
	*(destPtr+6) = sys3.buttonToProductIdx[6];
	*(destPtr+7) = sys3.buttonToProductIdx[7];
	*(destPtr+8) = sys3.buttonToProductIdx[8];
	*(destPtr+9) = sys3.buttonToProductIdx[9];
}	

uint8_t getRightSideTimerPair( void )
{	
	if ( sys3.right_side_tmr_mode == TM_DEDICATED )
		return(sys3.buttonToProductIdx[ sys3.right_side_dedicated_prod_btn_idx ]);
	else return(0xFF);   // not in dedicated mode
}

uint8_t getLeftSideTimerPair( void )
{	
	if ( sys3.left_side_tmr_mode == TM_DEDICATED )
		return(sys3.buttonToProductIdx[ sys3.left_side_dedicated_prod_btn_idx ]);
	else return(0xFF);   // not in dedicated mode
}

uint8_t getFryerType( void )
{
	if (sys1.fryer_type & ft_GAS) return(ET_GAS);
	else return(ET_ELECTRIC);
	//     else if (sys3.fryer_type == FRYER_OFP320) mb_packet.data[21] = ET_PROPANE;
}	
	
uint8_t getTmrUpdateThreshold( void )
{
	// Feature no longer used.
	// return (sys2.lc_timer_update_secs);
	return (5);			// old value was probably ~ 5 seconds.
}

uint8_t getFryerSerialNumberSize( void )
{
	return (sizeof( sys1.fryer_serial_num ));	
}

void getFryerSerialNumberText(uint8_t * destPtr)
{	
	*destPtr     = sys1.fryer_serial_num[0];
	*(destPtr+1) = sys1.fryer_serial_num[1];
	*(destPtr+2) = sys1.fryer_serial_num[2];
	*(destPtr+3) = sys1.fryer_serial_num[3];
	*(destPtr+4) = sys1.fryer_serial_num[4];
	*(destPtr+5) = sys1.fryer_serial_num[5];
	*(destPtr+6) = sys1.fryer_serial_num[6];
	*(destPtr+7) = sys1.fryer_serial_num[7];
	*(destPtr+8) = sys1.fryer_serial_num[8];	
}  

void getControlSoftwareVersion(uint8_t * destPtr)
{	
	*destPtr     = software_release_text8[0];
	*(destPtr+1) = software_release_text8[1];
	*(destPtr+2) = software_release_text8[2];
	*(destPtr+3) = software_release_text8[3];
	*(destPtr+4) = software_release_text8[4];
	*(destPtr+5) = 0;   //  null
}

/*
uint8_t getAIFFirmwareVersionSize( void )
{
	return (sizeof(aif_software_release_text5));
}

void getAIFFirmwareVersion(uint8_t * destPtr)
{
	*destPtr     = aif_software_release_text5[0];    // 'A'
	*(destPtr+1) = aif_software_release_text5[1];    // 'I'
	*(destPtr+2) = aif_software_release_text5[2];    // 'F'
}

void getAIFSoftwareVersion(uint8_t * destPtr)
{
	if ( aif_info.aif_software_version <= 9 )
	{
		*destPtr = aif_software_release_text5[3];    // '-'
		*(destPtr+1) = '0' + aif_info.aif_software_version;  //  '0' .. '9'
	}
	else 
	{
		put_ptr = (char*)destPtr;
		put_2dig( aif_info.aif_software_version, ZBLANK_NO );
	}
	*(destPtr+2) = aif_software_release_text5[5];    //  (null terminator)
}	
*/
	

	
void getProductData(uint8_t * destPtr, uint8_t prodIndex)
{
uint16_t TempUInt16;

	// Name.
	*destPtr = prod[prodIndex].name[0];
	*(destPtr+1) = prod[prodIndex].name[1];
	*(destPtr+2) = prod[prodIndex].name[2];
	*(destPtr+3) = prod[prodIndex].name[3];
	*(destPtr+4) = prod[prodIndex].name[4];
	*(destPtr+5) = prod[prodIndex].name[5];
	*(destPtr+6) = prod[prodIndex].name[6];
	*(destPtr+7) = prod[prodIndex].name[7];	

	// Name abbreviation.
	*(destPtr+8) = prod[prodIndex].abbrev[0];
	*(destPtr+9) = prod[prodIndex].abbrev[1];
	*(destPtr+10) = prod[prodIndex].abbrev[2];
	*(destPtr+11) = 0;

#ifdef COOK_INTERVALS_SUPPORTED
    // Add in product interval 1's cook temperature and time setpoint(s).
	// Cook time.
	*(destPtr+12) = HIGH_BYTE(prod[prodIndex].intvl[0].secs);
	*(destPtr+13) = LOW_BYTE(prod[prodIndex].intvl[0].secs);

	// Vat Set Temperature
	TempUInt16 = prod[prodIndex].intvl[0].oil_tmp_setpt_f * 16;
	*(destPtr+14) = HIGH_BYTE(TempUInt16);
	*(destPtr+15) = LOW_BYTE(TempUInt16);
#else
	// Cook time.
	*(destPtr+12) = HIGH_BYTE(prod[prodIndex].cook_secs);
	*(destPtr+13) = LOW_BYTE(prod[prodIndex].cook_secs);
	
	// Vat Set Temperature
	TempUInt16 = prod[prodIndex].oil_tmp_setpt_f * 16;
	*(destPtr+14) = HIGH_BYTE(TempUInt16);
	*(destPtr+15) = LOW_BYTE(TempUInt16);
#endif

	// Duty Time 1 (seconds)
	*(destPtr+16) = HIGH_BYTE(prod[prodIndex].alarm[0].secs);
	*(destPtr+17) = LOW_BYTE(prod[prodIndex].alarm[0].secs);

	// Duty Time 2 (seconds)
	*(destPtr+18) = HIGH_BYTE(prod[prodIndex].alarm[1].secs);
	*(destPtr+19) = LOW_BYTE(prod[prodIndex].alarm[1].secs);
	
	// Duty Time 3 (seconds)
	*(destPtr+20) = 0;	//  >>> UNUSED (we only have 2 duty alarms)
	*(destPtr+21) = 0;
	
	// Duty Time 4 (seconds)
	*(destPtr+22) = 0;	//  >>> UNUSED (we only have 2 duty alarms)
	*(destPtr+23) = 0;

	// Quality Time (seconds) 
	*(destPtr+24) = HIGH_BYTE(prod[prodIndex].quality_secs);
	*(destPtr+25) = LOW_BYTE(prod[prodIndex].quality_secs);

	// Auto Acknowledge Audio (user has to respond to alarms...)
	// We have removed the option to not have the user respond to alarms
	// So therefore, we can just put out 0's here....
	*(destPtr+26) = 0;
	*(destPtr+27) = 0;
	*(destPtr+28) = 0;
	*(destPtr+29) = 0;

	// Stretch Time (Load Compensation)
	*(destPtr+30) = prod[prodIndex].load_comp;

	// Proportional Control Factor
	*(destPtr+31) = prod[prodIndex].cooking_pc_factor;

	// Load Anticipation Time
	*(destPtr+32) = prod[prodIndex].load_anticip_secs;

	// Load Compensation Ref Temp
#ifdef COOK_INTERVALS_SUPPORTED
    // Use product's interval 1's cook temperature setpoint to calculate load comp. reference.
	TempUInt16 = (prod[prodIndex].intvl[0].oil_tmp_setpt_f + prod[prodIndex].load_comp_ofs_f) * 16;
#else
	TempUInt16 = (prod[prodIndex].oil_tmp_setpt_f + prod[prodIndex].load_comp_ofs_f) * 16;
#endif
	*(destPtr+33) = HIGH_BYTE(TempUInt16);
	*(destPtr+34) = LOW_BYTE(TempUInt16);	

	
	// AIF Enable
	*(destPtr+35) = (prod[prodIndex].product_flags & PRODUCT_FLAG_AIF_DISABLE) ? TRUE : FALSE;
}

prod_type * getProductAddress (uint8_t prodIndex)
{
	return (&prod[prodIndex]);
}	
	
void getGlobalFilterSettings( uint8_t * destPtr )
{
	// Filter Time:      ---  G L O B A L   V A L U E !  ---
	// (Originally this was a per-product parameter.  Now it is a global value.
	//  So every time we send a product record, we will send the global "sys" value.)
	*destPtr = HIGH_BYTE(sys3.global_filter_time);
	*(destPtr+1) = LOW_BYTE(sys3.global_filter_time);
	
	// Filter cycles:    ---  G L O B A L   V A L U E !  ---
	// (Originally this was a per-product parameter.  Now it is a global value.
	//  So every time we send a product record, we will send the global "sys" value.)
	*(destPtr+2) = HIGH_BYTE(sys3.global_filter_cycles);
	*(destPtr+3) = LOW_BYTE(sys3.global_filter_cycles);
}	

uint8_t GetTimer (cook_tmr_type * c_tmr_ptr)
{
	if (c_tmr_ptr == &left_side.cook_tmr[0]) return (VP_LEFT1);
	else if (c_tmr_ptr == &left_side.cook_tmr[1]) return (VP_LEFT2);
	else if (c_tmr_ptr == &right_side.cook_tmr[0]) return (VP_RIGHT1);
	else return (VP_RIGHT2);	
}	


// ********************************************************************************************************
// Validation routines:
// ********************************************************************************************************

// --------------------------------------------------------------------------------------------------------
// RangeCheckProductValues
//
//  ----- R e c e i v e d   P a c k e t -----
//  packet.data[0] = slave address (my address)
//  packet.data[1] = function 53 (hex) = set vat menu configuration
//  packet.data[2] = Byte Count NUM_VAT_MENU_BYTES = 0x29 [41]
//  packet.data[3] = Product Index (0-39)
//  packet.data[4]...[11] = Display Name (fixed length string padded with zeroes)
//  packet.data[12]..[15] = Abbreviated Name (fixed length string padded with zeroes)
//  packet.data[16],[17] = Cook Time (seconds)
//  packet.data[18],[19] = Vat Set Temperature
//  packet.data[20],[21] = Duty 1 Time (seconds)
//  packet.data[22],[23] = Duty 2 Time (seconds)
//  packet.data[24],[25] = Duty 3 Time (seconds)
//  packet.data[26],[27] = Duty 4 Time (seconds)
//  packet.data[28],[29] = Quality Time (seconds)
//  packet.data[30] = Auto-Acknowledge Audio1 (1=TRUE, 0=FALSE)
//  packet.data[31] = Auto-Acknowledge Audio2 (1=TRUE, 0=FALSE)
//  packet.data[32] = Auto-Acknowledge Audio3 (1=TRUE, 0=FALSE)
//  packet.data[33] = Auto-Acknowledge Audio4 (1=TRUE, 0=FALSE)
//  packet.data[34] = Stretch Time (Load Compensation) (0-20)
//  packet.data[35] = Proportional Control Factor (0-50)
//  packet.data[36] = Load Anticipation Time (0-90 seconds)
//  packet.data[37,38] = Load Compensations Reference Temp
//  packet.data[39] = AIF Enable (0- no auto filter, 1 - filter when count reached)
//  packet.data[40],[41] = Filter Time  (seconds between cook cycles to allow filter prompt to be given 
//  packet.data[42],[43] = Filter Cycles
//  packet.data[44],[45] = CRClo, CRChi
//
// valuePtr - The packet's starting address (packet.data[0]) is passed to this function.
// --------------------------------------------------------------------------------------------------------

uint8_t RangeCheckProductValues( uint8_t * valuePtr )
{
	uint8_t packetError;

	// accept all characters here for names and abbreviations....they will be massaged later... [4-15]

	// Cook Time (max cook time is 99:59) [16-17]
	if (valueOutOfRange((valuePtr+16), 0)) packetError = 16;

	// Vat Temp (Max of 380°F....380*16 = 6080) or if temp has a fractional part, show error [18-19]
	if (tmpOutOfRange(valuePtr+18)) packetError = 18;

	// Duty Time 1 (max cook time is 99:59) [20-21]
	if (valueOutOfRange((valuePtr+20), 0)) packetError = 20;

	// Duty Time 2 (max cook time is 99:59) [22-23]
	if (valueOutOfRange((valuePtr+22), 0)) packetError = 22;

	// Duty Time 3 (max cook time is 99:59)   >>> Not Used: Only have 2 duty times now [24-25]
	//  if (valueOutOfRange((valuePtr+24), 0)) packetError = 24;

	// Duty Time 4 (max cook time is 99:59)   >>> Not Used: Only have 2 duty times now [26-27]
	//  if (valueOutOfRange((valuePtr+26), 0)) packetError = 26;

	// Quality Time (max cook time is 99:59) [28-29]
	if (valueOutOfRange((valuePtr+28), 1)) packetError = 28;

	// Auto Acknowledge Audio 1 (TRUE or FALSE) [30]
	if ((*(valuePtr+30) != TRUE) && (*(valuePtr+30) != FALSE)) packetError = 30;

	// Auto Acknowledge Audio 2 (TRUE or FALSE) [31]
	if ((*(valuePtr+31) != TRUE) && (*(valuePtr+31) != FALSE)) packetError = 31;

	// Auto Acknowledge Audio 3 (TRUE or FALSE) [32]
	if ((*(valuePtr+32) != TRUE) && (*(valuePtr+32) != FALSE)) packetError = 32;

	// Auto Acknowledge Audio 4 (TRUE or FALSE) [33]
	if ((*(valuePtr+33) != TRUE) && (*(valuePtr+33) != FALSE)) packetError = 33;

	// Load Compensation (max 20) [34]
	if (byteValueOutOfRange(*(valuePtr+34), 0)) packetError = 34;

	// Proportional Control Factor (max 50) [35]
	if (byteValueOutOfRange(*(valuePtr+35), 1)) packetError = 35;

	// Load Antipation Time (max 90) [36]
	if (byteValueOutOfRange(*(valuePtr+36), 2)) packetError = 36;

	// Load Comp. Reference Temp (setpoint - 50) min.
	// Pass in the vat temperature address [18] and the load compensation reference temperature address [37].
	// NOTE:  Both temperatures are 16 bits in size.
	if (loadCompRefTmpOutOfRange((valuePtr+18), (valuePtr+37))) packetError = 37;

	// AIF Enable [39]         
	if ((*(valuePtr+39) != TRUE) && (*(valuePtr+39) != FALSE))  packetError = 39;

	// Filter Time [40-41]
	// if (valueOutOfRange((valuePtr+40), 0)) packetError = 40;

	// Filter Cycles [42-43]
	if (valueOutOfRange((valuePtr+42), 2)) packetError = 42;		

	return (packetError);
}	



// Looks at pointed to 16 bit value with MSB at *valuePtr and LSB at *(valuePtr+1) and determines if value
// is greater than max. parameter.
// paramType:  0-cook max time, 1 - quality max time, 2 - max. filter cycles.
uint8_t valueOutOfRange	(uint8_t * valuePtr, uint8_t paramType)
{
	if ((paramType == 0) && ((uint16_t)((*valuePtr)<<8) + *(valuePtr+1)) > max_cook_secs ) return (TRUE);
	else if ((paramType == 1) && ((uint16_t)((*valuePtr)<<8) + *(valuePtr+1)) > max_cook_secs ) return (TRUE);
	else if ((paramType == 2) && ((uint16_t)((*valuePtr)<<8) + *(valuePtr+1)) > max_filter_cycles ) return (TRUE);
	else return (FALSE);
}	

uint8_t byteValueOutOfRange (uint8_t value, uint8_t paramType)
{
	if ((paramType == 0) && (value > max_load_comp)) return (TRUE);	
	else if ((paramType == 1) && (value > max_cooking_pc_factor)) return (TRUE);	
	else if ((paramType == 2) && (value > max_load_anticip_secs)) return (TRUE);	
	else return (FALSE);
}	

// Looks at pointed to 16 bit value with MSB at *valuePtr and LSB at *(valuePtr+1) and determines if value 
// is greater than max. set point or if any fractional bits are seen (bottom 4 bits are expected to be 0).
uint8_t tmpOutOfRange (uint8_t * valuePtr)
{
uint16_t tempWord;
	
	tempWord = ((uint16_t)((*valuePtr)<<8) + *(valuePtr+1));
	if ( ( tempWord > (max_setpt_tmp_f * 16) ) ||  ((tempWord % 16) != 0) )	return (TRUE);
	else return (FALSE);
}	

// Returns TRUE if load comp reference temperature is out of range or if it has non zero fractional bits.
uint8_t loadCompRefTmpOutOfRange (uint8_t * vatTmpPtr, uint8_t * loadCompRefTmpPtr )
{
uint16_t vatTmp;
uint16_t loadCompRefTmp;

	vatTmp = ((uint16_t)((*vatTmpPtr)<<8) + *(vatTmpPtr+1));
	loadCompRefTmp = ((uint16_t)((*loadCompRefTmpPtr)<<8) + *(loadCompRefTmpPtr+1));
	
	// If load comp has non zero fractional bits (b3-b0) or load comp value out of range.
	if ((loadCompRefTmp%16 != 0) || ((vatTmp - loadCompRefTmp)/16 > max_load_comp_ofs_f)) return (TRUE);
	else return (FALSE);
}	

 


// --------------------------------------------------------------------------------------------------------
// Set routines:
// --------------------------------------------------------------------------------------------------------

// --------------------------------------------------------------------------------------------------------
// setGlobalFilterValues - pass the first address of 4 bytes of data.
// So address,adress+1 = MSB, LSB of global filter time.
// address+2, address+3 = MSB, LSB of global filter cycles.
// --------------------------------------------------------------------------------------------------------
	
void setGlobalFilterValues(uint8_t * destPtr)
{
	uint8_t sys3_changed;	
	uint16_t tempUInt16;

	//   - - - - - -  G L O B A L   S Y S   P A R A M E T E R S  - - - - - -
	//  We have a couple parameters which were originally going to be
	//  "per product" settings, but now are Global settings.  These values
	//  need to be sent to the "sys" record.
	sys3_changed = FALSE;

	// Filter Time:      ---  G L O B A L   V A L U E !  ---
	// (Originally this was a per-product parameter.  Now it is a global value.
	//  So every time we rcv a product record, we will set the global "sys" value.)

	tempUInt16 = (uint16_t)((*destPtr)<<8) + *(destPtr+1);
	if ( sys3.global_filter_time != tempUInt16 )
	{
		sys3.global_filter_time = tempUInt16;
		sys3_changed = TRUE;
	}
	// Filter cycles:    ---  G L O B A L   V A L U E !  ---
	// (Originally this was a per-product parameter.  Now it is a global value.
	//  So every time we rcv a product record, we will set the global "sys" value.)
	tempUInt16 = (uint16_t)((*(destPtr+2))<<8) + *(destPtr+3);
	if ( sys3.global_filter_cycles != tempUInt16 )
	{
		sys3.global_filter_cycles = tempUInt16;
		sys3_changed = TRUE;
	}

	//  If either of the two above fields changed, we need to update the
	//  sys record checksum, indicate that it needs to be saved, etc.
	if ( sys3_changed ) finish_sys3_edit_and_save( 3*16 );
}	
	
void setProductRecord(prod_type* newProductRecordPtr, uint8_t prodIndex)
{
	// Get the new product record and copy over to the selected product record in ram.
	prod[prodIndex] = *newProductRecordPtr;
	// Calculate CRC and trigger save to eeprom.
	finish_prod_edit_and_save( prodIndex );
}	



void setLanguage(uint8_t * language)
{
	if      (*language == LA_ENGLISH)            sys3.language_code = LCODE_ENGLISH;
	else if (*language == LA_FRENCH)             sys3.language_code = LCODE_FRENCH;
	else if (*language == LA_CANADIAN_FRENCH)    sys3.language_code = LCODE_CANADIAN_FRENCH;
	else if (*language == LA_SPANISH)            sys3.language_code = LCODE_SPANISH;
	else if (*language == LA_PORTUGUESE)         sys3.language_code = LCODE_PORTUGUESE;
	else if (*language == LA_GERMAN)             sys3.language_code = LCODE_GERMAN;
	else if (*language == LA_SWEDISH_UNOFFICIAL) sys3.language_code = LCODE_SWEDISH;
	else if (*language == LA_RUSSIAN_UNOFFICIAL) sys3.language_code = LCODE_RUSSIAN;
	else sys3.language_code = LCODE_ENGLISH;      //  Else if we don't support it, use English	
}	

void setDegCPreference(uint8_t * degCPref)
{
	sys3.deg_c_pref = *degCPref; 
}	

void setSpeakerVolume(uint8_t * volume)
{
	if (*volume == AL_OFF)           sys3.user_defined_spkr_vol = 0;
	else if (*volume == AL_LOW) // value = 1 or 2.
	{	
		// Leave value unchanged if already in range.
		if (sys3.user_defined_spkr_vol != 1) sys3.user_defined_spkr_vol = 2;
	}
	else if (*volume == AL_MED_LOW)  // value = 3 or 4.
	{
		if (sys3.user_defined_spkr_vol != 3) sys3.user_defined_spkr_vol = 4;
	}
	else if (*volume == AL_MED)  // value = 5 or 6.    
	{
		if (sys3.user_defined_spkr_vol != 5) sys3.user_defined_spkr_vol = 6;
	}
	else if (*volume == AL_MED_HIGH) // value = 7 or 8.
	{
		if (sys3.user_defined_spkr_vol != 7) sys3.user_defined_spkr_vol = 8;
	}	
	else sys3.user_defined_spkr_vol = SPKR_MAX_VOL;
}

void setProductButtonAssignments(uint8_t * assignment)
{
	sys3.buttonToProductIdx[0] = *assignment;
	sys3.buttonToProductIdx[1] = *(assignment+1);
	sys3.buttonToProductIdx[2] = *(assignment+2);
	sys3.buttonToProductIdx[3] = *(assignment+3);
	sys3.buttonToProductIdx[4] = *(assignment+4);
	sys3.buttonToProductIdx[5] = *(assignment+5);
	sys3.buttonToProductIdx[6] = *(assignment+6);
	sys3.buttonToProductIdx[7] = *(assignment+7);
	sys3.buttonToProductIdx[8] = *(assignment+8);
	sys3.buttonToProductIdx[9] = *(assignment+9);
}

void setRightSideTimerPair (uint8_t * tmrMode, uint8_t prodBtnIdx )
{
	//  Right side timer pair
	if ( *tmrMode == 0xFF )
	{
		sys3.right_side_tmr_mode = TM_MULTI;
		//  (leave our sys3.right_side_dedicated_prod_btn_idx value unchanged)
	}
	else 
	{
		sys3.right_side_tmr_mode = TM_DEDICATED;
		sys3.right_side_dedicated_prod_btn_idx = prodBtnIdx;
	}
}
		
void setLeftSideTimerPair (uint8_t * tmrMode, uint8_t prodBtnIdx)
{
	//  Left side timer pair
	if ( *tmrMode == 0xFF )
	{
		sys3.left_side_tmr_mode = TM_MULTI;
		//  (leave sys3.left_side_dedicated_prod_btn_idx value unchanged)
	}
	else 
	{
		sys3.left_side_tmr_mode = TM_DEDICATED;
		sys3.left_side_dedicated_prod_btn_idx = prodBtnIdx;
	}	
}

void setVatType (uint8_t * vatType)		
{
	if (*vatType == 1) 
		BIT_SET(sys1.fryer_type, ft_SPLIT_VAT);
	else  BIT_CLEAR(sys1.fryer_type, ft_SPLIT_VAT);
}

void setFryerType(uint8_t * fryerType)
{		
	if ( (*fryerType == ET_GAS) || (*fryerType == ET_PROPANE) ) 
		BIT_SET( sys1.fryer_type, ft_GAS );
	else BIT_CLEAR( sys1.fryer_type, ft_GAS );
}

void setTmrUpdateThreshold(uint8_t * tmrThreshold)
{
	// Feature no longer used.
	//	sys2.lc_timer_update_secs = *tmrThreshold;
}	



void setupWinkDisplay (void)
{	
	tmp_info_disp_tmr = 60 * 16;       //  60 second hang time, unless canceled by user
	tmp_info_disp_code = 99;
	tmp_info_latched_on = FALSE;
	chirp();		
}

void setFryerCfg(uint8_t * firstAddressInPacketPtr, uint8_t * rightSideProdBtnPtr, 
					  uint8_t * leftSideProdBtnPtr)
{
	setLanguage(firstAddressInPacketPtr+3);
	// Display Units
	setDegCPreference(firstAddressInPacketPtr+4);
	setSpeakerVolume(firstAddressInPacketPtr+5);

	// Button/Product Assignment.  Function sets 10 values from packet data[6]-data[15]. 
	setProductButtonAssignments(firstAddressInPacketPtr+6);

	//  NOTE: Timer PAIRS are either both dedicated mode or both multi-prod mode.
	//  This comm packet was originally set up to have individual dedication for
	//  each button, so we will use the Tmr1 info for each side and ignore Tmr2.

	//  NOTE: Gateway sends us PROD NUM, but we dedicate to BTN NUM!
	//  Validation code above already assured that prod_idx is in btn assign.

	// setLRSideTimerPair:
	// First parameter:  timer mode/product number.
	// Second parameter:  button number (that product is assigned to). 
	// The application needs a button index value (0-9) passed as the second parameter.
	// Products (0-39) are assigned to buttons (0-9).  Since the gateway sends us a product number,
	// the code must search through the product button assignment array and find the location of that 
	// product number in the product button assignment array.  

	setRightSideTimerPair (firstAddressInPacketPtr+16, rightSideProdBtnPtr - (firstAddressInPacketPtr+6)); 
	//  modbus.packet.data[17] not used -- was right-side tmr2 dedicated prod num
	setLeftSideTimerPair (firstAddressInPacketPtr+18, leftSideProdBtnPtr - (firstAddressInPacketPtr+6)); 
	//  modbus.packet.data[19] not used -- was left-side tmr2 dedicated prod num

	// Split/Full Vat
	setVatType(firstAddressInPacketPtr+20);		

	// Equipment Type (gas or electric fryer).
	setFryerType(firstAddressInPacketPtr+21);

	// Timer Update Threshold
	setTmrUpdateThreshold(firstAddressInPacketPtr+22);

	/*  Calculate the new checkvalue.  */
	finish_sys1_edit_and_save(0);  // save immediately
	finish_sys2_edit_and_save(0);  // save immediately
	finish_sys3_edit_and_save(0);  // save immediately
}	
