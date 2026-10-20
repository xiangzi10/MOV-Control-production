/* *********************************************************************** */
/*                                                                         */
/*                          S y s P a r m s . C                            */
/*                                                                         */
/*  This file also declares all "checksum protected" system settings --    */
/*  like DegC/DegF preference, programmed volume and tone settings,        */
/*  calibration data, etc., and provides routines for their management     */
/*  (fetch from and save into eeprom, validate checksum, etc).             */
/* *********************************************************************** */

#include "MyDefs.h"

#include "GPTimer3_public.h"
#include "GPTimer5_public.h"
#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"
#include "Watchdog_public.h"

#include "ActivityLog.h"
#include "Analog.h"			// init_rtd_calib_data(), bad_rtd_calib_data().
#include "CookMode.h"
#include "DefXXXXX.h"    /*  Default and customized settings, etc.  */
#include "DigInp.h"
#include "eeFileIo.h"
#include "Errors.h"
#include "filter.h" 
#include "fryrmode.h"
#include "LegacyMain.h"
#include "Misc.h"
#include "mvcMovCom.h"
#include "om_OilMgmt.h"
#include "OutpCtrl.h"
#include "Products.h"    /*  Needed for stats.H...  */
#include "Prog.h"
#include "PuIntro.h"
#include "pw_Passwords.h"
#include "SpkrCtrl.h"
#include "Stats.h"
#include "SysParms.h"


// Variables:

//  s y s 1 ,   s y s 2 ,   s y s 3
//  These are the data structures that hold the system calibration and configuration
//  settings, passwords, operating language, temp units, filter parameters, etc.
//  Note: init/default values are defined as constants in the DefXXXXX.C files.

uint8_t sys_settings_available;    //  Set FALSE at pwr up.  Set TRUE during pwr up
                                        	//  sequence after we've loaded sys records into RAM
sys1_type  sys1 __attribute__((section(".battBup_noinit")));
sys2_type  sys2 __attribute__((section(".battBup_noinit")));
sys3_type  sys3 __attribute__((section(".battBup_noinit")));

//  s y s X _ s t a t u s
//  These flags indicate if the sysX record has been updated and needs to be saved to 
//  eeprom, or the sysX record has faded out or been trashed out and needs to be read
//  in again from eeprom.
uint8_t  sys1_status __attribute__((section(".battBup_noinit")));
uint8_t  sys2_status __attribute__((section(".battBup_noinit")));
uint8_t  sys3_status __attribute__((section(".battBup_noinit")));

#define SS_OK             0
#define SS_NEED_TO_FETCH  1
#define SS_FETCHING       2        //  Currently reading from eeprom
#define SS_NEED_TO_SAVE   3
#define SS_SAVING         4        //  Currently writing to eeprom

#define SS_MAX_VALUE      4

uint8_t	sys_record_vat_config_item_changed __attribute__((section(".battBup_noinit")));
uint8_t sys_save_delay_tmr_16hz __attribute__((section(".battBup_noinit")));

uint8_t  sys_validity_check_tmr_16hz;
#define  SYS_VALIDITY_CHECK_16THS  (16)

uint8_t  sys_data_total_loss_yn __attribute__((section(".battBup_noinit")));


/*  T E X T   a n d   M E S S A G E S  */

//  M e l t   C y c l e   O p t i o n s
//  NOTE:  This one is really strange.  Originally, I had "0.NONE", "1.LIQ", and "2.SOLID".  
//  Later, we eliminated the "no melt" option, so I kept "1.LIQ" and changed the solid option to "0.SOLID".
//  A long time ago I changed almost all of these settings to be 1-based to the user, even though they
//  are actually 0-based internally.  However, I never changed the melt cycle settings.
//  I just recently noticed (April 26, 2000) that the OFG/OFE manual indicated the Melt settings
//  were "1.LIQ" and "2.SOLID", so I've changed these here to match.  The oddity here is that an
//  internal setting of sys.melt_cycle_select == 0 is actually the "2.SOLID" option, while a value
//  of 1 is actually the "1.LIQ" option.  On most of these other settings, the user values are
//  "1.XXX", "2.YYY", "3.ZZZ", while the internal settings are 0 = xxx, 1 = yyy, 2 = zzz.)
const char melt_cycle_options_text8[MCO_MAX_VALUE+1][9] =
               { "2.SOLID ",  "1.LIQUID" };

// DAYLIGHT SAVING TIME

// NOTE: These are normally 9 characters wide (on C8000) but reduced to 8 chars here.
// These should be displayed with the decimal point on after the first digit.
const char* const sysDstTextPtrs[DST_MAX_VALUE+1] =
{
	[DST_OFF] = 			"1OFF",
	[DST_USA] = 			"2USA/CAN",
	[DST_EUROPE] = 		"3EUROPE",
	[DST_MEXICO] =			"4MEXICO",
	[DST_AUSTRALIA] =		"5AUSTRAL",
	[DST_NEW_ZEALAND] =	"6NEWZLND",
	[DST_CHILE] = 			"7CHILE",
};
const uint8_t  sysAutoDstTextWidth = 8;    	//  Longest option is 8 characters

#define TEXT_FOR_UNKNOWN_VALUE ("??" "??")	// Equiv to "????". Avoid triglyph problems, ie "??x" chars.



const char sys_world_zone_text8[wz_MAX_VALUE+1][9] =
               { "USA     ",  "EUROPE  ", "CHINA   ", "OTHER   " };



//------------------------------------------------------------------------------------------------------
// getAutoDstText( dstCode )
//
// Returns a pointer to a null-terminated text string that describes the indicated Daylight Saving Time
// code in the currently-selected operating language, as indicated by the global "dstCode" variable.
// If the dstCode is invalid, a pointer to a generic "unknown" text ("????") is returned.
//------------------------------------------------------------------------------------------------------
const char * getAutoDstText(uint8_t dstCode)
{
	const char * 	textPtr;

	// Only English is currently supported.  We will need to rewrite this when mult languages supported.
	if (dstCode > DST_MAX_VALUE)
	{
		textPtr = TEXT_FOR_UNKNOWN_VALUE;			// Invalid option index passed here: return "?????".
	}
	else
	{
		textPtr = sysDstTextPtrs[dstCode];
	}

	return textPtr;
}



/*---------------------------------------------------------------------------------------
 *  c a l c d _ s y s X _ s e t t i n g s _ c h e c k v a l u e
 *
 *  This routine calculates the checkvalue for the ram-based "sys" system settings record
 *  and returns the calculated value to the caller.  This routine DOES NOT install the
 *  checkvalue into the sys record.
 *
 *  The "checkvalue" field must always be the FIRST field (word) in the sys record.  This
 *  routine uses a byte pointer to calculate the checkvalue of individual bytes in the 
 *  record starting 2 bytes after the start of the record, up to the end of the record.
 *-------------------------------------------------------------------------------------*/
uint16_t calcd_sys1_checkvalue( sys1_type *sys1_record_ptr )
     {
     //  Skip the sys.chkvalue field by starting 2 bytes past the start of the record
     return(  calcd_checkvalue( ((uint8_t*)sys1_record_ptr)+2, sizeof(sys1_type)-2 )  );
     }

uint16_t calcd_sys2_checkvalue( sys2_type *sys2_record_ptr )
     {
     //  Skip the sys.chkvalue field by starting 2 bytes past the start of the record
     return(  calcd_checkvalue( ((uint8_t*)sys2_record_ptr)+2, sizeof(sys2_type)-2 )  );
     }

uint16_t calcd_sys3_checkvalue( sys3_type *sys3_record_ptr )
     {
     //  Skip the sys.chkvalue field by starting 2 bytes past the start of the record
     return(  calcd_checkvalue( ((uint8_t*)sys3_record_ptr)+2, sizeof(sys3_type)-2 )  );
     }



// --------------------------------------------------------------------------------------
//  f i n i s h _ s y s _ e d i t _ a n d _ s a v e
//
//  This routine is called when some routine (ie here, config mode, tech mode...) has 
//  just changed the value of a parameter in the "sys" system settings record.  This 
//  routine "finishes" the edit by taking care of calculating a new checkvalue, and 
//  setting the sys_status is set to "NEED TO SAVE".
//
//  The "save delay" timer is a convenience that allows the actual eeprom write operation
//  to be held off for a brief time when further changes are likely in the very near 
//  future.  This avoids unnecessary writes to the eeprom chip, which can only perform a
//  limited number of write cycles before wearing out.
//
//  For example, if the user is incrementing the "idle setpoint temperature", the special
//  program mode routine will increment the setting and call this "finish_edit" routine
//  for every single increment -- perhaps 4 to 8 times per second if the user is holding
//  down the UP button and auto-repeating the increment.  By taking advantage of the 
//  "save delay" timer, however, the programming routine essentially says "I need you to
//  save the sys record to eeprom, but wait until the user has stopped making changes for
//  at least X seconds to do it".  So rather than writing to the eeprom 10 times as the
//  value is incremented from 250 to 300 (by 5's), the sys mgr only writes to eeprom 1 
//  time -- 3 seconds (or whatever) after the user has hit 300 and stopped making further
//  changes.
//
//  If an immediate save is required, the caller can simply specify "0" for a save delay.
//  This would be appropriate during initialize operations, or mfg mode, error recovery,
//  etc.  Note that the save is not actually performed in this routine.
// --------------------------------------------------------------------------------------

void finish_sys1_edit_and_save( uint8_t save_delay_16ths )
{
	//  Insert a "dummy" value for the checksum.  Sys Mgr will calculate a real
	//  checkvalue just before writing to eeprom.  If we are making changes in Sp Prog
	//  mode, for example, and more changes are likely, this might save us from wasting
	//  a bunch of time on checkvalue calculations, in the same way that the save delay
	//  keeps us from wasting eeprom writes.  Otherwise, we would do 10 chksum calcs
	//  if incementing Idle Tmp from 250 to 300 (by 5's).  With placeholder, we only
	//  calculate once -- when delay tmr expires and we are ready to write to eeprom.
	sys1.checkvalue = CHECKVALUE_PLACEHOLDER;

	//  Need to write the updated record to EEPROM...
	sys1_status = SS_NEED_TO_SAVE;

	//  Request that the save isn't actually performed until the specified delay
	//  expires.  If another edit is performed before the delay timer counts down to 0,
	//  then we will have saved an eeprom write operation.
	sys_save_delay_tmr_16hz = save_delay_16ths;

	//  If internal memory card is missing or non-responsive, signal a fresh error message.
	if ( eeSdMemoryCardReady == FALSE )
	{
		ee_eeprom_card_error_yna = YN_YES;
	}	  
}

void finish_sys2_edit_and_save( uint8_t save_delay_16ths )
{
	//  See comments above
	sys2.checkvalue = CHECKVALUE_PLACEHOLDER;
	sys2_status = SS_NEED_TO_SAVE;
	sys_save_delay_tmr_16hz = save_delay_16ths;

	//  If internal memory card is missing or non-responsive, signal a fresh error message.
	if ( eeSdMemoryCardReady == FALSE )
	{
		ee_eeprom_card_error_yna = YN_YES;
	}
}

void finish_sys3_edit_and_save( uint8_t save_delay_16ths )
{
	//  See comments above
	sys3.checkvalue = CHECKVALUE_PLACEHOLDER;
	sys3_status = SS_NEED_TO_SAVE;
	sys_save_delay_tmr_16hz = save_delay_16ths;

	//  If internal memory card is missing or non-responsive, signal a fresh error message.
	if ( eeSdMemoryCardReady == FALSE )
	{
		ee_eeprom_card_error_yna = YN_YES;
	}
}



//---------------------------------------------------------------------------------------
//  i n i t _ U S A _ d e f a u l t s
//
//  This routine assigns default values for time/temp settings when world zone has
//  been set to USA.  For example, set �F mode, 12-hour-clock, MM-DD-YY data,
//  US Daylight Saving Time.  This routine DOES NOT do anything with product settings.
//  This routine does not "finish and save" the changes.
//---------------------------------------------------------------------------------------

static void init_USA_defaults( void )
{
  //  Select 12-hour clock, MM-DD-YY date, US Daylight Saving Time
  BIT_CLEAR( sys2.misc_options, misc_24HR_CLOCK );
  BIT_CLEAR( sys2.misc_options, misc_DDMMYY_DATE );
  sys2.auto_dst_adj = DST_USA;

  //  Select °F temperature units
  sys3.deg_c_pref = FALSE;

  //  If primary language is English, set Second Language to Spanish
  //  (else set second language to English...)
  if ( sys3.language_code == LCODE_ENGLISH )
       sys3.second_language_code = LCODE_SPANISH;
  else sys3.second_language_code = LCODE_ENGLISH;

  // Full vat gas fryers have different cooking pulse cycle seconds (overall heat period on 
  // and off) depending if configured for Europe or for USA AND OTHER.  So, check here to
  // see if fryer is configured as a full vat gas fryer.  This is necessary when switching
  // zones over from Europe to USA or Other.
  // If full vat gas ...
  if (( sys1.fryer_type & ft_GAS ) && (( sys1.fryer_type & ft_SPLIT_VAT ) == 0))
    sys2.hc_cooking_pulse_cycle_secs = default_full_gas_hc_cooking_pulse_cycle_secs;  
}


//---------------------------------------------------------------------------------------
//  i n i t _ N O N _ U S A _ d e f a u l t s
//
//  This routine assigns default values for time/temp settings when world zone has
//  been set to NON-USA.  For example, set �C mode, 24-hour-clock, DD-MM-YY data,
//  No Daylight Saving Time.  This routine DOES NOT do anything with product settings.
//  This routine does not "finish and save" the changes.
//---------------------------------------------------------------------------------------

static void init_NON_USA_defaults( void )
{
  //  Select 24-hour clock, DD-MM-YY date, Europe Daylight Saving Time (or Off)
  BIT_SET( sys2.misc_options, misc_24HR_CLOCK );
  BIT_SET( sys2.misc_options, misc_DDMMYY_DATE );
  if ( sys3.world_zone == wz_EUROPE )
	  sys2.auto_dst_adj = DST_EUROPE;
  else
	  sys2.auto_dst_adj = DST_OFF;

  //  Select °C temperature units
  if ( sys3.world_zone == wz_CHINA )
	  sys3.deg_c_pref = default_deg_c_pref;	// China versions seem to use °F settings?
  else
	  sys3.deg_c_pref = TRUE;

  //  Set Second Language to English
  sys3.second_language_code = LCODE_ENGLISH;

  // Full vat gas fryers have different cooking pulse cycle seconds (overall heat period on 
  // and off) depending if configured for Europe or for USA AND OTHER.  So, check here to
  // see if fryer is configured as a full vat gas fryer.  This is necessary when switching
  // zones over from Europe to USA or Other.
  // If full vat gas ...
  if (( sys1.fryer_type & ft_GAS ) && (( sys1.fryer_type & ft_SPLIT_VAT ) == 0))
  {
    // If European zone chosen then use European full gas cycle time.
    if ( sys3.world_zone == wz_EUROPE ) 
      sys2.hc_cooking_pulse_cycle_secs = default_EUROPE_full_gas_hc_cooking_pulse_cycle_secs;        
    // Otherwise, use "other" setting.
    else sys2.hc_cooking_pulse_cycle_secs = default_full_gas_hc_cooking_pulse_cycle_secs;
  }
}


//---------------------------------------------------------------------------------------
//  s y s _ s e t _ U S A _ d e f a u l t s _ a n d _ s a v e 
//
//  This routine assigns default values for time/temp settings when world zone has
//  been set to USA.  For example, set �F mode, 12-hour-clock, MM-DD-YY data,
//  US Daylight Saving Time.  This routine DOES NOT do anything with product settings.
//---------------------------------------------------------------------------------------

void sys_set_USA_defaults_and_save( void )

     {
     init_USA_defaults();     
     finish_sys2_edit_and_save( 16 );   //  1 second save delay
     finish_sys3_edit_and_save( 16 );
     sys_record_vat_config_item_changed = TRUE;
     }


//---------------------------------------------------------------------------------------
//  s y s _ s e t _ N O N _ U S A _ d e f a u l t s _ a n d _ s a v e
//
//  This routine assigns default values for time/temp settings when world zone has
//  been set to NON-USA.  For example, set �C mode, 24-hour-clock, DD-MM-YY data,
//  No Daylight Saving Time.  This routine DOES NOT do anything with product settings.
//---------------------------------------------------------------------------------------

void sys_set_NON_USA_defaults_and_save( void )

     {
     init_NON_USA_defaults();     
     finish_sys2_edit_and_save( 16 );   //  1 second save delay
     finish_sys3_edit_and_save( 16 );
     sys_record_vat_config_item_changed = TRUE;
     }


// --------------------------------------------------------------------------------------
//  i n i t _ q u i c k _ c o n f i g _ s e t t i n g s
//
//  This routine installs the indicated quick_config settings, which establishes which
//  products are mapped to the 10 product buttons, the default (multi-mode) setpoints,
//  and whether timers operate in dedicated or multi-product mode.
//  
//  This routine DOES NOT calculate a new checkvalue!  Caller is responsible for 
//  updating the checkvalue and saving the new sys settings, etc.
// --------------------------------------------------------------------------------------

void init_quick_config_settings( uint8_t q )         //  Index into Quick Config array
{
	uint8_t prodIndex;

	//  Copy the quick-config settings into the system settings
	if ( q >= numQuickConfigs ) q = 0;    //  If invalid, assign some valid "quick init" number...

	memcpy( &sys3.buttonToProductIdx, quick_config[q].buttonToProductIdx, sizeof(sys3.buttonToProductIdx) );

	//  Set left side timer mode (dedicated or multi-cook) and left side dedicated prod num
	sys3.left_side_tmr_mode =                quick_config[q].left_side_tmr_mode;
	sys3.left_side_dedicated_prod_btn_idx =  quick_config[q].left_side_dedicated_prod_btn_idx;

	// Left Vat default tmp:
	// Use setpoint temperature of left side dedicated prod -- even if default is MultiCook mode.
    // -------------------------------------------------------------------------
    // The control has 10 product buttons, indexed 0–9 from left to right.
    // Each button is assigned a product index stored in buttonToProductIdx[].
    // The left-side timer(s) is tied to one specific product button.
    // Use the left side’s dedicated product-button number (index 0-9) as the index into
    // buttonToProductIdx[] to retrieve the product index for that button.
    // The product index can then be used to retrieve the setpoint for this vat.
    //  -------------------------------------------------------------------------
	prodIndex = sys3.buttonToProductIdx[ sys3.left_side_dedicated_prod_btn_idx ];

	// Range check product index.  Valid values are 0-29 for MOV.  The index could have been assigned an empty
	// product value of 0xFF.  If out of range use the first product's setpoint.
	if (prodIndex > MAX_PROD_INDEX) prodIndex = 0;

#ifdef COOK_INTERVALS_SUPPORTED
	sys3.left_vat_cook_tmp_setpt_f = prod[prodIndex].intvl[0].oil_tmp_setpt_f;
#else
	sys3.left_vat_cook_tmp_setpt_f = prod[prodIndex].oil_tmp_setpt_f;
#endif

	//  VALIDATION: On new unit or after reflash we might be doing an auto-init at 1st pwr up.
	//  At this point, product info might not yet be valid in the prod RAM array.
	//  If the setpt we just grabbed looks bad, then use the override setpoint value.
	if ( (sys3.left_vat_cook_tmp_setpt_f > max_setpt_tmp_f)
			|| (sys3.left_vat_cook_tmp_setpt_f < min_setpt_tmp_f) )
	{
		sys3.left_vat_cook_tmp_setpt_f = overrideVatCookSetPointF;
	}


	//  Set right side timer mode (dedicated or multi-cook) and right side dedicated prod num
	sys3.right_side_tmr_mode =                quick_config[q].right_side_tmr_mode;
	sys3.right_side_dedicated_prod_btn_idx =  quick_config[q].right_side_dedicated_prod_btn_idx;

	// Right Vat default tmp:
	// Use setpoint temperature of right side dedicated prod -- even if default is MultiCook mode.
    //  -------------------------------------------------------------------------
    // The control has 10 product buttons, indexed 0–9 from left to right.
    // Each button is assigned a product index stored in buttonToProductIdx[].
    // The right-side timer(s) is tied to one specific product button.
    // Use the right side’s dedicated product-button number (index 0-9) as the index into
    // buttonToProductIdx[] to retrieve the product index for that button.
    // The product index can than be used to retrieve the setpoint for this vat.
    //  -------------------------------------------------------------------------
	prodIndex = sys3.buttonToProductIdx[ sys3.right_side_dedicated_prod_btn_idx ];
	// Range check product index.  Valid values are 0-29 for MOV.  The index could have been assigned an empty
	// product value of 0xFF.  If out of range use the first product's setpoint.
	if (prodIndex > MAX_PROD_INDEX) prodIndex = 0;

#ifdef COOK_INTERVALS_SUPPORTED
	sys3.right_vat_cook_tmp_setpt_f = prod[prodIndex].intvl[0].oil_tmp_setpt_f;
#else
	sys3.right_vat_cook_tmp_setpt_f = prod[prodIndex].oil_tmp_setpt_f;
#endif

	//  VALIDATION: On new unit or after reflash we might be doing an auto-init at 1st pwr up.
	//  At this point, product info might not yet be valid in the prod RAM array.
	//  If the setpt we just grabbed looks bad, then use the override setpoint value.
	if ( (sys3.right_vat_cook_tmp_setpt_f > max_setpt_tmp_f)
			|| (sys3.right_vat_cook_tmp_setpt_f < min_setpt_tmp_f) )
	{
		sys3.right_vat_cook_tmp_setpt_f = overrideVatCookSetPointF;
	}

	//  Save the config num we just used.
	sys3.quick_config_num = q;

	//  Note for LonWorks that we just changed some Vat Config items
	sys_record_vat_config_item_changed = TRUE;

}


//---------------------------------------------------------------------------------------
//  i n i t _ g a s _ f r y e r _ s e t t i n g s
//
//  This routine DOES NOT calculate a new checkvalue!  Caller is responsible for updating
//  the checkvalue and saving the new sys settings, etc.
//---------------------------------------------------------------------------------------

void init_gas_fryer_settings( void )
{
  //  Apply default Gas fryer settings
  sys2.hc_at_setpt_pcnt = default_gas_hc_at_setpt_pcnt;
  sys2.hc_not_cooking_rise_adj = default_gas_hc_not_cooking_rise_adj;
  sys2.hc_not_cooking_pc_factor = default_gas_hc_not_cooking_pc_factor;
  sys2.hc_not_cooking_pulse_cycle_secs = default_gas_hc_not_cooking_pulse_cycle_secs;

  if ( sys1.fryer_type & ft_SPLIT_VAT )
  {
    sys2.hc_cooking_pulse_cycle_secs = default_split_gas_hc_cooking_pulse_cycle_secs;
    sys3.recovery_test_limit_secs = default_split_gas_recovery_test_limit_secs;    
  }
  else // Full
  {
    // If European zone chosen then use European full gas cycle time.
    if ( sys3.world_zone == wz_EUROPE ) 
      sys2.hc_cooking_pulse_cycle_secs = default_EUROPE_full_gas_hc_cooking_pulse_cycle_secs;        
    // else use value for USA or OTHER.
    else sys2.hc_cooking_pulse_cycle_secs = default_full_gas_hc_cooking_pulse_cycle_secs;
    
    sys3.recovery_test_limit_secs = default_full_gas_recovery_test_limit_secs;
  }
}

//---------------------------------------------------------------------------------------
//  i n i t _ e l e c _ f r y e r _ s e t t i n g s
//
//  This routine DOES NOT calculate a new checkvalue!  Caller is responsible for updating
//  the checkvalue and saving the new sys settings, etc.
//---------------------------------------------------------------------------------------

void init_elec_fryer_settings( void )
     {
     //  Apply default Electric fryer settings
     sys2.hc_at_setpt_pcnt = default_elec_hc_at_setpt_pcnt;
     sys2.hc_not_cooking_rise_adj = default_elec_hc_not_cooking_rise_adj;
     sys2.hc_not_cooking_pc_factor = default_elec_hc_not_cooking_pc_factor;
     sys2.hc_not_cooking_pulse_cycle_secs = default_elec_hc_not_cooking_pulse_cycle_secs;

     if ( sys1.fryer_type & ft_SPLIT_VAT )
          {
          sys2.hc_cooking_pulse_cycle_secs = default_split_elec_hc_cooking_pulse_cycle_secs;
          sys3.recovery_test_limit_secs = default_split_elec_recovery_test_limit_secs;
          }
     else {
          sys2.hc_cooking_pulse_cycle_secs = default_full_elec_hc_cooking_pulse_cycle_secs;
          sys3.recovery_test_limit_secs = default_full_elec_recovery_test_limit_secs;
          }
     }

/*---------------------------------------------------------------------------------------
 *  i n i t _ s p l i t _ v a t _ s e t t i n g s
 *
 *  This routine initializes various cook settings for Split Vat operation, 
 *  including setting the value of the "sys.prod_init_group",
 *  but DOES NOT include initiallization of the actual product records
 *
 *  NOTE: sys2 and sys3 records are modified here, but checkvalues ARE NOT!
 *  Caller must follow up by calculating new checkvalues for sys2, sys3, and saving.
 *------------------------------------------------------------------------------------ */

void init_split_vat_settings( void )
     {
     sys3.global_filter_cycles = default_split_vat_global_filter_cycles;

     // Replaces code above, user will have to manually set up last vat in fryer.
     // As of 7-Mar-2012, per Mel Hohler, there is not a special "fish only" vat,
     // so no other special handling is needed.
     init_quick_config_settings( default_split_vat_quick_config );
     
     //  Init the Oil Management drain/wash/fill times for split vat
     sys2.oil_drain_secs = SPLIT_VAT_DRAIN_SECS;
     sys2.oil_wash_secs  = SPLIT_VAT_WASH_SECS;
     sys2.oil_fill_secs	 = SPLIT_VAT_FILL_SECS;

     if ( sys1.fryer_type & ft_GAS )
          {
          sys2.hc_cooking_pulse_cycle_secs = default_split_gas_hc_cooking_pulse_cycle_secs;
          sys3.recovery_test_limit_secs = default_split_gas_recovery_test_limit_secs;
          }
     else {
          sys2.hc_cooking_pulse_cycle_secs = default_split_elec_hc_cooking_pulse_cycle_secs;
          sys3.recovery_test_limit_secs = default_split_elec_recovery_test_limit_secs;
          }

     //  Update the Alt Device ID to correspond to the normal default
     //  values of 11, 12, 13 for full vats, 21, 22, 23 for split vats.
     if ( sys2.my_ctrl_posn_id <= 9 )
          {
          sys2.my_alt_device_id = sys2.my_ctrl_posn_id + 20;
          }

     }

/*---------------------------------------------------------------------------------------
 *  i n i t _ f u l l _ v a t _ s e t t i n g s
 *
 *  This routine initializes various cook settings for Full Vat operation, 
 *  including setting the value of the "sys.prod_init_group",
 *  but DOES NOT include initiallization of the actual product records
 *
 *  NOTE: sys2 and sys3 records are modified here, but checkvalues ARE NOT!
 *  Caller must follow up by calculating new checkvalues for sys2, sys3, and saving.
 *------------------------------------------------------------------------------------ */

void init_full_vat_settings( void )
{
  sys3.global_filter_cycles = default_full_vat_global_filter_cycles;

  init_quick_config_settings( default_full_vat_quick_config );
     
  //  Init the Oil Management drain/wash/fill times for full vat
  sys2.oil_drain_secs = FULL_VAT_DRAIN_SECS;
  sys2.oil_wash_secs  = FULL_VAT_WASH_SECS;
  sys2.oil_fill_secs	 = FULL_VAT_FILL_SECS;

  if ( sys1.fryer_type & ft_GAS )
  {
    // If European zone chosen then use European full gas cycle time.
    if ( sys3.world_zone == wz_EUROPE ) 
      sys2.hc_cooking_pulse_cycle_secs = default_EUROPE_full_gas_hc_cooking_pulse_cycle_secs;        
    // else use value for USA or OTHER.
    else sys2.hc_cooking_pulse_cycle_secs = default_full_gas_hc_cooking_pulse_cycle_secs;
    
    sys3.recovery_test_limit_secs = default_full_gas_recovery_test_limit_secs;
  }
  else 
  {
    sys2.hc_cooking_pulse_cycle_secs = default_full_elec_hc_cooking_pulse_cycle_secs;
    sys3.recovery_test_limit_secs = default_full_elec_recovery_test_limit_secs;
  }

  //  Update the Alt Device ID to correspond to the normal default
  //  values of 11, 12, 13 for full vats, 21, 22, 23 for split vats.
  if ( sys2.my_ctrl_posn_id <= 9 )
  {
    sys2.my_alt_device_id = sys2.my_ctrl_posn_id + 10;
  }
}


/*-----------------------------------------------------------------------------
 *  i n i t _ s y s _ s e t t i n g s _ a n d _ s a v e
 *
 *  This routine takes care of initializing the values in all "sys" data blocks,
 *  which hold the checksum-protected system settings and calibration data.
 *
 *  This routine also calculates new checkvalues and stores them into
 *  sysX.checkvalue.  The sysX_status is set to "SS_NEED_TO_SAVE".
 *-----------------------------------------------------------------------------*/

void init_sys_settings_and_save( void )
{
	uint8_t i;

	// Initialize sys record to the current system version.
	sys1.sys_version = CURRENT_SYS_VERSION;
	
	//  We'll be changing lots of items that are reported in LonWorks Vat Config
	sys_record_vat_config_item_changed = TRUE;

	//  ONLY FOR EA MODE INIT or AUTO-INIT ON A BRAND NEW BOARD (first power up)
	//  Reset to default Fryer Type, default Zone.  Reset serial number to all 0's.
	//  For all other inits -- preserve existing values through an init.
	//  (If bad data for probe[0] calibration data, we'll assume this is a brand new board)
	if ( ((prog_mode_active == MFG_MODE) && (prog_mfg_mode_type == MFG_ELEC_ASSY_TEST))
			|| (bad_rtd_calib_data( &(sys1.rtd_calib_mx_b[0]) )) )
	{
		sys1.fryer_type = default_fryer_type;
		sys3.world_zone = default_world_zone;
		//  Fill the serial number with all 0's
		memset( &sys1.fryer_serial_num[0], '0', sizeof(sys1.fryer_serial_num) ); 
	}

  if ((prog_mode_active == MFG_MODE) && (prog_mfg_mode_type == MFG_ELEC_ASSY_TEST))
  {
    // In EA mode, MOV will set position id to 5 as a valid value that the LONWorks cannot
    // talk to.  The user will need to set the value in DataCom (level 3) or the line
    // will have to set the value in mfg. fryer test mode.
    sys2.my_ctrl_posn_id = 5;    // <-- USE 5 for default posn ID   
  }
  
	//  Fryer Type: Keep defined bits, zero out unused bits.
	sys1.fryer_type = sys1.fryer_type & ft_DEFINED_BITS;

	//  Zone: make sure we don't have invalid value.
	//  (Zone is reset to default for EA init, else preserved)
	if ( sys3.world_zone > wz_MAX_VALUE )
	{
		sys3.world_zone = wz_US;
	}	

	//  R T D   C a l i b r a t i o n   D a t a
	for ( i = 0; i <= MAX_RTD; i++ )
	{
		//  M f g   C a l i b r a t i o n s
		//  If out of range, or never calibrated, reset calibrations to default values.
		//  Else if current values are within allowed range, leave them alone.
		if ( (sys1.rtd_calib_yn[i] != YN_YES ) || bad_rtd_calib_data( &(sys1.rtd_calib_mx_b[i]) ) )
		{
			init_rtd_calib_data( &(sys1.rtd_calib_mx_b[i]) );
			sys1.rtd_calib_yn[i] = YN_NO;          //  show "not calibrated yet" 
		}

		//  U s e r - A c c e s s i b l e   O f f s e t s
		//  If offsets are out of range, or have never been officially set,
		//  then assign default values to them now.  (NOTE: offsets might not
		//  be 0!  An oven could have a fixed offset default to represent a
		//  known difference between rtd temperature and some designated
		//  temperature -- ie at the temp center of an oven, etc.)
		if (  (sys1.rtd_user_offset_yn[i] != YN_YES)
				|| (sys1.rtd_user_offset[i] < MAX_NEG_RTD_USER_OFFSET_F)
				|| (sys1.rtd_user_offset[i] > MAX_POS_RTD_USER_OFFSET_F) )
		{
			sys1.rtd_user_offset[i] = OIL_TMP_USER_OFFSET_INIT;
			sys1.rtd_user_offset_yn[i] = YN_NO; //  show "not calibrated yet"
		}
	}

	//  C P U   T e m p
	if (  (sys1.cpu_tmp_user_offset_yn != YN_YES)
			|| (sys1.cpu_tmp_user_offset < MAX_NEG_CPU_USER_OFFSET_F)
			|| (sys1.cpu_tmp_user_offset > MAX_POS_CPU_USER_OFFSET_F) )
	{
		sys1.cpu_tmp_user_offset = CPU_TMP_USER_OFFSET_INIT;
		sys1.cpu_tmp_user_offset_yn = YN_NO;     //  show "not calibrated yet"
	}

	//  P a s s w o r d s
	//  We automatically re-initialize any password to its default value if the contents of the
	//  programmed password appear invalid (too many keystrokes, or invalid numbers for keystrokes).
	//  In addition, we will ALWAYS reset passwords to default values if MFG_MODE (Not Tech, Not SP!)
	//  Otherwise, passwords are not changed by the "init" operation.

	if ( pw_bad_pwd_data( &sys3.setup_password4[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.setup_password4, 0, sizeof(sys3.setup_password4) );
		memcpy( &sys3.setup_password4, &default_setup_password4, default_setup_password4[0]+1 );
	}

	if ( pw_bad_pwd_data( &sys3.usage_password4[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.usage_password4, 0, sizeof(sys3.usage_password4) );
		memcpy( &sys3.usage_password4, &default_usage_password4, default_usage_password4[0]+1 );
	}

	if ( pw_bad_pwd_data( &sys3.level1_password4[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.level1_password4, 0, sizeof(sys3.level1_password4) );
		memcpy( &sys3.level1_password4, &default_level1_password4, default_level1_password4[0]+1 );
	}

	if ( pw_bad_pwd_data( &sys3.level2_password4[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.level2_password4, 0, sizeof(sys3.level2_password4) );
		memcpy( &sys3.level2_password4, &default_level2_password4, default_level2_password4[0]+1 );
	}

	if ( pw_bad_pwd_data( &sys3.get_mgr_password4[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.get_mgr_password4, 0, sizeof(sys3.get_mgr_password4) );
		memcpy( &sys3.get_mgr_password4, &default_get_mgr_password4, default_get_mgr_password4[0]+1 );
	}

	if ( pw_bad_pwd_data( &sys3.level3_password8[0] ) || (prog_mode_active == MFG_MODE) )
	{
		memset( &sys3.level3_password8, 0, sizeof(sys3.level3_password8) );
		memcpy( &sys3.level3_password8, &default_level3_password8, default_level3_password8[0]+1 );
	}


	//  Miscellaneous options (split vat / full vat below might alter misc bits)
	sys2.misc_options = default_misc_options;
	sys2.auto_dst_adj = default_auto_dst_adj; 
	sys2.begin_new_day_ctime = default_begin_new_day_ctime; 
	sys3.global_filter_time = default_global_filter_time;

	// Data Logging settings.
	sys2.dataLoggingEnabled = default_dataLoggingEnabled;	
	sys2.dataLogOutputTo = default_dataLogOutputTo;     
	sys2.dataLogContent = default_dataLogContent;		
	sys2.dataLogPeriodSeconds = default_dataLogPeriodSeconds;

  // Replaces code above, range check, since the AIF has been removed.  Values will need
  // to be manually set on control.  The value 5 is a special value.  This is used for
  // sending out a new control to the field or to the line.  The user will have to set
  // my control position to a value 1-4 for communications with the LONWorks interface.
  // The could set the value to 5 if they wanted to disable LONWorks comm.
  if ((sys2.my_ctrl_posn_id == 0) || (sys2.my_ctrl_posn_id > 5)) 
    sys2.my_ctrl_posn_id = 5;    // <-- USE 5 for default posn ID 
  
  // NOTE:  Alt. device id will be calculated in init_split_vat_settings or 
  // init_full_vat_settings below.
  
	//  Programmable heat control settings, etc, defaults depend on fryer type
	//  (These routines DO NOT take care of updating product settings!)
	if ( sys1.fryer_type & ft_GAS )
	{
		init_gas_fryer_settings();
	}	
	else
	{
		init_elec_fryer_settings();
	}	
	
	//  Init various items that differ between split vat and full vat
	//  (including the default "alt device id" settings)
	if ( sys1.fryer_type & ft_SPLIT_VAT )
	{
		init_split_vat_settings();    // Timer modes, default temps, oil mgmt times, etc.
	}	
	else
	{
		init_full_vat_settings();
	}	

	//  Oil Management
	sys2.melt_cycle_option = default_melt_cycle_option;

	
	//  I d l e
	sys3.auto_idle_minutes = default_auto_idle_minutes;   // ADDING IDLE:  1/11/2013 JLD
	sys3.idle_tmp_setpt_f = default_idle_tmp_setpt_f;     // ADDING IDLE:  1/11/2013 JLD

	sys2.deep_clean_setpt_tmp_f = default_deep_clean_setpt_tmp_f;

	//  Init other miscellaneous settings
	sys3.user_defined_spkr_vol = default_spkr_vol;
	sys3.user_defined_spkr_tone = default_spkr_tone;
	sys3.second_spkr_vol = default_second_spkr_vol;

	//  Language, Second Language, �F/C, 12-/24-Hr, MM-DD-YY/DD-MM-YY, 
	//  Daylight Saving Time, etc., depend on current US/NON-US Zone setting
	sys3.language_code = LCODE_ENGLISH;
	if ( sys3.world_zone == wz_US )
	{
		init_USA_defaults();     //  If language = English sets second language to Spanish
	}
	else 
	{
		init_NON_USA_defaults(); //  Always sets second language to English
	}                        //  World zone settings = Europe or Other.
	
  //  A I F   B L O C K E D   P E R I O D S 
  //  Clear out all these settings (12:00AM, 0 minutes duration)
  sys3.DoNotDisturbEnabled = FALSE;
  memset( &sys3.DoNotDisturbCTime, 0, sizeof(sys3.DoNotDisturbCTime) ); 
  memset( &sys3.DoNotDisturbDuration, 0, sizeof(sys3.DoNotDisturbDuration) ); 

	// Programmable polish time
	sys3.polish_secs = default_polish_secs;

	// For Self-Cancel alarms, how long to beep before self-canceling.
	sys2.alarm_max_active_secs = DEFAULT_ALARM_ACTIVE_SECONDS;

	//  " Need to do Set-Up " flag  (For ALL inits: Auto, SpProg, Tech, and Mfg)
	//  Set the flag that indicates we need to do the Set-Up procedure.
	//  When the user toggles the power button on, the control will automatically
	//  activate the Setup mode (rather than turning the fryer on).  Once the user has
	//  finally stepped through all items in the Setup mode, the "need to do setup" bit
	//  will be cleared, so the next press of the pwr button *will* turn the fryer on.
	BIT_SET( sys2.misc_options, misc_NEED_TO_DO_SETUP );

	// SPARE BYTES: Initialize all spare bytes to 0's
	memset( &sys2.spare, 0, sizeof(sys2.spare) );

	//  Finally, calculate a new checksum, etc, and request immediate save 
	finish_sys1_edit_and_save( 0 );   // 0 ==> immediate save
	finish_sys2_edit_and_save( 0 );   // 0 ==> immediate save
	finish_sys3_edit_and_save( 0 );   // 0 ==> immediate save
}


// --------------------------------------------------------------------------------------
//  r u n _ s y s _ r d _ w r _ m g r
//
//  This state machine handles transferring the sys record to or from eeprom.  This
//  machine uses the serial eeprom state machine (eeprom.c), when available, to perform
//  the actual transfers to and from the eeprom chip.
//
//  Basically, this machine initiates a write to eeprom when it is idle and sees the
//  sys_status == SS_NEED_TO_SAVE.  It initiates a read from eeprom (into the sys record)
//  when it sees the sys_status == SS_NEED_TO_FETCH.
// --------------------------------------------------------------------------------------
static void run_sys_rd_wr_mgr( void )
{
uint8_t resultCode;

	//  S y s t e m   S h u t d o w n   P e n d i n g ?
	//  If shutdown or power loss is imminent, don't start any reads or writes...
	if ( (ocSystemShutdownRequested == TRUE) || (pwr_fail_warning == TRUE) )
	{
		//  Can't risk losing power in the middle of a read or right.
		ocSysMgrShutdownOk = TRUE;
	}

	//  S D   C a r d   N o t   A v a i l a b l e ?
	//  Can't read or write if memory card is missing or is not accessible
	else if ( eeSdMemoryCardReady == FALSE )
	{
		//  Don't try to read or write if internal micro-SD card is not accessible.
	}
	
	else
	{	
		//  If we changed one of the Vat Config items that the LonWorks system
		//  keeps track of, we'll wait until the save delay expires before we
		//  inform the gateway that we made a change to the vat config item.
		//  (Note: we send gateway message even if we can't write to eeprom yet.)
		if ( sys_record_vat_config_item_changed && (sys_save_delay_tmr_16hz == 0) )
		{
			//  Tell ModBus routines to send the "Vat Config Changed" action
			_queue_gateway_event( VE_LONWORKS_VAT_CONFIG_CHANGED, 0 );
			sys_record_vat_config_item_changed = FALSE;
		}
		
		//  SYS1: Need to save?
		if ( (sys1_status == SS_NEED_TO_SAVE) && (sys_save_delay_tmr_16hz == 0) )
		{
			//  Do we have a "Placeholder" checkvalue?  If so, we need to
			//  calculate a real checkvalue before writing to EEPROM.
			if ( sys1.checkvalue == CHECKVALUE_PLACEHOLDER )
			{	
				sys1.checkvalue = calcd_sys1_checkvalue( &sys1 );
			}	

			//  Store the sys record into the microSD "EEPROM.DAT" file
         //  Copy the sys record into the read/write buffer, set eeprom
         //  address and number of bytes to write, then start the write.
			ee_buf.sys1 = sys1;
			resultCode = eeWriteFile_EepromDat( &ee_buf.sys1, ee_addr_of_sys1, sizeof(sys1_type) );
			
			//  Generate an "E-46" non-volatile mem write error.
         if ( resultCode != 0 )
         {
	         ee_eeprom_write_error_yna = YN_YES;
         }
         //  Clear the "need to save" status
         sys1_status = SS_OK;
		}
		//  SYS2: Need to save?
		else if ( (sys2_status == SS_NEED_TO_SAVE) && (sys_save_delay_tmr_16hz == 0) )
		{
			if ( sys2.checkvalue == CHECKVALUE_PLACEHOLDER )
			{	
				sys2.checkvalue = calcd_sys2_checkvalue( &sys2 );
			}
			
			//  Store the sys record into the microSD "EEPROM.DAT" file
         //  Copy the sys record into the read/write buffer, set eeprom
         //  address and number of bytes to write, then start the write.
			ee_buf.sys2 = sys2;
			resultCode = eeWriteFile_EepromDat( &ee_buf.sys2, ee_addr_of_sys2, sizeof(sys2_type) );
			
			//  Generate an "E-46" non-volatile mem write error.
         if ( resultCode != 0 )
         {
	         ee_eeprom_write_error_yna = YN_YES;
         }
         //  Clear the "need to save" status
         sys2_status = SS_OK;
		}
		//  SYS3: Need to save?
		else if ( (sys3_status == SS_NEED_TO_SAVE) && (sys_save_delay_tmr_16hz == 0) )
		{
			if ( sys3.checkvalue == CHECKVALUE_PLACEHOLDER )
			{	
				sys3.checkvalue = calcd_sys3_checkvalue( &sys3 );
			}	
			
			//  Store the sys record into the microSD "EEPROM.DAT" file
         //  Copy the sys record into the read/write buffer, set eeprom
         //  address and number of bytes to write, then start the write.
			ee_buf.sys3 = sys3;
			resultCode = eeWriteFile_EepromDat( &ee_buf.sys3, ee_addr_of_sys3, sizeof(sys3_type) );
			
			//  Generate an "E-46" non-volatile mem write error.
         if ( resultCode != 0 )
         {
	         ee_eeprom_write_error_yna = YN_YES;
         }
         //  Clear the "need to save" status
         sys3_status = SS_OK;
		}	
		//  SYS1: Need to Read?
		//  If Ram copy is bad, need to read it in from EEPROM.dat file again.
		else if ( sys1_status == SS_NEED_TO_FETCH )
		{		
			resultCode = eeReadFile_EepromDat( &ee_buf.sys1, ee_addr_of_sys1, sizeof(sys1_type) );
			
			//  Validate the data we just read.
			if ( (resultCode == 0) &&
				  (ee_buf.sys1.checkvalue == calcd_sys1_checkvalue(&ee_buf.sys1)) )
			{
				//  G o o d ! The SYS1 record we just read looks good!
				sys1 = ee_buf.sys1;
				sys1_status = SS_OK;
			}
			else
			{
				//  RAM copy is bad, micro SD copy is bad -- INIT the sys record!
				//  First, copy the sys record from eeprom into the RAM area.
				//  This is our best shot at retaining calibration data.
				sys1 = ee_buf.sys1;
				sys1_status = SS_OK;

				init_sys_settings_and_save(); // Inits "sys", sets "need to save"
				rt_auto_init_cnt++;
				if ( pwr_up_delay )
				{
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_FADED, SYS_RECORD_1 );
				}
				else 
				{	
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_BAD_WHILE_RUNNING, SYS_RECORD_1 );
				}	

				//  Flag for Pwr Up Display routine...
				pwr_up_intro_sys_init_flag = 1;    //  "Sys Init" message

				//  Need to signal E-41, increment "data total loss" count, etc.
				//  Error Reporting rtn will monitor "sys data total loss" flag,
				//  and will report E-41 when it sees flag == YES.  Error routine
				//  will reset flag back to NO when the user presses a button to
				//  acknowledge the error.
				sys_data_total_loss_yn = YN_YES;
				rt_data_total_loss_cnt++;     //  Increment stats counter...				
			}	
		}	
		//  SYS2: Need to Read?
		//  If Ram copy is bad, need to read it in from EEPROM.dat file again.
		else if ( sys2_status == SS_NEED_TO_FETCH )
		{		
			resultCode = eeReadFile_EepromDat( &ee_buf.sys2, ee_addr_of_sys2, sizeof(sys2_type) );
			
			//  Validate the data we just read.
			if ( (resultCode == 0) &&
				  (ee_buf.sys2.checkvalue == calcd_sys2_checkvalue(&ee_buf.sys2)) )
			{
				//  G o o d ! The SYS2 record we just read looks good!
				sys2 = ee_buf.sys2;
				sys2_status = SS_OK;
			}
			else
			{
				//  RAM copy is bad, micro SD copy is bad -- INIT the sys record!
				//  First, copy the sys record from eeprom into the RAM area.
				//  This is our best shot at retaining calibration data.
				sys2 = ee_buf.sys2;
				sys2_status = SS_OK;

				init_sys_settings_and_save(); // Inits "sys", sets "need to save"
				rt_auto_init_cnt++;
				if ( pwr_up_delay )
				{
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_FADED, SYS_RECORD_2 );
				}
				else 
				{	
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_BAD_WHILE_RUNNING, SYS_RECORD_2 );
				}

				//  Flag for Pwr Up Display routine...
				pwr_up_intro_sys_init_flag = 1;    //  "Sys Init" message

				//  Need to signal E-41, increment "data total loss" count, etc.
				//  Error Reporting rtn will monitor "sys data total loss" flag,
				//  and will report E-41 when it sees flag == YES.  Error routine
				//  will reset flag back to NO when the user presses a button to
				//  acknowledge the error.
				sys_data_total_loss_yn = YN_YES;
				rt_data_total_loss_cnt++;     //  Increment stats counter...				
			}	
		}
		//  SYS3: Need to Read?
		//  If Ram copy is bad, need to read it in from EEPROM.dat file again.
		else if ( sys3_status == SS_NEED_TO_FETCH )
		{		
			resultCode = eeReadFile_EepromDat( &ee_buf.sys3, ee_addr_of_sys3, sizeof(sys3_type) );
			
			//  Validate the data we just read.
			if ( (resultCode == 0) &&
				  (ee_buf.sys3.checkvalue == calcd_sys3_checkvalue(&ee_buf.sys3)) )
			{
				//  G o o d ! The SYS3 record we just read looks good!
				sys3 = ee_buf.sys3;
				sys3_status = SS_OK;
			}
			else
			{
				//  RAM copy is bad, micro SD copy is bad -- INIT the sys record!
				//  First, copy the sys record from eeprom into the RAM area.
				//  This is our best shot at retaining calibration data.
				sys3 = ee_buf.sys3;
				sys3_status = SS_OK;

				init_sys_settings_and_save(); // Inits "sys", sets "need to save"
				rt_auto_init_cnt++;
				if ( pwr_up_delay )
				{
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_FADED, SYS_RECORD_3 );
				}
				else 
				{	
					alog_add_to_activity_log( 0, log_AUTO_INIT, RAM_BAD_WHILE_RUNNING, SYS_RECORD_3 );
				}

				//  Flag for Pwr Up Display routine...
				pwr_up_intro_sys_init_flag = 1;    //  "Sys Init" message

				//  Need to signal E-41, increment "data total loss" count, etc.
				//  Error Reporting rtn will monitor "sys data total loss" flag,
				//  and will report E-41 when it sees flag == YES.  Error routine
				//  will reset flag back to NO when the user presses a button to
				//  acknowledge the error.
				sys_data_total_loss_yn = YN_YES;
				rt_data_total_loss_cnt++;     //  Increment stats counter...				
			}	
		}		
	}	
}

/*-----------------------------------------------------------------------------
*  p u _ i n i t 1 _ l o a d _ s y s _ s e t t i n g s 
*
*  This routine is called at power-up -- just before execution of the Main
*  loop begins -- to validate and initialize the system settings.
*
*  At the point this routine is called, interrupts have been enabled, 
*  but the main loop is not yet executing.
*
*  This routine will examine the sys settings record in RAM, and decide
*  whether we need to re-read from EEPROM or auto-initialize, etc.
* 
*-----------------------------------------------------------------------------*/

void pu_init1_load_sys_settings( void )
{
	uint8_t any_sys_record_bad;

	//  P w r   U p   S y s t e m   S e t t i n g s   I n i t
	//  If uninitialized, initialized for some other controller, or initialized for an
	//  older version of software, then this must be the first time we are powering up
	//  with new controller or software, etc.  If so, initialize or upgrade the settings
	//  now for this controller and this version of software.

	//  Assume everything is okay to start with...
	sys_data_total_loss_yn = YN_NO;

	//  Flag for Pwr Up Display routine... 
	//  Will set = 1 ==> SYS INIT if sys mgr detects bad sys record at pwr up
	pwr_up_intro_sys_init_flag = 0; 

	//  Note: we won't necessarily reset the "need to save" flag.  If the flag = 
	//  "need to save" and the sys record looks good, we'll leave things as they are.
	//  Its possible that we lost power just as we were about to write new sys settings
	//  out to eeprom.  If we automatically reset the flag here, the settings in eeprom
	//  won't get updated, and eventually (after a ram fade or ram data trash) the "old"
	//  settings would suddenly re-appear.  (If code below sees the sys data is bad,
	//  however, it will be sure to cancel save and will read data from eeprom.)
	if ( sys1_status > SS_MAX_VALUE )
	{
		sys1_status = SS_OK;    //  reset ONLY if invalid...
	}	
	if ( sys2_status > SS_MAX_VALUE )
	{
		sys2_status = SS_OK;
	}	
	if ( sys3_status > SS_MAX_VALUE )
	{
		sys3_status = SS_OK;
	}	

	//  Check to see if any "sys" record in RAM has faded.  If so, we'll read from eeprom.
	any_sys_record_bad = FALSE;

	if ( (sys1.checkvalue != calcd_sys1_checkvalue(&sys1))
			&& (sys1.checkvalue != CHECKVALUE_PLACEHOLDER) )
	{    
		//  Sys record in RAM looks fine.  Keep everything as is...
		sys1_status = SS_NEED_TO_FETCH;
		any_sys_record_bad = TRUE;
	}    

	if ( (sys2.checkvalue != calcd_sys2_checkvalue(&sys2))
			&& (sys2.checkvalue != CHECKVALUE_PLACEHOLDER) )
	{    
		//  Sys record in RAM looks fine.  Keep everything as is...
		sys2_status = SS_NEED_TO_FETCH;
		any_sys_record_bad = TRUE;
	}    

	if ( (sys3.checkvalue != calcd_sys3_checkvalue(&sys3))
			&& (sys3.checkvalue != CHECKVALUE_PLACEHOLDER) )
	{    
		//  Sys record in RAM looks fine.  Keep everything as is...
		sys3_status = SS_NEED_TO_FETCH;
		any_sys_record_bad = TRUE;
	}    

	if ( any_sys_record_bad )
	{
		// Sd card's status is checked one time before legacy main is started.
		if ( eeSdMemoryCardReady == FALSE ) 
		{
			init_sys_settings_and_save();
			rt_auto_init_cnt++;
			//  Flag for Pwr Up Display routine...
			pwr_up_intro_sys_init_flag = 1;    //  "Sys Init" message
		}
		else
		{	
			//  Bad Checkvalue at Pwr Up (Or mismatched Controller ID)
			//  Read sys record from eeprom (BUSY-WAIT UNTIL EEPROM READ IS COMPLETE!)
			//  (If record in eeprom is bad, automatically initializes sys record.)
			rt_sys_ram_fade_cnt++;
			//  Log this "sys fade detected" into the activity log cache
			alog_add_to_activity_log( 0, log_SYS_FADE, 0, 0 );

			//  RAM TRASHED -- RESET ERROR MONITORING SYSTEM?
			tot_reset_err_checking_sys();

			//  RAM TRASHED -- RESET RECOVERY TIMES?
			left_vat.recovery_test_state = rts_INIT;
			left_vat.recovery_test_secs = 0;
			left_vat.last_recovery_test_secs = 0;
			left_vat.consec_recovery_faults_cnt = 0;
			right_vat.recovery_test_state = rts_INIT;
			right_vat.recovery_test_secs = 0;
			right_vat.last_recovery_test_secs = 0;
			right_vat.consec_recovery_faults_cnt = 0;
			
			//  RAM TRASHED -- RESET THE FILTER COUNTS 
			reset_all_filter_vars();
			//  Reset filter states, filter menu, etc.
			om_reset_all_oil_mgmt_states();
			
			//  We need to manually call the Rd/Wr state machine until all sys records
			//  are okay.  If we can't read a good record from eeprom, the sys rd/wr mgr
			//  will automatically initialize the sys record & eventually set to SS_OK.
			while ( (sys1_status != SS_OK) || (sys2_status != SS_OK) || (sys3_status != SS_OK) )
			{
				if ( TIM5_16hz_alive && TIM3_300hz_alive )
				{
					//  Keep watchdog reset, provided both interrupts still alive
					//disable_interrupt(); LOV cjv
					wdogReloadWatchdogTimer();
					TIM5_16hz_alive = FALSE;
					TIM3_300hz_alive = FALSE;
					//enable_interrupt();  LOV cjv        
				}

				run_sys_rd_wr_mgr();
			}
		}
	}

	// It is possible above to recover an old record.  So keep this an independent check (not an else if).
	if ( sys1.sys_version != CURRENT_SYS_VERSION )
	{
		init_sys_settings_and_save();
		rt_auto_init_cnt++;
		//  Flag for Pwr Up Display routine...
		pwr_up_intro_sys_init_flag = 1;    //  "Sys Init" message
	}

	//  All "Sys" records are now available in RAM
	sys_settings_available = TRUE;

	//  Reset the "periodic validation check" timer.  The sys mgr routine uses this
	//  timer to trigger periodic validation (checkvalue testing) of the sys record.
	sys_validity_check_tmr_16hz = SYS_VALIDITY_CHECK_16THS;

	// RAM and EEProm are good at this point.  Validity check begin new day time.
	// Valid values are 12:00 AM through 8:00 AM (0 - 14400) in 2 second resolution
	// compressed time.  Set to default value if out of range and trigger EEProm 
	// save.
	if (sys2.begin_new_day_ctime > 14400) // $3840.
	{
		sys2.begin_new_day_ctime = default_begin_new_day_ctime; 
		finish_sys2_edit_and_save(0);
	} 
}


/*-----------------------------------------------------------------------------
*  c a l l _ s y s _ s e t t i n g s _ m a n a g e r
*
*  This routine examines the status flags associated with the sys record to 
*  see if it needs to be saved to or fetched from EEPROM.  If so, this routine 
*  will copy the record into the "sys_xfer_record" (for write operations...)
*  and initiate the transfer to EEPROM, etc.
*
*  Since the record is copied into a dedicated read-write record for the actual 
*  transfer to EE, the "sys" record is immediately available for further 
*  changes without any concern about corrupting the data being written.
*  
*-----------------------------------------------------------------------------*/
void call_sys_settings_manager( void )
{
	static uint8_t sys_index;  //  counts "0, 1, 2" for sys1, sys2, sys3
	
	//  - - - - - - - - - - - - - - -  V a l i d a t i o n  - - - - - - - - - - - - - -
	//  Each time the "validity check" timer counts down to 0, we will examine the
	//  next "sys" record to see if it has been corrupted.  Since we have three
	//  different sys records (sys1, sys2, sys3), and we check one block each second,
	//  each block gets re-checked every 3 seconds.
	if ( sys_validity_check_tmr_16hz == 0 )
	{
		if ( ++sys_index > 2 ) 
		{
			sys_index = 0;     //  Loop 0, 1, 2, 0, 1, 2, 0...
		}	

		switch ( sys_index )
		{
		case 0:
			//  If not already fetching the sys record from eeprom, see if current
			//  checkvalue is good.  If not, ask for fetch from eeprom.
			if ( (sys1_status == SS_NEED_TO_FETCH) || (sys1_status == SS_FETCHING) )
			{
			}
			else 
			{
				//  Make sure we have a valid status value here...     
				if ( sys1_status > SS_MAX_VALUE )
				{
					sys1_status = SS_OK;
				}	

				//  It was okay last time we checked it.  Is it STILL okay? 
				if ( sys1.checkvalue == CHECKVALUE_PLACEHOLDER )
				{
					//  Temporary "no checkvalue" status -- accept as is.
					//  When downloading new settings from PC or network, etc.,
					//  we can stuff this dummy value into the checksum to avoid calling
					//  the checkvalue calculation routine (very time intensive) as we
					//  receive and install each new item in the product record.
					//  We'll later calculate a good checksum before saving into eeprom.
				}
				else if ( sys1.checkvalue != calcd_sys1_checkvalue(&sys1) )
				{
					//  Checkvalue is BAD!  We need to request a READ from eeprom...
					//  (Rd/Wr mgr below will check status, request EE read if needed).
					sys1_status = SS_NEED_TO_FETCH;
					//  Tally another "data trashed" count.
					rt_ram_data_trashed_cnt++;
				}
			}
			break;

		case 1:
			if ( (sys2_status == SS_NEED_TO_FETCH) || (sys2_status == SS_FETCHING) )
			{
			}
			else 
			{
				if ( sys2_status > SS_MAX_VALUE )
				{
					sys2_status = SS_OK;
				}	

				if ( sys2.checkvalue == CHECKVALUE_PLACEHOLDER )
				{
				}
				else if ( sys2.checkvalue != calcd_sys2_checkvalue(&sys2) )
				{
					sys2_status = SS_NEED_TO_FETCH;
					rt_ram_data_trashed_cnt++;
				}
			}
			break;

		case 2:
			if ( (sys3_status == SS_NEED_TO_FETCH) || (sys3_status == SS_FETCHING) )
			{
			}
			else 
			{
				if ( sys3_status > SS_MAX_VALUE )
				{
					sys3_status = SS_OK;
				}	

				if ( sys3.checkvalue == CHECKVALUE_PLACEHOLDER )
				{
				}
				else if ( sys3.checkvalue != calcd_sys3_checkvalue(&sys3) )
				{
					sys3_status = SS_NEED_TO_FETCH;
					rt_ram_data_trashed_cnt++;
				}
			}
			break;
		}

		//  Reload the "check periodically" timer...  Check again in a little bit...
		sys_validity_check_tmr_16hz = SYS_VALIDITY_CHECK_16THS;
	}

	// ----- R e a d / W r i t e   T o   E E P R O M ? -----
	//  This state machine takes care of automatically reading the sys record from
	//  eeprom anytime it sees a "need to read" status value, and will automatically
	//  write the record to eeprom anytime it sees a "need to save" status.
	//  In addition, if an "old" version record is read from eeprom, it is
	//  automatically upgraded to a current version record format.

	run_sys_rd_wr_mgr();
}


/* end of file */


