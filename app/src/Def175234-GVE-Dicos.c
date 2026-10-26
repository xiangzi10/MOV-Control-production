/* *********************************************************************** */
/*                                                                         */
/*              D e f 1 7 5 2 3 4  - G V E - D i c o s . c                 */
/*                                                                         */
/*  This file declares the various default settings which may be customer  */
/*  or version specific -- ie default cook parameters, °F/°C, language,    */
/*  etc.  These values are declared at CONSTANTS here, so that other       */
/*  modules can access these values without having to be recompiled.       */
/*                                                                         */
/*  If the defaults were implemented as "#defines" in a custom header      */
/*  file, then ALL the modules that used these values would have to be     */
/*  re-compiled each time a value was changed, or each time a new customer */
/*  version was requested.  By making these items CONSTANTS, we will only  */
/*  have to re-link to produce a new custom version.                       */
/* *********************************************************************** */

#include "MyDefs.h"

#include "Display_public.h"

#include "CookMode.H"     /*  Default "cook mode operation" #defines.  */
#include "DefXxxxx.H"
#include "Display.H"
#include "FryrMode.H"
#include "KeyInp.H"
#include "Products.H"     /*  Product record and int16_terval definitions  */
#include "SpkrCtrl.H"
#include "SysParms.H"     /*  Definitions for Language Code, Oven Type, etc  */


/*   V A R I A B L E   D E C L A R A T I O N S    */


/*  Henny Penny Part Number for programmed chip (EPROM or PSD, etc.),  */
/*  plus corresponding identifier for customer-specific software.      */

const char software_hp_part_num_text7[8] = "175234E";

const char software_id_text8[9] =  "DICOS   ";

const uint8_t show_henny_penny_for_intro = FALSE;

const uint8_t thisSoftwareGetsProdProgAllAccess = FALSE;	// Hide the advanced settings for Dicos.


//  In Mfg Mode *EA Test ONLY* we will set fryer type to this default value.
//  In all other inits, we will preserve fryer type through an init operation.
const uint8_t default_fryer_type = 0;  //  default to Elec, Full vat.  Not Gas, not split.

const uint8_t default_world_zone = wz_CHINA;  // Set only in EA Test Mode.


//  P a s s w o r d s
//  NOTE: byte[0] is the number of key codes in the password.
//  The remaining bytes are numbers corresponding to password digits.

//  McDonald's passwords are always 4 digits long

const uint8_t default_setup_password4[] =       { 4,   1, 2, 3, 4 };
const uint8_t default_usage_password4[] =       { 4,   4, 3, 2, 1 };
const uint8_t default_level1_password4[] =      { 4,   1, 2, 3, 4 };
const uint8_t default_level2_password4[] =      { 4,   1, 2, 3, 4 };
const uint8_t default_get_mgr_password4[] =     { 4,   1, 2, 3, 4 };

//  Henny Penny can be up to 8 digits long
const uint8_t default_level3_password8[] =  { 8,   1, 1, 2, 2, 1, 1, 2, 2 };

//  Backdoor and Mfg passwords defined in DefCommon.C



const uint8_t first_keypad_key = { NUMBER_1_KEY };
const uint8_t last_keypad_key = { NUMBER_10_KEY };

const uint16_t keypad_number_leds =
          { N1_BTN_LED+N2_BTN_LED+N3_BTN_LED+N4_BTN_LED+N5_BTN_LED
            +N6_BTN_LED+N7_BTN_LED+N8_BTN_LED+N9_BTN_LED+N10_BTN_LED };


//  Product buttons -- how many buttons, default mode of operation, etc.

const uint8_t  first_prod_key = { NUMBER_1_KEY };
const uint8_t  last_prod_key =  { NUMBER_10_KEY };

//  Internally, products are indexed as 0..9
const uint8_t  first_prod_idx = { 0 };     //  "Prod #1" to user
const uint8_t  last_prod_idx =  { 9 };     //  "Prod #10" to user


//  This tables returns the "prod_leds" bit masks for use with number_btn_leds.
//  This table is indexed by "key_code - 1" for buttons 1..10.
const uint16_t prod_leds_tbl[10] =
          { N1_BTN_LED, N2_BTN_LED, N3_BTN_LED, N4_BTN_LED, N5_BTN_LED,
               N6_BTN_LED, N7_BTN_LED, N8_BTN_LED, N9_BTN_LED, N10_BTN_LED };


//  Product BUTTON identifiers:  We have a pool of 40 products which we can
//  assign to the 10 product buttons.  These ID's are for when we are referring
//  to the product buttons -- i.e. cook cnt for button #1, for button #2.
//  References to the actual 40 products would use "-P1-", "-P2-", etc.
const char prod_btn_id_text3[10][4] = { "-1-", "-2-", "-3-", "-4-", "-5-",
                                        "-6-", "-7-", "-8-", "-9-", "-0-"  };


//......................................................................................................

//  M u l t i - C o o k   S e t p t s

//  FULL VAT
const int16_t  default_full_vat_cook_setpt_f = 330;
const uint8_t  default_full_vat_tmr_mode = TM_DEDICATED;
const uint8_t  default_full_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT
const int16_t  default_split_vat_cook_setpt_f = 330;
const uint8_t  default_split_vat_tmr_mode = TM_MULTI;
const uint8_t  default_split_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT -- LAST VAT (Fish vat)
const int16_t  default_split_vat_last_vat_cook_setpt_f = 330;
const uint8_t  default_split_vat_last_vat_tmr_mode = TM_DEDICATED;
const uint8_t  default_split_vat_last_vat_dedicated_prod_btn_num = 7;  //  Default to "dedicated" on Fish product #8


//  F i l t e r
//  Default filter settings for newer "Soft power switch" (filter enforcement) fryers
const uint8_t  default_split_vat_global_filter_cycles = 6;
const uint8_t  default_full_vat_global_filter_cycles = 12;
const uint16_t  default_global_filter_time = 0;

/*  The "DEFAULT" values are mainly used when performing an initialize operation.  */

const uint8_t default_language_code = LCODE_ENGLISH;
const uint8_t default_second_language_code = LCODE_SPANISH;   // SECOND_LANGUAGE_NONE;


//  D a t e   &   T i m e
const uint8_t  default_auto_dst_adj = DST_OFF;   //  Automatic Adjustment for Daylight Saving Time?
const uint16_t  default_begin_new_day_ctime = 3*60*30;    // 3:00 AM  (3 hrs * 60min/hr * 30ticks/min)


//  I d l e       // IDLE ADDED: 1/11/2013 JLD
const uint8_t 	default_auto_idle_minutes = 30;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_f = 200;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_c = 93;      // Initialized 3/21/2013   JLD

//  C o m m u n i c a t i o n s   &   M i s c e l l a n e o u s

const uint16_t  default_misc_options = 0
													 + misc_ALARM_AUTO_CANCEL
												//	+ misc_USER_POLISH_ENABLED
													+ misc_HEAT_ERR_ENABLED
#if LOW_TMP_LOCKOUT_FEATURE
// 10/22/2026:  This project does not conditionally compile the low temperature lockout feature into the code
// at this time.  The software today always checks for low temperature conditions while attempting to start a cook.
// Adding in the feature would allow the software to ignore low temperature conditions while attempting to start a
// cook if lock out is disabled (misc_LOW_TMP_LOCKOUT not set).
// If the feature was added then misc_LOW_TMP_LOCKOUT should be set so that software would go into low temperature
// lockout mode when appropriate as operates today.
													+ misc_LOW_TMP_LOCKOUT
#endif
													+ misc_AUTO_MONDAY_REPORT
													+ misc_MODBUS_COM_ENABLED
												//	+ misc_OK_TO_SKIP_SKIM
													;

//const uint8_t  default_comm_interface = CI_MODBUS;     //  Default to MODBUS-to-LONWORKS gateway for all fryers


//  Options for DataLogging protocol
//const uint8_t  default_datalog_format_code = DFC_ACTIVITY;     //  Selects data format

//const uint8_t  default_datalog_trigger_code = DTC_TIMED_AUTO;   //  Automatic timed logging?  Event based?  Etc.

//const uint8_t  default_datalog_auto_period_secs = 1;     //  Logging Period in seconds, for auto timed logging


const uint8_t  default_melt_cycle_option = MCO_SOLID;

const uint8_t  default_deg_c_pref = FALSE;


//  C l e a n - o u t  (fryer boil-out mode)
const uint8_t  default_clean_out_minutes = 0;        //  Clean-out disabled
const int16_t  default_clean_out_tmp_f = 195;
const int16_t  default_clean_out_tmp_c = 90;



/*   P R O D U C T    R E C O R D   I N I T I A L I Z A T I O N    */

const int16_t	default_cook_setpt_f =  350;
const int16_t	default_cook_setpt_c =  175;

const alarm_type    empty_alarm = {  0, 0  };   //  secs




// ------------------  D E F A U L T   P R O D U C T   R E C O R D S  -------------------
//
//  These definitions must exactly match the product record definitions
//
// --------------------------------------------------------------------------------------


// 2020.09.23 (Landwehr)
// Max Chen has requested that for Dicos the four advanced settings should be deactivated.
// The products all have Load Comp set to OFF, but the existing products already had the Full Heat
// (i.e. load anticipation) set to 20 and the Cook PC factor set to 20 (except Fries, which is
// set differently).  I informed Max, and I am keeping those settings as they are, since that is
// what Dicos has been using already for a long time.  The "Empty" product is set with similar
// default settings, so that if a user programs settings into an "empty" product, he will unknowingly
// be getting the same Off/0/20/20 settings for the advance settings that almost all the other
// products are already using.
const prod_type empty_prod =
{
		// Set default "Empty" product to be similar to other Dicos products.

		//  checkvalue
		0,

		//  name[8],   abbrev[3], "name edited",
		"EMPTY   ",   "EMP",       FALSE,

		//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
		(0*60 +0),         330,            0,           0,              20,         20,

		// alarm[0], alarm[1], alarm[2]
		{  {0, 5},   {0, 5},   {0, 5}  },		// Prod rec alarms have unused "max active" field.

		//  quality_secs
		0,

		//  product_flags    See notes in struct prod_type definition
		PRODUCT_FLAG_AIF_DISABLE
};




// 2020.09.23 (Landwehr)
// DICOS PRODUCT SETTINGS.
// These are the latest Dicos settings, based on a spreadsheet file "Dicos Settings-HP.xlsx" set to
// me from Max Chen.  The file properties do not list an author.
//
// Translations added by me from Google Translate. The product name letters come from the Romanized
// version of the Chinese words.
//
// For example, Product "æ‰‹æžªè…¿" is called "SQT" for "ShÇ’uqiÄ�ng tuÇ�", which is "Pistol leg" in English.

const prod_init_type SQT_default_data =		// ShÇ’uqiÄ�ng tuÇ� -- Pistol Leg
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "SQT     ", "SQT     ", "SQT     ", "SQT     ", "SQT     ", "SQT     ", "SQT     ", "SQT     " },
     { "SQT",      "SQT",      "SQT",      "SQT",      "SQT",      "SQT",      "SQT",      "SQT",     },

     //  alarm[0],  alarm[1],	alarm[2],   quality_secs, aif_disable, quantity_input_required
     {    {3*60,     6*60,     9*60  },    (0),           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),    330,            0,           0,              30,          3     }

     }

};



const prod_init_type ZJ_default_data =		// ZhÃ¡ jÄ« -- Fried chicken
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "ZJ      ", "ZJ      ", "ZJ      ", "ZJ      ", "ZJ      ", "ZJ      ", "ZJ      ", "ZJ      " },
     { "ZJ ",      "ZJ ",      "ZJ ",      "ZJ ",      "ZJ ",      "ZJ ",      "ZJ ",      "ZJ "      },

     //  alarm[0],  alarm[1],	 alarm[2],  quality_secs, aif_disable, quantity_input_required
     {    { 3*60,    6*60,      9*60 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (13*60 +30),     330,            0,          0,              20,         20     }

     }

};


const prod_init_type LC_default_data =			// XiÄ�ng lÃ  jÄ«chÃ¬ -- Spicy chicken wings
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "LC      ", "LC      ", "LC      ", "LC      ", "LC      ", "LC      ", "LC      ", "LC      " },
     { "LC ",      "LC ",      "LC ",      "LC ",      "LC ",      "LC ",      "LC ",      "LC "      },

     //  alarm[0],  alarm[1],	 alarm[2],   quality_secs, aif_disable, quantity_input_required
     {   { 1*60,     0,         0  },       0,             TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +30),      330,            0,          0,              20,         20     }

     }

};


const prod_init_type TR_default_data =			// TuÇ� rÃ²u -- Thigh
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "TR      ", "TR      ", "TR      ", "TR      ", "TR      ", "TR      ", "TR      ", "TR      " },
     { "TR ",      "TR ",      "TR ",      "TR ",      "TR ",      "TR ",      "TR ",      "TR "      },

     //  alarm[0],  alarm[1],   alarm[2],  quality_secs, aif_disable, quantity_input_required
     {   { 1*60,     0,          0 },       0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +0),       330,            0,          0,              20,         20     }

     }

};

const prod_init_type XXR_default_data =			// XiÇŽo xiÅ�ng rÃ²u -- Small brisket
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "XXR     ", "XXR     ", "XXR     ", "XXR     ", "XXR     ", "XXR     ", "XXR     ", "XXR     " },
     { "XXR",      "XXR",      "XXR",      "XXR",      "XXR",      "XXR",      "XXR",      "XXR"      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 1*60,      0,         0 },        0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),       330,            0,          0,              20,         20     }
     }
};

const prod_init_type TY_default_data =				// TÃ¡ng yÃ¡ng jÄ« kuÃ i -- Tang Yang Chicken Nuggets
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "TYJK    ", "TYJK    ", "TYJK    ", "TYJK    ", "TYJK    ", "TYJK    ", "TYJK    ", "TYJK    " },
     { "TY ",      "TY ",      "TY ",      "TY ",      "TY ",      "TY ",      "TY ",      "TY "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 1*60,      0,         0  },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +0 ),      330,            0,          0,              20,         20     }
     }
};


const prod_init_type ZR_default_data =				// ZÄ« rÃ¡n jÄ« liÇ” -- Cumin Chicken Fillet
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "ZRJL    ", "ZRJL    ", "ZRJL    ", "ZRJL    ", "ZRJL    ", "ZRJL    ", "ZRJL    ", "ZRJL    " },
     { "ZR ",      "ZR ",      "ZR ",      "ZR ",      "ZR ",      "ZR ",      "ZR ",      "ZR "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 0*60+30,    1*60+30,     0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +0),      350,            0,          0,              20,         20     }
     }
};


const prod_init_type JP_default_data =				// JÄ« pÃ¡i -- Chicken chop
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "JP      ", "JP      ", "JP      ", "JP      ", "JP      ", "JP      ", "JP      ", "JP      " },
     { "JP ",      "JP ",      "JP ",      "JP ",      "JP ",      "JP ",      "JP ",      "JP "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 2*60,    (4*60 +30),  0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +30),      330,            0,          0,              20,         20     }
     }
};

const prod_init_type GGJ_default_data =				// Spicy Chicken Leg Nuggets
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "KLJTK   ", "KLJTK   ", "KLJTK   ", "KLJTK   ", "KLJTK   ", "KLJTK   ", "KLJTK   ", "KLJTK   " },
     { "GGJ",      "GGJ",      "GGJ",      "GGJ",      "GGJ",      "GGJ",      "GGJ",      "GGJ"      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 3*60+0,    6*60+0,     0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (8*60 +0),      330,            0,          0,              20,         20     }
     }
};

const prod_init_type MFJ_default_data =				// Magic Chicken Nuggets
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "MFJK    ", "MFJK    ", "MFJK    ", "MFJK    ", "MFJK    ", "MFJK    ", "MFJK    ", "MFJK    " },
     { "MFJ",      "MFJ",      "MFJ",      "MFJ",      "MFJ",      "MFJ",      "MFJ",      "MFJ"      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 2*60+0,       0,         0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0),      330,            0,          0,              20,         20     }
     }
};

const prod_init_type ST_default_data =			// ShÇ” tiÃ¡o -- French fries
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "ST      ", "ST      ", "ST      ", "ST      ", "ST      ", "ST      ", "ST      ", "ST      " },
     { "ST ",      "ST ",      "ST ",      "ST ",      "ST ",      "ST ",      "ST ",      "ST "      },

     //  alarm[0],     alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { (0*60 +30),   0,         0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +10),      350,            0,          0,              20,         20     }
     }
};


const prod_init_type DK_default_data =				// DÃ© kuÃ i -- De block (?)
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "DKZJK   ", "DKZJK   ", "DKZJK   ", "DKZJK   ", "DKZJK   ", "DKZJK   ", "DKZJK   ", "DKZJK   " },
     { "DK ",      "DK ",      "DK ",      "DK ",      "DK ",      "DK ",      "DK ",      "DK "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { (1*60 +0),   0,       0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +15),      350,            0,          0,              20,         20     }
     }
};

const prod_init_type XP_default_data =					// XiÄ� pÃ¡i -- Shrimp steak
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "XP      ", "XP      ", "XP      ", "XP      ", "XP      ", "XP      ", "XP      ", "XP      " },
     { "XP ",      "XP ",      "XP ",      "XP ",      "XP ",      "XP ",      "XP ",      "XP "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { 0,         0,         0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      350,            0,          0,              20,         20     },
     }
};

const prod_init_type SB_default_data =				// ShÇ” bÇ�ng -- Potato cake
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "SB      ", "SB      ", "SB      ", "SB      ", "SB      ", "SB      ", "SB      ", "SB      " },
     { "SB ",      "SB ",      "SB ",      "SB ",      "SB ",      "SB ",      "SB ",      "SB "      },

     //  alarm[0],  alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { (0*60 +30),   0,      0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +0 ),      350,            0,          0,              20,         20     }
     }
};

const prod_init_type DYS_default_data =	// DiÄ�o yÃº shÄ�o -- Taiyaki (fish shaped batter, red bean filling)
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "DYS     ", "DYS     ", "DYS     ", "DYS     ", "DYS     ", "DYS     ", "DYS     ", "DYS     " },
     { "DYS",      "DYS",      "DYS",      "DYS",      "DYS",      "DYS",      "DYS",      "DYS"      },

     //  alarm[0],    alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { (1*60 +0),   0,         0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +45),      350,            0,          0,              20,         20     }
     }
};

const prod_init_type YT_default_data =					// YÃ³utiÃ¡o -- like a churro, fried dough stick
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "YT      ", "YT      ", "YT      ", "YT      ", "YT      ", "YT      ", "YT      ", "YT      " },
     { "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT "      },

     //  alarm[0],    alarm[1],  alarm[2],  quality_secs, aif_disable, quantity_input_required
     {  { (0*60 +30),  0,         0   },      0,          TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (1*60 +30),      350,            0,          0,              20,         20     },
     }
};


/* --------------------- P R O D _ D E F A U L T _ D A T A _ P T R   A R R A Y ---------------------- */
const prod_init_type *const prod_default_data_ptr[NUM_PRODS] =

    {
#define SQT 0
        &SQT_default_data, //	0     P1

#define ZJ 1
        &ZJ_default_data, // 1   P2

#define LC 2
        &LC_default_data, // 2   P3

#define TR 3
        &TR_default_data, // 3   P4

#define XXR 4
        &XXR_default_data, // 4   P5

#define TY 5
        &TY_default_data, // 5   P6

#define ZR 6
        &ZR_default_data, // 6   P7

#define JP 7
        &JP_default_data, // 7   P8

#define ST 8
        &ST_default_data, // 8   P9

#define DK 9
        &DK_default_data, // 9   P10

#define XP 10
        &XP_default_data, // 10  P11

#define SB 11
        &SB_default_data, // 11  P12

#define DYS 12
        &DYS_default_data, // 12  P13

#define YT 13
        &YT_default_data, // 13  P14

#define GGJ 14
        &GGJ_default_data, // 14  P15

#define MFJ 15
        &MFJ_default_data, //  15     P16
        0, //  16     P17
        0, //  17     P18
        0, //  18     P19
        0, //  19     P20

        0, //  20     P21
        0, //  21     P22
        0, //  22     P23
        0, //  23     P24
        0, //  24     P25

        0, //  25     P26
        0, //  26     P27
        0, //  27     P28
        0, //  28     P29
        0, //  29     P30

}; // MOV HAS ONLY 30 PRODUCTS.

#define EMPTY 0xFF

/* ************************************************************************* */
/* **********************   Q U I C K   C O N F I G S   ******************** */
/* ************************************************************************* */


//  These data structure make it easy to quickly assign product button configs
//  and establish timer modes (dedicated/non-dedicated), etc.

// typedef struct
//     {
//     char  id_text8[9];
//
//     //  Product button assignments
//     uint8_t  buttonToProductIdx[10]; // Holds prod index 0-MAX_PROD_INDEX, 0xFF = unassigned
//
//     uint8_t left_side_tmr_mode;                //  TM_MULTI or TM_DEDICATED
//     uint8_t left_side_dedicated_prod_btn_num;  //  Product button index, 0..9
//
//     uint8_t right_side_tmr_mode;
//     uint8_t right_side_dedicated_prod_btn_num;
//     } quick_config_type;


const quick_config_type quick_config[] =
{
     //  The "dedicated product" number determines the default vat temperature,
     //  even if the vat is set to operate in Multi-Product mode.
     //  For Full Vat fryers, the right-side dedicated product is used.
     //  NOTE: Dedicated product is BUTTON NUMBER (0..9)!  (Not product number)

     {    // QuickConfig [0]
     //  Buttons:    0      1      2      3      4      5      6      7      8      9
     "EMPTY   ",   { EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
     TM_MULTI, 0,    TM_MULTI, 0
     },

     {    // QuickConfig [1]
     //  Buttons:    0      1      2      3      4      5      6      7      8      9
     "330F    ",   { SQT,   ZJ,    LC,    TR,    XXR,   TY,    JP,    GGJ,   MFJ,  EMPTY },
     TM_MULTI, 0,    TM_MULTI, 0
     },

     {    // QuickConfig [2]
     //  Buttons:    0      1      2      3      4      5      6      7      8      9
     "350F    ",   { ST,   DK,     XP,    SB,    DYS,   YT,    ZR, EMPTY, EMPTY, EMPTY },
     TM_MULTI, 0,    TM_MULTI, 0
     },
};

const uint8_t numQuickConfigs = sizeof(quick_config) / sizeof(quick_config[0]);

// 2020.09.23 (Landwehr)
// Max Chen has requested that for Dicos the control starts with all products built into the software
// but with no products assigned to any buttons.  They will decide in the store which products --
// the 350's or the 330's -- to install in a particular fryer.  Until now it sounds like they manually
// go to each product and assign to a button.
//
// I am setting up option Quick Configs to let them accomplish the button assignments easily, by
// selecting the "330F" products or the "350F" products.

const uint8_t default_full_vat_quick_config = 1;

const uint8_t default_split_vat_quick_config = 2;



/* end of file */
