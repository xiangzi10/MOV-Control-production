/* *********************************************************************** */
/*                                                                         */
/*          D e f 1 6 7 1 1 0 - M V E - M c D C h i n a . C                */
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

#include "MyDefs.H"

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

const char software_hp_part_num_text7[8] = "167110H";

const char software_id_text8[9] =  "McD MOV ";

const uint8_t show_henny_penny_for_intro = FALSE;

const uint8_t thisSoftwareGetsProdProgAllAccess = FALSE;	// Hide the advanced settings for McDonalds.


//  In Mfg Mode *EA Test ONLY* we will set fryer type to this default value.
//  In all other inits, we will preserve fryer type through an init operation.
const uint8_t default_fryer_type = 0;  //  default to Elec, Full vat.  Not Gas, not split.

const uint8_t default_world_zone = wz_CHINA;  // Set only in EA Test Mode.


//  P a s s w o r d s
//  NOTE: int16_t[0] is the number of key codes in the password.
//  The remaining int16_ts are numbers corresponding to password digits.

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

//  int16_ternally, products are indexed as 0..9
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
const int16_t   default_full_vat_cook_setpt_f = 335;       //  French Fries
const uint8_t  default_full_vat_tmr_mode = TM_DEDICATED;
const uint8_t  default_full_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT
const int16_t   default_split_vat_cook_setpt_f = 345;      //  Nuggets, McChicken, Selects, Crispy
const uint8_t  default_split_vat_tmr_mode = TM_MULTI;
const uint8_t  default_split_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT -- LAST VAT (Fish vat)
const int16_t   default_split_vat_last_vat_cook_setpt_f = 350;      //  Fish
const uint8_t  default_split_vat_last_vat_tmr_mode = TM_DEDICATED;
const uint8_t  default_split_vat_last_vat_dedicated_prod_btn_num = 7;  //  Default to "dedicated" on Fish product #8


//  F i l t e r 
//  Default filter settings for newer "Soft power switch" (filter enforcement) fryers
const uint8_t   default_split_vat_global_filter_cycles = 6;  // Standard LOV setting.
const uint8_t   default_full_vat_global_filter_cycles = 12;  // Standard LOV setting.
const uint16_t  default_global_filter_time = 0;

/*  The "DEFAULT" values are mainly used when performing an initialize operation.  */

const uint8_t default_language_code        = LCODE_ENGLISH;
const uint8_t default_second_language_code = LCODE_SPANISH;   // SECOND_LANGUAGE_NONE;


//  D a t e   &   T i m e
const uint8_t  default_auto_dst_adj = DST_OFF;   //  Automatic Adjustment for Daylight Saving Time?
const uint16_t default_begin_new_day_ctime = 3*60*30;    // 3:00 AM  (3 hrs * 60min/hr * 30ticks/min)


//  I d l e       // IDLE ADDED: 1/11/2013 JLD
const uint8_t 	default_auto_idle_minutes = 30;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_f = 200;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_c = 93;      // Initialized 3/21/2013   JLD

//  C o m m u n i c a t i o n s   &   M i s c e l l a n e o u s

// Comment out options that should not be enabled by default:
const uint16_t  default_misc_options = 0
												//	+ misc_ALARM_AUTO_CANCEL	-- McD has Manual Cancel alarms
												//	+ misc_USER_POLISH_ENABLED
													+ misc_HEAT_ERR_ENABLED
#if LOW_TMP_LOCKOUT_FEATURE
// 10/22/2026:  This project does not conditionally compile the low temperature lockout feature into the code
// at this time.  The software today always checks for low temperature conditions while attempting to start a cook.
// If the feature was added then misc_LOW_TMP_LOCKOUT should be set so that software would go into low temperature
// lockout mode when appropriate as operates today.
// If the feature was added and disabled (misc_LOW_TMP_LOCKOUT not set), the software would ignore low temperature
// conditions while attempting to start a cook.
//
// Should be enabled if LOW_TMP_LOCKOUT_FEATURE is defined in project.
// If enabled, a low temperature will prevent a cook from starting.
// If disabled, low temperatures do not stop a cook start.
// NOTE:  This code also uses a seconds since ready timer which can override
// the low temperature condition.  i.e. oil temperature is low but it's only
// been 5 seconds since ready so allow a cook to start.
													+ misc_LOW_TMP_LOCKOUT
#endif
                                                            //	+ misc_MODBUS_COM_ENABLED
												//	+ misc_OK_TO_SKIP_SKIM
													;

//const uint8_t  default_comm_int16_terface = CI_MODBUS;     //  Default to MODBUS-to-LONWORKS gateway for all fryers

//  Options for DataLogging protocol
//const uint8_t  default_datalog_format_code = DFC_ACTIVITY;     //  Selects data format

//const uint8_t	default_datalog_trigger_code = DTC_TIMED_AUTO;   //  Automatic timed logging?  Event based?  Etc.

const int16_t  default_datalog_auto_period_secs = 1;     //  Logging Period in seconds, for auto timed logging



const uint8_t  default_melt_cycle_option = MCO_LIQUID;

const uint8_t  default_deg_c_pref = FALSE;


//  C l e a n - o u t  (fryer boil-out mode)
const uint8_t   default_clean_out_minutes = 0;        //  Clean-out disabled
const int16_t   default_clean_out_tmp_f = 195;
const int16_t   default_clean_out_tmp_c = 90;



/*   P R O D U C T    R E C O R D   I N I T I A L I Z A T I O N    */

const int16_t default_cook_setpt_f =  350;
const int16_t default_cook_setpt_c =  175;

const alarm_type    empty_alarm = {  0  };   //  secs




// ------------------  D E F A U L T   P R O D U C T   R E C O R D S  -------------------
//
//  These definitions must exactly match the product record definitions
//
// --------------------------------------------------------------------------------------


const prod_type empty_prod =
     {
     //  checkvalue
           0,

     //  name[8],   abbrev[3], "name edited", 
        "EMPTY   ",   "EMP",       FALSE,
                           
     //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
        (0*60 +0),      360,           5,             0,              20,         5,

     //  alarm[0], alarm[1], 		Note: McD has only TWO alarms, and alarm struct has only .secs.
        {  {0},      {0}  },		// McD Prod rec alarms DO NOT have unused "max active" field.

     //  quality_secs,
         0,

     //  product_flags    See notes in struct prod_type definition
         0
     };


// NOTE: For the Chinese market, all "languages" use English for product names and abbreviations.
// ALSO: All zones, gas & electric have the same values; the values specified for McDonalds China.

const prod_init_type nuggets_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "NUG     ",  "NUG     ","NUG     ",  "NUG     ","NUG     ",  "NUG     ", "NUG     ", "NUG     " },
     { "NUG",       "NUG",     "NUG",       "NUG",     "NUG",       "NUG",      "NUG",      "NUG" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,          FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },
          
          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +30),      360,          7,           0,              10,          25     },

     }

};



const prod_init_type mcchicken_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "McCk    ",  "McCk    ","McCk    ",  "McCk    ","McCk    ",  "McCk    ", "McCk    ", "McCk    " },
     { "McC",       "McC",     "McC",       "McC",     "McC",       "McC",      "McC",      "McC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE  },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           5,          0,              20,         15     },

     }

};



const prod_init_type chicken_wings_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "WINGS   ",  "WINGS   ","WINGS   ",  "WINGS   ","WINGS   ",  "WINGS   ", "WINGS   ", "WINGS   " },
     { "WNG",       "WNG",     "WNG",       "WNG",     "WNG",       "WNG",      "WNG",      "WNG" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { (1*60 + 30),  0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (6*60 +10),      360,            0,          0,              10,         20     },

     }

};



const prod_init_type gcfb_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "GCFB    ",  "GCFB    ","GCFB    ",  "GCFB    ","GCFB    ",  "GCFB    ", "GCFB    ", "GCFB    " },
     { "GCF",       "GCF",      "GCF",      "GCF",      "GCF",      "GCF",      "GCF",      "GCF" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (5*60 +00),      360,           0,            0,             20,         20     },

     }

};



const prod_init_type spicy_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "SCFB    ", "SCFB    ", "SCFB    ", "SCFB    ", "SCFB    ", "SCFB    ", "SCFB    ", "SCFB    " },
     { "SCF",      "SCF",      "SCF",      "SCF",      "SCF",      "SCF",      "SCF",      "SCF" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (4*60 +30),      360,           0,           0,              20,         20     },

     }

};



const prod_init_type pie_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "PIE     ", "PIE     ", "PIE     ", "PIE     ", "PIE     ", "PIE     ", "PIE     ", "PIE     " },
     { "PIE",      "PIE",      "PIE",      "PIE",      "PIE",      "PIE",      "PIE",      "PIE" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +0),      360,           5,           0,              20,         20     },

     }

};




const prod_init_type fish_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "FISH    ", "FISH    ", "FISH    ", "FISH    ", "FISH    ", "FISH    ", "FISH    ", "FISH    " },
     { "FSH",      "FSH",      "FSH",      "FSH",      "FSH",      "FSH",      "FSH",      "FSH" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),      360,           3,         -10,              20,         15     },

     }

};



const prod_init_type fries_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "FFRY    ", "FFRY    ", "FFRY    ", "FFRY    ", "FFRY    ", "FFRY    ", "FFRY    ", "FFRY    " },
     { "FRY",      "FRY",      "FRY",      "FRY",      "FRY",      "FRY",      "FRY",      "FRY" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 30,        0 },      (7*60) +0,      TRUE,     FALSE   },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

     }

};



const prod_init_type vcut_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "VCUT    ", "VCUT    ", "VCUT    ", "VCUT    ", "VCUT    ", "VCUT    ", "VCUT    ", "VCUT    " },
     { "VC ",      "VC ",      "VC ",      "VC ",      "VC ",      "VC ",      "VC ",      "VC " },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      (10*60) +0,      TRUE,     FALSE   },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (3*60 +00),     335,            3,           0,              30,          3     },

     }

};



const prod_init_type hash_browns_default_data =
{   
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "HBRN    ", "HBRN    ", "HBRN    ", "HBRN    ", "HBRN    ", "HBRN    ", "HBRN    ", "HBRN    " },
     { "HBR",      "HBR",      "HBR",      "HBR",      "HBR",      "HBR",      "HBR",      "HBR" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      (10 * 60) +0,   TRUE,     FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone
     
          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {   (2*60 +45),      360,           10,          0,              30,          5     },

     }

};



const prod_init_type psbc_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "PSBC    ", "PSBC    ", "PSBC    ", "PSBC    ", "PSBC    ", "PSBC    ", "PSBC    ", "PSBC    " },
     { "PSB",      "PSB",      "PSB",      "PSB",      "PSB",      "PSB",      "PSB",      "PSB" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { (1*60 +30),        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     360,           0,           0,              20,         20     },

     }

};



const prod_init_type youtiao_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "YOUTIAO ", "YOUTIAO ", "YOUTIAO ", "YOUTIAO ", "YOUTIAO ", "YOUTIAO ", "YOUTIAO ", "YOUTIAO " },
     { "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT ",      "YT " },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      10*60,        TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (1*60 +30),     360,           0,           0,              20,         20     },

     }

};



const prod_init_type bcc_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "BCC     ", "BCC     ", "BCC     ", "BCC     ", "BCC     ", "BCC     ", "BCC     ", "BCC     " },
     { "BCC",      "BCC",      "BCC",      "BCC",      "BCC",      "BCC",      "BCC",      "BCC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (5*60 +00),     360,           0,           0,              20,         20     },

     }

};



const prod_init_type bic430_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "BIC430  ", "BIC430  ", "BIC430  ", "BIC430  ", "BIC430  ", "BIC430  ", "BIC430  ", "BIC430  " },
     { "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (4*60 +30),     330,           0,           0,              20,         20     },

     }

};



const prod_init_type bic630_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "BIC630  ", "BIC630  ", "BIC630  ", "BIC630  ", "BIC630  ", "BIC630  ", "BIC630  ", "BIC630  " },
     { "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (6*60 +30),     330,           0,           0,              20,         20     },

     }

};



const prod_init_type bic230_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "BIC230  ", "BIC230  ", "BIC230  ", "BIC230  ", "BIC230  ", "BIC230  ", "BIC230  ", "BIC230  " },
     { "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (2*60 +30),     330,           0,           0,              20,         20     },

     }

};



const prod_init_type bic300_default_data =
{
     // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
     { "BIC300  ", "BIC300  ", "BIC300  ", "BIC300  ", "BIC300  ", "BIC300  ", "BIC300  ", "BIC300  " },
     { "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC",      "BIC" },

     //  alarm[0], alarm[1], quality_secs, aif_disable, quantity_input_required   Note: McD has only TWO alarms!
     {  { 0,        0 },      0,           TRUE,        FALSE },

     {    //  Need cook settings for Elec and Gas for each world zone

          //  --- US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- Europe, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- Europe, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- China, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- China, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- Non-US, ELEC ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

          //  --- Non-US, GAS ---
          //  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
          {    (3*60 +00),     330,           0,           0,              20,         20     },

     }

};





/* --------------------- P R O D _ D E F A U L T _ D A T A _ P T R   A R R A Y ---------------------- */

const prod_init_type* const prod_default_data_ptr[NUM_PRODS] = 

           {  
               #define NUG 0
               &nuggets_default_data,        //   0     P1

               #define McC 1
               &mcchicken_default_data,      //   1     P2

               #define WNG 2
               &chicken_wings_default_data,  //   2     P3

               #define GCF 3
               &gcfb_default_data,           //   3     P4

               #define FSH 4
               &fish_default_data,           //   4     P5

               #define HBR 5
               &hash_browns_default_data,    //   5     P6

               #define SCF 6
               &spicy_default_data,          //   6     P7

               #define PIE 7
               &pie_default_data,            //   7     P8

               #define PSB 8
               &psbc_default_data,           //   8     P9

               #define YT  9
               &youtiao_default_data,        //   9     P10

               #define BCC 10
               &bcc_default_data,            //   10    P11

               #define FF  11
               &fries_default_data,          //   11    P12

               #define VC  12
               &vcut_default_data,           //   12    P13

               #define BIC430 13
               &bic430_default_data,         //   13    P14

               #define BIC630 14
               &bic630_default_data,         //   14    P15

               #define BIC230 15
               &bic230_default_data,         //   15    P16

               #define BIC300 16
               &bic300_default_data,         //   16    P17

               0,                            //  17     P18
               0,                            //  18     P19
               0,                            //  19     P20


               0,                            //  20     P21
               0,                            //  21     P22
               0,                            //  22     P23
               0,                            //  23     P24
               0,                            //  24     P25

               0,                            //  25     P26
               0,                            //  26     P27
               0,                            //  27     P28
               0,                            //  28     P29
               0,                            //  29     P30
           };											// MOV HAS ONLY 30 PRODUCTS.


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
//     int16_t  buttonToProductIdx[10]; // Holds prod index 0-MAX_PROD_INDEX, 0xFF = unassigned
//
//     int16_t left_side_tmr_mode;                //  TM_MULTI or TM_DEDICATED
//     int16_t left_side_dedicated_prod_btn_num;  //  Product button index, 0..9
//
//     int16_t right_side_tmr_mode;
//     int16_t right_side_dedicated_prod_btn_num;
//     } quick_config_type;


const quick_config_type quick_config[] =
{
	//  The "dedicated product" number determines the default vat temperature,
	//  even if the vat is set to operate in Multi-Product mode.
	//  For Full Vat fryers, the right-side dedicated product is used.
	//  NOTE: Dedicated product is BUTTON NUMBER (0..9)!  (Not product number)

	{  // QuickConfig [0]
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"EMPTY   ",   { EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_MULTI, 0,         TM_MULTI, 0
	},

	{  // QuickConfig [1]
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"FF/HBR  ",   { FF,    EMPTY, HBR,   EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_DEDICATED, 0,     TM_DEDICATED, 0
	},

	{  // QuickConfig [2]
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"CHKN    ",   { NUG,   McC,   WNG,   EMPTY, EMPTY,  EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_MULTI, 0,         TM_MULTI, 0
	},

	{  // QuickConfig [3]
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"CHKN+FSH",   { NUG,   McC,   WNG,   EMPTY, EMPTY, FSH,   EMPTY, EMPTY, EMPTY, EMPTY },
		TM_MULTI, 0,         TM_DEDICATED, 5
	}
};

const uint8_t numQuickConfigs = sizeof(quick_config) / sizeof(quick_config[0]);

const uint8_t default_full_vat_quick_config = 1;

const uint8_t default_split_vat_quick_config = 2;



/* end of file */
