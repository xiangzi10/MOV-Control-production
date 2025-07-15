/* ***************************************************************************
*
*                          S p k r C t r l . C
*
*  This file contains the information about the speaker interface, etc.
*
*
***************************************************************************** */

#define FILE_SpkrCtrl_C

#include <stdint.h>

#include "MyDefs.h"      /*  Standard "#define" & macro definitions  */ 

#include "GPTimer4_public.h"	// BSP: frequency generation support.

#include "Misc.h"        //  Run-time value of spkr_vol (primary or secondary vol)
#include "SpkrCtrl.h"
#include "SysParms.h"    /*  User-defined Volume and Tone settings  */

uint8_t  disp_io_req_spkr_tone;  //  User Io routine sets to non-zero tone value to
                                 //   indicate he wants the speaker ON.
uint8_t  disp_io_req_spkr_vol;   //  User Io routine requested volume
uint8_t  MainReqSpeakerTone;  	//  Tone code -- table index into "tone period" table 
uint8_t  MainReqSpeakerVolume;   //  User Io routine requested speaker volume
uint8_t  KeyBeepSeq;         		//  0 ==> no keep beep pending or in progress
uint8_t	SongIsPlaying;          //  != 0  ==>  Currently playing a song sequence
const song_type *SongStartPtr;  	//  Points to the start of the current song
const song_type *SongPlayPtr;   	//  Points to the current duration/tone combination
uint8_t  SongTimer50Hz;   			//  Counts down at 50Hz via the low-level spkr control routine.
											//  Times the duration of the current segment in song tone seq.
uint8_t  SongPlayedCnt;   			//  Allows defined auto-repeat sequencing of a song pattern.
uint8_t  song_repeat_tmr_16hz;

/*  S o u n d   /  S o n g   D e f i n i t i o n s
 *  
 *  These constant declarations define the various songs and sound effects.
 *
 *                                         duration, in 1/50ths of a second
 *                                           /   
 *                                          /      tone number (index into tone data table)
 *                                         /       / tone = 0 to indicate "silent" for indicated duration
 *                                        /       / 
 *  FORMAT OF A SONG:                    /       /  
 *     const song_type xxx_song[] = { { dur1,  tone1 },
 *                                    { dur2,  tone2 },
 *                                    { dur3,  tone3 },
 *                                       :     : 
 *                                    { dur.n, tone.n},
 *                                    { 0,      x    }  }; 
 *                                       \       \
 *                                        \     repeat option: if tone value = 5, song plays 5 times, then done.
 *                                         \
 *                                        terminator: duration = 0
 *
 *  NOTE: For "off" periods, the tone is specified as 0.
 *
 *  ALSO: The USER_DEF_TONE constants may be used for any tone value.
 *        The low-level speaker control routines will substitute the current user-define tone setting.
 *
 *
 *  
 *  EXAMPLE 1:
 *     const song_type yyy_song[] = { {6, 10},
 *                                    {3, 0 },
 *                                    {6, 13},
 *                                    {0, 0 }   };
 *
 *    This song sounds a 6/50ths of a second tone at 1000 Hz (tone 10 = 1000 Hz), is silent for 3/50ths,
 *    sounds another 6/50ths second tone -- this time at 1300 Hz, then terminates (SongIsPlaying set to FALSE).
 *    All tones are sounded at the "sys.user_defined_spkr_vol" value -- ie the user programmed volume setting.
 *    The silent period is indicated by tone = 0 (or NO_TONE).  Once started, the song plays for 15/50ths of second
 *    total (6+3+6), then the song is over.  Application code can test for the completion of the song by watching 
 *    for the value of "SongIsPlaying" to change from TRUE to FALSE.
 *
 *    Note that 3/50ths of a second is approximately 1/16th of a second.
 *
 *
 *  EXAMPLE 2:
 *     const song_type zzz_song[] = { {25, USER_DEF_TONE},
 *                                    {25, TONE(500) },
 *                                    {0,  10 }   };
 *
 *    This song sounds a 25/50ths of a second tone at whatever the current user-programmed tone setting is,
 *    then sounds a 25/50ths second tone at 500Hz, then repeats (half second at User Tone, half second at 500Hz)
 *    until the entire song has played 10 times.  The song stops after the 10th time (sets "SongIsPlaying"
 *    to FALSE), or can be stopped at anytime if the application code manually sets the "SongIsPlaying" 
 *    variable to FALSE -- or when another song is started.
 *
 *
 *  Note that these "songs" are really just defined sequences of duration/tone combinations.  Even simple, 
 *  monotonic beeps are implemented conveniently as "songs".  That is, the application code only has to 
 *  start a song, and the low-level speaker control code takes over from there, keeping track of when
 *  the beep should end, etc.
 *
 *  For example, we generally want to sound some kind of beep when we exit program mode.  If we want a 
 *  half-second beep to sound, however, we don't necessarily want to stick around in program mode an 
 *  extra half-second just to sustain the beep sound.  By implementing this beep as a "song" it becomes 
 *  automatically managed by the lowlevel speaker control routines.  The exit code starts the "prog_exit_song"
 *  and can immediately  return to normal mode.  The exit song continues to play to completion, without any
 *  further attending from the application level code.   */


/* ----------------  G e n e r a l   U s e   B e e p s ,   e t c .  ---------------- */

const song_type bad_key_song[] = 
{ 
	{ 6, BAD_KEY_TONE },
	{ 3, 0 },
	{ 0, 2 }		//  <-- repeat to get two beeps.
};     

const song_type bad_entry_song[] = 
{ 
	{ 50, BAD_KEY_TONE },
   { 0, 0 }
};

const song_type good_entry_song[] =
{ 
	{ 12, 0 },     			//  Delay at start of song to separate from key press beep.
	{  3, GOOD_KEY_TONE },
	{  3, 0 },
	{  3, GOOD_KEY_TONE },
	{  3, 0 },
	{  3, GOOD_KEY_TONE },
	{  0, 0 }         		//  <-- can't repeat due to delay at start of song...
};

const song_type good_event_song[] =
{ 
	{  3, GOOD_KEY_TONE },	//  No delay at start of song.
	{  3, 0 },
	{  0, 3 }         		//  <-- repeat to get three quick beeps.
};

const song_type data_entry_accept_song[] =
{ 
	{1,  TONE(2000) },
	{1,  TONE(1600) },
	{1,  TONE(2000) },
	{1,  TONE(1600) },
	{0,  0 }  
};


const song_type cancel_song[] =
{ 
	{ 50, CANCEL_TONE },   /*  1 second beep  */
	{  0, 0 }     
};

const song_type query_song[] =                              /*  Prompting for user input   */
{ 
	{ 5, TONE(1000) },
	{ 2, 0 },
	{ 5, TONE(1500) },
	{ 0,  0 }    
};

const song_type attention_song[] = 
{  //  3 quick beeps
	{ 3,  TONE(1500) },
	{ 3,  0 },
	{ 0,  3 }				//  <-- Play 3 times   
};      

/* Not currently used. cjv.
const song_type check_jib_song[] =
{ 
	{ 5, TONE(1500) },
	{ 2, 0 },
	{ 5, TONE(1000) },
	{ 2, 0 },
	{ 5, TONE(1500) },
	{ 0,  0 }    
};
*/

const song_type start_now_song[] =        // User forgot to hit timer button to start cook cycle
{ 
	{ 2, TONE(1500) },
	{ 4, 0 },
	{ 0,  2 }				//  <--- two quick beeps
};


/* Not currently used. cjv.
const song_type closing_drain_valve_song[] =
{ 
	{  3, TONE(1300) },
	{  3, 0 },
	{  3, TONE(1100) },
	{  40, 0 },
	{  0, 4 }          	//  play 4 times
};
*/

/* Not currently used. cjv.
const song_type lower_elements_reminder_song[] =        // User must lower elements before we'll close drain
{ 
	{ 2, TONE(1500) },
	{ 2, 0 },
	{ 0,  4 }         	//  <--- Four beeps
};
*/

const song_type long_beep_song[] =      /*  2 second duration  */
{ 
	{ 100, USER_DEF_TONE },
	{   0, 0 }     
};

const song_type medium_beep_song[] =    /*  1 second duration  */
{ 
	{ 50, USER_DEF_TONE },
	{  0, 0 }     
};

const song_type short_beep_song[] =     /*  1/2 second duration  */
{ 
	{ 25, USER_DEF_TONE },
	{  0, 0 }     
};

const song_type chirp_song[] =   
{ 
	{1,  TONE(2000) },
	{1,  TONE(1600) },
	{1,  TONE(2000) },
	{1,  TONE(1600) },
	{0,  0 }  
};

const song_type two_beep_song[] =       
{ 
	{  3, GOOD_KEY_TONE },  /*  No delay at start of song  */
	{  5, 0 },
	{  0, 2 }         		//  <-- repeat to get two quick beeps.
};


const song_type pip_song[] =
{ 
	{ 1, TONE(2000) },
	{ 0, 0  }     
};


//  U S B  F l a s h   D r i v e --  F o u n d ,   L o s t

const song_type usb_found_song[] =    //  Low-High beep
{
   {  3, TONE(450) },		//  Should be 440?   (440 = A)
   {  3, 0 },
   {  3, TONE(700) },		//  Should be 659?	(659 = E)
   {  0, 0 }
};


const song_type usb_lost_song[] =              //  Menu Exit: High-Low beep
{
   {  3, TONE(700) },
   {  3, 0 },
   {  3, TONE(450) },
   {  0, 0 }
};


//  M e n u   A c t i v a t i o n s   ( O p t i o n s   M e n u )

const song_type menu_activate_song[] =
{ 
	{ 3, TONE(1000) },       //  Low-High beeps
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 0, 0 }  
};

const song_type menu_exit_song[] =
{ 
	{ 3, TONE(1500) },       //  High-Low beeps
	{ 3, 0 },
	{ 3, TONE(1000) },
	{ 0, 0 }  
};

const song_type menu2_activate_song[] =
{ 
	{ 25, TONE(1500) }, 
	{ 0, 0 }  
};

const song_type menu2_exit_song[] =
{ 
	{ 3, TONE(1500) }, 
	{ 3, 0 },
	{ 3, TONE(1000) },
	{ 0, 0 }  
};


const song_type menu_choice_song[] =
{ 
	{ 13, TONE(1500) },      /*  1/4 second beep  */
	{ 0, 0 }  
};
                                               
/* Not currently used. cjv.
const song_type manual_prog_complete_song[] =     //  1/4 second duration
{ 
	{  3, GOOD_KEY_TONE },   //  No delay at start of song
	{  3, 0 },
	{  3, GOOD_KEY_TONE },
	{  3, 0 },
	{  3, GOOD_KEY_TONE },
	{  0, 0 }     
};
*/

/* ----------------  G e n e r a l   U s e   B e e p s ,   e t c .  ---------------- */

const song_type error_siren_song[] =
{ 
	{ 1,  TONE(500) },
	{ 1,  TONE(600) },
	{ 1,  TONE(700) },
	{ 1,  TONE(800) },
	{ 1,  TONE(900) },
	{ 1,  TONE(1000) },
	{ 1,  TONE(1100) },
	{ 1,  TONE(1200) },
	{ 1,  TONE(1300) },
	{ 1,  TONE(1400) },
	{ 1,  TONE(1500) },
	{ 1,  TONE(1600) },
	{ 1,  TONE(1700) },
	{ 1,  TONE(1800) },
	{ 1,  TONE(1900) },
	{ 1,  TONE(2000) },
	{ 0,  5 }         	//  <-- Autorepeat: play pattern 5 times, then done.
};



/*  P r o g r a m m i n g   S o n g s  */

const song_type info_mode_entry_song[] =  /*  Info mode activated...   */
{ 
	{ 2, TONE(1000) },
	{ 2, 0 },
	{ 2, TONE(1000) },
	{ 2, 0 },
	{ 2, TONE(1000) },
	{ 2, 0 },
	{ 2, TONE(1000) },
	{ 2, 0 },

	{ 2, TONE(1500) },
	{ 2, 0 },
	{ 2, TONE(1500) },
	{ 2, 0 },
	{ 2, TONE(1500) },
	{ 2, 0 },
	{ 2, TONE(1500) },
												 
	{ 0,  0 }    
};


const song_type p_h_prog_1st_beep[] =        /*  1/2 second duration  */
{ 
	{ 25, TONE(1000) },
	{  0, 0 }     
};

const song_type p_h_prog_level2_song[] = 
{ 
	{ 3, TONE(1200) },
	{ 3, 0  },
	{ 25, TONE(1200) },
	{  0, 0 }     
};


const song_type p_h_prog_level3_song[] =
{ 
	{ 3, TONE(1000) },
	{ 3, 0  },
	{ 3, TONE(1000) },
	{ 3, 0  },
	{50, TONE(1500) },
	{ 0, 0  }     
};


const song_type general_exit_song[] =
{ 
	{1,  TONE(2000) },
	{1,  TONE(1800) },
	{1,  TONE(1600) },
	{1,  TONE(1400) },
	{1,  TONE(1200) },
	{1,  TONE(1000) },
	{1,  TONE(800)  },
	{1,  TONE(600)  },
	{1,  TONE(400)  },
	{1,  TONE(200)  },
	{1,  TONE(100)  },
	{0,  0 }  
};


const song_type auto_exit_warning_song[] =     /*  brief beep, 2 second period  */
{ 
	{  3, USER_DEF_TONE },
	{ 97, 0 },
	{  0, 0 }     
};



/*  P o w e r   U p   I n t r o   S o n g  */

const song_type pwr_up_intro_song[] =
{ 
	{ 3, USER_DEF_TONE },
	{ 3, 0 },
	{ 0, 5 }		//  <-- Repeat to get five beeps total.
};     



const song_type turn_off_song[] =                 //  Sound when soft On/Off button turned off
{ 
	{ 3, TONE(800) },
	{ 3, 0 },
	{ 3, TONE(600) },
	{ 0, 0 }     
};  
 



/*   M e l t   M o d e   E x i t   */
const song_type exit_melt_song[] =  /*   LOW  LOW  LOW  HIGH  HIGH  HIGH  */
{ 
	{ 5, TONE(1000) },
	{ 5,  0 },
	{ 5, TONE(1000) },
	{ 5,  0 },
	{ 5, TONE(1000) },
	{ 5,  0 },
	{ 5, TONE(1500) },
	{ 5,  0 },
	{ 5, TONE(1500) },
	{ 5,  0 },
	{ 5, TONE(1500) },
	{ 0,  0 }    
};


/*   F i l t e r   M o d e   */
const song_type filter_mode_song[] =         /*  Hi-Lo-Hi-Lo-Hi-Lo  */
{ 
	{ 10, TONE(1500) },
	{ 10, TONE(1000) },
	{  0, 3  }        		//  <-- Play through three times.
};

/* Not currently used. cjv.
const song_type filter_err_song[] =         //  A long series of fast beeps
{ 
	{ 3,  TONE(1500) },
	{ 3,  0 },
	{ 0, 15 }        			//  <-- Play through 15 times
};
*/

/* Not currently used. cjv.
const song_type change_filter_pad_reminder_song[] = 
{ 
	{ 3,  TONE(1500) },
	{ 3,  0 },
	{ 3,  TONE(1500) },
	{ 0,  0 }   
};
*/

const song_type open_purge_valve_song[] =                              /*  Prompting to open purge valve  */
                                 { { 14, TONE(750) },   // Near "G5"
                                   { 2,  0 },
                                   { 7,  TONE(1300) },  // Near "E6"
                                   { 3,  0 },
                                   { 7,  TONE(1300) },  // Near "E6"
                                   { 0,  0 }    };


const song_type close_purge_valve_song[] =                             /*  Prompting to close purge valve  */
                                 { { 7,  TONE(1300) },  // Near "E6"
                                   { 2,  0 },
                                   { 7,  TONE(1300) },  // Near "E6"
                                   { 3,  0 },
                                   { 14, TONE(750) },   // Near "G5"
                                   { 0,  0 }    };



/*  S t a n d b y   I d l e   */

const song_type standby_idle_entry_song[] =  /*  Idle mode activated: HI-MED-LOW  */
{ 
	{ 3, TONE(1500) },
	{ 3,  0 },
	{ 3, TONE(1000) },
	{ 3,  0 },
	{ 3, TONE(750)  },
	{ 0,  0 }    
};

const song_type standby_idle_exit_song[] =  /*  Idle mode exit: LOW-MED-HI  */
{ 
	{ 3, TONE(750)  },
	{ 3,  0 },      
	{ 3, TONE(1000) },
	{ 3,  0 },
	{ 3, TONE(1500) },
	{ 0,  0 }    
};


/*  S p e c i a l   P r o g r a m   M o d e   S o n g s  */

/* Not currently used. cjv.
const song_type user_defined_tone_vol_sample_song[] =
{ 
	{ 50, USER_DEF_TONE },
	{  0, 0 }     
};
*/

/*  T e c h   /   M f g   M o d e   S o n g s  */

const song_type mfg_intro_song[] =
{ 
	{ 3, TONE(750)  },
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 3, 0 },
	{ 3, TONE(1000) },
	{ 0, 0 }   
};

const song_type mfg_elec_assy_test_song[] =
{ 
	{ 3, TONE(750)  },
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 0, 0 }   
};

const song_type mfg_fryer_test_song[] =
{ 
	{ 3, TONE(750)  },
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 0, 0 }   
};

const song_type mfg_panel_test_song[] =
{ 
	{ 3, TONE(1500)  },
	{ 3, 0 },
	{ 3, TONE(750) },
	{ 3, 0 },
	{ 3, TONE(1500) },
	{ 0, 0 }   
};

const song_type cook_quantity_alert_song[] =                 /*  Prompting for user cook quantity input   */
{
  { 20, TONE(350) },	// Generate the tone for 20/50 (0.4) seconds.
  { 30, 0 },					// Then quiet for 30/50 (0.6) seconds.
  { 0, 0 }
};


// bbbbbbbbbbbbbbbbbbbbbbbbbbb  B A T T E R Y - B A C K E D   R A M  bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb

// __attribute__((section(".battBup_noinit")))




// vvvvvvvvvvvvvvvvvvvvvvvv  V O L A T I L E   R A M   V A R I A B L E S  vvvvvvvvvvvvvvvvvvvvvvvvv

//  L o w   L e v e l   S p e a k e r   C o n t r o l   V a r i a b l e s
//  These variables control the actual speaker operation.  After examining the various requests
//  for speaker operation (user io, key beeps, sound or song generators, etc), the speaker control
//  software arbitrates the bottom line values to actually apply to the speaker hardware.  These
//  are the "lowlvl" (low-level) control values.  The actual speaker output is driven according
//  to the values in these "lowlvl" parameters.

 uint8_t  SpeakerTone;         //  Tone number (tone-period table index) for desired freq

 uint8_t  SpeakerVolume;       //  Volume request: typ 0..10 (MAX_VOL)

// NOTE:  There is no speaker effects for the LOV code base.  Other projects might need these variables.
// uint8_t  SpeakerEffect;       //  Speaker effect: normal, pulsed, warble, etc.

//  This only needed for chirp/warble feature
// uint8_t  SpeakerEffectTmr; 	//  Counts down at 50Hz from 255 to 0 with continuouse rollover.
											//  Used as a bit/timing reference for the audio effects.






//  NOTES:  The tone-code "0" is used in song definitions (below) to indicate periods where the
//  speaker should be silent.  Normally, tone-code == 0 would not actually be used as an index
//  into the look-up table.  To be safe, however, a NON-ZERO pulse period has been specified
//  for the 0 setting, so that we are assured that safe operation will continue if somebody
//  does try to play tone code = 0.

/* Currently using function below to return frequency value from passed index.
const uint16_t FrequencyTable[41] = 
{
	0,	
	50,
	100,
	150,
	200,
	250,
	300,
	350,
	400,
	450,
	500,
	550,
	600,
	650,
	700,
	750,
	800,
	850,
	900,
	950,
   1000,
   1050,
   1100,
   1150,
   1200,
   1250,
   1300,
   1350,
   1400,
   1450,
   1500,
   1550,
   1600,
   1650,
   1700,
   1750,
   1800,
   1850,
   1900,
   1950,
   2000 
};
*/

#define MAX_FREQUENCY_INDEX 40

uint16_t GetFrequency (uint8_t FrequencyIndex)
{
	if ((FrequencyIndex == 0) || (FrequencyIndex > MAX_FREQUENCY_INDEX))
		return 0;
	else return (FrequencyIndex * 50);
}
	
//  This table converts our volume setting 0..10 to corresponding DAC output level percent.
const uint8_t AudioDAC[SPKR_MAX_VOL+1] = { 0, 1, 5, 10, 20, 30, 40, 55, 70, 85, 100 };
	
// This function expects the volume to be in range.
uint8_t GetVolumePercent(uint8_t VolumeIndex)
{
	return AudioDAC[VolumeIndex];
}
	
	
// ((((((((((((((((((((((((((((((((((((  F U N C T I O N S  )))))))))))))))))))))))))))))))))))))))


/*===========================================================================*/
/*           S P E A K E R   S Y S T E M   R O U T I N E S                   */
/*                                                                           */
/*  These routines are used in association with the Speaker interface.       */
/*===========================================================================*/


// ------------------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ s p k r _ s y s
//
//  This routine takes care of initializing the spkr variables, interrupt system, etc.
// ------------------------------------------------------------------------------------------------

void pu_init0_spkr_sys( void )
{
   //  Make sure the frequency generator is initialized and OFF
   InitSpeakerParms();

	// NOTE:  SpeakerTone and SpeakerVolume don't need initialized as they are always refreshed in
	// PerformSpeakerControl50Hz.
	
	//  Initialize Main Loop Request values
   MainReqSpeakerTone = NO_TONE;

   //  Initialize btn-beep request: no beep yet
   KeyBeepSeq = 0;

   //  Initialize song/sound-playing request
   SongIsPlaying = FALSE;
	
	song_repeat_tmr_16hz = 0;
   // song_repeat_event_cnt = 0;  // Uncomment if this feature is needed.
}


// ------------------------------------------------------------------------------------------------
//  s t a r t _ s o n g
//
//  This routine starts the song pointed to by the parameter by setting the SongPlayPtr to the
//  first segment (duration/volume/frequency) of the song, and then loading the "SongTimer50Hz"
//  with the duration PLUS 1.
//
//  Note that the song will not actually start playing until the next 50 Hz call to the
//  "PerformLowLevelSpeakerCtrl()" (at the next 50Hz interrupt).  Also, we add "1" to the first
//  duration here because the very next call to the PerformLowLevelSpeakerCtrl() routine will
//  decrement the timer, even though the song will not have actually been playing yet.
// ------------------------------------------------------------------------------------------------

void start_song( const song_type *SongPtr )
{

   //  Set the song start pointers
   SongStartPtr = SongPtr;

   //  Set the playback point to the first segment
   SongPlayPtr = SongStartPtr;

   //  Start the ticker at 1st duration + 1  <-- Will get full duration starting NEXT interrupt
   SongTimer50Hz = (*SongPlayPtr).duration + 1;

   //  Note that the song is now playing...
   SongIsPlaying = TRUE;
   SongPlayedCnt = 0;

   //  Cancel the normal "key beep" if a key beep is pending and the song generates a tone right
   //  at the start.  This helps get rid of the key beep if we start a song *immediately* in
   //  response to a key press.  However, this code has no affect except at the instant we start
   //  a song -- we will still get key beeps *during* a song.

   if ( (*SongStartPtr).tone > 0 )       //  Note: If song is silent at start,
	{	
		KeyBeepSeq = 0;                    //  the key beep will still be executed.
	}
}



// ------------------------------------------------------------------------------------------------
//  d o _ b a d _ k e y _ s o u n d   (custom "start_song" routine)
//
//  This routine basically duplicates the "start_song" routine, except that no parameter is
//  passed here: this routine is hardcoded to start the "bad_key_song".
//
//  Note that the song will not actually start playing until the next 50 Hz call to the
//  "PerformLowLevelSpeakerCtrl()" (at the next 50Hz interrupt).
// ------------------------------------------------------------------------------------------------

void do_bad_key_sound( void )
{
	start_song( bad_key_song );
}


/*-----------------------------------------------------------------------------
*  d o _ m e n u _ a c t i v a t e _ s o u n d 
*
*  We make this a routine because it may (or may not) need to cancel the
*  key beep sound.  (If activate song starts right away, cancel key beep)
*-----------------------------------------------------------------------------*/

void do_menu_activate_sound( void )
{
	start_song( menu_activate_song );
}


/*-----------------------------------------------------------------------------
*  d o _ m e n u _ e x i t _ s o u n d 
*
*  We make this a routine because it may (or may not) need to cancel the
*  key beep sound.  (If exit song starts right away, cancel key beep)
*-----------------------------------------------------------------------------*/

void do_menu_exit_sound( void )
{
	start_song( menu_exit_song );
}

/*-----------------------------------------------------------------------------
*  d o _ m e n u _ c h o i c e _ s o u n d 
*
*  We make this a routine because it may (or may not) need to cancel the
*  key beep sound.  (If choice song starts right away, cancel key beep)
*-----------------------------------------------------------------------------*/

void do_menu_choice_sound( void )
{
	start_song( menu_choice_song );
}


/*-----------------------------------------------------------------------------
*  d o _ m e n u 2 _ a c t i v a t e _ s o u n d 
*
*  Like "do_menu_activate_sound", but this is slightly higher, for 2nd level
*-----------------------------------------------------------------------------*/

void do_menu2_activate_sound( void )
{
	start_song( menu2_activate_song );
}


/*-----------------------------------------------------------------------------
*  d o _ m e n u 2 _ e x i t _ s o u n d 
*
*  Like "do_menu_exit_sound", but this is slightly higher, for 2nd level
*-----------------------------------------------------------------------------*/

void do_menu2_exit_sound( void )
{
	start_song( menu2_exit_song );
}




/*-----------------------------------------------------------------------------
*  c h i r p   (custom "start_song" routine)
*
*-----------------------------------------------------------------------------*/

void chirp( void )
{
	start_song( chirp_song );
}


/*-----------------------------------------------------------------------------
*  p i p   (custom "start_song" routine)
*
*-----------------------------------------------------------------------------*/

void pip( void )
{
	start_song( pip_song );       //  A single, 1/50th second "pip" sound
}


/*-----------------------------------------------------------------------------
 *  PerformSpeakerControl50Hz
 *
 *  This routine takes care of the low-level spkr control system, etc.
 *-----------------------------------------------------------------------------*/
void PerformSpeakerControl50Hz( void )
{
   //  S o n g   P l a y i n g ?
   //  First of all, check to see if we are playing a song.  If so, knock another 1/50th second
   //  off the duration timer for the current step, then see if the current segment is done.
   if ( SongIsPlaying )
   {
      //  Decrement the 50 Hz timer that times each segment
      SongTimer50Hz--;

      //  If duration timer has hit 0, move on to next segment
      if ( SongTimer50Hz == 0 )
      {
         //  Advance the duration/tone pointer, get new duration
         SongPlayPtr++;
         SongTimer50Hz = (*SongPlayPtr).duration;

         //  If the new segment has *duration* == 0,  we have hit the "terminator" segment...
         if ( SongTimer50Hz == 0 )
         {
            //  Just finished another play of this song.  Increment count.
            SongPlayedCnt++;

            //  Terminator segment "tone" value indicates desired number of iterations.
            //  If tone value = 0 or 1, just play one time through (no repeat).
            //  However, if tone value > 1, we repeat until we've played this song
            //  the desired number of times:
            //     if (play_cnt >= req_play_cnt), we're done;  else repeat now.
            if ( SongPlayedCnt >= (*SongPlayPtr).tone )
            {
               //  This song is DONE!
               SongIsPlaying = FALSE;
            }
            else
            {
               //  Else loop back to the beginning again
               SongPlayPtr = SongStartPtr;
               SongTimer50Hz = (*SongPlayPtr).duration;
            }
         }
      }
   }     


	// --------------- S p e a k e r   A r b i t r a t i o n ------------
	//  Decide who gets control of the speaker for this 1/50th sec update

	//  Check the key beep sequence value first...
	//  Key beeps are implemented by a "sequence" variable (KeyBeepSeq)
	//  which gives the main loop user-io code a chance to cancel the
	//  the beep before we even start it here.  (See SpkrCtrl.H)

	//  Priority is:   1. Key Beep,   else 2. Song play,   else 3. Main/Io Request
	  
	if ( KeyBeepSeq == kbs_GENERATE_BEEP )
   {
		//  Need to sound a beep for a new button press.
		//  Already got past Main Loop Top & Bottom -- nobody cancelled it.
		SpeakerTone = KEY_BEEP_TONE;
		SpeakerVolume = spkr_vol;   //  Main loop selects primary or secondary spkr vol

		//  Key beep sequence complete -- return it to 0
		KeyBeepSeq = 0;
   }
	  
	//  Else see if we are currently playing a "song"
	else if ( SongIsPlaying )
	{
		SpeakerTone = (*SongPlayPtr).tone;
		SpeakerVolume = spkr_vol;   //  Main loop selects primary or secondary spkr vol
	}     
	//  Else do whatever is indicated by user-io request from the main loop (could be NO_TONE)
	else 
	{
		SpeakerTone = MainReqSpeakerTone;
		SpeakerVolume = MainReqSpeakerVolume;
	}     
     

	//  T o n e   S u b s t i t u t i o n ?
   //  Check here to see if we are supposed to substitute the user-defined tone value.
   //  A dummy value (0xFF?) is used to indicate to us here that we are to get the tone from
   //  the user-programmed tone setting, which is stored in the "sys" system settings record.
   //  However, to accomodate INVALID tone values that might be given to us here, we will
   //  actually substitute the user-defined value for *any* tone value that is greater than
   //  the SPKR_MAX_TONE value.
   if ( SpeakerTone > SPKR_MAX_TONE )      //  typ, testing for "lowlvl_spkr_tone == USER_DEF_TONE"
   {
      SpeakerTone = sys3.user_defined_spkr_tone;
      if ( SpeakerTone > SPKR_MAX_TONE )   // Make sure sys.user_defined_spkr_tone is valid!
      {
         SpeakerTone = SOME_VALID_TONE;
      }
   }

	//  V o l u m e   S e t t i n g
   //  If the tone is currently "off", we'll indicate volume = 0 here.  If the tone is supposed
   //  to be ON, the arbitration code above has specified the appropriate volume.
   if ( SpeakerTone == NO_TONE )
   {
      SpeakerVolume = 0;
   }
   else // some valid tone.
   {
		// Set for Volume == 0?
		// If requesting volume = 0, keep the tone generator off....
		// (We still go through all the motions of playing songs, etc.)
		if ( SpeakerVolume == 0 )
		{
			SpeakerTone = NO_TONE;
		}
			
		//  Whatever we just grabbed -- make sure it is valid!
      //  (volume = 0 is considered invalid at this point.)
      else if ( SpeakerVolume > SPKR_MAX_VOL )
      {
         SpeakerVolume = SPKR_MAX_VOL;
      }
   }

	

	// --------------------------  U p d a t e   H a r d w a r e !  ---------------------------
   // Activate the currently requested tone and volume
	// The last parameter is the pwm duty cycle.  This value is configurable
	// here but may be fixed and handled by the bsp in the future.  50 = 50%.
	SetAudioParameters(GetFrequency(SpeakerTone), 50, GetVolumePercent(SpeakerVolume));
}



/*  end of file  */



