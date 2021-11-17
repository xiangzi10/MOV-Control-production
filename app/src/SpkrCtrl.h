/* ***************************************************************************
*
*                             S p k r C t r l . h
*
*  This file contains the information about the speaker interface, etc.
*
***************************************************************************** */

#ifndef SPKRCTRL_H
#define SPKRCTRL_H

/*   S P E A K E R   C O N T R O L   V A R I A B L E S    */


/*  V o l u m e   C o n t r o l
 *  While we could allow specific volume control throughout all of the various speaker control tasks
 *  (display io requests, song definitions, key beeps, etc.), we have, in the past, generally ended up
 *  with all of these elements requesting the user-defined volume setting anyway.
 *  Consequently, this project will simply use the user-defined volume setting for ALL speaker
 *  sounds.  This saves the code overhead and execution time overhead of specifying and processing
 *  the speaker volume, as well as saving ROM space in the song definitions, which used to specify
 *  a volume setting for each note of the song.
 *  
 *  The following variable indicates the maximum volume setting for the speaker output,
 *  though its only purpose here is to indicate to the Special Programming routine what the
 *  highest volume setting is (upper programming limit).  */

#define  SPKR_MAX_VOL  (10)



/*  T o n e   C o d e s   ( F r e q u e n c y   C o n t r o l )
 *
 *  Rather than calculating "period vs. freq" on the fly (ie at run-time) and having a continuous (1hz step) 
 *  selection of frequencies available, we will support only a limited set of available frequencies, for which 
 *  we have pre-calculated (compile time) pulse period values, given in the table below.
 *
 *  All definitions and assignments which need to supply a "frequency" value will actually do so by working with
 *  a "tone" number, which is basically an index into the pulse-period table below.
 *
 *  Tone "0" is reserved to indicate "off" periods, ie pauses between beeps in a "song" definition.
 *
 *  Tone "0xFF" -- or any code past the last table index -- is used to reference the user-defined
 *  (user selectable) frequency code.  This lets us build the user-defined tone/frequency into 
 *  compile-time songs and beeps, even though the actual tone setting isn't known until run-time.
 *  When the low-level speaker update code encounters the "0xFF" tone, it will look up the current value
 *  of sys.user_defined_spkr_tone, and will use *that* value to look up the appropriate pulse-period value.  
 * 
 *  The "tone data" table below is indexed by "tone" number, and returns the "period" of the indicated tone, 
 *  in TCNT ticks -- ie the ticks of the TCNT register (E-clk div by 4?) used to run the Output Compares.
 *
 *  Note that the table is defined in regular steps of 50 Hz, so we can conveniently expect that
 *  tone "5" is 250 Hz (5*50),  tone "13" is 750 Hz (13*50), etc.   */

#define SPKR_MAX_TONE (40)         /*  Max valid value for any "tone" variable  */
#define SPKR_MIN_TONE (1)          /*  Min valid value for any "tone" variable  */

#define SPKR_TONE_TABLE_STEP_HZ  (50)       /*  Each step in the table is +100 Hz  */


/*  NOTES:  The freq-code "0" is used in song definitions (below) to indicate periods where the speaker
 *  should be silent.  Normally, freq-code == 0 would not actually be used as an index into the look-up table.
 *  To be safe, however, a NON-ZERO pulse period has been specified for the 0 setting, so that we are
 *  assured that safe operation will continue if somebody does try to play freq_code 0.   */

// >>> Currently using a function for frequency in place of the frequency table. 

/*  T O N E ( F )
 *  This macro provides a convenient way to assign tone values -- referenced by frequency in Hertz. 
 *  If the indicated frequency is not actually in the table, the next lower tone will be used.
 *  For example, if table is defined in 50 hz steps, then "TONE_HZ(750)" will return index 15,
 *  which *is* the 750 Hz tone.  If the table is defined in 100 hz steps, then "TONE_HZ(750)"
 *  will return index 7 -- which is the index of the 700 hz tone.
 *
 *  NOTE: This macro does not provide any kind of validation, for "F" values past the end of the table.
 *  If a value past the end of the table is specified, it WILL end up in the song definition that way --
 *  as an index past the end of the table.  However, the run-time routines should be fault-tolerant in
 *  this regard, and will end up playing the "user-defined tone" for any index past end of table.  */

#define  TONE(F)  ( F / SPKR_TONE_TABLE_STEP_HZ )









/*  U s e r   P r o g r a m m e d   V o l u m e   a n d   T o n e
 *
 *  The user may program in a "default" value for volume and tone (frequency).  
 *
 *  The user-defined volume setting will be used for ALL speaker sounds.  The user-defined "tone" value 
 *  will be used for most "normal use" sounds -- end-of-cycle beeps, etc. -- so that individual pieces of equipment 
 *  can have their own signature tone (can recognize holding cabinet vs. rotisserie, or recognize each
 *  individual well of a 3-well fryer, etc).
 *
 *  These user-programmable settings are stored in the checksum protected "sys" system settings record:
 *
 *      sys.user_defined_spkr_vol  &  sys.user_defined_spkr_tone
 *
 *  The USER_DEF_TONE definition here is a special values that can be used to force the lowlevel 
 *  speaker control routines -- at run-time -- to substitute the currently active user-programmed tone values.  
 *  This define can be used anywhere that a tone value may be set -- ie in song definitions, direct control 
 *  variables, etc.  The substitution is performed at the lowest level of control, at run time, by the 
 *  "perform_lowlevel_spkr_control" routine.   */

#define  USER_DEF_TONE  (0xFF)     /*  This value may be specified anywhere that a tone value is needed,  */
                                   /*  in order to to reference the current user-programmed tone setting. */



/*   P r e d e f i n e d   V o l   a n d   F r e q   V a l u e s    */

/*   ==>  SEE ALSO THE PREDEFINED "SONGS" IN THE SPKRCTRL.C FILE!   */

#define  NO_TONE  (0)              /*  0 ==> Special value -- no tone  */

/* "Some Valid Tone" is used as a general startup tone value, or as a "known good" value  
 *  when the low-level speaker update code encounters an invalid tone value.  */
#define  SOME_VALID_TONE (TONE(1000))        /* 1000 Hz  */

/*  Keyboard beep -- beeped each time a button is pressed  */
#define  KEY_BEEP_TONE  (TONE(2000))         /*  2000 Hz  */

/*  "Error" or alert sounds  */
#define  ALERT_TONE     (TONE(1000))         /*  1000 Hz  */

/*  General "bad choice" or "invalid response" type sounds  */
#define  BAD_KEY_TONE   (TONE(100))          /*  100 Hz   */

/*  General "good choice" sounds */
#define  GOOD_KEY_TONE  (TONE(2000))         /*  2000 Hz  */


/*  Choose and Cancel Tones: used with menus, password entry, etc.  */
#define  CHOOSE_TONE    (TONE(1500))         /*  1500 Hz  */

#define  CANCEL_TONE    (TONE(1000))         /*  1000 Hz  */





/*  U s e r - i o   d i r e c t   r e q u e s t   v a l u e s
 *
 *  The user interface routines may directly request the speaker to be on at a given tone (frequency) by 
 *  indicating the appropriate non-zero tone value in the "disp_io_req_spkr_tone" variable.  This request variable
 *  is specifically coordinated with the "need_display_update" activity -- so that the request can be made
 *  at the same time that display information is updated, and the requested value will remain active
 *  until the next time displays must be updated.
 *
 *  The "disp_io_req_spkr_tone" value may be changed freely, without concern for spurious speaker activity, since 
 *  that variable is NOT monitored by interrupt driven code.  Instead, the "disp_io" request value is examined at 
 *  the bottom of the main loop, and used in turn to set the value of MainReqSpeakerTone.  It is the "main req"
 *  variable that is monitored by the 50 Hz interrupt code, so changes to this variable must be interrupt-safe.
 *
 *  What this two-level scheme allows us to do is reset the request at the top of the main loop, set it to one value
 *  inside the current user-io routine, then change that value to yet another value, etc, without any of these 
 *  affecting the speaker output at all until we've finally made up our minds about what we want in the user-io
 *  routine, and returned to the main loop.  (This sounds goofy, but is actually very convenient and efficient!)
 *
 *  The basic operation is as follows:
 *
 *         main():
 *              {
 *              if ( need_display_update )
 *                   {
 *                   disp_io_req_spkr_tone = NO_TONE;
 *                   }
 *
 *              <call user-io routine: Error mode, Program mode, etc >
 *
 *              MainReqSpeakerTone = disp_io_req_spkr_tone;
 *              }
 *
 *  At each "need_display_update" trigger, the disp_io_req_spkr_tone is reset to indicate "no tone requested".
 *
 *  The currently active User I/O routine is called in the middle of the main loop.  If the currently active
 *  user i/o routine (normal mode, prog mode, error mode, etc.) wants the speaker on, it simply sets the
 *  "disp_io_req_spkr_tone" to the desired tone number.  Other wise, it may assume the speaker request is off.
 *
 *  At the bottom of the main loop -- after we return from the user i/o routine -- the disp_io_req_spkr_tone flag 
 *  is examined to see if the user io routine has set it on.  The current disp_io_req_spkr_tone value will be
 *  copied into the "MainReqSpeakerTone" variable -- effectively handing the current request to the lowlevel
 *  (interrupt drive) speaker control routines.  If nobody has requested the speaker on, then the 
 *  disp_io_req_spkr_tone will still be set to "NO_TONE".  Otherwise, the req_spkr_tone will hold the 
 *  current tone request, as request by the currently active user-io routine.
 *
 *  The summary of user-io control of the speaker -- as told by the main loop to a user-io routine -- is as follows:
 *
 *    1. Unless you tell me you want the speaker on, it will be off.
 *
 *    2. If you DO tell me you want the speaker on, you must specify the tone you want.
 *        (The volume used is always the sys.user_defined_spkr_vol setting.)
 *
 *    3. The requests you make are good for one "need_display_update" period only.  If you want the speaker 
 *       on continuously, you must tell me again each time the "need_display_update" flag is set. 
 * 
 *  There are two main reasons for this method of speaker control.  First of all, it saves all the many user-io
 *  routines from having to specifically turn the speaker OFF when they don't want it on.  With the system above, 
 *  the speaker will automatically be off unless the user-io routine has requested it on.  Secondly, it makes it 
 *  very easy to share the speaker among multiple user-io requesters.  For example, a system might have several timers
 *  (six timers? sixteen timers?) running at once -- any of which might need to sound a beep during end-of-cycle, etc.
 *  With the system we implement here, the user-io routine can simply request the speaker to be on as it encounters
 *  a timer that needs it.  Otherwise, it would have to implement a big "if-else" statement to summarize whether or 
 *  not the speaker should be on or off:
 *
 *    if ((tmr1 wants spkr) or (tmr2 wants spkr) or ... (tmr13... ))
 *         request_spkr_on = TRUE
 *    else request_spkr_on = FALSE;
 *
 *  Consider also a system where end-of-cycle tones are a different than alarm tones.  If we want the eoc to be a 
 *  higher priority, then the code can change the disp_io_spkr_freq to several different values without concern for 
 *  spurious operation, since the only disp_io_req_spkr_tone value that matters is the value at the bottom of the
 *  main loop:
 *
 *    for ( i=1, i<MAX_TMR, i++ );
 *         {
 *         if (tmr[i].status == eoc)
 *              {
 *              display( tmrdigits[i], "done " );
 *              disp_io_req_spkr_tone = EOC_TONE;           / want eoc frequency /
 *              }
 *         else if (tmr[i].status == alarm)
 *              {
 *              display( tmrdigits[i], "alarm" );
 *              if ( disp_io_req_spkr_tone == NO_TONE )
 *                  disp_io_req_spkr_tone = ALARM_TONE;     / use alarm frequency /
 *              }
 *
 *         }
 *
 *  In this example, if Tmr1 was in "alarm" mode, then we would ask for the speaker to be on -- at the "alarm" tone --
 *  in the first pass through the loop.  If tmr13 was in "eoc" mode, then we would ask for the speaker to be on
 *  in the 13th pass of the loop, and would be asking for a different tone.  With the system we have implemented,
 *  this is not a problem, since the requests are not actually acted on until we reach the bottom of the main loop.
 *  However, if the userio requests were acted on directly, we would be getting conflicting frequency
 *  requests each time through the main loop -- would hear a little bit of the alarm tone alternating with
 *  the eoc tone.
 *
 *  */


//  "display io" spkr request variables:  may be freely changed without concern
//  for spurious speaker operation.  The value in this variable only matters at
//  the bottom of the main loop. (see descr above)

extern uint8_t  disp_io_req_spkr_tone;    //  User Io routine sets to non-zero tone value to
                                             //   indicate he wants the speaker ON.

//  This volume override function is primarily used for Mfg Test mode
extern uint8_t  disp_io_req_spkr_vol;     //  User Io routine requested volume
                                             //  (main loop will preset to sys.user_defined_spkr_vol)

//  "main_req" variable:  may be set ONLY by code at the bottom of the main loop.
//  The 50Hz interrupt code examines this value to determine whether or not the speaker
//  should be on or off, etc.  Consequently, this variable must be "interrupt safe".
//  That is, any value assign to it -- even for an brief instant -- might actually
//  make it to the speaker control hardware, and have an audible effect.

extern uint8_t  MainReqSpeakerTone;  //  Tone code -- table index into "tone period" table 

extern uint8_t  MainReqSpeakerVolume;   //  User Io routine requested speaker volume




//  K e y   B e e p   S e q
//
//  Rather than sound a key beep at the very next 50Hz audio update, we will give the user-io
//  routines one chance (one pass through the Main Loop) to cancel the normal key beep in lieu
//  of some other key sound (ie "do_bad_key_sound").  This lets us avoid the extra "bip" sound
//  in front of the "bad key sound", etc.:
//
//     "beeeeep---beeeeep"   instead of  "bip-beeeeeep---beeeeeep"
//
//  Note: to assure that the currently active user io routine has had an opportunity to cancel
//  the beep, we must specifically look for the SEQUENCE of execution before the USER-IO routines,
//  followed by execution after the USER-IO routines.
//
//  (Remember -- the key input and audio output routines are interrupt driven and could kick in
//  just before the end of the user io rtn)
//
//
//    MAIN LOOP CODE:
//             :
//             :
//         if ( KeyBeepSeq == kbs_WAIT_USER_IO_TOP )
//              KeyBeepSeq = kbs_WAIT_USER_IO_BOTTOM;
//
//         < User-Io Arbitration:  call currently active user-io routine >
//         < User-Io routine could cancel the key beep by setting KeyBeepSeq = 0>
//
//         if ( KeyBeepSeq == kbs_WAIT_USER_IO_BOTTOM )
//              KeyBeepSeq = kbs_GENERATE_BEEP;
//
//  When the 50Hz audio handler detects that the KeyBeepSeq = GENERATE_BEEP, it will sound the
//  key beep sound and return the KeyBeepSeq to 0.  The key beep can be canceled by any routine
//  by simply forcing KeyBeepSeq to 0 before it advances to the "Generate Beep" value.

extern  uint8_t  KeyBeepSeq;         //  0 ==> no keep beep pending or in progress

#define kbs_WAIT_USER_IO_TOP     1     //  When we see top of main loop, advance to 2
#define kbs_WAIT_USER_IO_BOTTOM  2     //  When we see bottom of main loop, advance to 3
#define kbs_GENERATE_BEEP        3     //  Speaker ctrl routine sounds the beep




/*  S o u n d   /  S o n g   P l a y i n g 
 *
 *  These variables implement a means of generating pre-defined sounds or songs, 
 *  which are basically a sequence of duration-tone groups.
 *
 *  A sound may be composed of any number of these pairs, as defined below.
 *
 *  The application can initiate the song or sound effect by calling the "start_song" routine.  
 *  A few common routines have been defined separately to perform a similar function for "system" 
 *  sound sequences, like the tone generated when a bad key is pressed, etc.  */

typedef struct
     {
     uint8_t      duration;      /*  tone duration, in 1/50ths of seconds  */
     uint8_t      tone;          /*  tone value -- index into tone data table  */
                              /*  NOTE: tone = 0 may be specified to indicate silent parts of song  */
     } song_type;


/*  The following variables track where we are in the current song sequence.  See SpkrCtrl.C for details.  */

//extern const song_type* song_start_ptr;      /*  Points to the start of the current song  */

//extern const song_type* song_play_ptr;       /*  Points to the current duration/tone combination  */

//extern uint8_t  song_is_playing;          /*  != 0  ==>  Currently playing a song sequence  */

//extern uint8_t  song_duration_ticker;     /*  Counts down at 50Hz call rate to "lowlevel" routine.   */
                                             /*  This ticker times the duration of the current segment. */

// extern uint8_t  song_played_cnt;          /*  Allows defined auto-repeat sequencing of a song pattern.  */

//  The following variables track where we are in the current song sequence.  See SpkrCtrl.C for details.

extern	uint8_t	SongIsPlaying;          //  != 0  ==>  Currently playing a song sequence

extern 	const song_type *SongStartPtr;  	//  Points to the start of the current song


/*  s o n g _ r e p e a t _ t m r _ 1 6 h z    (utility timer)
 *  This general use timer is available to user-io routines that want to repeat a song at certain intervals.
 *
 *  THIS TIMER IS NOT ACCESSED OR SET BY THE SPKR CTRL ROUTINES -- Other than resetting to 0 at pwr up init.
 *
 *  For example, error routines will sound the error siren periodically -- every 15 seconds or so -- rather
 *  than continuously.  There is no automatic support for this kind of operation, but the error io routines
 *  can use this countdown timer to assist in the sequencing.
 *
 *  Use of this timer is pretty much up to the currently selected user-io routine.  Be aware that other
 *  "pre-emptive" io routines might also use this timer...  */
extern uint8_t  song_repeat_tmr_16hz;


/*  s o n g _ r e p e a t _ e v e n t _ c n t     (utility timer)
 *  This general use counter is available to user-io routines that want to repeat a song based on
 *  a number of events (ie every Nth time a message is displayed, or if X bad keys are pressed, etc.)
 *
 *  THIS COUNTER IS NOT ACCESSED OR SET BY THE SPKR CTRL ROUTINES -- Other than resetting to 0 at pwr up init.
 *
 *  For example, a "request for user" input routine might want a "query" sound every 2nd or 3rd time a
 *  prompt sequence repeats.  There is no automatic support for this kind of operation, but the user-io
 *  routines can use this counter to assist in the sequencing: Every time the message sequence is performed
 *  increment the count.  If count reaches a trigger value, play the query song and reset the count to 0.
 *
 *  Use of this timer is pretty much up to the currently selected user-io routine.  
 *  Be aware that other "pre-emptive" io routines might also use this counter...  */
// extern uint8_t  song_repeat_event_cnt;





/*   F U N C T I O N   P R O T O T Y P E S   */

// #pragma function=banked

extern void pu_init0_spkr_sys( void );

extern void start_song( const song_type *song_ptr );

extern void do_bad_key_sound( void );

extern void do_menu_activate_sound( void );

extern void do_menu_choice_sound( void );

extern void do_menu_exit_sound( void );

extern void do_menu2_activate_sound( void );

extern void do_menu2_exit_sound( void );

extern void chirp( void );

extern void pip( void );

extern void PerformSpeakerControl50Hz( void );

// #pragma function=default



/*  end of file  */

#endif // SPKRCTRL_H

