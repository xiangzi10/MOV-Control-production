// -----------------------------------------------------------------------------
// GPTimer3-300Hz.c
// -----------------------------------------------------------------------------

#include <stdint.h>

#include "MyDefs.h"

#include "DDrvr_public.h"
#include "GPTimer3_public.h"

#include "Analog.h"
#include "bbBitBangUart.h"
#include "dataLog.h"
#include "DigInp.h"
#include "FryrMode.h"
#include "KeyInp.h"
#include "mvcMovCom.h"
#include "OutpCtrl.h"
#include "SpkrCtrl.h"

//  The main loop will monitor the TIM3_alive and TIM5_alive flags
//  to assure that TIM3 / TIM5 timer interrupts do not somehow get
//  disabled.  These flags are SET byte ISR routines, and may  	
//  be cleared by main loop or other validation monitoring code.  
uint8_t TIM3_300hz_alive;

uint8_t TIM3_10HzOutpTrigger;   // increments at 50 Hz rate -- every 5th interrupt = 10 Hz.

#ifdef DEMO_SOFTWARE
uint8_t TIM3UpCounter;
#endif

// ---------------------------------------------------------------------------
// TIM3_CallBack()
//
// Application level call back function to the timer 3 interrupt.
// Called by the TIM3_IRQHandler.
// NOTE:  This function is an ISR.
// ---------------------------------------------------------------------------

uint8_t TIM3_isr_counter; // Utility variable to count interrupts for "div by x" rates.

void TIM3_CallBack(void)
{
    // Update display drivers on every 300 Hz interrupt.
    // Clock out 14 bytes to the display driver(s) and bank chip.
    strobeAndUpdateDisplayDrvrs();

    // Inform the main loop that we are alive!  The main loop will monitor the
    // TIM3_300hz_alive flag to assure that TIM3 interrupt does not somehow get disabled.
    TIM3_300hz_alive = TRUE;

#ifdef DEMO_SOFTWARE
    TIM3UpCounter++;
#endif

    //  Increment the ISR counter, mod 6:   0, 1, 2, 3, 4, 5, 0, 1, 2, 3, etc.
    //
    //  Note that the count increments 300 times per second, so the same number
    //  comes up 50 times per second.  This is used for the 50 Hz tasks below.
    //
    //  Also, we can test for 100 Hz by checking for two of the six numbers --
    //  ie 0 and 3, or 1 and 4, etc: if ( (isr_cnt == 0) || (isr_cnt == 3) ) ...

    if (++TIM3_isr_counter > 5)
    {
        TIM3_isr_counter = 0;
    }

    //  300 Hz: Read one Analog input every interrupt.  Restart scan every 16.7 Hz.
    scan_next_analog_inp_300hz();

    //  300 Hz: Read and debounce the digital inputs (just read shift reg's above)
    //  (This includes reading the AIF comm bit from the I/O board shift register)
    upd_digital_inps_300hz();

    //  300 Hz: Monitor AIF communications inputs and respond with data as needed
    //  The AIF board clocks data to us, and we clock data out to the AIF at the same time.
    //  (AIF Clk and Data inputs are read in by the ddrivr1 routine above, which reads
    //  the shift registers in while clocking display driver data out.)
    //  rlh
    //do_aif_comm_300hz();


    // rlh >>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>
    // >>>   M O V   C O M   B I T   B A N G   C O M M U N I C A T I O N S

    //  We'll use the normal AIF Data In and Data Out lines for our bit bang uart
    //  communications scheme between controls.  We've left the AIF board stuff
    //  intact above, but whatever is set for the output bit -- we'll override
    //  here and put what WE want.

    //  NOTE: We want an unconnected line = "Idle".  Therefore we want current
    //  coming in/going out (opto led on) = '0', and no current (opto led off) = '1'.

    //  First, look at the physical RXD input and update the TxdRxdStatus bit.
    //  The digital I/O routines have already converted input to Pos True Logic.
    //  We actually want Neg True Logic: opto on ==> data '0'; opto off ==> data '1'.
    if ( bb_ring_comm_inps & AIF_COMM_DATA_BIT )
    {
        BIT_CLEAR( bbUart1.TxdRxdStatus, trs_RXD );
    }
    else
    {
        BIT_SET( bbUart1.TxdRxdStatus, trs_RXD );
    }

    //  Now call the low-level Bit Bang Uart state machine
    bbRunBitBangUartStateMachine300Hz_isr( &bbUart1 );

    //  Now examine the Txd logic output (as set by state machine) and update
    //  the physical output to match.  Actual hardware update occurs below.
    //  Again, '0' ==> turn the output on; '1' ==> turn the output off.
    if ( bbUart1.TxdRxdStatus & trs_TXD )
    {
        BIT_CLEAR( bb_ring_comm_outp_data, OUTP_DATA_TO_AIF );
    }
    else
    {
        BIT_SET( bb_ring_comm_outp_data, OUTP_DATA_TO_AIF );
    }

    //  Finally, run the MovCom packet communications state machine
    mvcRunMovComStateMachine300Hz_isr();

    // >>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>


    //  300 Hz: Update the UCN5891 outputs on the I/O board.  We need to clock new data
    //  out at 300 Hz because one of these outputs is the data comm line to the AIF
    //  Filter Ctrl Board.  However, the other outputs (heat, motors, etc) are actually
    //  managed using a slower 10 Hz timebase within the 300 hz outputs driver routine.
    update_io_board_outp_drvrs_300hz();

    // ------------------------  1 0 0 H z :  every 3rd interrupt  ------------------------
    if ( (TIM3_isr_counter == 0) || (TIM3_isr_counter == 3) )
    {
        //  1 0 0 H z   C o u n t d o w n   t i m e r s

        //  "cook_lc_adj_ticks_per_second" is set by cook routines.  Nom value = 100.
        //  Cook routines can set lower or higher to run timer faster or slower than
        //  true time, in order to compensate for oil tmp higher or lower than setpt.

        //  "cook_tmr_new_second" flag is set here whenever the seconds component changes to a new value.
        //  Cook routines can monitor this flag, and only check for alarms, set load comp adj, etc.,
        //  once each second, instead of checking each and every call.  This can save a lot of execution time.
        //  (Cook routines should clear the "new_second" flag once they have seen it.)

        //  XXXXXXXXXXXXXXXXXXXXXXXXX  C o o k   T i m e r s  XXXXXXXXXXXXXXXXXXXXXXXXXXX
        static cook_tmr_type *cd;

        // For each of the 4 cook timers (2 each side), take care of the cooking timer (if running)
        // Left side timers.
        for ( cd = &(left_side.cook_tmr[0]); cd <= &(left_side.cook_tmr[1]); cd++ )
        {
            if ( (*cd).cooking_tmr.status & TMR_RUNNING )
            {
                if ( (*cd).cooking_tmr.ticks != 0 )
                {
                    (*cd).cooking_tmr.ticks--;
                }
                else // else cooking_tmr.ticks == 0...
                {
                    if ( (*cd).cooking_tmr.secs != 0 )
                    {   //  Note: 100 ticks per sec would count down as 99..0
                        (*cd).cooking_tmr.ticks = (*cd).lc_adj_ticks_per_sec - 1;
                        (*cd).cooking_tmr.secs--;
                        (*cd).cooking_tmr.new_ss_flag = TRUE;
                    }
                    else
                    {
                        (*cd).cooking_tmr.status = TMR_TIMED_OUT;
                    }

                    //  Increment the elapsed time values...
                    (*cd).cooking_tmr.elapsed_secs++;
                }
            }
        }

        // Right side timers.
        for ( cd = &(right_side.cook_tmr[0]); cd <= &(right_side.cook_tmr[1]); cd++ )
        {
            if ( (*cd).cooking_tmr.status & TMR_RUNNING )
            {
                if ( (*cd).cooking_tmr.ticks != 0 )
                {
                    (*cd).cooking_tmr.ticks--;
                }
                else
                {
                    if ( (*cd).cooking_tmr.secs != 0 )
                    {   //  Note: 100 ticks per sec would count down as 99..0
                        (*cd).cooking_tmr.ticks = (*cd).lc_adj_ticks_per_sec - 1;
                        (*cd).cooking_tmr.secs--;
                        (*cd).cooking_tmr.new_ss_flag = TRUE;
                    }
                    else
                    {
                        (*cd).cooking_tmr.status = TMR_TIMED_OUT;
                    }

                    //  Increment the elapsed time values...
                    (*cd).cooking_tmr.elapsed_secs++;
                }
            }
        }

        //  XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX

    }    /*  end of 100 hz  */


    //  5 0 H z:  each slot executes/repeats every 6th interrupt

    //  By testing for one of the 6 count values (0..5), we generate a 50 Hz
    //  timebase.  By having different tasks check for different counts, we
    //  run all of them at 50 Hz, but we distribute the workload so that they
    //  don't all hit in the same 300Hz interrupt.

    // - - - - - - -  5 0   H Z   T i m e s l o t   # 0   - - - - - - -
    //  (Timeslot #0 is used for the 100 hz activity above: cook timers)

    // - - - - - - -  5 0   H Z   T i m e s l o t   # 1   - - - - - - -
    if ( TIM3_isr_counter == 1 )
    {

    }

    // - - - - - - -  5 0   H Z   T i m e s l o t   # 2   - - - - - - -
    else if ( TIM3_isr_counter == 2 )
    {
        //  Scan keys 50 times per second
        scan_key_inps_50hz( );

        //  Each subslot here (0, 1, 2, 3, 4 ) executes at 10 Hz.
        if ( ++TIM3_10HzOutpTrigger >= 5 )
        {
            TIM3_10HzOutpTrigger = 0;

            //  Tell the main loop it's time to take care of the Data Logging again
            dlDataLogTimerInterrupt10Hz();
        }

        /*
        //  Use different 10 Hz slots to balance the load (20 mS apart)
        //  Slot 0 already handled above.
        if ( TIM3_10HzOutpTrigger == 1,2,3,4,5 )
        {
            ...
        }
        */
    }

    // - - - - - - -  5 0   H Z   T i m e s l o t   # 3   - - - - - - -
    //  (Timeslot #3 is used for the 100 hz activity above: cook timers)


    // - - - - - - -  5 0   H Z   T i m e s l o t   # 4   - - - - - - -
    else if ( TIM3_isr_counter == 4 )
    {

    }

    // - - - - - - -  5 0   H Z   T i m e s l o t   # 5   - - - - - - -
    else if ( TIM3_isr_counter == 5 )
    {
        //  See if we have any change in speaker volume or frequency due to key beep,
        //  song routine, display routine request, etc.  50 Hz low-level speaker
        //  control routine will take care of everything -- playing songs, turning
        //  tone generator or or off, setting period, etc.
        PerformSpeakerControl50Hz();
    }
}


/*  end of file  */