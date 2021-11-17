/* *********************************************************************** */
/*                                                                         */
/*                          P r o d u c t s . H                            */
/*                                                                         */
/*  This file provides database routines, particularly for product         */
/*  (program) record management, checksum calculations, etc.               */
/*                                                                         */
/* *********************************************************************** */

// #define FILE_Products_H

#ifndef PRODUCTS_H
#define PRODUCTS_H

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = dataseg( Products_NVRam )


//  P r o d u c t   A r r a y
//  We keep a RAM copy of all product records stored in the serial EEPROM.  This greatly
//  reduces the complexity of using serial EEPROM storage for the product records.
//
//  The product array will be refreshed from EEPROM, if necessary, at power up.  Each
//  product record has its own checkvalue, and is handled independently. 
//
//  The "product manager" routine is responsible for periodically checking the validity
//  of each of the ram product records, re-reading from eeprom if necessary, and 
//  re-initializing to default values when both the ram and the eeprom copies of a
//  product record are bad and unrecoverable.

extern uint8_t		prod_settings_available; 	//  Reset to FALSE immediately at pwr up.
                                             //  Set TRUE when all 40 products avail in RAM.
extern prod_type  prod[NUM_PRODS] __attribute__((section(".battBup_noinit")));


//  p _ m g r _ s a v e _ d e l a y _ t m r _ 1 6 h z
//  A single "save delay" timer and related product number is implemented, to hold off
//  the write to eeprom for a single product record at a time.  This normally applies
//  only to product settings received from a network or PC, etc.  We want to hold off
//  saving product X if we are still receiving new settings for it.  If we then start
//  receiving settings for product Y, then the delay timer will be used to hold off
//  saving product Y, but we can then begin writing product X out to EEPROM.

extern uint8_t  prod_save_delay_tmr_16hz __attribute__((section(".battBup_noinit")));


//  p r o d _ v a l i d i t y _ c h e c k _ t m r _ 1 6 h z 
//  This timer is used to trigger periodic checks of the validity of the product records. 
extern uint8_t  prod_validity_check_tmr_16hz;   //  16 hz countdown, stops at 0 

#define  PROD_VALIDITY_CHECK_16THS  (8*16)     // Start scan every 10 seconds


//  p r o d _ d a t a _ t o t a l _ l o s s _ y n ' s
//  These "latched flags" indicate to the error reporting routines that both the ram copy
//  and the eeprom copy of a product record data have been corrupted, and the product 
//  record had to be re-initialized to default values.  By the time this flag gets set,
//  the product mgr code (below) has already initialized the product record, so the error
//  has already been corrected as best we can.  These flags are simply a means of 
//  notifying the error display routine so it can report what happened to the user.
//
//  When the product mgr determines both copies of a product record are trashed, it 
//  re-inits the product record and sets its "data_total_loss_flag" = YN_YES.  When the
//  error routine sees this flag set, it should report the error to the user, and can 
//  reset this flag when the user acknowledges the error. 

extern uint8_t  prod_data_total_loss_yn[NUM_PRODS] __attribute__((section(".battBup_noinit")));   //  YES ==>  lost both copies of prod 


// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */





/* --------------  F U N C T I O N   P R O T O T Y P E S  ------------------- */

// #pragma function=banked

uint16_t calcd_prod_checkvalue( prod_type *prod_ptr );

//  Note: the "erase_product_record" and "init_product_record" routines do not necessarily
//  work with records in the actual prod[] array!  The caller can pass a pointer to any
//  product record -- ie prog_product, etc.  Consequently, these routines do not do anything
//  with "need to save" flags or validity status values, etc.
 
void erase_prod_record( prod_type *prod_ptr, uint8_t prod_num );

void init_prod_record( prod_type *prod_ptr, uint8_t prod_num );


//  "Finish edit and save" works directly with one of the product array records.
//  It calculates a new checkvalue and then sets the "need to save" flag, etc.
void finish_prod_edit_and_save( uint8_t prod_num );


//  This "init all" routine actually inits all the records in the product array to default values,
//  and sets the "need to save" flag for each, so the records will be written to eeprom.
//  This is appropriate for a "total init" type of operation.
void init_all_prods_and_save( void );
 

//  NOTE: this routine ONLY affects products which have a non-empty default value
//  in the prod-init array.  Product positions which have "empty" init pointers in the
//  array will be left untouched by this routine.
//
//  This routine is called to re-initialize product records in the prod[] array to 
//  default values when changing world regions or changing between gas & elec.  If the
//  user has programmed settings into products which don't have any defined default
//  values, then those products will be preserved.
void init_only_default_prods_and_save( void );


//  This routine sets product name and abbreviation for each product to the appropriate
//  value based on the current sys.language_code setting.  For any product that has
//  xnum = 0, no changes are made.
void set_all_prods_lcoded_name_and_abbrev_and_save( void );

unsigned int prodGetProdTotalLossCount( void );

void pu_init1_load_prod_settings( void );

void call_prod_manager( void );

// #pragma function=default

#endif // PRODUCTS_H

/* end of file */


