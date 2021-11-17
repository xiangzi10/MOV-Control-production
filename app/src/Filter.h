/* *********************************************************************** */
/*                                                                         */
/*                           F i l t e r . H                               */
/*                                                                         */
/* This file supplies the defines and externs for the filter use tracking. */
/* *********************************************************************** */

// #define FILE_Filter_H
#ifndef FILTER_H
#define FILTER_H	 


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = dataseg( Filter_NVRam )


//  f i l t e r _ c y c l e s _ a c c u m _ p c n t    ( M i x e d   m o d e )
//  This variable is used to accumulate filter cycle information for forced filtration.  Each time a product
//  is cooked, the reciprocal of the product.filter_cycles value is added to this accumulator.  When the
//  accumulator reaches specified thresholds, the "filter indication" and "filter lockout" modes are activated.
// 
//  For example, assume a product's filter_cycles value is set to 8.  Each time that product is cooked,
//  0.125 (i.e. 1/8) is added to the accumulator.  After cooking 7 times, the accumulator will be at 0.875
//  (assuming the accumulator started at 0).  When cooked for the 8th time, another 1/8th (0.125) is added, 
//  bringing the accumulator up to 1.00. 
// 
//  Note that the accumulator below is necessary because the filter factor for each product is programmed
//  as a "number of cycles", and consequently we need to include fractional bits in our accumulation.  
//  Otherwise, a setting of 99 (1.01%) would accumulate the same as a setting of 67 (1.49%).
// 
//  Note also that our accumulation will stop at a certain value (typ 200%), and that the [9i:7f] format 
//  is designed to avoid rollover when tbe maximum addition (100%) is added to an accumulator already at 
//  or near the maximum value (200%).  Since we have 9 integer bits, the resulting sum of 100+200 can fit 
//  into the accumulator without loss, and the accumulator can then be adjusted back down to the clipping
//  value AFTER the addition is performed. 

// extern uint16_t  filter_cycles_accum_pcnt;       //  Unsigned [9i:7f] accumulation of reciprocals -- 100.00 = 100% 


//  f i l t e r _ u s e d _ p c n t   ( M i x e d   m o d e )
//  This single-byte value indicates the current filter usage as a percent, from 0 to 250 (typ).
//  That is, 100 (100%) would be the point at which the user typically should filter, but the configuration can be
//  such that he can continue cooking and therefore accrue 110%, 150%, etc., in the filter usage accumulator.
//  The actual usage is clipped to 250 for convenience, and to assure we can use a byte-value for settings.

// extern uint8_t  filter_used_pcnt;          /*  Single-byte rounded "used" percent.  100 = 100% used.  */




//  f i l t e r _ c y c l e s _ a c c u m _ c n t   ( G l o b a l   m o d e )
//  This variable indicates -- for "global" mode -- the number of filter cycles remaining.

// extern uint8_t  filter_cycles_accum_cnt;        //  Count -- simply count of non-exempt cook cycles



//  f l _ t i m e _ t o _ m o n i t o r _ f i l t e r _ 1 h z
//  This 1hz flag is set by the timer interrupt routine once per second.
//  It signals the main loop to call the "fl_monitor_filter_status_1hz()" routine.

extern uint8_t  fl_time_to_monitor_filter_1hz;


                                                                                 
                                                                                  


/* GJS  Does not appear to be used on MOV.
//  f l _ s e c s _ s i n c e _ f i l t e r _ t o n e s
//  This variable (incremented once each second by the fl_monitor_filter_status_1hz
//  routine) can be used by user-io routines to periodically repeat the filter tones
//  during the "filter suggested" phase.  Normally, once we reach the suggested level,
//  the filter tones are sounded at the end of each cook cycle.  If the user is not
//  cooking, however, the user-io routine can automatically sound the tones again
//  every 10 minutes or so.
extern word  fl_secs_since_filter_tones;  //  Incr each second by monitor_filter_status
                                          //  NOTE: No check for rollover (not needed).
*/

extern uint8_t fl_open_purge_valve_delay_time_1hz;
#define OPEN_PURGE_VALVE_DELAY_1HZ_DEFAULT    45;   // 45 seconds after filter menu is exited, "Open Purge Valve" message is triggered.

extern uint8_t fl_DoNotDisturbPeriod;  //  TRUE ==> no "Filter Now" prompts because we are in blocked period
                                    //  ("Do Not Disturb" periods are programmed in AIF CLOCK mode.)
        
// NOTE: Variable was called om_aif_blocked_by_time_period because it was a variable in the oil management routine; but,
// because the automated drains and return valves were removed for the MOV there are no oil management routines.
// The user must manually filter on their own with drain lever, return lever, filter pump and filter pump switch.



void fl_pu_init2_filter_sys( void );




/*---------------------------------------------------------------------------------------------------------------------
*  r e s e t _ f i l t e r _ u s e (  )
*
*  This routine resets filter-use total variables and updates the filter status variable to values which essentially
*  indicate "filtering has just been performed".
*  
*--------------------------------------------------------------------------------------------------------------------*/

void reset_filter_use( vat_data_type *this_side );



/*---------------------------------------------------------------------------------------------------------------------
*  r e s e t _ a l l _ f i l t e r _ v a r s (  )
*
*  This routine resets all filter related variables, as appropriate for a "total initialize" operation
*  
*--------------------------------------------------------------------------------------------------------------------*/

void reset_all_filter_vars( void );


/*---------------------------------------------------------------------------------------
 *  c o o k _ s t a r t _ a d d _ t o _ f i l t e r _ u s e (  )
 *
 *  Called at the START of the cook cycle, for ALL cook cycles.  
 *  This routine will check whether this product counts against AIF filter cycles or not.
 *---------------------------------------------------------------------------------------*/

void cook_start_add_to_filter_use( uint8_t aif_disabled, vat_data_type *this_vat );


/*---------------------------------------------------------------------------------------
 *  r e m o v e _ f r o m _ f i l t e r _ u s e (  )
 *
 *  This routine REMOVES the indicated filter use from the accumulators.  We add a
 *  product's filter use to the total used count at the START of a cook cycle.  If the 
 *  user then cancels that cycle early, or switches to another product while cooking,
 *  we need to remove the counts we already added.
 *---------------------------------------------------------------------------------------*/

void remove_from_filter_use( uint8_t aif_disabled, vat_data_type *this_vat );


/*---------------------------------------------------------------------------------------
 *  c o o k _ e n d _ a d d _ t o _ f i l t e r _ u s e (  )
 *
 *  Called at the START of the cook cycle, for ALL cook cycles.  
 *  This routine will check whether this product counts against AIF filter cycles or not.
 *---------------------------------------------------------------------------------------*/

void cook_end_add_to_filter_use( uint8_t aif_disabled, vat_data_type *this_vat );


//---------------------------------------------------------------------------------------
//  f i l t e r _ c y c l e s _ r e m ( )
//
//---------------------------------------------------------------------------------------

extern uint8_t filter_cycles_rem( vat_data_type *this_side );         //  Filter cycles remaining


//---------------------------------------------------------------------------------------
//  d e c l i n e _ f i l t e r (  )
//
//---------------------------------------------------------------------------------------

void decline_filter( vat_data_type *this_vat );


//---------------------------------------------------------------------------------------
// c o u n t _ a n o t h e r _ f i l t e r _ o p e r a t i o n (  ) 
//---------------------------------------------------------------------------------------

void count_another_filter_operation( vat_data_type *this_vat );

// --------------------------------------------------------------------------------------
//  f l _ m o n i t o r _ f i l t e r i n g _ s t a t u s _ 1 h z
//
//
// --------------------------------------------------------------------------------------
void fl_monitor_filtering_status_1hz( void );


//---------------------------------------------------------------------------------------
//  f l _ n o t e _ f i l t e r i n g _ c o m p l e t e
//
//---------------------------------------------------------------------------------------
void fl_note_filtering_complete( vat_data_type *this_vat );



#endif //FILTER_H

/*  end of file  */


