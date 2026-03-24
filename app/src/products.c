/* *********************************************************************** */
/*                                                                         */
/*                          P r o d u c t s . C                            */
/*                                                                         */
/*  This file provides database routines, particularly for product         */
/*  (program) record management, checksum calculations, etc.               */
/*                                                                         */
/* *********************************************************************** */

#include "MyDefs.h"

#include "CRC_public.h"
#include "GPTimer3_public.h"
#include "GPTimer5_public.h"
#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"
#include "Watchdog_public.h"

#include "ActivityLog.h"
#include "DefXXXXX.h"    /*  Default and customized settings, etc.  */
#include "DigInp.h"
#include "eeFileIo.h"
#include "FryrMode.h"
#include "Misc.h"
#include "OutpCtrl.h"
#include "Products.h"
#include "Put.h"         /*  Using "put_text", etc., to init product names  */
#include "Stats.h"
#include "SysParms.h"

// Variables:

uint8_t	prod_settings_available; 	//  Reset to FALSE immediately at pwr up.
												//  Set TRUE when all 40 products avail in RAM.

prod_type  prod[NUM_PRODS] __attribute__((section(".battBup_noinit")));

//  p r o d _ s t a t u s   a r r a y
//  These flags indicate which product records have been updated and need to be saved to
//  eeprom, and which records have faded out or been trashed out and need to be read
//  in again from eeprom.

uint8_t  prod_status[NUM_PRODS] __attribute__((section(".battBup_noinit")));    //  (does not include the Dummy product)

enum
{
	PS_OK=0,           
	PS_NEED_TO_FETCH,
	PS_FETCHING,     
	PS_NEED_TO_SAVE, 
	PS_SAVING,
	NUM_OF_PROD_STATUS
};		
	
#define PS_MAX_VALUE     NUM_OF_PROD_STATUS-1

uint8_t  prod_save_delay_tmr_16hz __attribute__((section(".battBup_noinit")));
uint8_t  prod_save_delay_prod_num __attribute__((section(".battBup_noinit")));
uint8_t  prod_data_total_loss_yn[NUM_PRODS] __attribute__((section(".battBup_noinit")));   //  YES ==>  lost both copies of prod 

uint8_t  prod_validity_check_tmr_16hz;   //  16 hz countdown, stops at 0


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

//  Validity check index.  Every few seconds, we scan through the array of products
//  and validate the checksum for each product record, individually.
static uint8_t v_chk_index;	//  product array manager product index

static uint8_t rd_wr_index;	//  product rd/wr manager product index

static const prod_init_type* prod_init_ptr;	//  default product pointer -- used to init product record to default



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/*-----------------------------------------------------------------------------
*  c a l c d _ p r o d _ c h e c k v a l u e
*
*  This routine calculates the checkvalue for the product record pointed to by
*  "prod_ptr", and returns the calculated value to the caller.  This routine
*  DOES NOT install the checkvalue into the product record.
*
*  The "checkvalue" field must always be the last field (word) in the product
*  record.  This routine uses byte pointers to calculate the checkvalue of
*  individual bytes in the record UP TO BUT NOT INCLUDING the "checkvalue"
*  field itself.
*-----------------------------------------------------------------------------*/
uint16_t calcd_prod_checkvalue( prod_type *prod_ptr )

     {

     //  Skip the prod.chkvalue field by starting 2 bytes past the start of the record
     return(  calcd_checkvalue2( ((uint8_t*)prod_ptr)+2, sizeof(prod_type)-2 )   );
     
     }


// --------------------------------------------------------------------------------------
//   s e t _ p r o d _ x _ n a m e _ a n d _ a b b r e v 
//
//  This routine sets the name and abbrev fields to the generic "PROD XX" and "PXX" values
//  (i.e. "PROD 01" / "P01",   "PROD 18" / "P18", etc.
// --------------------------------------------------------------------------------------

static void set_prod_x_name_and_abbrev( prod_type *prod_ptr, uint8_t prod_num )
     {
     //  Initially, fill both fields with blanks 
     //  (in case fields are longer then what we are going to put in them)
     memset( &((*prod_ptr).name), ' ', PROD_NAME_NUM_CHARS );
     memset( &((*prod_ptr).abbrev), ' ', PROD_ABBREV_NUM_CHARS );

     //  Set the NAME and ABBREV using the product number
     put_ptr = (char *)&((*prod_ptr).name);
     put_text( "PROD " );
     put_2dig( prod_num+1, ZBLANK_NO );

     put_ptr = (char *)&((*prod_ptr).abbrev);
     put_text( "P" );
     put_2dig( prod_num+1, ZBLANK_NO );
     
     (*prod_ptr).name_was_edited = FALSE;
     }

/*------------------------------------------------------------------------------------------------------------------
 *  e r a s e _ p r o d _ r e c o r d
 *
 *  This routine sets the indicated product record to the "empty" state and calculates a valid checkvalue
 *  for the newly-erased record.
 *
 *  Note that the product record erased is not necessarily one of the actual product array records --
 *  it can be ANY product record pointed to by prod_ptr (ie the prog_product record, etc.).
 *  Consequently, this routine DOES NOT set a need-to-save flag, or do anything to the validity status, etc.
 *  If that activity is desired, the caller should follow this routine with a call to "finish_prod_edit_and_save()".
 *
 * ----------------------------------------------------------------------------------------------------------------- */
void erase_prod_record( prod_type *prod_ptr, uint8_t prod_num )

     {
     //  Simply copy the "empty" product record into this one, then update the ckvalue
     memcpy( prod_ptr, &empty_prod, sizeof(prod_type) );

     //  Set the name to "PROD XX" and the abbrev to "PXX"
     set_prod_x_name_and_abbrev( prod_ptr, prod_num);

     //  Finally, calculate the "check value" for this product record 
     prod_ptr->checkvalue = calcd_prod_checkvalue( prod_ptr );

     }


// --------------------------------------------------------------------------------------
//  s e t _ p r o d _ l c o d e d _ n a m e _ a n d _ a b b r e v
//
//  This routine sets the product.name and product.abbrev to the matching name for the 
//  CURRENT sys.language value.  The prod_num value is used to determine what slot
//  of the language arrays to use.
//
//  If the prod_num value is invalid, then no change will be made to the product names.
//  If sys.language_code is invalid, then the names will be initialized to English.
//
//  The text assignments here are strict memcopy's using the full size of the name or
//  abbrev field.  This routine WILL NOT pad with blanks, etc., if the name from the
//  array is too short.  The names in the arrays must be full length. 
// --------------------------------------------------------------------------------------
static void set_prod_lcoded_name_and_abbrev( prod_type *prod_ptr, uint8_t prod_num )
     {
     uint8_t  lang;
     
     if ( prod_num <= MAX_PROD_INDEX )
          {
          lang = sys3.language_code;
          if (lang > MAX_LCODE )
               lang = LCODE_ENGLISH;

          prod_init_ptr = prod_default_data_ptr[prod_num];
     
          if ( prod_init_ptr != 0 )
               {
               //  If we have default data available, set as specified
               memcpy( &((*prod_ptr).name), &((*prod_init_ptr).name[lang]), PROD_NAME_NUM_CHARS );

               memcpy( &((*prod_ptr).abbrev), &((*prod_init_ptr).abbrev[lang]), PROD_ABBREV_NUM_CHARS );
               }
          else {
               //  Else set the name to "PROD XX" and the abbrev to "PXX"
               set_prod_x_name_and_abbrev( prod_ptr, prod_num);
               }

          //  Just installed a default name
          (*prod_ptr).name_was_edited = FALSE;

          }
     
     }



// --------------------------------------------------------------------------------------
//  i n i t _ p r o d _ r e c o r d 
//
//  This routine initializes the indicated product record to the default values.
//
//  Note that the product record initialized is not necessarily one of the actual product
//  array records -- it can be ANY product record pointed to by prod_ptr (ie the prog_prod
//  record, etc.).  Consequently, this routine DOES NOT set a need-to-save flag, or do 
//  anything to the validity status, etc.  If that activity is desired, the caller should
//  follow this routine with a call to "finish_prod_edit_and_save()".
// --------------------------------------------------------------------------------------
void init_prod_record( prod_type *prod_ptr, uint8_t prod_num )
{
     uint8_t  i;
#ifdef COOK_INTERVALS_SUPPORTED
     uint8_t  j;
#endif
     
     //  First, see if there IS any init data for this product.  
     prod_init_ptr = prod_default_data_ptr[prod_num];

     //  If so, copy the default product data, then set the name to current language version
     if ( prod_init_ptr != 0 )
          {
   	    //  The core settings are the same for all world zones
#ifdef McDONALDS_MOV
   	  	 // McD retains original Alarm design of only 2 alarms and struct has only alarm.secs.
          (*prod_ptr).alarm[0].secs = (*prod_init_ptr).core_settings.alarm_secs[0];
          (*prod_ptr).alarm[1].secs = (*prod_init_ptr).core_settings.alarm_secs[1];
#else
          // All other (newer) software has 3 alarms and an unused "max active secs" setting.
          (*prod_ptr).alarm[0].secs = (*prod_init_ptr).core_settings.alarm_secs[0];
          (*prod_ptr).alarm[1].secs = (*prod_init_ptr).core_settings.alarm_secs[1];
          (*prod_ptr).alarm[2].secs = (*prod_init_ptr).core_settings.alarm_secs[2];

          // This alarm[].max_active variable not actually used, but we need to init it to something.
          // We keep it around so prod rec size is preserved -- don't break the prod rec.
          (*prod_ptr).alarm[0].xxx_max_active_secs = DEFAULT_ALARM_ACTIVE_SECONDS;
          (*prod_ptr).alarm[1].xxx_max_active_secs = DEFAULT_ALARM_ACTIVE_SECONDS;
          (*prod_ptr).alarm[2].xxx_max_active_secs = DEFAULT_ALARM_ACTIVE_SECONDS;
#endif
          (*prod_ptr).quality_secs = (*prod_init_ptr).core_settings.quality_secs;

          if ( (*prod_init_ptr).core_settings.aif_disable )
               {
               (*prod_ptr).product_flags |= PRODUCT_FLAG_AIF_DISABLE;
               }
          else
               {
               (*prod_ptr).product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
               }

          //  The cook settings depend on world zone (US, Europe, Other), and depend on gas or elec
          //  (index = 2*zone, plus 1 if gas)
          if ( sys3.world_zone <= wz_MAX_VALUE )  //  (guard against invalid zone value...)
               i = 2 * sys3.world_zone;           //  US Elec = [0], US Gas = [1], Euro Elec = [2], Euro Gas = [3], 
          else i = 0;                             //  NonUS Elec = [4], NonUS Gas = [5], etc.
          if ( sys1.fryer_type & ft_GAS ) i++;    
          
#ifdef COOK_INTERVALS_SUPPORTED
          //  N u m b e r   o f   I n t e r v a l s
          //  Get the number of intervals.  Validation of "num_of_intvls" is handled later: If the init
          //  record says here that it has 10 intvls for us, for example, but the product record can only
          //  hold 4 intvls, then we will set "num_of_intvls" to 10 here, but only copy the first 4 into the
          //  product record during the initialization copy loop.  We *will* later loop 10 times through,
          //  in order to step the "def_ptr" past the 10 intvls that are supposedly defined in the default
          //  product record.  After the copy loop, however, we will set "num_of_intvls" in the product
          //  record to 4 -- the actual number of intvls in the record.
          prod_ptr->num_of_intvls = prod_init_ptr->num_of_intvls;

          //  I n t e r v a l   S e t t i n g s
          //  If any intervals are defined, go get them...
          if (prod_ptr->num_of_intvls > 0)
          {
             //  Loop through as many times as init record specifies...
             for (j = 0;j < prod_ptr->num_of_intvls;j++)
             {
                //  ...but copy no more than MAX_INTVL intervals
                if (j <= PROD_REC_MAX_INTVL)
                {
                   prod_ptr->intvl[j] = prod_init_ptr->cook_settings[i].intvl[j];						// <-- Needs fixed to point within product init record.  Use i. cjv.
                }
             }
             //  Now go back and validate the number of intervals (see comments above)
             if (prod_ptr->num_of_intvls > PROD_REC_NUM_INTVLS)
             {
                prod_ptr->num_of_intvls = PROD_REC_NUM_INTVLS;
             }
          }

#else // 1 interval only.
          (*prod_ptr).cook_secs = (*prod_init_ptr).cook_settings[i].cook_secs;
          (*prod_ptr).oil_tmp_setpt_f = (*prod_init_ptr).cook_settings[i].oil_tmp_setpt_f;
#endif

          (*prod_ptr).load_comp = (*prod_init_ptr).cook_settings[i].load_comp;
          (*prod_ptr).load_comp_ofs_f = (*prod_init_ptr).cook_settings[i].load_comp_ofs_f;
          (*prod_ptr).load_anticip_secs = (*prod_init_ptr).cook_settings[i].load_anticip_secs;
          (*prod_ptr).cooking_pc_factor = (*prod_init_ptr).cook_settings[i].cooking_pc_factor;


          //  Update the Name and Abbrev to current operating language
          set_prod_lcoded_name_and_abbrev( prod_ptr, prod_num );
          //  This flag == FALSE indicates product is still using default name.  
          //  Later if we change languages we'll update prod name to new language.  
          //  Else if user has manually edited the name after prod was initialized, then
          //  we'll keep the name that the user has entered and we WON'T install the
          //  new-language prod name.
          (*prod_ptr).name_was_edited = FALSE;

          // Require quantity input at start of cook?
          if ( (*prod_init_ptr).core_settings.quantity_input_required )
               {
               (*prod_ptr).product_flags |= PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
               }
               else
               {
               (*prod_ptr).product_flags &= ~PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
               }

          //  Finally, calculate the "check value" for this product record
          prod_ptr->checkvalue = calcd_prod_checkvalue( prod_ptr );
          }

     //  Else clear out the product to an "empty" record
     else erase_prod_record( prod_ptr, prod_num );

          
     }





/* -----------------------------------------------------------------------------------------------------------------
 *  f i n i s h _ p r o d _ e d i t _ a n d _ s a v e
 *
 *  This routine is called when some routine (ie here, prod prog mode, etc...) has just changed the value of a 
 *  parameter in the indicated product array record.  This routine "finishes" the edit by taking care of calculating
 *  a new checkvalue, setting the p_mgr_val_status[x] to "OK" (we just put good data into it), and setting the
 *  p_mgr_need_to_save_flag[x] to YES.
 *
 *  Note that no "save delay" timer is implemented.  This is because the product records are normally edited
 *  in a separate prog_prod record, and saves are generally requested just when we select a new prog product
 *  or as we exit prog mode, etc.
 * ----------------------------------------------------------------------------------------------------------------- */

void finish_prod_edit_and_save( uint8_t prod_num )
     {

     if ( prod_num <= MAX_PROD_INDEX )
          {
          prod[prod_num].checkvalue = calcd_prod_checkvalue( &prod[prod_num] );
          prod_status[prod_num] = PS_NEED_TO_SAVE;
          }

     }

// --------------------------------------------------------------------------------------
//  u p d a t e _ v a t _ s e t p t s
//
//  This routine is called after an "init all prods" or "init only default prods", to
//  assure that the vat setpoint temperatures are updated, if necessary, to conform to
//  the newly initialized product setpoints.
//
//  Vat tmp should always match the dedicated product tmps, even if operating in 
//  Non-dedicated mode.
// --------------------------------------------------------------------------------------

void update_vat_setpts( void )
{
	uint8_t  pnum;
	uint8_t 	i;

	// If any components are invalid, simply assure something valid gets installed.

	// VALIDATION:
	// Validate the "vat is dedicated to *button* i" value for each side.  Fix if needed.
	if ( sys3.left_side_dedicated_prod_btn_num > MAX_PROD_BTN_NUM )
	{
		sys3.left_side_dedicated_prod_btn_num = 0;		// "finish edit and save" called below.
	}

	if ( sys3.right_side_dedicated_prod_btn_num > MAX_PROD_BTN_NUM )
	{
		sys3.right_side_dedicated_prod_btn_num = 0;		// "finish edit and save" called below.
	}

	// NOTE: buttonToProductIdx[i] indicates what product is assigned to button i.
	// buttonToProductIdx[i] = 0xFF indicates that button i has *no* product assigned to it.

	// LEFT *VAT*    (always put something there, even if this is a full vat)
	// Left vat tmp always comes from left *side* dedicated product (ignored if full vat)
	pnum = sys3.buttonToProductIdx[ sys3.left_side_dedicated_prod_btn_num ];
	if (pnum > MAX_PROD_INDEX)
	{
		pnum = 0;		// If invalid product or no product assigned (0xFF), default to product[0].
	}

#ifdef COOK_INTERVALS_SUPPORTED
	sys3.left_vat_cook_tmp_setpt_f = prod[pnum].intvl[0].oil_tmp_setpt_f;
#else // 1 interval only.
	sys3.left_vat_cook_tmp_setpt_f = prod[pnum].oil_tmp_setpt_f;
#endif

	// RIGHT *VAT*
	// If split vat: right vat tmp always comes from right *side*.
	if ( sys1.fryer_type & ft_SPLIT_VAT )
	{
		i = sys3.right_side_dedicated_prod_btn_num;
	}
	// Else full vat... try right side dedicated, else left side dedicated, etc.
	else {
		if ( sys3.right_side_tmr_mode == TM_DEDICATED )
			i = sys3.right_side_dedicated_prod_btn_num;
		else if ( sys3.left_side_tmr_mode == TM_DEDICATED )
			i = sys3.left_side_dedicated_prod_btn_num;
		else
			i = sys3.right_side_dedicated_prod_btn_num;
	}

	pnum = sys3.buttonToProductIdx[i]; // What product is assigned to our dedicated button?
	if (pnum > MAX_PROD_INDEX)
	{
		pnum = 0; // If invalid product or no product assigned (0xFF), default to product[0].
	}

#ifdef COOK_INTERVALS_SUPPORTED
	sys3.right_vat_cook_tmp_setpt_f = prod[pnum].intvl[0].oil_tmp_setpt_f;
#else // 1 interval only.
	sys3.right_vat_cook_tmp_setpt_f = prod[pnum].oil_tmp_setpt_f;
#endif

	finish_sys3_edit_and_save(3*16);		// Finish the official edit of the sys3 record.

	// Update the run-time variables as well.
	left_vat.cook_tmp_setpt_f = sys3.left_vat_cook_tmp_setpt_f;
	right_vat.cook_tmp_setpt_f = sys3.right_vat_cook_tmp_setpt_f;
}


// --------------------------------------------------------------------------------------
//  i n i t _ a l l _ p r o d s _ a n d _ s a v e
//
//  This routine is called to initialize ALL product records in the prod[] array to 
//  default values -- as when performing a system init or total init. 
//
//  This operation consists of initializing the RAM product array records and setting
//  the "need to save" flag for each to indicate "need to save to EEPROM".  This routine
//  does not actually save the records or wait around for them to be saved.
// --------------------------------------------------------------------------------------

void init_all_prods_and_save( void ) 
     {
     static uint8_t i;

     //  Init-to-defaults each record in the prod array, & set each to be saved to eeprom.
     for ( i = 0; i <= MAX_PROD_INDEX; i++ )
          {   
          init_prod_record( &(prod[i]), i );

          prod_status[i] = PS_NEED_TO_SAVE;
          }
     
     //  Update the vat regulating temps to match (possibly) new product temps
     update_vat_setpts();

     //  Tell ModBus routines to send the "All Product Records Initialized" action
     _queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, 0xFF );   //  "FF" = All Products

     prod_save_delay_tmr_16hz = 0;
     prod_save_delay_prod_num = 0;
     }


// --------------------------------------------------------------------------------------
//  i n i t _ o n l y _ d e f a u l t _ p r o d s _ a n d _ s a v e
//
//  NOTE: this routine ONLY affects products which have a non-empty default value
//  in the prod-init array.  Product positions which have "empty" init pointers in the
//  array will be left untouched by this routine.
//
//  This routine is called to re-initialize product records in the prod[] array to 
//  default values when changing world regions or changing between gas & elec.  If the
//  user has programmed settings into products which don't have any defined default
//  values, then those products will be preserved.
//
//  This operation consists of initializing the RAM product array records and setting
//  the "need to save" flag for each to indicate "need to save to EEPROM".  This routine
//  does not actually save the records or wait around for them to be saved.
// --------------------------------------------------------------------------------------

void init_only_default_prods_and_save( void ) 
     {
     uint8_t  i;

     //  Init-to-defaults all products that have default values defined.
     //  Set each to be saved to eeprom.
     for ( i = 0; i <= MAX_PROD_INDEX; i++ )
          {   
          if ( prod_default_data_ptr[i] != 0 )
               init_prod_record( &(prod[i]), i );

          prod_status[i] = PS_NEED_TO_SAVE;
          }
     
     //  Update the vat regulating temps to match (possibly) new product temps
     update_vat_setpts();

     //  Tell ModBus routines to send the "All Product Records Initialized" action
     _queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, 0xFF );   //  "FF" = All Products

     prod_save_delay_tmr_16hz = 0;
     prod_save_delay_prod_num = 0;
     }


// --------------------------------------------------------------------------------------
//  s e t _ a l l _ p r o d s _ l c o d e d _ n a m e _ a n d _ a b b r e v _ a n d _ s a v e
//
//  This routine sets product name and abbreviation for each product to the appropriate
//  value based on the current sys.language_code setting.  For any product that has
//  had its name manually changed, no changes are made.
// --------------------------------------------------------------------------------------

void set_all_prods_lcoded_name_and_abbrev_and_save( void ) 
     {
     static uint8_t i;

     //  Init-to-defaults each record in the prod array, & set each to be saved to eeprom.
     for ( i = 0; i <= MAX_PROD_INDEX; i++ )
          {   
          if ( prod[i].name_was_edited == FALSE )
               {
               set_prod_lcoded_name_and_abbrev( &(prod[i]), i );

               prod[i].checkvalue = calcd_prod_checkvalue( &(prod[i]) );

               prod_status[i] = PS_NEED_TO_SAVE;
               }
          }
     
     prod_save_delay_tmr_16hz = 0;
     prod_save_delay_prod_num = 0;
     }


//---------------------------------------------------------------------------------------
//  r u n _ p r o d _ r d _ w r _ m g r 
//
//  This routine checks to see if any product records from the RAM array need to be
//  saved to micro SD, or if any product records need to be read from micro SD into RAM.
//  The rd_wr_index controls which product record we examine on this call.  If the 
//  current prod is okay, we simply advance the index for the next call.  Otherwise,
//  if the current product needs to be saved or loaded, we initiate the transfer as
//  needed, then stay on the same product for multiple calls here until the task
//  is complete.
//---------------------------------------------------------------------------------------
static void run_prod_rd_wr_mgr( void )
{
uint8_t MicroSDWriteResult;
uint8_t MicroSDReadResult;

	//  - - - - - - - - -  R E A D / W R I T E   M A N A G E M E N T  - - - - - - - - -
	//  Do we need to save a product record to eeprom?  Do we need to read from eeprom?
	
	//  p r o d _ r d _ w r _ i n d e x :
	//  This index indicates which prod we are currently working with.  In general, we
	//  stay on one prod -- even for multiple consecutive calls to this routine -- until
	//  it's needs are completely taken care of.
	//  
	//  The product manager routine is called each pass through the main loop.  In a 
	//  single call here, we only deal with one product.  If the current product doesn't
	//  need anything, then we increment the index for the next call here (ie next pass
	//  through the main loop).  (see code in RD_WR_IDLE case...)
	//
	//  For example, if we need to write prod[i] to eeprom, we will request the write
	//  operation in this call to the prod mgr routine, then check for "write-to-ee 
	//  completed" in subsequent calls here, and retry if necessary, etc, until this
	//  product is taken care of.  Once we see the current product is ok, we then move
	//  on to the next product in the array for the next call to the product manager
	//  routine.  We could be on the same product for a dozen or more calls to the
	//  product manager routine before moving on to the next product index.

	//  First of all, validate the product manager rd/wr index (should *always* be valid)
	if ( rd_wr_index > MAX_PROD_INDEX )  rd_wr_index = 0;

   //  S y s t e m   S h u t d o w n   P e n d i n g ?
	//  If shutdown or power loss is imminent, don't start any reads or writes...
	if ( (ocSystemShutdownRequested == TRUE) || (pwr_fail_warning == TRUE) )
	{
		//  Can't risk losing power in the middle of a read or write.
		ocProdMgrShutdownOk = TRUE;
	}

	//  S D   C a r d   N o t   A v a i l a b l e ?
	//  Can't read or write if memory card is missing or is not accessible
	else if ( eeSdMemoryCardReady == FALSE )
	{
		//  Don't try to read or write if internal micro-SD card is not accessible.

	}	

	else
	{	
		//  Now see what the current product's needs are...
		//  N e e d   t o   S a v e ?
		if ( prod_status[rd_wr_index] == PS_NEED_TO_SAVE )
		{
			//  YES -- NEED TO SAVE IT
			//  If the "save delay timer" > 0, don't start the write yet.  
			if ( (prod_save_delay_prod_num == rd_wr_index)
					&& (prod_save_delay_tmr_16hz > 0) )
			{
				// Save delay is currently in effect for *this* product.
				// Move ahead to see if we can service another product below *.
			}
			//  Else if no delay write to USB.
			else 
			{
				if ( prod[rd_wr_index].checkvalue == CHECKVALUE_PLACEHOLDER )
				{
					prod[rd_wr_index].checkvalue = calcd_prod_checkvalue(&prod[rd_wr_index]);
				}
				// Save current selected product record to micro SD card.
				ee_buf.prod = prod[rd_wr_index];
				MicroSDWriteResult = eeWriteFile_EepromDat(&ee_buf.prod, 
																		 ee_addr_of_prod0 + (rd_wr_index*ee_size_of_each_prod), 
																		 sizeof( prod_type ));
				
				//  If write failed, generate an "E-46" non-volatile mem write error.
         	if ( MicroSDWriteResult != 0 )
         	{
	         	ee_eeprom_write_error_yna = YN_YES;
         	}
         	//  Clear the "need to save" status
				prod_status[rd_wr_index] = PS_OK;
			}
			//  Optimized below: * Advance to next product
		}

		//  N e e d   t o   F e t c h ?
		else if ( prod_status[rd_wr_index] == PS_NEED_TO_FETCH )
		{
			// Get current selected product record from micro SD card.
			MicroSDReadResult = eeReadFile_EepromDat( &ee_buf.prod,
																	ee_addr_of_prod0 + (rd_wr_index*ee_size_of_each_prod),
																	sizeof( prod_type ) );
			
			//  Validate the data just read.
			if ( (MicroSDReadResult == 0) &&
				  (ee_buf.prod.checkvalue == calcd_prod_checkvalue(&ee_buf.prod)) )
			{
				//  Copy the record into the actual product data array.
				prod[rd_wr_index] = ee_buf.prod;
				prod_status[rd_wr_index] = PS_OK;
				// Advance to next product:  * see common code below.
			}
			else
			{
				//  RAM and EEPROM copies both bad -- INIT the product record.
				init_prod_record( &prod[rd_wr_index], rd_wr_index );
				prod_status[rd_wr_index] = PS_NEED_TO_SAVE;
				prod_save_delay_tmr_16hz = 0;
				prod_save_delay_prod_num = rd_wr_index;

				//  Tell ModBus routines to send the "Product Record Changed" action
				_queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, rd_wr_index );

				//  Need to signal E-41, increment the "data total loss" count
				prod_data_total_loss_yn[rd_wr_index] = YN_YES;
				rt_data_total_loss_cnt++;
				//  NOTE: Error Reporting routine will reset the "prod data
				//  total loss" flag back to "NO" when the user presses a button
				//  to acknowledge the error.  Each product "data loss" error is
				//  reported and cleared individually.

				//  Advance to next product -- even though we need to save this one!
				//  We might have a bunch of prod's that need to be read from eeprom
				//  or initialized.  Don't waste time saving this record right now --
				//  take care of the other "fetch's" first.  Next time through when
				//  we scan to this product we'll take care of saving it.
				//  NOTE: * Common line of code below.
			}
		}               

		//  * Optimized -  current product doesn't need anything further.
		//  Move on to the next product for next time we come here.
		if ( ++rd_wr_index > MAX_PROD_INDEX )  rd_wr_index = 0;
	}
}


// ------------------------------------------------------------------------------------------------
//  p r o d G e t P r o d T o t a l L o s s C o u n t
//
//  Examines the prod_data_total_loss[] value for all products and returns the number of products
//  currently indicating TRUE (data was lost -- RAM copy and EEPROM copy both bad).
// ------------------------------------------------------------------------------------------------
unsigned int prodGetProdTotalLossCount( void )
{
	unsigned int i;
	unsigned int count;

	count = 0;
	for ( i = 0; i <= MAX_PROD_INDEX; i++ )
	{
		if ( prod_data_total_loss_yn[i] == YN_YES )
		{
			count++;
		}
	}

	return count;
}


//---------------------------------------------------------------------------------------
//  p u _ i n i t 1 _ l o a d _ p r o d _ s e t t i n g s
//
//  This routine is called at power-up after interrupts have been enabled.
//  It validates the products in RAM.  If RAM copy is bad, it reads from EEPROM.
//  If EEPROM copy is bad it resets to default value.
//  
//  NOTE: This routine will busy-wait until ALL products have good values in RAM.
//  Execution might take quite a while.  15 ms just to go through all 40 products
//  and validate the checkvalues.  Additional time required if re-reading from 
//  the EEPROM.  Additional time if EEPROM copy bad (3 times) and have to init.
//---------------------------------------------------------------------------------------

void pu_init1_load_prod_settings( void )
{
	uint8_t  i, bad_prod_cnt;
	
	//  Go through entire product array and verify checksums -- 
	//  Any product records that are bad must be read from EEPROM. 
	bad_prod_cnt = 0;
	
	for ( i = 0; i <= MAX_PROD_INDEX; i++ )
	{

		//  Note: We won't necessarily reset the status flags.  If a status flag = 
		//  "need to save", and the prod record looks good, we'll leave things as they
		//  are.  Its possible that we lost power just as we were about to write new
		//  product settings out to eeprom.  If we automatically reset the flag here,
		//  the settings in eeprom won't get updated, and eventually (after a ram fade
		//  or ram data trash) the "old" settings would suddenly re-appear.  (If code
		//  below sees prod data is bad, however, it will be sure to cancel save...)
		if ( prod_status[i] > PS_MAX_VALUE )
		{	 
			prod_status[i] = PS_OK;  //  reset ONLY if invalid...
		}		

		//  Reset the "data loss" error flags...
		prod_data_total_loss_yn[i] = YN_NO;

		//  If ram record is bad now (at pwr up), assume the RAM "faded" during pwr loss
		if ( (prod[i].checkvalue == CHECKVALUE_PLACEHOLDER) 
				|| (prod[i].checkvalue == calcd_prod_checkvalue(&prod[i]))  )
		{
			//  Product record in RAM still looks okay!
			//  Leave product record, status, just as they are.
		}
		else 
		{
			//  Found one that ISN'T good...
			bad_prod_cnt++;
			//  Set "need to read" -- rd_wr_mgr below will read record from eeprom
			prod_status[i] = PS_NEED_TO_FETCH;
			//  Tally another "product ram fade" count
			rt_prod_ram_fade_cnt++;
		}
	}

	//  Log how many products were faded (if any).  We can't log each, individual
	//  product because 10 products would overwrite our activity log cache.
	//  If products are faded, sys and stats probably were as well, and we also
	//  probably have PWR LOSS, PWR UP items, etc., already in the cache.
	if ( bad_prod_cnt > 0 )
	{	  
		alog_add_to_activity_log( 0, log_PROD_FADES, bad_prod_cnt, 0 );
	}

	//  No "save delay" yet     
	prod_save_delay_tmr_16hz = 0;
	prod_save_delay_prod_num = 0;

	//  We need to manually call the Rd/Wr state machine until all prod records
	//  in RAM are okay.  If RAM copy bad and we can't read a good record from eeprom,
	//  the prod rd/wr mgr will automatically initialize the prod record & eventually
	//  set to PS_OK.  
	//
	//  NOTE: We don't necessarily wait for SAVE's to complete -- we'll move on here as
	//  soon as all prod's have good data, even if data not actually saved to eeprom yet.

	//  Init the product array manager index...
	rd_wr_index = 0;

	//  If any prod's had bad RAM copies above, we'll loop here until the rd/wr mgr
	//  retrieves good copies from the eeprom, or gives up and initializes if needed.                            
	while ( bad_prod_cnt > 0 )
	{
		//  Keep watchdog reset, provided both interrupts still alive
		if ( TIM5_16hz_alive && TIM3_300hz_alive )
		{
			// disable_interrupt();  cjv.
			wdogReloadWatchdogTimer();
			TIM5_16hz_alive = FALSE;
			TIM3_300hz_alive = FALSE;
			// enable_interrupt();   cjv.       
		}

		//  Run the Read/Write state machine.  One call only handles one prod.
		//  Will take multiple calls to complete load or save of current prod. 
		//  Advances rd_wr_index when current prod is done.
		run_prod_rd_wr_mgr();

		//  Test all prods to see if any still need to be fetched from eeprom.
		//  We don't care if any were initialized and need to be saved to eeprom,
		//  because those products have good values in RAM.  It seems a little
		//  wasteful to do this scan every pass through the loop, but if we
		//  are reading/writing eeprom we are waiting on 100hz actions anyway.
		bad_prod_cnt = 0;
		for ( i = 0; i <= MAX_PROD_INDEX; i++ )
		{
			//  If marked as "need to fetch", RAM copy must be bad
			if ( (prod_status[i] == PS_NEED_TO_FETCH) || (prod_status[i] == PS_FETCHING) )
			{	
				bad_prod_cnt++;
			}
		}
	}

	//  AT THIS POINT... all 40 products in the product array are thought to have 
	//  "good" values.  They could actually have bad data if the prod record either
	//  in RAM or in EEPROM had bad data with a good checksum.  But in general,
	//  we consider all the product settings to be reliable from here on out.
	prod_settings_available = TRUE;

	//  Just did a validity check -- set validity index to "invalid" value and load up
	//  the "validity check tmr".  Index will sit at "past last product" value until 
	//  "validity_check_tmr" times out and kicks the index back to 0, which will trigger
	//   the product manager below to do another validity scan.
	v_chk_index = 0xFF;
	prod_validity_check_tmr_16hz = PROD_VALIDITY_CHECK_16THS;

	prod_save_delay_tmr_16hz = 0;
	prod_save_delay_prod_num = 0;
}



//---------------------------------------------------------------------------------------
//  c a l l _ p r o d _ m a n a g e r
//
//  This routine handles monitoring the prod[] records array, periodically checking the
//  validity of each record, re-reading product records from the eeprom, when necessary,
//  and writing updated product records to the eeprom when requested.
//---------------------------------------------------------------------------------------
void call_prod_manager( void )
{
	// - - - - - - - - - - - - - - -  V a l i d a t i o n  - - - - - - - - - - - - - - -
	//  Since calculating checksums takes a bit of time, we won't check every product
	//  every time we come here (especially since we have 40 products).  Intead, we will
	//  check one product every time the validity check timer counts down to 0.
	//  For example, if we validate one product record every 1/2 second, it will take
	//  20 seconds to get through all 40 product records.  (All 40 products are scanned
	//  at power up, so this scan only catches products that go bad while we are running,
	//  which is pretty rare.)

	//  Time to initiate another scan?
	if ( prod_validity_check_tmr_16hz == 0 ) 
	{
		//  For now, we will keep the "prod settings available" flag set TRUE once
		//  we hit the Main Loop and are calling this prod manager routine.  At some point
		//  we might want to make the "available" flag smarter, so that it goes back to
		//  FALSE if any of the forty prod records gets trashed out during normal 
		//  operation.  For now, however, it is basically FALSE at power up until we have
		//  loaded the prod settings into RAM, then it goes TRUE and stays TRUE.
		prod_settings_available = TRUE;

		//  Advance to the next product
		if ( ++v_chk_index > MAX_PROD_INDEX )
		{
			v_chk_index = 0;
		}	

		//  (First, check for invalid status code...)
		if ( prod_status[v_chk_index] > PS_MAX_VALUE )
		{
			prod_status[v_chk_index] = PS_OK;
		}	

		//  If checkvalue is bad, re-read product record from eeprom
		if ( (prod_status[v_chk_index] != PS_NEED_TO_FETCH) && (prod_status[v_chk_index] != PS_FETCHING) )
		{
			//  Is product checkvalue STILL okay?
			if ( (prod[v_chk_index].checkvalue == CHECKVALUE_PLACEHOLDER)
					|| (prod[v_chk_index].checkvalue == calcd_prod_checkvalue(&prod[v_chk_index])) )
			{
				//  Everything okay -- leave as is (i.e. PS_OK or PS_NEED_TO_SAVE)
			}
			else 
			{
				//  Checkvalue is BAD!  We need to request a READ from eeprom...
				prod_status[v_chk_index] = PS_NEED_TO_FETCH;
				//  Tally another "data trashed" count.
				rt_ram_data_trashed_cnt++;
			}
		}

		//  Reload the timer for the next period
		prod_validity_check_tmr_16hz = PROD_VALIDITY_CHECK_16THS;
	}

	//  - - - - - - - - -  R E A D / W R I T E   M A N A G E M E N T  - - - - - - - - -
	//  Do we need to save a product record to eeprom?  Do we need to read from eeprom?
	//  Check through the prod_status flags to see if any products need to be saved or
	//  loaded from eeprom.  "rd_wr_index" indicates which prod we are working with
	//  this time.  If no needs for this prod, advance to next.  Else initiate the rd
	//  or wr and stay on the same rd_wr_index, for multiples calls here, until the
	//  rd/wr operation is complete, then move on to next prod.
	
	run_prod_rd_wr_mgr();
}


/* end of file */
