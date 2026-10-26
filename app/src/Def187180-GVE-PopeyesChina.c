/* *********************************************************************** */
/*                                                                         */
/*            D e f 1 8 7 1 8 0 - G V E - P o p e y e s C h i n a . c      */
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


const char software_hp_part_num_text7[8] = "187180A";

const char software_id_text8[9] =  "POPEYES ";

const uint8_t show_henny_penny_for_intro = TRUE;

const uint8_t thisSoftwareGetsProdProgAllAccess = TRUE;	// Gen Mkt sees ALL product settings in Level 1 (or Level 2)


//  In Mfg Mode *EA Test ONLY* we will set fryer type to this default value.
//  In all other inits, we will preserve fryer type through an init operation.
const uint8_t default_fryer_type = 0;  //  default to Elec, Full vat.  Not Gas, not split.

const uint8_t default_world_zone = wz_US;  // Set only in EA Test Mode.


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
const int16_t  default_full_vat_cook_setpt_f = 335;       //  French Fries
const uint8_t  default_full_vat_tmr_mode = TM_DEDICATED;
const uint8_t  default_full_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT
const int16_t  default_split_vat_cook_setpt_f = 345;      //  Nuggets, McChicken, Selects, Crispy
const uint8_t  default_split_vat_tmr_mode = TM_MULTI;
const uint8_t  default_split_vat_dedicated_prod_btn_num = 0;

//  SPLIT VAT -- LAST VAT (Fish vat)
const int16_t  default_split_vat_last_vat_cook_setpt_f = 350;      //  Fish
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
const uint8_t  default_auto_dst_adj = DST_USA;   //  Automatic Adjustment for Daylight Saving Time?
const uint16_t default_begin_new_day_ctime = 3*60*30;    // 3:00 AM  (3 hrs * 60min/hr * 30ticks/min)


//  I d l e       // IDLE ADDED: 1/11/2013 JLD
const uint8_t 	default_auto_idle_minutes = 30;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_f = 200;     // Initialized 3/21/2013   JLD
const int16_t  default_idle_tmp_setpt_c = 93;      // Initialized 3/21/2013   JLD

// C o m m u n i c a t i o n s   &   M i s c e l l a n e o u s

// Comment out options that should not be enabled by default:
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
//
													+ misc_LOW_TMP_LOCKOUT
#endif
													+ misc_AUTO_MONDAY_REPORT
													+ misc_MODBUS_COM_ENABLED		// ModBus Enabled?
													+ misc_OK_TO_SKIP_SKIM
													;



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

#ifdef COOK_INTERVALS_SUPPORTED
const interval_type empty_intvl =
{
    .secs = 0,
    .oil_tmp_setpt_f = 330,
};
#endif // COOK_INTERVALS_SUPPORTED


// ------------------  D E F A U L T   P R O D U C T   R E C O R D S  -------------------
//
//  These definitions must exactly match the product record definitions
//
// --------------------------------------------------------------------------------------


const prod_type empty_prod =
{
    .checkvalue = 0,
    .name = "EMPTY   ",
    .abbrev = "EMP",
    .name_was_edited = FALSE,

#ifdef COOK_INTERVALS_SUPPORTED
    .num_of_intvls = 0,
    .intvl =
    {
        [0] = {(0*60 +0),  335},
        // remaining intervals (if any) auto-zero
    },
#else // 1 interval only!
    .cook_secs = (0*60 +0),
    .oil_tmp_setpt_f = 335,
#endif

    .load_comp = 5,
    .load_comp_ofs_f = 0,
    .load_anticip_secs = 20,
    .cooking_pc_factor = 3,

    .alarm =
    {
        [0] = {0, 5},
        [1] = {0, 5},
        [2] = {0, 5},
        // remaining alarms (if any) auto-zero
    },

    .quality_secs = 0,
    // There are two product flags: PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED and PRODUCT_FLAG_AIF_DISABLE
    // Quantity input is turned off.  Products trigger filtering based on global cooks.
    .product_flags = 0,
};




/*GJS
// NOTE:  Chinese has not been added as a language; so, the additional_prod_init routine was added below
// so that substitutions for the name (APMC) and abbrev (APC, also called cook id) could be done.
// If Chinese was added as a language then every text message would need a new field with the
// chinese language support.
*/

// Added to make product initialization clearer.
enum
{
	US_ELEC,
	US_GAS,
	EUROPE_ELEC,
	EUROPE_GAS,
	CHINA_ELEC,
	CHINA_GAS,
	OTHER_ELEC,
	OTHER_GAS
};

// Popeyes China product 1.  No name has been given to product yet.  cjv.
// All Popeyes China products have the possibility of multiple cook intervals.
// So, no need to add cc flag COOK_INTERVALS_SUPPORTED.

const prod_init_type product1_default_data =
{
    // char name[MAX_LCODE+1][PROD_NAME_NUM_CHARS]:
    // English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
    //{ " PROD-1 ", " PROD-1 ", " PROD-1 ", " PROD-1 ", " PROD-1 ", " PROD-1 ", " PROD-1 ", " PROD-1 " },

	.name =
	{
		[LCODE_ENGLISH] =         " PROD-1 ",
		[LCODE_FRENCH] =          " PROD-1 ",
		[LCODE_CANADIAN_FRENCH] = " PROD-1 ",
		[LCODE_SPANISH] =         " PROD-1 ",
		[LCODE_PORTUGUESE] =      " PROD-1 ",
		[LCODE_GERMAN] =          " PROD-1 ",
		[LCODE_SWEDISH] =         " PROD-1 ",
		[LCODE_RUSSIAN] =         " PROD-1 ",
	},

	// char abbrev[MAX_LCODE+1][PROD_ABBREV_NUM_CHARS]:
    //{ "P-1",      "P-1",      "P-1",      "P-1",      "P-1",      "P-1",      "P-1",      "P-1" },

	.abbrev =
	{
		[LCODE_ENGLISH] =         "P-1",
		[LCODE_FRENCH] =          "P-1",
		[LCODE_CANADIAN_FRENCH] = "P-1",
		[LCODE_SPANISH] =         "P-1",
		[LCODE_PORTUGUESE] =      "P-1",
		[LCODE_GERMAN] =          "P-1",
		[LCODE_SWEDISH] =         "P-1",
		[LCODE_RUSSIAN] =         "P-1",
	},


	// core_settings struct:
    //  alarm[0],  alarm[1],  alarm[2], quality_secs, aif_disable, quantity_input_required
    //{   {  0,      0,        0  },     (7*60 +0),    TRUE,        FALSE },

	.core_settings =
	{
		.alarm_secs =
		{
			[0] = 0,
			[1] = 0,
			[2] = 0,
		},
		.quality_secs = (7*60 + 0),
		.aif_disable = FALSE,
		.quantity_input_required = FALSE,
	},

    .num_of_intvls = 5,

    .cook_settings =
    {
        [US_ELEC] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

		[US_GAS] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [EUROPE_ELEC] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [EUROPE_GAS] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [CHINA_ELEC] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [CHINA_GAS] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [OTHER_ELEC] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },

        [OTHER_GAS] =
        {
            .intvl =
            {
                [0]	= {(12*60 + 0),  330},
                [1] = {(11*60 + 55), 320},
                [2] = {(10*60 + 0),  315},
                [3] = {(7*60  + 0),  320},
                [4] = {(2*60 + 0),  330},
            },
            .load_comp = 3,
            .load_comp_ofs_f = 0,
            .load_anticip_secs = 30,
            .cooking_pc_factor = 3,
        },
    }
};

const prod_init_type fries_default_data =
{
	// char name[MAX_LCODE+1][PROD_NAME_NUM_CHARS]:
	// English     French     CanFrench    Spanish    Portuguese   German      Swedish     Russian
	{ "FR FRIES", "FRITES  ", "FRITES  ", "PAPAS F ", "FRITAS  ", "FRIT    ", "FRIES   ", "\xD4\xD0\xC8     " },
	// char abbrev[MAX_LCODE+1][PROD_ABBREV_NUM_CHARS]:
	{ "FRY",      "FRI",      "FRI",      "PAP",      "FRI",      "FRI",      "FRY",      "\xD4\xD0\xC8" },

	// core_settings struct:
	//  alarm[0],  alarm[1],  alarm[2], quality_secs, aif_disable, quantity_input_required
	{   {  30,      0,        0  },     (7*60 +0),    FALSE,        FALSE },

	// Number of intervals:
	1,

	{    //  Need cook settings for Elec and Gas for each world zone

			//  --- US, ELEC ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- US, GAS ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- Europe, ELEC ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- Europe, GAS ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- China, ELEC ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- China, GAS ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- Non-US, ELEC ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

			//  --- Non-US, GAS ---
			//  cook_secs, oil_tmp_setpt_f, load_comp, load_comp_ofs_f, load_anticip, cooking_pc
			{   {{(3*60 +10),     335}},            3,           0,              30,          3     },

	}
};


/* --------------------- P R O D _ D E F A U L T _ D A T A _ P T R   A R R A Y ---------------------- */
// Note:  Returning a 0 = returning a null pointer.  i.e. no product data for initialization.
const prod_init_type* const prod_default_data_ptr[NUM_PRODS] =
{
// If no cook intervals then use standard Fry as first product.
// If code built for cook intervals then use Product 1 as first product.
#ifdef COOK_INTERVALS_SUPPORTED
#define PR1 0                     // Index, Product
    &product1_default_data,       // 0      P1
#else
#define FRY 0
    &fries_default_data,          // 0      P1
#endif    
    0,                            // 1      P2
    0,                            // 2      P3
    0,                            // 3      P4
    0,                            // 4      P5

    0,                            // 5      P6
    0,                            // 6      P7
    0,                            // 7      P8
    0,                            // 8      P9
    0,                            // 9      P10

    0,                            // 10     P11
    0,                            // 11     P12
    0,                            // 12     P13
    0,                            // 13     P14
    0,                            // 14     P15

    0,                            // 15     P16
    0,                            // 16     P17
    0,                            // 17     P18
    0,                            // 18     P19
    0,                            // 19     P20


    0,                            // 20     P21
    0,                            // 21     P22
    0,                            // 22     P23
    0,                            // 23     P24
};                                // Popeyes China MOV has only 24 products.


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

	{  // QuickConfig [0]
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"EMPTY   ",   { EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_MULTI, 0,         TM_MULTI, 0
	},

// If no cook intervals then use standard Fry as first product.
// If cook intervals then use Product 1 as first product.
// NOTE:  Only one of the quick config [1] is built into the code base.
#ifdef COOK_INTERVALS_SUPPORTED
	{  // QuickConfig [1] -- Fries on button 1, buttons 2..0 assigned to empty prods P2..P10.
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"POPEYES1",   { PR1,  EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_DEDICATED, 0,     TM_DEDICATED, 0
	},
#else
	{  // QuickConfig [1] -- Fries on button 1, buttons 2..0 assigned to empty prods P2..P10.
		//  Buttons:    0      1      2      3      4      5      6      7      8      9
		"FRIES   ",   { FRY,  EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY, EMPTY },
		TM_DEDICATED, 0,     TM_DEDICATED, 0
	},
#endif
};


const uint8_t numQuickConfigs = sizeof(quick_config) / sizeof(quick_config[0]);

const uint8_t default_full_vat_quick_config = 1;

const uint8_t default_split_vat_quick_config = 1;



/* end of file */
