/* *********************************************************************** */
/*                                                                         */
/*                             M s g s . C                                 */
/*                                                                         */
/*  This file supplies general-use message display routines, which         */
/*  generally display ASCII messages into destination DigType variables.   */
/*                                                                         */
/* *********************************************************************** */

#define FILE_Msgs_C

#include "MyDefs.h"

#include "Display.h"
#include "Misc.h"
#include "Msgs.h"
#include "Songs.h"
#include "SpkrCtrl.h"
#include "SysParms.h"    /*  Language code setting & definitions  */

/*   N O T E S   R E G A R D I N G   D I S P L A Y   O P E R A T I O N

 *  The basic premise of display updating and operation is that the display
 *  buffers (which feed the display driver hardware) will only be updated
 *  periodically, at fixed intervals (perhaps 8Hz or 16Hz).  Consequently,
 *  the high-level display variables only need to be updated at this same
 *  rate -- if updated any faster we are wasting our time.  That is, if
 *  we update the display buffers 8 times per second, then the routine
 *  that displays a temperature value into the AlphaDigits only needs to
 *  be called 8 times per second -- just before the buffer update.
 *
 *  Since the display routines (DispMsg, DispMsgSeq, DispScrollingMsg, etc)
 *  are CALLED at fixed intervals, we will use the calling event itself to
 *  generate the appropriate timebase for sequenced or scrolling messages.
 *
 *  For example, if the display routines are expected to be called 8 times
 *  per second, then a scrolling message routine could step the message
 *  EVERY 3RD CALL to achieve a scroll rate of 3/8's second per character.   */

/*   V A R I A B L E   D E C L A R A T I O N S    */

char msg_sub_digit[NUM_MSG_SUB_DIGITS];

msg_mgr_type left_msg_mgr;
msg_mgr_type right_msg_mgr;
msg_mgr_type *msg_mgr_ptr;

/* The following define's establish the embedded codes for message control. */
/* We define two sets of constants here: the 'sXyxCode' form creates a      */
/* "\xFF" form (with double-quotes) which is suitable for embedding in      */
/* the message string definition.  The 'cXyzCode' form creates a 0xFF       */
/* character equivalent (no quotes), which is suitable for use with the     */
/* parsing routine which examines individual bytes.                         */

/* String Forms -- These control codes can be used in message definitions  */

#define   END_MSG        "\xFF"    /* End of the message -- signal done */
#define   REPEAT_MSG     "\xFE"    /* Restart at beginning of message -- never done */

/*  "IF", "ELSE_IF" implicitly check for a match to the current  */
/*  language code setting (sys.language_code).                   */
#define   END_IF         "\xFD"
#define   ELSE           "\xFC"
#define   ELSE_IF        "\xFB"
#define   IF             "\xFA"

/*  NOTE!  Order of above codes is critical -- language selector skip ahead  */
/*   loop will look specifically for a byte value >= "IF" code, etc.         */

#define   JUMP_TO_YES_NO "\xF9"    //  Display YES NO, then brief blanks, then repeat orig msg

#define   SET_SCROLL     "\xF8"    /* SET_SCROLL xx, where xx = NumOfTicks  */

#define   CLR            "\xF7"    /* Clear VDisp line, put cursor at beginning */
#define   CLR_XEND       "\xF6"    /* Clear VDisp line, put cursor at end */

#define   SET_XPOSN      "\xF5"    /* SET_XPOSN xx, where xx = CursorPos  */

#define   SET_SIGNAL     "\xF4"    /* SET_SIGNAL xx, where xx = value to assign  */

/*  NOTE!  In order to avoid improper parsing of "IF" statements, the signal  */
/*         value SHOULD NEVER be set to a value >= "IF" token value --        */
/*         at least not within an IF structure.  Parsing "skip ahead" code    */
/*         would misinterpret the signal value as an IF token END_IF, etc.    */

#define   DO_QUERY_BEEPS "\xF3"    //  Sounds query song (lo-hi) when this token found,
//  unless some other song is already playing

#define   DO_ATTENTION_BEEPS "\xF2"     //  Sounds attention song when this token found,
//  unless some other song is already playing


//  We have allocated 16 tokens that are self-contained, single-byte pause commands,
//  where the low 4 bits (plus 1) indicate the delay in 8ths of a second.
//  0xE0 is pause for 1/8th.  0xE1 is pause for 2/8ths.  0xE7 is pause for 8/8ths (one sec)
//  0xEF is pause for 16/8ths (two sec).
#define   PAUSE_two_sec            "\xEF"
#define   PAUSE_one_and_3qtr_sec   "\xED"
#define   PAUSE_one_and_half_sec   "\xEB"
#define   PAUSE_one_and_qtr_sec    "\xE9"
#define   PAUSE_one_sec            "\xE7"
#define   PAUSE_3qtr_sec           "\xE5"
#define   PAUSE_half_sec           "\xE3"
#define   PAUSE_qtr_sec            "\xE1"
#define   PAUSE_eighth_sec         "\xE0"

/*  Character forms -- HEX VALUES MUST MATCH STRING DEFINITIONS ABOVE! ! !  */

#define   END_MSG_token       0xFF 
#define   REPEAT_MSG_token    0xFE

#define   END_IF_token        0xFD
#define   ELSE_token          0xFC
#define   ELSE_IF_token       0xFB
#define   IF_token            0xFA

#define   JUMP_TO_YES_NO_token 0xF9
#define   SET_SCROLL_token     0xF8

#define   CLR_token           0xF7
#define   CLR_XEND_token      0xF6

#define   SET_XPOSN_token     0xF5

#define   SET_SIGNAL_token    0xF4

#define   DO_QUERY_BEEPS_token 0xF3
#define   DO_ATTENTION_BEEPS_token 0xF2

//  We have allocated 16 tokens that are self-contained, single-byte pause commands,
//  where the low 4 bits (plus 1) indicate the delay in 8ths of a second.
//  0xE0 is pause for 1/8th.  0xE1 is pause for 2/8ths.  0xE7 is pause for 8/8ths (one sec)
//  0xEF is pause for 16/8ths (two sec).
#define   FIRST_PAUSE_X_token 0xE0
#define   LAST_PAUSE_X_token  0xEF

#define   MAX_DISPLAYABLE_CHAR  0xDF

//  NOTE: Russian (Cyrillic) character set is A8 to DF.

/*  M E S S A G E   S U B S T I T U T I O N   C H A R A C T E R S   */

/*  F o r   " M e s s a g e "  d e f i n i t i o n s   o n l y :
 *  ASCII Codes 0..0x0F are the "substitution" characters, allowing
 *  one level of character indirection/substitution.  If the message
 *  display update code encounters an ASCII code 0-15, it fetches the
 *  corresponding byte from the substitution array, and uses that
 *  value for next displayed message character.
 *
 *  This feature allows "run-time" information to be coded into
 *  the predefined messages (scrolling or sequenced messages).
 *
 *  */

#define   SUB_0    "\x00"
#define   SUB_1    "\x01"
#define   SUB_2    "\x02"
#define   SUB_3    "\x03"
#define   SUB_4    "\x04"
#define   SUB_5    "\x05"
#define   SUB_6    "\x06"
#define   SUB_7    "\x07"
#define   SUB_8    "\x08"
#define   SUB_9    "\x09"
#define   SUB_10   "\x0A"
#define   SUB_11   "\x0B"
#define   SUB_12   "\x0C"
#define   SUB_13   "\x0D"
#define   SUB_14   "\x0E"
#define   SUB_15   "\x0F"

/* These definitions are provided as a convenience to insert numeric values */
/* into the string definitions, as for Cursor commands.                     */
/* (The "s" at the beginning is a reminder that they are string constants.) */

#define   s0        "\x00"
#define   s1        "\x01"
#define   s2        "\x02"
#define   s3        "\x03"
#define   s4        "\x04"
#define   s5        "\x05"
#define   s6        "\x06"
#define   s7        "\x07"
#define   s8        "\x08"
#define   s9        "\x09"
#define   s10       "\x0A"

/*   L a n g u a g e   S e l e c t i o n   */
/*  MUST match up to the "language code" defines in the SysParms.H file...  */
#define  ENGLISH    s0
#define  FRENCH     s1
// #define  CANFRENCH  s2   >>> NOTE: Canadian-French is changed to French in Main Loop
#define  SPANISH    s3
#define  PORTUGUESE s4
#define  GERMAN     s5
#define  SWEDISH    s6
#define  RUSSIAN    s7

//     B A S E D   O N   8   T I C K S   P E R   S E C O N D :

//  These definitions are provided for the SetScroll operations. 

#define   QTR_SEC       "\x02"    /* One-quarter second delay */
#define   EIGHTH_SEC    "\x01"    /* One-eighth second delay */

/* ++++++++++++++  M s g C o n s t   C o n s t S e g   +++++++++++++++++++
 *  In order to preserve these variables through power interruptions, and
 *  perhaps even through software upgrades, they are assigned specifically
 *  to their own data segment.
 *  +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/*        M E S S A G E   D E F I N I T I O N S          */
/*
 const char msg999_turnFryerOffToReflash[] =
 {
 DO_ATTENTION_BEEPS
 CLR "TURN    FRYER"		PAUSE_one_sec
 CLR "-OFF- TOREFLASH"	PAUSE_two_sec
 CLR PAUSE_qtr_sec

 REPEAT_MSG
 };
 */

const char henny_penny_slower_intro_msg[] =
{
	// Full vat pwr up intro has more time because each step can display info in both sides.
	SET_SCROLL EIGHTH_SEC			// Fast scrolling
	CLR " HENNY  "			PAUSE_half_sec		// First part appears immediately.
		  "PENNY  "			PAUSE_half_sec		// Second part scrolls in quickly.
	END_MSG
};

const char henny_penny_faster_intro_msg[] =
{
	// Need a much quicker message in split vat pwr up display.  Everything displayed in one side.
	CLR "HENNY"				PAUSE_3qtr_sec
	CLR "PENNY"				PAUSE_3qtr_sec
	END_MSG
};


const char msg999_cantReflashWhileCooking[] =
		{
		DO_ATTENTION_BEEPS
		CLR "CAN'T   REFLASH" PAUSE_one_sec
		CLR "WHILE   COOKING" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

const char msg999_cantReflashWhileFiltering[] =
		{
		DO_ATTENTION_BEEPS
		CLR "CAN'T   REFLASH" PAUSE_one_sec
		CLR "DURING  FILTER" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

const char msg999_cantReflashStandaloneApp[] =
		{
		DO_ATTENTION_BEEPS
		CLR "CAN'T   REFLASH" PAUSE_one_sec
		CLR " NO BOOTLOADER" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

const char USB_test_msg[] =
		{
		CLR "USB TEST" PAUSE_two_sec
		END_MSG
		};

const char sys_init_msg[] =
		{
		CLR "* SYSTEM INIT *" PAUSE_two_sec
		END_MSG
		};

// =======================  M E L T   M O D E  ==========================  

const char melt_mode_msg[] =            //  Temperature display included in message
		{
		//  This message only uses half of display and INCLUDES temperature display
			IF FRENCH
			CLR "CHAUFFE" PAUSE_two_sec PAUSE_two_sec

			ELSE_IF GERMAN
			CLR " VOR-" PAUSE_one_sec
			CLR "WARMEN" PAUSE_two_sec PAUSE_one_sec//  Babelfish: the "A" should have two dots over it

			ELSE_IF SPANISH
			CLR "PRECALEN" PAUSE_two_sec PAUSE_two_sec//  Precalentamiento

			ELSE_IF PORTUGUESE
			CLR " PRE-" PAUSE_one_sec
			CLR "AQUECA" PAUSE_two_sec PAUSE_one_sec//  Babelfish -- first E should have an accent mark

			ELSE_IF SWEDISH
			CLR "SMALT" PAUSE_two_sec PAUSE_two_sec//  A should have two dots over it

			ELSE_IF RUSSIAN
			CLR "\xCF\xD0\xCE\xC3\xD0\xC5\xC2" PAUSE_two_sec PAUSE_two_sec// Michael Philippov
																							  // RUSSIAN UPDATED: 7/8/2013	RED
			ELSE
			CLR " MELT" PAUSE_two_sec PAUSE_two_sec
			END_IF

																							  //  Display present temperature
			CLR PAUSE_eighth_sec " " SUB_0 SUB_1 SUB_2 SUB_3 SUB_4

			PAUSE_two_sec PAUSE_two_sec

			END_MSG
		};

const char melt_exit_at_xxx_msg[] =
		{
		//  This message scrolls through half of display
			/*  sub_digits[0]..[4] should hold Melt Exit temperature   */

			/*  blank period before starting...  */
			CLR PAUSE_eighth_sec

			/*  Scroll message in from right  */
			"  "
			IF FRENCH
			"CHAUFFE JUSQU' A"       //  (from Jean Richard)

			ELSE_IF GERMAN
			"VORWARMEN BIS"//  Babelfish: "w�rmen Sie bis 123 vor"  / "vorw�rmen bis 123"

			ELSE_IF SPANISH
			"PRECALEN HASTA"//  Precalentamiento

			ELSE_IF PORTUGUESE
			"PRE-AQUECA ATE"//  Babelfish -- "pr�-aque�a at� 123"

			ELSE_IF SWEDISH
			"SMALT UTFORT VID"//  A and O should each have two dots over them

			ELSE_IF RUSSIAN
			"\xCF\xD0\xCE\xC3\xD0\xC5\xC2 \xC4\xCE"// RUSSIAN UPDATED: 7/8/2013	RED

			ELSE
			"EXIT AT"
			END_IF

			" " SUB_0 SUB_1 SUB_2 SUB_3 "..."//  NOTE: We leave out the temperature "F" or "C"

			/*  ...blank period after scrolled message  */
			CLR PAUSE_eighth_sec

			END_MSG
		};

const char melt_confirm_exit_yes_no_msg[] =
		{
		CLR                    //  (copied from C8000 2005.07.21)
			DO_QUERY_BEEPS

			IF FRENCH
			"QUITTER" PAUSE_one_sec
			CLR "CHAUFFE?" PAUSE_one_and_half_sec

			ELSE_IF GERMAN		  // German v5 2009.11.19
			"AUFWARM" PAUSE_one_sec
			CLR "BEENDEN?" PAUSE_one_and_half_sec

			ELSE_IF SPANISH
			"SALIR" PAUSE_one_sec
			CLR "PRECAL ?" PAUSE_one_and_half_sec

			ELSE_IF PORTUGUESE
			"  RETIRE PRE-AQ ?  "//  Babelfish: "retire pr�-aquecem?"

			ELSE_IF SWEDISH
			"AR SMALT" PAUSE_one_sec//  All A's and O's should have two dots
			CLR "UTFORT ?" PAUSE_one_and_half_sec

			ELSE_IF RUSSIAN
			"\xCF\xD0\xC5\xD0\xC2\xC0\xD2\xDC" PAUSE_one_sec// RUSSIAN UPDATED: 7/8/2013
			CLR "\xCF\xD0\xCE\xC3\xD0\xC5\xC2?" PAUSE_one_and_half_sec

			ELSE
			"EXIT" PAUSE_one_sec
			CLR "MELT ?" PAUSE_one_and_half_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

// =======================  I D L E   M O D E  ==========================

const char activate_idle_yes_no_msg[] =
		{
		CLR
		IF FRENCH
		"REPOS?"              //  Jean Paul Zajda  2009.03.13

			ELSE_IF SPANISH
			"DESCANSO"//  JP Perdomo  2009.03.05

			ELSE_IF RUSSIAN// RUSSIAN ADDED: 7/11/2013	RED
			"\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6"

			/*      GREEK & POLISH NOT IMPLEMENTED IN LOV   1/17/2013 JLD
			 ELSE_IF GREEK
			 ALPHA NU ALPHA MU OMICRON NU ETA " ?"

			 ELSE_IF POLISH      // JLD
			 "IDLE ?"
			 */
			ELSE
			"IDLE ?"
			END_IF

			PAUSE_one_sec

			JUMP_TO_YES_NO

			END_MSG
		};

const char idle_mode_msg[] =
		{
		CLR
		IF FRENCH
		" REPOS.."          //  Jean Paul Zajda  2009.03.13

			ELSE_IF SPANISH
			"DESCANSO"//  JP Perdomo  2009.03.05

			ELSE_IF RUSSIAN// RUSSIAN ADDED: 7/11/2013
			"\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6"

			/*      GREEK & POLISH NOT IMPLEMENTED IN LOV   1/17/2013 JLD
			 ELSE_IF GREEK
			 ALPHA NU ALPHA MU OMICRON NU ETA

			 ELSE_IF POLISH      // JLD
			 " IDLE..."
			 */
			ELSE
			" IDLE..."

			END_IF

			PAUSE_two_sec

			END_MSG
		};

//  ====================  Y E S   O R   N O   P R O M P T  ====================

//  S t a n d a r d   M e s s a g e   f o r   " Y E S   N O " .
//  This message displays "YES NO", then briefly blanks the display and repeats.
//  It could be used on its own, but in general it is the common jump point for
//  the "JUMP_TO_YES_NO" command.  Other messages can include the JUMP_TO_YES_NO
//  command at the end of their message, and the message handler will set the
//  working pointer to this message.  Once we hit the REPEAT_MSG at the end of
//  this message, the msg handler will reset to the beginning of the original msg.
const char yes_no_then_blanks_and_repeat_msg[] =
		{
		/*  Self-timed msg for " /=YES  X=NO "  prompt.  */

		/*  common */
		CLR

		/*  language dependent  */
		IF FRENCH
		" OUI NON"
		ELSE_IF GERMAN
		" JA NEIN"
		ELSE_IF SPANISH
		" SI  NO"
		ELSE_IF PORTUGUESE
		" SIM NO"
		ELSE_IF SWEDISH
		" JA NEJ"
		ELSE_IF RUSSIAN
		" \xC4\xC0 \xCD\xC5\xD2"          //  DA (da)   HET (nyet)
			ELSE
			" YES NO"
			END_IF

			PAUSE_one_and_half_sec

			CLR PAUSE_qtr_sec

			REPEAT_MSG     //  If we got to this msg from a JUMP_TO_YES_NO token in
		//  another msg, then this repeat returns us to the start
		//  of the original message.
		};

//  This message displays a static YES NO.  No repeat, no blanking, etc.
//  This message is used by the "DEEP CLN?  YES NO"  display
const char static_yes_no_msg[] =
		{
		//  common
			CLR

		//  language dependent
			IF FRENCH
			" OUI NON"
			ELSE_IF GERMAN
			" JA NEIN"
			ELSE_IF SPANISH
			" SI  NO"
			ELSE_IF PORTUGUESE
			" SIM NO"
			ELSE_IF SWEDISH
			" JA NEJ"
			ELSE_IF RUSSIAN
			" \xC4\xC0 \xCD\xC5\xD2"//  DA (da)   HET (nyet)
			ELSE
			" YES NO"
			END_IF

			END_MSG
		};

//  After the drain is closed, the user is prompted to indicate whether or not the pot is filled.
//  If the user responds YES, we resume heating.  If the user responds NO, we lock out until power down.

const char is_pot_filled_yes_no_with_beeps_msg[] =
		{
		CLR

		DO_QUERY_BEEPS

		IF FRENCH
		" CUVE" PAUSE_3qtr_sec
		CLR "REMPLIE?"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_3qtr_sec
		CLR "GEFULLT?"

		ELSE_IF SPANISH
		"TINA" PAUSE_3qtr_sec
		CLR "LLENA ?"

		ELSE_IF PORTUGUESE
		"ENCHIDO?"

		ELSE_IF SWEDISH
		"OLJEBAD" PAUSE_3qtr_sec
		CLR "FULLT ?"

		ELSE_IF RUSSIAN
		"\xC2\xC0\xCD\xCD\xC0" PAUSE_3qtr_sec
		CLR "\xCF\xCE\xCB\xCD\xC0\xDF?"

		ELSE
		"IS POT" PAUSE_3qtr_sec
		CLR "FILLED?"
		END_IF
		PAUSE_one_sec
		JUMP_TO_YES_NO
		END_MSG
		};

const char is_pot_filled_yes_no_without_beeps_msg[] =
		{
		CLR

		IF FRENCH
		" CUVE" PAUSE_3qtr_sec
		CLR "REMPLIE?"

		ELSE_IF GERMAN                // Babelfish: The "U" should have two dots above it
			"BECKEN" PAUSE_3qtr_sec
			CLR "GEFULLT?"

			ELSE_IF SPANISH
			"TINA" PAUSE_3qtr_sec
			CLR "LLENA ?"

			ELSE_IF PORTUGUESE
			"ENCHIDO?"

			ELSE_IF SWEDISH
			"OLJEBAD" PAUSE_3qtr_sec
			CLR "FULLT ?"

			ELSE_IF RUSSIAN
			"\xC2\xC0\xCD\xCD\xC0" PAUSE_3qtr_sec
			CLR "\xCF\xCE\xCB\xCD\xC0\xDF?"

			ELSE
			"IS POT" PAUSE_3qtr_sec
			CLR "FILLED?"
			END_IF
			PAUSE_one_sec
			JUMP_TO_YES_NO
			END_MSG
		};

const char keep_off_until_filled_msg[] =
		{
		CLR

		IF FRENCH
		"GARDER" PAUSE_one_sec
		CLR "ETEINT" PAUSE_one_sec
		CLR "JUSQUE" PAUSE_one_sec
		CLR "FIN DE" PAUSE_one_sec
		CLR "POMPAGE"

		ELSE_IF GERMAN
		"'AUS'" PAUSE_one_sec
		CLR " BIS" PAUSE_one_sec
		CLR "GEFULLT"

		ELSE_IF SPANISH
		"APAGA" PAUSE_one_sec
		CLR "HASTA" PAUSE_one_sec
		CLR "LLENAR"

		ELSE_IF PORTUGUESE
		"'OFF'" PAUSE_one_sec
		CLR " ATE" PAUSE_one_sec
		CLR "ENCHIDO"

		ELSE_IF SWEDISH
		"HALLS" PAUSE_one_sec
		CLR "AVSTANGD" PAUSE_one_sec
		CLR "TILLS" PAUSE_one_sec
		CLR "OLJEBAD" PAUSE_one_sec
		CLR "AR" PAUSE_3qtr_sec
		CLR "PAFYLLT"

		ELSE_IF RUSSIAN																	// RUSSIAN UPDATED: 7/8/2013	RED
			"\xC2\xDB\xCA\xCB\xD7\xC8\xD2\xDC" PAUSE_one_sec
			CLR "\xC4\xCE " PAUSE_one_sec
			CLR "\xC7\xC0\xCF\xCE\xCB\xCD-\xDF"

			ELSE
			"KEEP OFF" PAUSE_one_sec
			CLR " UNTIL" PAUSE_one_sec
			CLR " FILLED"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char prod_select_start_now_msg[] =
		{
		CLR SET_SIGNAL s1

		//  First Half...
			IF FRENCH
			"VALIDER"
			ELSE_IF GERMAN
			" JETZT"
			ELSE_IF SPANISH
			" INICIE"
			ELSE_IF SWEDISH
			" STARTA"
			ELSE_IF RUSSIAN
			" \xCD\xC0\xD7\xC0\xD2\xDC"
			ELSE
			" START"
			END_IF

			PAUSE_one_sec

			CLR SET_SIGNAL s1

		//  Second Half...
			IF FRENCH
			" DEBUT"
			ELSE_IF GERMAN
			"STARTEN"
			ELSE_IF SPANISH
			" AHORA"
			ELSE_IF SWEDISH
			"  NU"
			ELSE_IF RUSSIAN
			" \xD1\xC5\xC9\xD7\xC0\xD1"
			ELSE
			"  NOW"
			END_IF

			PAUSE_3qtr_sec

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

// -----------------------------  P R O G   M E N U S  ---------------------------------

const char level_x_pending_msg[] =
		{
		//  CLR "LEVEL 1 PROG"
		//  -- caller must supply number in msg_sub_digit[0]
			CLR PAUSE_eighth_sec

			IF FRENCH
			"NIVEAU " SUB_0 "NIVEAU "

			ELSE_IF SPANISH
			"NIVEL " SUB_0 " NIVEL "

			ELSE_IF SWEDISH
			"NIVA " SUB_0 "  NIVA "

			ELSE_IF RUSSIAN// ("YPOBEHb1" = Level1)
			"\xD3\xD0\xCE\xC2\xC5\xCD\xDC" SUB_0 "\xD3\xD0\xCE\xC2\xC5\xCD\xDC"

			ELSE//  German uses "level" also
			"LEVEL " SUB_0 " LEVEL "
			END_IF

			SUB_0// Level value common to all messages.

			END_MSG
		};

const char level_x_pwd_msg[] =
		{
		//  Note: the "ENTER CODE" part of the prompt is supplied
		//  separately by the "enter_code_msg".
		//  -- caller must supply number in msg_sub_digit[0]
			CLR

			IF FRENCH
			"NIVEAU "

			ELSE_IF SPANISH
			"NIVEL "

			ELSE_IF SWEDISH
			"NIVA "

			ELSE_IF RUSSIAN// ("YPOBEHb1" = Level1)
			"\xD3\xD0\xCE\xC2\xC5\xCD\xDC"

			ELSE//  German uses "level" also
			"LEVEL "
			END_IF

			//  Level number is in msg_sub_digit[0]
			SUB_0 PAUSE_two_sec

			END_MSG
		};

const char level_x_prog_intro_msg[] =
		{
		//  CLR "LEVEL 1 PROG"
		//  -- caller must supply number in msg_sub_digit[0]
			CLR PAUSE_eighth_sec

			IF FRENCH
			"*NIVEAU" SUB_0 " *PROG*"

			ELSE_IF SPANISH
			"*NIVEL" SUB_0 "* *PROG*"

			ELSE_IF SWEDISH
			"*NIVA " SUB_0 "* *PROG*"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xD3\xD0\xCE\xC2\xC5\xCD\xDC" SUB_0 "*\xCF\xD0\xCE\xC3\xD0* "

			ELSE//  German uses "level" also
			"*LEVEL" SUB_0 "* *PROG*"
			END_IF

			END_MSG
		};

/*  The "ENTER CODE" message is generally alternated with a mode-specific    */
/*  ID message (ie "PROG", "SP PROG", etc.).  To provide separation between  */
/*  the two, this enter_code_msg includes brief blanking periods before and  */
/*  after the actual "ENTER CODE" display.                                   */
const char pw_enter_code_msg[] =
		{
		SET_SCROLL QTR_SEC

		//  1st blanking period
			CLR PAUSE_qtr_sec

		//  "ENTER CODE" prompt...
			"   "//  common leader...

			IF FRENCH
			"ENTREZ LE CODE"

			ELSE_IF GERMAN
			"CODE EINGEBEN"

			ELSE_IF SPANISH
			"ENTRE CODIGO"

			ELSE_IF PORTUGUESE
			"ENTRAR COM O CODIGO"

			ELSE_IF SWEDISH
			"MATA IN KOD"

			ELSE_IF RUSSIAN
			"\xC2\xC2\xC5\xC4\xC8\xD2\xC5 \xCF\xC0\xD0\xCE\xCB\xDC"

			ELSE
			"ENTER CODE"
			END_IF

			"   "//  common trailer...

			//  2nd blanking period
			CLR PAUSE_qtr_sec

			END_MSG
		};

const char pw_invalid_pwd_16_msg[] =
		{
		/*  Signal = 1 ==> Turn the speaker on!  */
		SET_SCROLL QTR_SEC
		SET_SIGNAL s1

		CLR
		IF FRENCH
		//  ........,,,,,,,,
			"  CODE  INVALIDE"

			ELSE_IF GERMAN
			"FALSCHER CODE"

			ELSE_IF SPANISH
			" CODIGO INVALIDO"// Claudio

			ELSE_IF PORTUGUESE
			" CODIGO INVALIDO"

			ELSE_IF SWEDISH
			"FELAKTIG KOD"

			ELSE_IF RUSSIAN
			" \xCF\xC0\xD0\xCE\xCB\xDC \xCD\xC5\xC2\xC5\xD0\xC5\xCD "// RUSSIAN UPDATED: 7/8/2013	RED

			/* McD does not support Greek right now.
			 ELSE_IF GREEK
			 "-" LAMBDA ALPHA THETA OMICRON SIGMA "  " KAPPA OMEGA DELTA IOTA KAPPA OMICRON SIGMA "-"
			 */

			ELSE
			"-INVALID CODE-"
			END_IF

			PAUSE_two_sec

			CLR PAUSE_qtr_sec

			SET_SIGNAL s0
			END_MSG
		};

const char pw_invalid_pwd_8_msg[] =
		{
		//  Signal = 1 ==> Turn the speaker on!
			SET_SCROLL QTR_SEC
			SET_SIGNAL s1

			CLR
			IF FRENCH
		//  ........,,,,,,,,
			"  CODE " PAUSE_one_sec
			CLR "INVALIDE"

			ELSE_IF GERMAN
			"FALSCHER" PAUSE_one_sec
			CLR " CODE"

			ELSE_IF SPANISH
			" CODIGO " PAUSE_one_sec
			CLR "INVALIDO"

			ELSE_IF PORTUGUESE
			" CODIGO " PAUSE_one_sec
			CLR "INVALIDO"

			ELSE_IF SWEDISH
			"FELAKTIG" PAUSE_one_sec
			CLR "  KOD"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 2/12/2014	CJV
			"\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec
			CLR "\xCD\xC5\xC2\xC5\xD0\xC5\xCD"

			/* McD does not support Greek right now.
			 ELSE_IF GREEK
			 " " LAMBDA ALPHA THETA OMICRON SIGMA        PAUSE_one_sec
			 CLR  KAPPA OMEGA DELTA IOTA KAPPA OMICRON SIGMA
			 */

			ELSE
			"INVALID" PAUSE_one_sec
			CLR " CODE"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec

			SET_SIGNAL s0
			END_MSG
		};

/* Not used. cjv.
const char xxxxxxxx_pwd_msg[] =
		{
		//  Note: the "ENTER CODE" part of the prompt is supplied
		//  separately by the "enter_code_msg" defined above.

		//  We use this for the "Dispose" function: substitute the language-coded "Dispose" text
			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7

			END_MSG
		};
*/

//  ----------  L E V E L   1   P R O G R A M M I N G   M E N U  ----------

const char level1_menu_prod_prog_msg[] =
		{
		CLR
		IF FRENCH
		"PROGRAM PRODUITS"

		ELSE_IF GERMAN
		"PRODUKTEAENDERN"        //  Produkte Aendern

			ELSE_IF SPANISH
			"PROGRAM PRODUCTO"

			ELSE_IF SWEDISH
			"PRODUKT PROGRAM"

			ELSE_IF RUSSIAN
			"\xC2\xDB\xC1\xCE\xD0   \xCF\xD0\xCE\xC4\xD3\xCA\xD2\xC0"

			ELSE
			"PRODUCT SELECTN"
			END_IF

			END_MSG
		};

const char level1_menu_aif_clock_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"HORLOGE FILTRAGE"

			ELSE_IF GERMAN
			"AUTOFLTRZEIT"

			ELSE_IF SPANISH
			"RELOJ   AIF"

			ELSE_IF SWEDISH
			"AIF     KLOCKA"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"  \xC2\xD0\xC5\xCC\xDF \xC1\xC5\xC7 AIF "

			ELSE
			"AIF     CLOCK"
			END_IF

			END_MSG
		};

const char level1_menu_deep_clean_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"NETTOYERA FOND"

			ELSE_IF GERMAN
			"AUS-    KOCHEN"

			ELSE_IF SPANISH
			"LIMPIEZAA FONDO"

			ELSE_IF SWEDISH
			"KOKA UR"

			ELSE_IF RUSSIAN
			"\xC1\xCE\xCB\xDC\xD8\xC0\xDF \xD7\xC8\xD1\xD2\xCA\xC0"

			ELSE
			"DEEP    CLEAN"
			END_IF

			END_MSG
		};

const char level1_menu_fryer_setup_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"PROGRAM FRITEUSE"

			ELSE_IF GERMAN
		//  "FRIT    EINSTALL"
			"EINSTEL-LUNGEN"

			ELSE_IF SPANISH
			"CONFIG  FREIDORA"

			ELSE_IF SWEDISH
			"FRITOS  SETUP"

			ELSE_IF RUSSIAN
			"\xCE\xD1\xCD\xCE\xC2\xCD\xDB\xC5  \xC4\xC0\xCD\xCD\xDB\xC5"

			ELSE
			"FRYER   SETUP"
			END_IF

			END_MSG
		};

//  ----------  L E V E L   2   P R O G R A M M I N G   M E N U  ----------

const char level2_menu_prod_comp_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"PROGRAM AVANCE"

			ELSE_IF GERMAN
			"PROD REIHENFOLGE"

			ELSE_IF SPANISH
			"COMP    PRODUCTO"

			ELSE_IF SWEDISH
			"PRODUKT KOMPENSA"

			ELSE_IF RUSSIAN
			" \xC4\xCE\xCF\xCE\xCB\xCD. \xC4\xC0\xCD\xCD\xDB\xC5 "

			ELSE
			"PROD    COMP"
			END_IF

			END_MSG
		};

const char level2_menu_e_log_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"JOURNAL ERREURS"

			ELSE_IF GERMAN
			"FEHLER  MELDUNG"

			ELSE_IF SPANISH
			"REPORTE ERRORES"

			ELSE_IF SWEDISH
			"FEL LOGG"

			ELSE_IF RUSSIAN
			"\xCF\xCE\xD1\xCB\xC5\xC4\xCD.10 \xD1\xC1\xCE\xC5\xC2"

			ELSE
			"E-LOG"
			END_IF

			END_MSG
		};

const char level2_menu_passwords_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"MODIFIERCODES"

			ELSE_IF GERMAN
			"PASSWORT" "AENDERN"// passwort aerndern = password change

			ELSE_IF SPANISH
			"CODIGOS"

			ELSE_IF SWEDISH
			"LOSENORDPROGRAM"

			ELSE_IF RUSSIAN
			"\xD3\xD1\xD2-\xCA\xC0  " "\xCF\xC0\xD0\xCE\xCB\xC5\xC9"

			ELSE
			"PASSWORD"
			END_IF

			END_MSG
		};

const char level2_menu_alert_tone_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"MODIFIERSONNERIE"

			ELSE_IF GERMAN
			"ALARMTON"

			ELSE_IF SPANISH
			"TONO    ALERTA"

			ELSE_IF SWEDISH
			"HOGTALARLJUD"

			ELSE_IF RUSSIAN
			"\xD3\xD1\xD2-\xCA\xC0  \xD1\xC8\xC3\xCD\xC0\xCB\xCE\xC2"

			ELSE
			"ALERT   TONE"
			END_IF

			END_MSG
		};

const char level2_menu_filter_after_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"CYCLFLTR"

			ELSE_IF GERMAN
			"FLTRNACH"

			ELSE_IF SPANISH
			"FILTRE" PAUSE_3qtr_sec
			CLR "DESPUES" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SWEDISH
			"FLTREFTE"

			ELSE_IF RUSSIAN// RUSIAN UPDATED: 7/8/2013	RED
			"\xD7\xC0\xD1\xD2\xD4\xCB\xD2\xD0"

			ELSE
			"FLTRAFTR"
			END_IF

			END_MSG
		};

const char level2_menu_filter_time_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"TEMPSFTR"

			ELSE_IF GERMAN
			"FLTRZEIT"

			ELSE_IF SPANISH
			"FILTRAR" PAUSE_3qtr_sec
			CLR "TIME" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SWEDISH
			"FLTR TID"

			ELSE_IF RUSSIAN// RUSIAN UPDATED: 7/8/2013	RED
			"\xC2\xD0\xC5\xCC\xD4\xCB\xD2\xD0"

			ELSE
			"FLTRTIME"
			END_IF

			END_MSG
		};

/* -------------------  P R O D U C T   P R O G R A M M I N G  ---------------------- */

const char prod_prog_intro_msg[] =
		{
		//  McDonald's spec actually calls for 3 seconds here (too long)
			CLR
		//    ........,,,,,,,,
			IF FRENCH
			"*PROGRAMPRODUIT*"

			ELSE_IF GERMAN
			" *PROD* *AENDRN*"//  Produkte Aendern

			ELSE_IF SPANISH
			"*PROGRAMPRODUCTO"

			ELSE_IF SWEDISH
			"*PRODUKTPROGRAM*"

			ELSE_IF RUSSIAN//  *nPOD*  *nPO7*  (n=pi, 7=gamma)  <<< UNOFFICIAL (my creation)
			"\xD0\xC5\xC6\xC8\xCC   \xC3\xCE\xD2\xCE\xC2\xCA\xC8"

			ELSE
			"*PRODUCTSELECTN*"
			END_IF

			PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec

			END_MSG
		};

const char select_prog_prod_msg[] =
		{
			"  "
			//  Scrolling "SELECT PRODUCT...
			IF FRENCH
			"CHOIX PRODUIT"

			ELSE_IF GERMAN
			"PRODUKT WAHLEN"

			ELSE_IF SPANISH
			"ELEGIR PRODUCTO"

			ELSE_IF PORTUGUESE
			"ESCOLHA O PRODUTO"

			ELSE_IF SWEDISH
			"VALJ PRODUKT"

			ELSE_IF RUSSIAN//  RUSSIAN UPDATED: 7/8/2013	RED
			"\xC2\xDB\xC1\xCE\xD0 \xCF\xD0\xCE\xC4\xD3\xCA\xD2\xC0"

			ELSE
			"SELECT PRODUCT"
			END_IF

			//  Common trailer
			"...  "

			REPEAT_MSG
		};

const char prog_modify_yes_no_msg[] =
		{
		CLR
		//        ........
			IF FRENCH
			"MODIFIER"

			ELSE_IF GERMAN
			"AENDERN?"

			ELSE_IF SPANISH
			"CAMBIAR?"

			ELSE_IF SWEDISH
			"VALJ ?"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xCC\xC5\xCD\xDF\xC5\xCC?"
			ELSE
			"MODIFY ?"
			END_IF

			PAUSE_one_and_half_sec

			JUMP_TO_YES_NO

			END_MSG
		};

const char prog_name_msg[] =
		{
		//   8 characters available for legend
			CLR

		//   "xxxxxxxx"
			IF FRENCH
			"NOM"

			ELSE_IF GERMAN
			"NAME"// Same word in German...

			ELSE_IF SPANISH
			"NOMBRE"

			ELSE_IF PORTUGUESE
			"NOME"

			ELSE_IF SWEDISH
			"NAMN"

			ELSE_IF RUSSIAN
			"\xC8\xCC\xDF"//  Michael Philippov
			ELSE
			"NAME"
			END_IF

			END_MSG
		};

#ifdef COOK_INTERVALS_SUPPORTED

const char prog_first_intvl_time_msg[] =
{
	/*  Time Setting "XXXX"                 */
	/*    1.b _ _ _ _ _ _ _ _ _ b X X:X X   */
	/*   9 characters available for legend  */

	CLR

	/*   "xxxxxxxxx"   */
	IF FRENCH
	"TEMPS"
	ELSE_IF GERMAN
	"KOCH  ZEIT"
	ELSE_IF SPANISH
	"TIEMPO"
	ELSE_IF PORTUGUESE
	"TEMPO"
	ELSE_IF RUSSIAN
	"\xC2\xD0\xC5\xCC\xC3\xCE\xD2\xC2"
	ELSE
	"COOK  TIME"
	END_IF

	PAUSE_one_sec
	REPEAT_MSG
	END_MSG
};

const char prog_chained_intvl_time_msg[] =
{
	//  Interval number 1..10 in the msg_sub_digit[0] and [1] digits.
	CLR

	/*   "xxxxxxxxx"   */
	IF FRENCH
	"ETAP" SUB_0 SUB_1 " A"
	ELSE_IF GERMAN
	"KOCH" SUB_0 SUB_1 " AT"
	ELSE_IF SPANISH
	"PASO" SUB_0 SUB_1 "  A"
	ELSE_IF PORTUGUESE
	"PASSO" SUB_0 SUB_1 " A"
	ELSE_IF RUSSIAN
	"\xD8\xC0\xC3" SUB_0 SUB_1 " \xCD\xC0"
	ELSE
	"STEP" SUB_0 SUB_1 " AT"
	END_IF

	END_MSG
};

const char prog_intvl_tmp_msg[] =
{
	/*  Temperature Setting "XXX�F"         */
	/*    I.b _ _ _ _ _ _ _ _ b X X X � F   */
	/*  8 characters available for legend   */

	CLR

	/*   "xxxxxxxx"   */
	IF FRENCH
	"TEMPER."      // "la temp�rature" (temperature)
	ELSE_IF GERMAN
	"HEITZEN"
	ELSE_IF SPANISH
	"TEMP"
	ELSE_IF RUSSIAN
	"\xD2\xC5\xCC\xCF-\xD0\xC0"
	ELSE
	"TEMP"
	END_IF

	END_MSG
};

#else // Non interval messages.  i.e. only 1 interval ever.

const char prog_cook_secs_msg[] =
		{
		//  8 characters available for legend
			CLR

		//   "xxxxxxxx"
			IF FRENCH
			"TEMPS"

			ELSE_IF GERMAN
			"KOCHZEIT"

			ELSE_IF SPANISH
			"TIEMPO"

			ELSE_IF PORTUGUESE
			"TEMPO"

			ELSE_IF SWEDISH
			"  TILLAGNINGSTID  " CLR

			ELSE_IF RUSSIAN
			"\xC2\xD0\xC5\xCC\xDF" PAUSE_one_sec//  RUSSIAN UPDATED: 7/8/2013	RED
			CLR "\xC3\xCE\xD2\xCE\xC2\xCA\xC8" PAUSE_one_sec

			ELSE
			"COOKTIME" PAUSE_one_sec
			END_IF

			PAUSE_qtr_sec

			REPEAT_MSG
		};

const char prog_cook_tmp_msg[] =
		{
		//  8 characters available for legend
			CLR

		//   "xxxxxxxx"
			IF FRENCH
			"TEMPERAT"// "temp�rature" (temperature)

			ELSE_IF GERMAN
			"TEMP"

			ELSE_IF SPANISH
			"TEMP"

			ELSE_IF SWEDISH
			"TEMPERAT"//  TEMPERATUR

			ELSE_IF RUSSIAN
			"\xD2\xC5\xCC\xCF-\xD0\xC0"//  Michael Philippov

			ELSE
			"TEMP"
			END_IF

			END_MSG
		};
#endif // END OF COOK_INTERVALS_SUPPORTED.

const char prog_abbrev_msg[] =
		{
		//  8 characters available for legend
			CLR

		//   "xxxxxxxx"
			IF FRENCH
			"NOMCOURT"

			ELSE_IF GERMAN
			"PRODNAME"

			ELSE_IF SPANISH
			"ID PROD"

			ELSE_IF SWEDISH
			"KORT ID"

			ELSE_IF PORTUGUESE
			"COZINHAN"

			ELSE_IF RUSSIAN
			"\xD1\xCE\xCA\xD0.\xC8\xCC\xDF"

			ELSE
			"COOK ID"
			END_IF

			END_MSG
		};

//  (For Alarm Time programming, we actually display the language coded "alarm" text.
//   Same exact text -- DUTY 1, DUTY 2, etc. -- as we display while cooking.)

const char prog_quality_secs_msg[] =
		{
		CLR

		//   "xxxxxxxx"
			IF FRENCH
			"TIMEUR" PAUSE_one_sec
			CLR "QUALITE" PAUSE_one_sec
			CLR// (uses qtr sec delay below)

			ELSE_IF GERMAN
			"HALTE-" PAUSE_3qtr_sec
			CLR " ZEIT QA" PAUSE_one_sec
			CLR// (uses qtr sec delay below)

			ELSE_IF SPANISH
			"CALIDAD"

			ELSE_IF PORTUGUESE
			"Q-TIEMPO"

			ELSE_IF SWEDISH
			"KVALITET" PAUSE_one_sec
			CLR "TID" PAUSE_one_sec
			CLR// (uses qtr sec delay below)

			ELSE_IF RUSSIAN
			"\xD2\xC0\xC9\xCC\xC5\xD0" PAUSE_one_sec//  Michael Philippov
			CLR "\xCA\xC0\xD7\xC5\xD1\xD2\xC2\xC0" PAUSE_one_sec
			CLR

			ELSE
			"QUAL TMR"
			END_IF

			PAUSE_qtr_sec//  Absolutely need some kind of pause with any repeat to avoid infinite loop!

			REPEAT_MSG          //  Need repeat here for msgs which have multiple lines
		};

//  This message is used for filter cycles setting; each product included or not.
const char prog_aif_disable_yes_no_msg[] =
		{
		//          "xxxxxxxx"
			CLR
			IF FRENCH
			"AIF" PAUSE_3qtr_sec
			CLR "DESACTIV"

			ELSE_IF GERMAN
			"AIF" PAUSE_3qtr_sec
			CLR "SPERREN"

			ELSE_IF SPANISH
			"AIF" PAUSE_3qtr_sec
			CLR "INACTIVO"

			ELSE_IF SWEDISH
			"AIF" PAUSE_3qtr_sec
			CLR "AVSTANGD"

			ELSE_IF RUSSIAN
			"\xCD\xC5\xD4\xC8\xCB\xDC\xD2\xD0"

			ELSE
			"AIF" PAUSE_3qtr_sec
			CLR "DISABLE"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

const char tech_movcom_info_msg[] =
                         {
                         CLR
                         "MOV COM"  PAUSE_one_and_half_sec
                         CLR
                         END_MSG };

const char prog_assign_btn_msg[] =
		{
		//        "xxxxxxxx"
			CLR
			IF FRENCH
			"ASSIGNER" PAUSE_3qtr_sec
			CLR " TOUCHE" PAUSE_3qtr_sec

			ELSE_IF GERMAN
			"PROD" PAUSE_3qtr_sec
			CLR "ZUORDNEN" PAUSE_3qtr_sec

			ELSE_IF SPANISH
			"ASIGNAR" PAUSE_3qtr_sec
			CLR " BOTON" PAUSE_3qtr_sec

			ELSE_IF SWEDISH
			"FAST" PAUSE_3qtr_sec
			CLR "LAGE" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 6/7/2016	CJV Bug - was load comp message.
					  "\xCD\xC0\xC7\xCD\xC0\xD7\xDC"	PAUSE_one_sec
				CLR  "\xCA\xCD\xCE\xCF\xCA\xD3"  	PAUSE_one_sec

			ELSE
			"ASSIGN" PAUSE_3qtr_sec
			CLR " BTN" PAUSE_3qtr_sec
			END_IF

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

const char prog_load_comp_msg[] =
		{
		CLR

		//  "xxxxxxxx"
			IF FRENCH
			"COMPENSE" PAUSE_two_sec

			ELSE_IF GERMAN
			"ZEIT-" PAUSE_one_sec
			CLR " ZUGABE" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SPANISH
			"COMP" PAUSE_one_sec
			CLR "PRODUCTO" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SWEDISH
			"TID KOMP" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN
		//	  "\xCA\xCE\xCC.\xC7\xC0\xC3\xD0"  PAUSE_two_sec  //  Michael Philippov
				  "\xCA\xCE\xCC\xCF\xC5\xCD-\xDF"     PAUSE_one_sec
			CLR  "\xC7\xC0\xC3\xD0\xD3\xC7\xCA\xC8"  PAUSE_one_sec
			CLR             								  PAUSE_qtr_sec

			ELSE
			"LD COMP" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char prog_load_comp_ref_msg[] =
		{
		CLR

		//  "xxxxxxxx"
			IF FRENCH
			"COMP REF" PAUSE_two_sec

			ELSE_IF GERMAN
			"TEMP-" PAUSE_3qtr_sec
			CLR " ZUGABE" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SPANISH
			"COMP REF" PAUSE_two_sec

			ELSE_IF SWEDISH
			"KOMPTEMP" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xD2\xC5\xCC\xCF\xD0-\xD0\xC0" PAUSE_one_sec//  Michael Philippov
			CLR "\xCA\xCE\xCC\xCF\xC5\xCD\xD1" PAUSE_one_sec

			ELSE
			"LCMP REF" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char prog_load_anticip_secs_msg[] =         //  "Full Ht" setting
		{
		CLR

		//  "xxxxxxxx"
			IF FRENCH
			"PLEINE" PAUSE_one_sec
			CLR "CHAUFFE" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF GERMAN
			"HEIZ MAX" PAUSE_one_sec

			ELSE_IF SPANISH
			"FULL" PAUSE_one_sec
			CLR "CALOR" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SWEDISH
			"FULLVARM" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN
			"\xCF\xCE\xCB\xCD\xCD\xC0\xC3\xD0" PAUSE_one_sec

			ELSE
			"FULL HT" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char prog_cooking_pc_factor_msg[] =
		{
		CLR

		//  "xxxxxxxx"
			IF FRENCH
			"PULS CON" PAUSE_two_sec

			ELSE_IF GERMAN
			"PULS" PAUSE_3qtr_sec
			CLR "AUFHEIZ" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SPANISH
			"FACTR PC" PAUSE_two_sec

			ELSE_IF SWEDISH
			"PULS" PAUSE_3qtr_sec
			CLR "FAKTOR" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF RUSSIAN
			"\xCF\xD3\xCB\xD1\xCD\xC0\xC3\xD0" PAUSE_two_sec//  Michael Philippov

			ELSE
			"PC FACTR" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};


#if COOK_QUANTITY_ENABLED
const char prog_quantity_input_required_msg[] =
{
      CLR
         "QUANTITY" PAUSE_one_sec
      CLR "INPUT" PAUSE_one_sec
      CLR "REQ'D?" PAUSE_two_sec

      CLR PAUSE_half_sec
      REPEAT_MSG
      END_MSG
};


const char enter_quantity_msg[]=
{
      CLR
          "ENTER" PAUSE_one_sec
      CLR "COOK" PAUSE_one_sec
      CLR " QTY" PAUSE_one_sec
      CLR  PAUSE_qtr_sec

   REPEAT_MSG
   END_MSG
};

#endif


// -----------------------------  S E T - U P   M O D E  --------------------------------

const char setup_pwd_msg[] =
		{
		/*  Note: the "ENTER CODE" part of the prompt is supplied  */
		/*  separately by the "enter_code_msg" defined above.      */
		CLR
		//    ........
			IF FRENCH
			"FRITEUSE"

			ELSE_IF GERMAN
			"EINSTELL"

			ELSE_IF SPANISH
			"CONFIG"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"    \xD3\xD1\xD2\xC0\xCD\xCE\xC2\xCA\xC0"// Scrolling

			ELSE//  Swedish also uses "SETUP"
			"SETUP"
			END_IF

			PAUSE_two_sec

			END_MSG
		};

const char setup_mode_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"  MODE  FRITEUSE"

			ELSE_IF GERMAN
			"*EINSTELLUNGEN*"

			ELSE_IF SPANISH
			" *MODO* *CONFIG*"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCE\xD1\xCD\xCE\xC2\xCD\xDB\xC5\xC4\xC0\xCD\xCD\xDB\xC5"

			ELSE
			" *SETUP* *MODE*"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec

			END_MSG
		};

//  N O T E :  "Msg Repeat" provided by the CALLER!  No MSG_REPEAT's here!

const char setup_language_msg[] =
		{
		CLR
		IF FRENCH
		"LANGUAGE"

		ELSE_IF GERMAN
		"SPRACHE"

		ELSE_IF SPANISH
		"IDIOMA"

		ELSE_IF SWEDISH
		"SPRAK"

		ELSE_IF RUSSIAN
		"\xDF\xC7\xDB\xCA"

		ELSE
		"LANGUAGE"
		END_IF

		END_MSG
		};

const char setup_deg_f_c_msg[] =
		{
		CLR
		IF FRENCH
		"FORMAT" PAUSE_one_sec
		CLR "TEMP"

		ELSE_IF SPANISH
		"FORMATO" PAUSE_one_sec
		CLR "TEMP"

		ELSE_IF SWEDISH
		"TEMP F/C" PAUSE_one_sec // PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xC5\xC4\xC8\xCD\xC8\xD6\xC0" PAUSE_one_sec
			CLR "\xD2\xC5\xCC\xCF-\xD0\xDB"

			ELSE//  "temp format" for German also
			"TEMP" PAUSE_one_sec
			CLR "FORMAT"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char setup_misc_24hr_clock_msg[] =
		{
		CLR
		IF FRENCH
		"FORMAT" PAUSE_one_sec
		CLR "HEURE"

		ELSE_IF GERMAN
		"ZEIT" PAUSE_one_sec
		CLR "FORMAT"

		ELSE_IF SPANISH
		"FORMATO" PAUSE_one_sec
		CLR "TIEMPO"

		ELSE_IF SWEDISH
		"TIDS" PAUSE_one_sec
		CLR "FORMAT"

		ELSE_IF RUSSIAN
		"\xD4\xCE\xD0\xCC\xC0\xD2" PAUSE_one_sec
		CLR "\xC2\xD0\xC5\xCC\xC5\xCD\xC8"

		ELSE
		"TIME" PAUSE_one_sec
		CLR "FORMAT"
		END_IF
		PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char tk_set_time_msg[] =
		{
		CLR
		IF FRENCH
		"ENTRER" PAUSE_one_sec
		CLR "HEURE"

		ELSE_IF GERMAN
		"ZEIT-" PAUSE_one_sec
		CLR " EINST"

		ELSE_IF SPANISH
		"ENTRE" PAUSE_one_sec
		CLR "TIEMPO"

		ELSE_IF SWEDISH
		"STALL" PAUSE_one_sec
		CLR "TID"

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/8/2013	RED
			"\xD2\xC5\xCA\xD3\xD9\xC5\xC5" PAUSE_one_sec
			CLR "\xC2\xD0\xC5\xCC\xDF"

			ELSE
			"ENTER" PAUSE_one_sec
			CLR "TIME"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char setup_misc_ddmmyy_date_msg[] =
		{
		CLR
		IF FRENCH
		"FORMAT" PAUSE_one_sec
		CLR "DATE"

		ELSE_IF GERMAN
		"DATUM" PAUSE_one_sec
		CLR "FORMAT"

		ELSE_IF SPANISH
		"FORMATO" PAUSE_one_sec
		CLR "FECHA"

		ELSE_IF SWEDISH
		"DATUM" PAUSE_one_sec
		CLR "FORM"

		ELSE_IF RUSSIAN
		"\xD4\xCE\xD0\xCC\xC0\xD2" PAUSE_one_sec
		CLR "\xC4\xC0\xD2\xDB"

		ELSE
		"DATE" PAUSE_one_sec
		CLR "FORMAT"
		END_IF
		PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char tk_set_date_xx_xx_xx_msg[] =
		{
		//  Msg Substitution digits should hold "MM-DD-YY" or "DD-MM-YY"
			CLR
			IF FRENCH
			"ENTRER" PAUSE_one_sec
			CLR "DATE"

			ELSE_IF GERMAN
			"DATUM" PAUSE_one_sec
			CLR "EINGEBEN"

			ELSE_IF SPANISH
			"ENTRE" PAUSE_one_sec
			CLR "FECHA"

			ELSE_IF SWEDISH
			"STALL" PAUSE_one_sec
			CLR "DATUM"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013
			"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
			CLR "\xC4\xC0\xD2\xD3"

			ELSE
			"ENTER" PAUSE_one_sec
			CLR "DATE"
			END_IF

			PAUSE_one_sec

			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7
			PAUSE_two_sec
			END_MSG
		};

const char setup_fryer_gas_elec_msg[] =
		{
		CLR
		IF FRENCH
		"TYPE" PAUSE_one_sec
		CLR "FRITEUSE"

		ELSE_IF GERMAN
		"GERATE-" PAUSE_one_sec
		CLR " TYP"

		ELSE_IF SPANISH
		"TIPO" PAUSE_one_sec
		CLR "FREIDORA"

		ELSE_IF SWEDISH
		"FRITOS" PAUSE_one_sec       //  fritostyp
			CLR "TYP"

			ELSE_IF RUSSIAN
			"\xD2\xC8\xCF" PAUSE_3qtr_sec
			CLR "\xD4\xD0\xC8\xD2\xDE\xD0\xCD\xD6"

			ELSE
			"FRYER" PAUSE_one_sec
			CLR "TYPE"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char setup_fryer_split_full_msg[] =
		{
		CLR
		IF FRENCH
		"TYPE" PAUSE_one_sec
		CLR "CUVE"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_one_sec
		CLR " TYP"

		ELSE_IF SPANISH
		"TIPO" PAUSE_one_sec
		CLR "TINA"

		ELSE_IF SWEDISH
		"BAD TYP" PAUSE_one_sec // PAUSE_two_sec

			ELSE_IF RUSSIAN
			"\xD2\xC8\xCF" PAUSE_3qtr_sec
			CLR "\xC2\xC0\xCD\xCD\xDB"

			ELSE
			"VAT" PAUSE_one_sec
			CLR "TYPE"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

//   >>> Messages for when we have separate Bulk Supply and Bulk Dispose settings

//  --  NOTE  --  NOTE  --  NOTE  --  NOTE  --
//  We want the messages to say "BULK OIL" "DISPOSE" and "BULK OIL" "SUPPLY".
//  However, when stepping through these settings, we see "BULK OIL" (from the dispose
//  setting) and step ahead and see "BULK OIL" again (from the supply setting) and
//  it looks like we're still on the same setting.  To make it clear that there
//  are two separate settings here, the messages are designed to start on the 
//  "DISPOSE" or "SUPPLY" setting, but the blank gap is situated so that as they repeat 
//  they are readable as "BULK OIL" "DISPOSE", and "BULK OIL" "SUPPLY".
//
//  They may look strange here, but this works much better for the user.

/* Not used.  cjv.
const char setup_fryer_bulk_dispose_msg[] =
		{
		IF FRENCH
		CLR "DECHARGE" PAUSE_one_sec       // JPZajda 2010.09.20
			CLR PAUSE_qtr_sec
			CLR "VRAC" PAUSE_3qtr_sec
			CLR "HUILE" PAUSE_3qtr_sec

			ELSE_IF GERMAN
			//  Looks like "ENTSORGN" ... "BULK OEL" "ENTSORGN" ... "BULK OEL" "ENTSORGN"
			CLR "ENTSORGN" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "BULK OEL" PAUSE_one_sec

			ELSE_IF SPANISH
			CLR "DESCARTE" PAUSE_3qtr_sec
			CLR "ACEITE" PAUSE_3qtr_sec
			CLR "HACIA EL" PAUSE_3qtr_sec
			CLR "TANQUE" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			// *************************************************
			// ELSE_IF SWEDISH
			// "OLJE"     PAUSE_one_sec
			// CLR "SYSTEM"   PAUSE_one_sec
			// *************************************************

			ELSE_IF RUSSIAN
			CLR "\xD6\xC5\xCD\xD2\xD0-\xDB\xC9" PAUSE_one_sec
			CLR "\xD1\xC1\xD0\xCE\xD1" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "\xCC\xC0\xD1\xCB\xC0" PAUSE_one_sec

			ELSE
			//  Looks like "DISPOSE" ... "BULK OIL" "DISPOSE" ... "BULK OIL" "DISPOSE"
			CLR "DISPOSE" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "BULK OIL" PAUSE_one_sec
			END_IF

			END_MSG
		};

// Not used.  cjv.
const char setup_fryer_bulk_supply_msg[] =
		{
		IF FRENCH
		CLR "ARRIVEE" PAUSE_one_sec       // JPZajda 2010.09.20
			CLR PAUSE_qtr_sec
			CLR "VRAC" PAUSE_3qtr_sec
			CLR "HUILE" PAUSE_3qtr_sec

			ELSE_IF GERMAN
			//  Looks like "VERSORGN" ... "BULK OEL" "VERSORGN" ... "BULK OEL" "VERSORGN"
			CLR "VERSORGN" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "BULK OEL" PAUSE_one_sec

			ELSE_IF SPANISH
			CLR "TRAER" PAUSE_3qtr_sec
			CLR "ACEITE" PAUSE_3qtr_sec
			CLR "DEL" PAUSE_3qtr_sec
			CLR "TANQUE" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			// *************************************************
			// ELSE_IF SWEDISH
			// "OLJE"     PAUSE_one_sec
			// CLR "SYSTEM"   PAUSE_one_sec
			// *************************************************

			ELSE_IF RUSSIAN
			CLR "\xD6\xC5\xCD\xD2\xD0-\xDB\xC9" PAUSE_one_sec
			CLR "\xC7\xC0\xCB\xC8\xC2" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "\xCC\xC0\xD1\xCB\xC0" PAUSE_one_sec// RUSSIAN UPDATED: 7/8/2013

			ELSE
			//  Looks like "DISPOSE" ... "BULK OIL" "DISPOSE" ... "BULK OIL" "DISPOSE"
			CLR "SUPPLY" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "BULK OIL" PAUSE_one_sec
			END_IF

			END_MSG
		};
*/

const char cs_auto_dst_adj_msg[] =
		{
		CLR
		IF FRENCH
		"HEURE" PAUSE_one_sec
		CLR "ETE /" PAUSE_one_sec
		CLR "HIVER" PAUSE_one_sec

		ELSE_IF GERMAN
		"  SOMMERZEIT/WINTERZEIT   "  // >>> Won't this be blank after first time displayed??? >>> cjv.

			ELSE_IF SWEDISH
			"SOMMAR" PAUSE_one_sec
			CLR "TID" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xCB\xC5\xD2\xCD\xC5\xC5" PAUSE_one_sec
			CLR "\xC2\xD0\xC5\xCC\xDF" PAUSE_one_sec

			ELSE//  Spanish also uses "Daylight Saving Time"
			"DAYLIGHT" PAUSE_one_sec
			CLR "SAVING" PAUSE_one_sec
			CLR "TIME" PAUSE_one_sec
			END_IF

			CLR PAUSE_qtr_sec
			END_MSG
		};

const char setup_complete_msg[] =
		{  // ........,,,,,,,,
		CLR
		IF FRENCH
		"PROGRAM TERMINE"

		ELSE_IF GERMAN
		"EINSTELLBEENDET"

		ELSE_IF SPANISH
		"PROGRAM COMPLETO"

		ELSE_IF SWEDISH
		"SETUP   FARDIG"

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/8/2013	RED
		"\xD3\xD1\xD2\xC0\xCD-\xCA\xC8 \xCF\xD0\xC8\xCD\xDF\xD2\xDB"

		ELSE
		" SETUP  COMPLETE"
		END_IF

		PAUSE_two_sec PAUSE_one_sec

		CLR PAUSE_qtr_sec

		END_MSG
		};

// Global zone
// French:  zone monde.
// Spanish: zona global or zona mundial.  
// German:  welt zone.

const char setup_world_zone_msg[] =
		{
		CLR
		IF SPANISH
		"ZONA"

		ELSE_IF RUSSIAN		// RUSSIAN UPDATED: 7/8/2013	RED
			"\xC7\xCE\xCD\xC0" PAUSE_one_sec
			CLR "\xD0\xC0\xD1\xCF\xCE\xCB\xCE\xC6"

			ELSE
			"ZONE"// NOTE:  German and French both use zone so same as English.
			END_IF

			PAUSE_two_sec

			END_MSG
		};

// -------------------  A I F   C l o c k   P r o g r a m m i n g  ----------------------
const char aif_blocked_enable_disable_msg[] =
		{  // ........,,,,,,,,        //  This message occupies left half of display
		CLR

		IF FRENCH
		"AIFHORLG"

		ELSE_IF GERMAN
		"AIF UHR"

		ELSE_IF SPANISH
		"RELOJAIF"

		ELSE_IF SWEDISH
		"AIFKLOCK"

		ELSE_IF RUSSIAN
		"\xC2\xD0\xC5\xCC AIF"	// RUSSIAN UPDATED: 7/8/2013               
		ELSE
		"AIFCLOCK"
		END_IF

		PAUSE_two_sec

		REPEAT_MSG
		};

const char aif_blocked_disabled_exit_msg[] =
		{  // ........,,,,,,,,         //  One-time message, then exit
		CLR

		IF FRENCH
		"HORLOGE DESACTIV"

		ELSE_IF GERMAN
		"  UHR   GESPERRT"

		ELSE_IF SPANISH
		" RELOJ  INACTIVO"

		ELSE_IF SWEDISH
		"KLOCKA  AVSTANGD"

		ELSE_IF RUSSIAN
		"  \xC2\xD1\xC5\xC3\xC4\xC0" "AIF"	// RUSSIAN UPDATED: 7/8/2013	RED
		ELSE
		" CLOCK  DISABLED"
		END_IF

		PAUSE_two_sec PAUSE_one_sec

		CLR PAUSE_qtr_sec

		END_MSG
		};

// --------------  M c D   A l e r t   T o n e   P r o g r a m m i n g  ----------------

const char alert_tone_prog_mode_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			" *MODIF**SONNER*"

			ELSE_IF GERMAN
			" * ALARMTON *"

			ELSE_IF SPANISH
			" *TONO* *ALERTA*"

			ELSE_IF SWEDISH
			"*HOGTALRLJUD*"//  hogtallar ljud

			ELSE_IF RUSSIAN//  RUSSIAN UDATED: 7/10/2013	RED
			"\xD2\xCE\xCD \xD1\xC8\xC3\xCD\xD2\xD0\xC5\xC2\xCE\xC3\xC8"

			ELSE
			"* ALERT  TONE *"
			END_IF

			PAUSE_one_and_half_sec

			END_MSG
		};

const char prog_spkr_vol_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"VOLUME"

			ELSE_IF GERMAN
			"LAUTSTRK"

			ELSE_IF SPANISH
			"VOLUMEN"

			ELSE_IF SWEDISH
			"VOLYM"

			ELSE_IF RUSSIAN
			"\xC3\xD0\xCE\xCC-\xD2\xDC"

			ELSE
			"VOLUME"
			END_IF

			END_MSG
		};

const char prog_spkr_tone_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"TON"

			ELSE_IF GERMAN
			"TONART"

			ELSE_IF SPANISH
			"TONO"

			ELSE_IF SWEDISH
			"TON"

			ELSE_IF RUSSIAN
			"\xD2\xCE\xCD"

			ELSE
			"TONE"
			END_IF

			END_MSG
		};

// ----------------  M c D   P a s s w o r d   P r o g r a m m i n g  ------------------

const char password_prog_mode_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			" *MODIF**CODES*"

			ELSE_IF GERMAN
			"*PASSWRTAENDERN*"

			ELSE_IF SPANISH
			" *PROG* CODIGOS"

			ELSE_IF SWEDISH
			" *PROG* LOSENORD"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"*\xCF\xD0\xCE\xC3\xD0* \xCF\xC0\xD0\xCE\xCB\xC5\xC9"

			ELSE
			" *PROG* PASSWRDS"
			END_IF

			PAUSE_one_and_half_sec

			END_MSG
		};

const char prog_usage_pwd_msg[] =
		{
		//  this message is used only for programming the "Reset Usage" password
			CLR

			IF FRENCH
			"USAGE"

			ELSE_IF GERMAN
			"NUTZ"

			ELSE_IF SPANISH
			"USO"

			ELSE_IF SWEDISH
			"KOKFAKTA"//  KOK FAKTA

			ELSE_IF RUSSIAN//  RUSSIAN UPDATED: 7/10/2013	RED
			"\xC3\xCE\xD2\xCE\xC2\xCA\xC8"

			ELSE
			"USAGE"
			END_IF

			PAUSE_two_sec

			END_MSG
		};

const char password_prog_mode_modify_yes_no_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"MODIFIER"

			ELSE_IF GERMAN
			"AENDERN?"

			ELSE_IF SPANISH
			"CAMBIAR?"

			ELSE_IF SWEDISH
			"VALJ ?"// I think "VALJ" actually means choose or select

			ELSE_IF RUSSIAN
			"\xC8\xC7\xCC\xC5\xCD\xC8\xD2\xDC"

			ELSE
			"MODIFY?"
			END_IF

			PAUSE_one_and_half_sec

			JUMP_TO_YES_NO

			END_MSG
		};

const char password_prog_mode_new_password_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"NOUVEAU" PAUSE_3qtr_sec
		CLR " CODE" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"NEUES" PAUSE_3qtr_sec
		CLR "PASSWORT" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		"NUEVO" PAUSE_3qtr_sec
		CLR "CODIGO" PAUSE_3qtr_sec

		ELSE_IF SWEDISH
		"NYTT" PAUSE_3qtr_sec
		CLR "LOSENORD" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN
		"\xCD\xCE\xC2\xDB\xC9" PAUSE_one_sec
		CLR "\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec

		ELSE
		"  NEW" PAUSE_3qtr_sec
		CLR "PASSWORD" PAUSE_3qtr_sec
		END_IF

		REPEAT_MSG
		};

const char password_prog_mode_confirm_msg[] =
		{
		CLR PAUSE_qtr_sec

		DO_QUERY_BEEPS

		//  Scrolling...
			"  "
			IF FRENCH
			"CONFIRME CODE"

			ELSE_IF GERMAN
			"PASSWORT BESTGN"

			ELSE_IF SPANISH
			"CONFIRME CODIGO"

			ELSE_IF SWEDISH
			"BEKRAFTA LOSENORD"

			ELSE_IF RUSSIAN
			"\xCF\xCE\xC4\xD2\xC2\xC5\xD0\xC4\xC8 \xCF\xC0\xD0\xCE\xCB\xDC"

			ELSE
			"CONFIRM PASSWORD"
			END_IF
			"   "

			REPEAT_MSG
		};

/* -------------------------  T M P - I N F O   M O D E  ---------------------------- */

const char info_filter_rem_msg[] =
		{
		CLR
		//         ........
			IF FRENCH
			"CUISSONS" PAUSE_3qtr_sec
			CLR "RESTANTE"

			ELSE_IF GERMAN
			"VERBLEIB" PAUSE_3qtr_sec
			CLR "FRITVORG"

			ELSE_IF SPANISH
			"CICLOS" PAUSE_3qtr_sec
			CLR "REMANENT"

			ELSE_IF SWEDISH
			"KORGAR" PAUSE_3qtr_sec
			CLR "KVAR"

			ELSE_IF RUSSIAN
			"\xCE\xD1\xD2\xC0\xCB\xCE\xD1\xDC" PAUSE_one_sec
			CLR "\xC3\xCE\xD2\xCE\xC2\xCE\xCA"

			ELSE
			"COOKS" PAUSE_3qtr_sec
			CLR "REMAIN"
			END_IF

			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

/* Not used.  cjv.
const char info_show_filter_pad_hours_msg[] =
		{
		//  In Filter Info user can press F button 3 times to view
		//  how many hours use on the current filter pad.
		//  ie   "PAD =  "    " 16 HRS"
			IF FRENCH
			CLR "FILTRE ="

			ELSE_IF GERMAN
			CLR "FILTR ="

			ELSE_IF SPANISH
			CLR "FILTRO ="

		// ELSE_IF PORTUGUESE

		// ELSE_IF SWEDISH

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec
			CLR "\xCD\xC5 \xCC\xC5\xCD\xDF\xCB"

			ELSE
			CLR "FLTR PAD"
			END_IF
			PAUSE_one_sec
			END_MSG
		};
*/

// --------------------------  M c D   I N F O   M O D E  ------------------------------

const char mcinfo_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"* INFO ** MODE *"

			ELSE_IF SPANISH
			"* MODO ** INFO *"

			ELSE_IF SWEDISH
			"* INFO ** LAGE *"

			ELSE_IF RUSSIAN
			"*\xC8\xCD\xD4\xCE\xD0\xCC*" "*\xD0\xC5\xC6\xC8\xCC*"

			ELSE//  German is using "INFO MODE"
			"* INFO ** MODE *"
			END_IF

			PAUSE_one_and_half_sec

			END_MSG
		};

const char mcinfo_filter_stats_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"STATS   FILTRAGE"

			ELSE_IF GERMAN
			"FILTER  STAT"

			ELSE_IF SPANISH
			"DATOS   FILTRADO"

			ELSE_IF SWEDISH
			"FILTER  FAKTA"

			ELSE_IF RUSSIAN
			"\xD1\xD2\xC0\xD2\xC8\xD1\xD2 \xD4\xC8\xCB\xDC\xD2\xD0-\xC9"

			ELSE
			"FILTER  STATS"
			END_IF

			END_MSG
		};

const char mcinfo_review_usage_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"STATS   USAGE"

			ELSE_IF GERMAN
			"ANZ     ZYKL"

			ELSE_IF SPANISH
			"REVISE  USO"

			ELSE_IF SWEDISH
			"KOK     FAKTA"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xC8\xD1\xD2\xCE\xD0\xC8\xDF \xC3\xCE\xD2\xCE\xC2\xCE\xCA"

			ELSE
			"REVIEW  USAGE"
			END_IF

			END_MSG
		};

const char mcinfo_last_load_x_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"DERNIER CYCLE " SUB_0

			ELSE_IF GERMAN
			"LETZT   PROD " SUB_0

			ELSE_IF SPANISH
			"ULTIMO  CICLO " SUB_0

			ELSE_IF SWEDISH
			"SISTA   KORG " SUB_0 SUB_1//  Swedish has "VA" or "HO"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xCF\xCE\xD1\xCB\xC5\xC4\xCD.\xC3\xCE\xD2\xCE\xC2\xCA\xC0" SUB_0

			ELSE
			"LAST    LOAD " SUB_0
			END_IF

			END_MSG
		};

/* Not used.  cjv.
const char mcinfo_volume_label_msg[] =
		{
		CLR PAUSE_qtr_sec
		//  Scrolling...
			"  "
			SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7
			SUB_8 SUB_9 SUB_10 SUB_11 SUB_12 SUB_13 SUB_14 SUB_15
			"  "
			REPEAT_MSG
		};
*/

// ---------------  F i l t e r   S t a t s  ---------------
const char mcinfo_filter_stats_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"*STATS* *FILTR*"

			ELSE_IF GERMAN
			"*FILTER**STAT*"

			ELSE_IF SPANISH
			"*DATOS* *FILTR*"

			ELSE_IF SWEDISH
			"*FILTER**FAKTA*"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			" \xD1\xD2\xC0\xD2\xC8\xD1\xD2" "\xD4\xC8\xCB\xDC\xD2\xD0-\xC9"

			ELSE
			"*FILTER**STATS*"
			END_IF

			END_MSG
		};

const char mcinfo_filtered_msg[] =
		{
		CLR
		IF FRENCH
		"FILTRAGE" PAUSE_one_sec     //  <<< My abbreviation, based on submitted text:
			CLR "ACCEPTES" PAUSE_one_sec//  "nombre de filtrage acceptes ce jour"

			ELSE_IF GERMAN
			"GEFILTRT" PAUSE_two_sec

			ELSE_IF SPANISH
			"FILTRADO" PAUSE_two_sec

			ELSE_IF SWEDISH
			"FILTERED" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec
			CLR "\xC7\xC0" PAUSE_one_sec
			CLR "\xC4\xC5\xCD\xDC" PAUSE_one_sec

			ELSE
			"FILTERED" PAUSE_two_sec

			END_IF

			CLR// <<< This is needed...

			END_MSG
		};

const char mcinfo_filter_bypassed_msg[] =
		{
		CLR
		IF FRENCH
		"FILTRAGE" PAUSE_one_sec     //  <<< My abbreviation, based on submitted text:
			CLR "REFUSES" PAUSE_one_sec//  "nombre de filtrage refuses ce jour"

			ELSE_IF GERMAN
			"FILTER" PAUSE_one_sec
			CLR "UMGANGEN" PAUSE_one_sec

			ELSE_IF SPANISH
			"FILTRO" PAUSE_one_sec
			CLR "SALTADO" PAUSE_one_sec

			ELSE_IF SWEDISH
			"FLT BPSD" PAUSE_two_sec

			ELSE_IF RUSSIAN
			"\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec
			CLR "\xD1\xC1\xD0\xCE\xD1 \xC7\xC0" PAUSE_one_sec
			CLR "\xC4\xC5\xCD\xDC" PAUSE_one_sec

			ELSE
			"FLT BPSD" PAUSE_two_sec

			END_IF

			CLR// <<< This is needed...

			END_MSG
		};

const char mcinfo_filter_average_msg[] =
		{
		CLR
		IF FRENCH
		"MOYEN" PAUSE_one_sec     //  <<< My abbreviation, based on submitted text:
			CLR "CUISSONS" PAUSE_one_sec//  "nombre moyen de cuissons entre deux filtrage ce jour"
			CLR "PAR" PAUSE_one_sec//  "median number of cooks between two filters this day"
			CLR "FILTRAGE" PAUSE_one_sec

			ELSE_IF GERMAN
			"ANZ FILT" PAUSE_two_sec

			ELSE_IF SPANISH
			"FILTRO" PAUSE_one_sec
			CLR "PROMEDIA" PAUSE_one_sec

			ELSE_IF SWEDISH
			"FLT AVG" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/8/2013	RED
			"\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec
			CLR "\xD3\xD1\xD0\xC5\xC4\xCD." PAUSE_one_sec
			CLR "\xC7\xC0 \xC4\xC5\xCD\xDC" PAUSE_one_sec

			ELSE
			"FLT AVG" PAUSE_two_sec

			END_IF

			CLR// <<< This is needed...

			END_MSG
		};

// ---------------  R e v i e w   U s a g e  ---------------
const char mcinfo_review_usage_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"*STATS* *USAGE*"

			ELSE_IF GERMAN
			"*ANZ*   *ZYKL*"

			ELSE_IF SPANISH
			"*REVISE**USO*"

			ELSE_IF SWEDISH
			"*KOK*   *FAKTA*"

			ELSE_IF RUSSIAN
			"*\xC8\xD1\xD2\xCE\xD0\xC8\xDF" "\xC3\xCE\xD2\xCE\xC2\xCE\xCA*"

			ELSE
			"*REVIEW**USAGE*"
			END_IF

			END_MSG
		};

const char mcinfo_usage_since_msg[] =
		{
		CLR
		IF FRENCH
		"DERNIER" PAUSE_3qtr_sec
		CLR "RESET" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"BENUTZT" PAUSE_3qtr_sec
		CLR "SEIT" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		"USO" PAUSE_3qtr_sec
		CLR "DESDE" PAUSE_3qtr_sec

		ELSE_IF SWEDISH
		"SENAST" PAUSE_3qtr_sec
		CLR "REDERAT" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN   // RUSSIAN UPDATED: 7/8/2013	RED
			"\xD3\xD7\xC5\xD2" PAUSE_3qtr_sec
			CLR "\xC3\xCE\xD2\xCE\xC2\xCA \xD1" PAUSE_3qtr_sec

			ELSE
			"USAGE" PAUSE_3qtr_sec
			CLR "SINCE" PAUSE_3qtr_sec

			END_IF

			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

const char mcinfo_total_cooks_msg[] =
		{
		CLR
		IF FRENCH
		"CUISSONS" PAUSE_3qtr_sec
		CLR "TOTALES" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"ANZ" PAUSE_3qtr_sec
		CLR "FRITVORG" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		"TOTAL" PAUSE_3qtr_sec
		CLR "CICLOS" PAUSE_3qtr_sec

		ELSE_IF SWEDISH
		"ANTAL" PAUSE_3qtr_sec
		CLR "KORGAR" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN
		"\xC2\xD1\xC5\xC3\xCE" PAUSE_one_sec
		CLR "\xC3\xCE\xD2\xCE\xC2\xCE\xCA" PAUSE_one_sec

		ELSE
		"TOTAL" PAUSE_3qtr_sec
		CLR "COOKS" PAUSE_3qtr_sec

		END_IF

		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char mcinfo_quit_cooks_msg[] =
		{     //   "xxxxxxx"
		CLR
		IF FRENCH
		"CUISSONS" PAUSE_3qtr_sec
		CLR "ANNULEES" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"ABGE-" PAUSE_3qtr_sec      //  ABGEBROCH FRITVORG
		CLR "   BROCH" PAUSE_3qtr_sec
		CLR "FRITVORG" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		"CICLOS" PAUSE_3qtr_sec
		CLR "CANCEL" PAUSE_3qtr_sec//  CICLOS CANCELADOS

		ELSE_IF SWEDISH
		"AVBRUTNA" PAUSE_3qtr_sec
		CLR "KORGAR" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
		"\xCF\xD0\xC5\xD0\xDB\xC2." PAUSE_one_sec
		CLR "\xC3\xCE\xD2\xCE\xC2\xCE\xCA" PAUSE_one_sec

		ELSE
		"QUIT" PAUSE_3qtr_sec
		CLR "COOK" PAUSE_3qtr_sec

		END_IF

		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char mcinfo_on_hours_msg[] =
		{     //   "xxxxxxx"
		CLR
		IF FRENCH
		"TEMPS ON"

		ELSE_IF GERMAN
		"BETRSTD"

		ELSE_IF SPANISH
		"HRS USO"

		ELSE_IF RUSSIAN	// RUSSIAN UPDATED: 7/9/2013	RED
		"\xC2\xCA\xCB \xD7"

		ELSE
		"ON HRS"
		END_IF

		END_MSG
		};

const char mcinfo_reset_usage_yes_no_msg[] =
		{      //   ........,,,,,,,,
		CLR
		IF FRENCH
		" RESET" PAUSE_3qtr_sec
		CLR " STATS" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"RESET" PAUSE_3qtr_sec
		CLR "NUTZUNG" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		" RESET" PAUSE_3qtr_sec
		CLR "  USO" PAUSE_3qtr_sec      //  CICLOS CANCELADOS

		ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
		"\xC2\xD0\xC5\xCC\xD4\xC0\xCA\xD2" PAUSE_one_sec

		ELSE
		CLR "RESET" PAUSE_3qtr_sec
		CLR "USAGE" PAUSE_3qtr_sec
		END_IF

		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char mcinfo_reset_usage_enter_code_msg[] =
		{
		//  Empty message here: We call the normal password routine,
		//  which automatically alternates between an ID message and a
		//  message that says "ENTER CODE".  McD just wants the display
		//  to say "ENTER CODE", so we just need a blank ID message.
			CLR
			END_MSG
		};

// --------------------  M c D   L a s t   L o a d  ---------------------

const char mcinfo_last_load_xx_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"*DERNIERCYCLE " SUB_0 "*"

			ELSE_IF GERMAN
			"*LETZT  PROD " SUB_0 "*"

			ELSE_IF SPANISH
			"*ULTIMO CICLO " SUB_0 "*"

			ELSE_IF SWEDISH
			"*SISTA  KORG " SUB_0 SUB_1 "*"//  Swedish has "VA" or "HO"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCF\xCE\xD1\xCB\xC5\xC4\xCD.\xC3\xCE\xD2\xCE\xC2\xCA\xC0"

			ELSE
			"*LAST*  *LOAD* " SUB_0
			END_IF

			PAUSE_one_sec

			END_MSG
		};

const char mcinfo_last_load_product_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"PRODUIT"

			ELSE_IF GERMAN
			"PRODUKT"

			ELSE_IF SPANISH
			"PRODUCTO"

		// ELSE_IF SWEDISH
		// 	"PRODUCT"

			ELSE_IF RUSSIAN
			"\xCF\xD0\xCE\xC4\xD3\xCA\xD2"

			ELSE
			"PRODUCT"
			END_IF

			PAUSE_one_sec

			END_MSG
		};

const char mcinfo_last_load_started_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"DERNIERE" PAUSE_one_sec
			CLR "CUISSON" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF GERMAN
			"  EINGESCHALT  "// scrolling
			CLR PAUSE_qtr_sec

			ELSE_IF SPANISH
			"INICIADO" PAUSE_two_sec

			// ELSE_IF SWEDISH
			// 	"STARTED"      PAUSE_two_sec

			ELSE_IF RUSSIAN
			"\xCD\xC0\xD7\xC0\xCB\xCE" PAUSE_two_sec

			ELSE
			"STARTED" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_actual_time_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"TEMPS" PAUSE_3qtr_sec
			CLR "ACTUEL" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF GERMAN
			"IST ZEIT" PAUSE_two_sec

			ELSE_IF SPANISH
			"TIEMPO" PAUSE_3qtr_sec
			CLR "REAL" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

		//          ELSE_IF SWEDISH
		//               "ACTUAL"       PAUSE_two_sec

			ELSE_IF RUSSIAN
			"\xD4\xC0\xCA\xD2\xC8\xD7-\xC5" PAUSE_two_sec

			ELSE
			"ACTUAL" PAUSE_3qtr_sec
			CLR "TIME" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_prog_time_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"TEMPS" PAUSE_3qtr_sec
			CLR "PROGRAMM" PAUSE_3qtr_sec//  (should be "programme")
			CLR PAUSE_qtr_sec

			ELSE_IF GERMAN
			"PROGZEIT" PAUSE_two_sec

			ELSE_IF SPANISH
			"TIEMPO" PAUSE_3qtr_sec
			CLR "PROG" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			// ELSE_IF SWEDISH
			// 	"ACTUAL"       PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC2\xD0\xC5\xCC\xCF\xD0\xCE\xC3" PAUSE_two_sec

			ELSE
			"PROGTIME" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_max_temp_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"MAX" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF SPANISH
			"MAX" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"  \xCC\xC0\xCA\xD1 \xD2-\xD0\xC0  "// Scrolling

			ELSE//  German same as English
			"MAX TEMP" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_min_temp_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"MINI" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF SPANISH
			"MIN" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"  \xCC\xC8\xCD \xD2-\xD0\xC0  "// Scrolling

			ELSE//  German same as English
			"MIN TEMP" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_average_temp_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"MOYENNE" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF SPANISH
			"PROM" sCHAR_DEGREE PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"  \xD1\xD0\xC5\xC4 \xD2-\xD0\xC0  "// Scrolling

			ELSE//  German same as English
			"AVG TEMP" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_heat_on_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"%CHAUFFE" PAUSE_two_sec

			ELSE_IF GERMAN
			"HEIZ AN" PAUSE_two_sec

			ELSE_IF SPANISH
			"CALOR ON" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013
			"\xCD\xC0\xC3\xD0\xC5\xC2 %" PAUSE_one_sec
			CLR "\xC0\xCA\xD2\xC8\xC2\xC5\xCD" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE
			"HEAT ON" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char mcinfo_last_load_ready_msg[] =
		{
		CLR
		//    ........
			IF FRENCH
			"PRET ?" PAUSE_two_sec

			ELSE_IF GERMAN
			"FERTIG ?" PAUSE_two_sec

			ELSE_IF SPANISH
			"LISTO ?" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC7\xC0\xC4\xC0\xCD\xCD\xC0\xDF" PAUSE_one_sec
			CLR "\xD2-\xD0\xC0" PAUSE_one_sec
			CLR "\xC1\xDB\xCB\xC0" PAUSE_one_sec
			CLR "\xC4\xCE\xD1\xD2\xC8\xC3\xCD?" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE
			"READY ?" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

// --------------------  M c D   L e v e l   2   E - L o g  ---------------------

const char mcinfo_e_log_intro_msg[] =
		{
		CLR
		//    ........,,,,,,,,
			IF FRENCH
			"*JOURNALERREURS*"

			ELSE_IF GERMAN
			" *FEHLERMELDUNG*"

			ELSE_IF SPANISH
			"*REPORTEERRORES*"

			ELSE_IF SWEDISH
			" *FELL* *LOGG*"

			ELSE_IF RUSSIAN
			"\xCF\xCE\xD1\xCB\xC5\xC4\xCD." "10\xD1\xC1\xCE\xC5\xC2 "

			ELSE
			" *ERROR**LOG*"
			END_IF

			PAUSE_one_and_half_sec

			END_MSG
		};

// ===============================================================================
//
//                 O I L   M A N A G E M E N T   M E S S A G E S
//
// ===============================================================================

/* Not used. cjv.
const char om_change_filter_pad_reminder_msg[] =
		{
		IF FRENCH
		CLR "CHANGER" PAUSE_one_sec
		CLR "FILTRE" PAUSE_one_sec

		ELSE_IF GERMAN
		CLR "FILTR" PAUSE_one_sec
		CLR "WECHSEL" PAUSE_one_sec

		ELSE_IF SPANISH
		CLR "CAMBIAR" PAUSE_one_sec
		CLR "FILTRO" PAUSE_one_sec

		//     ELSE_IF PORTUGUESE

			ELSE_IF SWEDISH
			CLR "*BYT UT*" PAUSE_one_sec
			CLR "*FILTER*" PAUSE_one_sec
			CLR " *PAD*" PAUSE_one_sec

			ELSE_IF RUSSIAN
			CLR "\xD1\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_one_and_half_sec
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_and_half_sec

			ELSE
			CLR "*CHANGE*" PAUSE_one_sec
			CLR "*FILTER*" PAUSE_one_sec
			CLR " *PAD*" PAUSE_one_sec
			END_IF

			CLR PAUSE_qtr_sec

		//  " 25 HRS" or "CLOGGED"
			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7

			PAUSE_two_sec

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};
*/

/* Not used on MOV.  cjv.
const char heating_elements_must_be_down_msg[] =
		{
		SET_SCROLL QTR_SEC

		CLR PAUSE_qtr_sec
		SET_SIGNAL s1      //  This signal coordinates reminder song (caller resets to 0)

			IF FRENCH
			CLR "  ELEMENTS CHAUFFANTS A BAISSER  "// scrolling

			ELSE_IF GERMAN
			CLR "HEIZELEM" PAUSE_one_sec
			CLR "UNTEN" PAUSE_one_sec

			ELSE_IF SPANISH
			CLR "CALNTDRS" PAUSE_one_sec
			CLR "DEBEN" PAUSE_one_sec
			CLR "ESTAR" PAUSE_one_sec
			CLR "ABAJO" PAUSE_two_sec

			ELSE_IF SWEDISH
			CLR "VARME" PAUSE_one_sec
			CLR "ELEMENT" PAUSE_one_sec
			CLR "MASTE" PAUSE_one_sec
			CLR "SANKAS" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xCE\xCF\xD3\xD1\xD2\xC8\xD2\xDC" PAUSE_one_sec
			CLR "\xCD\xC0\xC3\xD0\xC5-\xCB\xDC" PAUSE_two_sec

			ELSE
			CLR "HEATING" PAUSE_one_sec
			CLR "ELEMENTS" PAUSE_one_sec
			CLR "MUST BE" PAUSE_one_sec
			CLR "DOWN" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};
*/

const char ask_drain_pan_ready_msg[] =
{
  CLR  PAUSE_qtr_sec

  IF RUSSIAN
  "\xCF\xCE\xC4\xC4\xCE\xCD \xD1" PAUSE_one_sec
  CLR "\xD4\xC8\xCB\xDC\xD2\xD0\xCE\xCC" PAUSE_one_sec
  CLR " \xCD\xC0 \xCC\xC5\xD1\xD2\xC5?" PAUSE_one_sec

  ELSE
  "DRAIN" PAUSE_one_sec
  CLR "PAN" PAUSE_one_sec
  CLR "READY?" PAUSE_one_sec
  END_IF

  PAUSE_one_and_half_sec   //  Common 1-1/2 second pause
  JUMP_TO_YES_NO
  END_MSG
};

/* Not used.  cjv.
const char drain_pan_missing_msg[] =
		{                                  //  2007.04.26
		//  DRAIN PAN MISSING... (scrolling)
		CLR PAUSE_qtr_sec

		DO_QUERY_BEEPS

		IF FRENCH
		"VERIFIER" PAUSE_3qtr_sec
		CLR "BAC" PAUSE_3qtr_sec
		CLR "FILTRAGE" PAUSE_one_sec

		ELSE_IF GERMAN
		"  PRUEF FILTRWANNE...  "

		ELSE_IF SPANISH
		"REVISE" PAUSE_one_sec
		CLR "BANDEJA" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		"  DESAPARECIDOS DA BANDEJA DO FILTRO...  "

		ELSE_IF SWEDISH
		"  KONTROLLERA FILTERING PANNA...  "

		ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
		"\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_one_sec
		CLR "\xCF\xCE\xC4\xC4\xCE\xCD" PAUSE_one_sec

		ELSE
		"CHK PAN" PAUSE_two_sec

		END_IF

		REPEAT_MSG
		};
*/

/* Commented out where it used to be used in code. cjv.
const char drain_pan_missing_quit_msg[] =
		{                                  //  2007.04.26
		CLR PAUSE_qtr_sec

		DO_QUERY_BEEPS

		//  DRAIN PAN MISSING... (scrolling)
		IF FRENCH
		"VERIFIER" PAUSE_3qtr_sec
		CLR "  BAC" PAUSE_3qtr_sec
		CLR "FILTRAGE" PAUSE_one_sec

		ELSE_IF GERMAN
		"  PRUEF FILTRWANNE...  "

		ELSE_IF SPANISH
		"REVISE" PAUSE_one_sec
		CLR "BANDEJA" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		"   DESAPARECIDOS DA BANDEJA DO FILTRO...  "

		ELSE_IF SWEDISH
		"  KONTROLLERA FILTERING PANNA...  "

		ELSE_IF RUSSIAN
		"\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_3qtr_sec
		CLR "\xCF\xCE\xC4\xC4\xCE\xCD" PAUSE_3qtr_sec
		CLR "\xC2\xDB\xD5\xCE\xC4" PAUSE_one_sec

		ELSE
		"CHK PAN" PAUSE_two_sec

		END_IF

		CLR PAUSE_qtr_sec

		//  Q U I T ?  (static)
		IF FRENCH
		" QUITTER"

		ELSE_IF GERMAN
		" BEENDEN"

		ELSE_IF SPANISH
		"  PARADO"

		ELSE_IF PORTUGUESE
		"  PARADO"

		ELSE_IF SWEDISH
		"   SLUTA"

		ELSE_IF RUSSIAN
		"   \xC2\xDB\xD5\xCE\xC4"

		ELSE
		"    QUIT"
		END_IF

		//  Common pause for "QUIT"
		PAUSE_two_sec

		REPEAT_MSG
		};
*/

// ------------  F i l t e r   O p e r a t i o n   S t o p p e d   M s g s  ------------

// >>> NOTE: The Continue? and Quit? messages could use some good translations...

const char om_filter_stopped_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"-ARRETE-"

		ELSE_IF GERMAN
		"GESTOPPT"

		ELSE_IF SPANISH
		"-PARADO-"

		ELSE_IF SWEDISH
		"-STOPPAD"

		ELSE_IF RUSSIAN     //  "-STOP-"
			"\xD4\xCB\xD2\xD0\xD1\xD2\xCE\xCF"

			ELSE
			"-STOPPED"
			END_IF

			PAUSE_two_sec

			CLR PAUSE_qtr_sec

			END_MSG
		};

const char om_ask_continue_xxxxxxxx_msg[] =
		{
		DO_QUERY_BEEPS

		IF FRENCH
		CLR "CONTINUE" PAUSE_one_sec

		ELSE_IF SPANISH
		CLR "CONTINUE" PAUSE_one_sec

		// ELSE_IF PORTUGUESE

			ELSE_IF GERMAN
			CLR "WEITER" PAUSE_one_sec

			ELSE_IF SWEDISH
			CLR "  FORTSATTA   "

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xCF\xD0\xCE\xC4\xCE\xCB\xC6." PAUSE_one_sec
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec

			ELSE
			CLR "CONTINUE" PAUSE_one_sec
			END_IF

			//  CONTINUE "FILTER", CONTINUE "DISCARD", etc.
			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7 PAUSE_one_sec

			JUMP_TO_YES_NO

			END_MSG
		};

const char om_ask_quit_xxxxxxxx_msg[] =
		{
		DO_QUERY_BEEPS

		IF FRENCH
		CLR "QUITTER" PAUSE_one_sec

		ELSE_IF GERMAN
		//  Nothing *before* "filter" --
		//  display as "FILTERN ABBRECH" rather than "ABBRECH FILTERN"

			ELSE_IF SPANISH
			CLR "CANCELAR" PAUSE_one_sec

		// ELSE_IF PORTUGUESE

			ELSE_IF SWEDISH
			CLR "SLUTA" PAUSE_one_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xC2\xDB\xD5\xCE\xC4 \xC8\xC7" PAUSE_one_sec
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0" PAUSE_one_sec

			ELSE
			CLR "QUIT" PAUSE_one_sec
			END_IF

			//  QUIT "FILTER", QUIT "DISCARD", etc.
			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7 PAUSE_one_sec

			//  Messages here if language puts the verb AFTER the "filter" part
			IF GERMAN
			CLR "ABBRECH" PAUSE_one_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

/* Not used. cjv.
const char drain_closing_msg[] =
		{
		//  Scrolling message
			SET_SCROLL QTR_SEC
			"  "
			IF FRENCH
			"VALVE VIDANGE FERMEE"

			ELSE_IF GERMAN
			"ABLAUF SCHLIEST"

			ELSE_IF SPANISH
			"CERRANDO EL DRENAJE"

			ELSE_IF PORTUGUESE
			"DRENE O FECHAMENTO"

			ELSE_IF SWEDISH
			"AVLOPP STANGS"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC7\xC0\xCA\xD0\xDB\xC2\xC0\xDE \xD1\xCB\xC8\xC2"

			ELSE
			"DRAIN CLOSING "

			END_IF

			"... "

			REPEAT_MSG
		};
*/

const char checking_for_permission_msg[] =
		{                                  //  2007.04.26
		//  Scrolling messages first
		IF SWEDISH
		"  KONTROLLERAR  "
		ELSE
		CLR PAUSE_qtr_sec

		IF FRENCH
		"CONTROLE"

		ELSE_IF GERMAN
		"PRUEFEN"

		ELSE_IF SPANISH
		"REVISNDO"

		ELSE_IF RUSSIAN
		"\xCF\xD0\xCE\xC2\xC5\xD0\xCA\xC0"

		ELSE
		"CHECKING"
		END_IF

		PAUSE_one_sec
		END_IF

		REPEAT_MSG
		};

const char filter_in_use_msg[] =
		{                                  //  2007.04.26
		CLR PAUSE_qtr_sec

		//        ........
		IF FRENCH
		"FLTR EN" PAUSE_one_sec
		CLR "SERVICE" PAUSE_one_sec

		ELSE_IF GERMAN
		CLR "*FILTER" PAUSE_one_sec
		CLR "*BETRIEB" PAUSE_one_sec

		ELSE_IF SPANISH
		"*FILTRO*" PAUSE_one_sec
		CLR "*EN USO*" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		"*FILTRO*" PAUSE_one_sec
		CLR "*NO USO*" PAUSE_one_sec

		ELSE_IF SWEDISH
		CLR "  FILTERING PAGAR REDAN   "

		ELSE_IF RUSSIAN
		"*\xD4\xC8\xCB\xDC\xD2\xD0*" PAUSE_one_sec
		CLR "*\xC7\xC0\xCD\xDF\xD2*" PAUSE_one_sec

		ELSE
		"*FILTER*" PAUSE_one_sec
		CLR "*IN USE*" PAUSE_one_sec

		END_IF
		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

//  This message is used specifically when the RTI Dispose switch has been
//  left on.  Pump turns off automatically after 5 minutes, then people
//  forget and leave the RTI rocker in the Dispose position, which keeps
//  the filter system tied up and unavailable to other vats.  If the current
//  filter user is 7 -- the "RTI" switch -- we will display this message,
//  which hopefully will prompt the user to turn the Dispose switch off.

/* MOV doesn't have an AIF, so no dispose switch.  cjv.
const char filter_in_use_xxxxxxxx_msg[] =
		{
		CLR PAUSE_qtr_sec

		//        ........
			IF FRENCH
			"FLTR EN" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec

			ELSE_IF GERMAN
			CLR "*FILTER" PAUSE_one_sec
			CLR "*BETRIEB" PAUSE_one_sec

			ELSE_IF SPANISH
			"*FILTRO*" PAUSE_one_sec
			CLR "*EN USO*" PAUSE_one_sec

			ELSE_IF PORTUGUESE
			"*FILTRO*" PAUSE_one_sec
			CLR "*NO USO*" PAUSE_one_sec

			ELSE_IF SWEDISH
			CLR "  FILTERING PAGAR REDAN   "

			ELSE_IF RUSSIAN
			"*\xD4\xC8\xCB\xDC\xD2\xD0*" PAUSE_one_sec
			CLR "*\xC7\xC0\xCD\xDF\xD2*" PAUSE_one_sec

			ELSE
			"*FILTER*" PAUSE_one_sec
			CLR "*IN USE*" PAUSE_one_sec

			END_IF

			CLR PAUSE_qtr_sec

		//   Explain what is tying up the filter system: "DISPOSE", "JIB", etc.
			CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 SUB_7 PAUSE_two_sec

			REPEAT_MSG
		};
*/

const char please_wait_msg[] =
		{
		IF FRENCH
		"  PATIENTEZ  "

		ELSE_IF GERMAN
		CLR "WARTEN" PAUSE_qtr_sec
		"." PAUSE_half_sec
		"." PAUSE_qtr_sec
		ELSE_IF SPANISH
		CLR "ESPERE" PAUSE_qtr_sec
		"." PAUSE_half_sec
		"." PAUSE_qtr_sec
		ELSE_IF SWEDISH
		CLR "VANTA" PAUSE_qtr_sec
		"." PAUSE_half_sec
		"." PAUSE_half_sec
		"." PAUSE_qtr_sec

		ELSE_IF RUSSIAN		// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xC6\xC4\xC5\xCC" PAUSE_one_sec

			ELSE
			CLR "WAIT" PAUSE_qtr_sec
			"." PAUSE_half_sec
			"." PAUSE_half_sec
			"." PAUSE_half_sec
			"." PAUSE_qtr_sec
			END_IF

			REPEAT_MSG
		};

/* Not used.  Manual drain on MOV. cjv.
const char om_ask_ok_to_close_drain_msg[] =
		{
		// >>> NEED TRANSLATIONS HERE!
			CLR PAUSE_qtr_sec

			DO_ATTENTION_BEEPS

			IF FRENCH
			"OK" PAUSE_3qtr_sec// Jean Paul: OK OUVRIR VIDANGE?
			CLR "FERMER" PAUSE_one_sec
			CLR "VIDANGE?" PAUSE_one_sec

			ELSE_IF GERMAN//  Scrolling
			"  OK ABLAUF SCHLIESN?  "

			ELSE_IF SPANISH
			"OK" PAUSE_3qtr_sec//  JP: OK CERRAR DENAJE?
			CLR "CERRAR" PAUSE_one_sec
			CLR "DRENAJE?" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xCC\xCE\xC6\xCD\xCE" PAUSE_one_sec
			CLR "\xC7\xC0\xCA\xD0\xDB\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2 ?" PAUSE_one_sec

			ELSE
			"OK TO" PAUSE_one_sec
			CLR "CLOSE" PAUSE_one_sec
			CLR "DRAIN ?" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};
*/

const char is_there_oil_in_pan_yes_no_msg[] =
		{
		CLR PAUSE_qtr_sec

		DO_ATTENTION_BEEPS

		// >>> NEED TRANSLATIONS, BETTER WORDING!!!

			IF FRENCH//  From Jean Paul Zajda 2009.03.13
			// "  Y A T'IL DE L'HUILE DANS LA FILTREUSE?  "

			"Y A T'IL" PAUSE_one_sec
			CLR "DE" PAUSE_3qtr_sec
			CLR "L'HUILE" PAUSE_one_sec
			CLR "DANS LA" PAUSE_one_sec
			CLR "  FILTREUSE?  "
			CLR PAUSE_eighth_sec

			ELSE_IF GERMAN//  2009.11.05
			"IST OEL" PAUSE_one_sec
			CLR " IN" PAUSE_3qtr_sec
			CLR "FILTR" PAUSE_3qtr_sec
			CLR "WANNE ?" PAUSE_one_and_half_sec

			ELSE_IF SPANISH//  From JP Perdomo 2009.03.05
			"HAY" PAUSE_3qtr_sec
			CLR "ACEITA" PAUSE_one_sec
			CLR "EN LA" PAUSE_one_sec
			CLR "BANDEJA?" PAUSE_one_and_half_sec

			ELSE_IF RUSSIAN
			"\xC5\xD1\xD2\xDC" PAUSE_one_sec
			CLR "\xCC\xC0\xD1\xCB\xCE \xC2" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xC4\xCE\xCD\xC5?" PAUSE_one_and_half_sec

			ELSE
			"IS THERE" PAUSE_one_sec
			CLR "  OIL" PAUSE_one_sec
			CLR "IN PAN ?" PAUSE_one_and_half_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char you_must_empty_pan_msg[] =
		{
		CLR PAUSE_qtr_sec

		// >>> NEED TRANSLATIONS, BETTER WORDING!!!

			IF FRENCH//  From Jean Paul Zajda 2009.03.13
			"  VIDER D'ABORD LA FILTREUSE... "

			ELSE_IF GERMAN//  Matthias Hartmann 2009.04.01
			"  FILTERWANNE  VOLL    "//  "filterpan full"
			CLR PAUSE_qtr_sec
			"ERST" PAUSE_one_sec
			CLR "WANNE" PAUSE_one_sec//  "only empty pan!"
			CLR "LEEREN" PAUSE_one_and_half_sec

			ELSE_IF SPANISH//  From JP Perdomo 2009.03.05
			"DEBE" PAUSE_one_sec
			CLR "VACIAR" PAUSE_one_sec
			CLR "BANDEJA" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xD1\xCD\xC0\xD7\xC0\xCB\xC0" PAUSE_one_sec
			CLR "\xD3\xC4\xC0\xCB\xC8\xD2\xDC" PAUSE_one_sec
			CLR "\xCC\xC0\xD1\xCB\xCE \xC8\xC7" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xC4\xCE\xCD\xC0" PAUSE_one_and_half_sec

			ELSE
			"YOU MUST" PAUSE_one_sec
			CLR " EMPTY" PAUSE_one_sec
			CLR "THE PAN" PAUSE_one_sec
			END_IF

			END_MSG
		};

// ------------------------------  F I L T E R   M E N U  -------------------------------

const char filter_menu_title_msg[] =
		{                                  //  2007.04.26
		CLR PAUSE_eighth_sec

		IF FRENCH

		" *MENU*" PAUSE_3qtr_sec
		CLR "*FILTRE*" PAUSE_3qtr_sec

		ELSE_IF SPANISH

		" *MENU*" PAUSE_3qtr_sec
		CLR "FILTRADO" PAUSE_3qtr_sec

		ELSE_IF PORTUGUESE

		" *MENU*" PAUSE_3qtr_sec
		CLR "*FILTRO*" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN

		"*\xCC\xC5\xCD\xDE*" PAUSE_3qtr_sec
		CLR "\xD4\xC8\xCB\xDC\xD2\xD0\xC0" PAUSE_3qtr_sec     //  Babelfish, + Marty's translator

		ELSE//  "FILTER MENU" also used for German and Swedish
		"*FILTER*" PAUSE_3qtr_sec
		CLR " *MENU*" PAUSE_3qtr_sec

		END_IF

		CLR PAUSE_eighth_sec

		END_MSG
		};

const char menu_item_usr_polish_msg[] =
		{
			CLR
			//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
				IF FRENCH
				" POLISH" PAUSE_3qtr_sec
				CLR " USER" PAUSE_3qtr_sec

				ELSE_IF SPANISH
				" POLISH" PAUSE_3qtr_sec
				CLR " USER" PAUSE_3qtr_sec

				ELSE_IF PORTUGUESE
				" POLISH" PAUSE_3qtr_sec
				CLR " USER" PAUSE_3qtr_sec

				ELSE_IF RUSSIAN
				"\xC1\xDB\xD1\xD2\xD0\xC0\xDF" PAUSE_3qtr_sec
				CLR "\xD4\xC8\xCB\xD2\xD0-\xDF" PAUSE_3qtr_sec

				ELSE//  "AUTO FILTER" also used for German and Swedish
				" USER" PAUSE_3qtr_sec
				CLR " POLISH" PAUSE_3qtr_sec
				END_IF

				CLR PAUSE_qtr_sec

				REPEAT_MSG

};

const char polish_done_msg[] =
		{
			CLR
			//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
				IF FRENCH
				" POLISH" PAUSE_3qtr_sec
				CLR " DONE" PAUSE_3qtr_sec

				ELSE_IF SPANISH
				" POLISH" PAUSE_3qtr_sec
				CLR " DONE" PAUSE_3qtr_sec

				ELSE_IF PORTUGUESE
				" POLISH" PAUSE_3qtr_sec
				CLR " DONE" PAUSE_3qtr_sec

				ELSE_IF RUSSIAN
				"\xC1\xDB\xD1\xD2\xD0\xC0\xDF" PAUSE_3qtr_sec
				CLR "\xD4\xC8\xCB\xD2\xD0-\xDF" PAUSE_3qtr_sec

				ELSE//  "AUTO FILTER" also used for German and Swedish
				" POLISH" PAUSE_3qtr_sec
				CLR " DONE" PAUSE_3qtr_sec
				END_IF

				CLR PAUSE_qtr_sec

				REPEAT_MSG

};

const char menu_item_quick_filter_msg[] =
		{
		CLR
		//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
			IF FRENCH
			" FILTRE" PAUSE_3qtr_sec
			CLR " QUICK" PAUSE_3qtr_sec

			ELSE_IF SPANISH
			" FILTRO" PAUSE_3qtr_sec
			CLR " QUICK" PAUSE_3qtr_sec

			ELSE_IF PORTUGUESE
			" FILTRO" PAUSE_3qtr_sec
			CLR " QUICK" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN
			"\xC1\xDB\xD1\xD2\xD0\xC0\xDF" PAUSE_3qtr_sec
			CLR "\xD4\xC8\xCB\xD2\xD0-\xDF" PAUSE_3qtr_sec

			ELSE//  "AUTO FILTER" also used for German and Swedish
			" QUICK" PAUSE_3qtr_sec
			CLR " FILTER" PAUSE_3qtr_sec
			END_IF

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

const char menu_item_maintenance_filter_msg[] =
		{
		CLR

		//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
			IF FRENCH
			" FILTRE" PAUSE_3qtr_sec
			CLR " ENTRET" PAUSE_3qtr_sec//  babelfish: filtre d'entretien

			ELSE_IF GERMAN
			"WARTUNG" PAUSE_3qtr_sec//  babelfish: wartung filter
			CLR " FILTER" PAUSE_3qtr_sec

			ELSE_IF SPANISH
			"MNTNMTO" PAUSE_one_sec//  mantenimiento filtro
			CLR "FILTRO" PAUSE_3qtr_sec

			ELSE_IF PORTUGUESE
			" FILTRO" PAUSE_3qtr_sec//  babelfish: filtro da manutencao
			CLR "MANUTEN" PAUSE_3qtr_sec

			ELSE_IF SWEDISH
			"MANUELL" PAUSE_3qtr_sec
			CLR " FILTER" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 5/9/2014                RED
			"\xC3\xCB\xCE\xC1\xC0\xCB" PAUSE_3qtr_sec
			CLR "\xD4\xC8\xCB\xD2\xD0-\xDF" PAUSE_3qtr_sec

			ELSE
			" MAINT" PAUSE_3qtr_sec
			CLR " FILTER" PAUSE_3qtr_sec
			END_IF

			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

const char menu_item_dispose_msg[] =
		{
		CLR

		//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
			IF FRENCH
			" JETER" PAUSE_3qtr_sec
			CLR "L'HUILE" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF GERMAN
			" FETT" PAUSE_3qtr_sec//  "FAT CHANGE"
			CLR "WECHSEL" PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF SPANISH
			"DESCART" PAUSE_one_and_half_sec

			ELSE_IF PORTUGUESE
			"DISPOSE" PAUSE_one_and_half_sec//need 6 char abbrev for DISPOSE/DISCARD for portuguese

			ELSE_IF SWEDISH
			"KASSERA" PAUSE_3qtr_sec
			CLR " OLJA " PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD1\xCB\xC8\xC2" PAUSE_3qtr_sec
			"\xC4\xCB\xDF" PAUSE_3qtr_sec
			"\xC7\xC0\xCC\xC5\xCD\xDB" PAUSE_3qtr_sec

			ELSE
			"DISPOSE" PAUSE_one_and_half_sec

			END_IF

			REPEAT_MSG
		};

const char menu_item_drain_to_pan_msg[] =
		{                                  //  2007.04.26
		CLR

		//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
		IF FRENCH
		"VIDANGE" PAUSE_3qtr_sec
		CLR " DANS" PAUSE_3qtr_sec
		CLR " BAC" PAUSE_one_and_half_sec

		ELSE_IF GERMAN
		" FETT  " PAUSE_3qtr_sec
		CLR " ABLASS" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		" DRENE" PAUSE_3qtr_sec
		CLR " A LA" PAUSE_3qtr_sec
		CLR "BANDEJA" PAUSE_one_and_half_sec

		ELSE_IF PORTUGUESE
		"DRENO A" PAUSE_3qtr_sec
		CLR "BANDEJA" PAUSE_one_and_half_sec

		ELSE_IF SWEDISH
		" TOM I" PAUSE_3qtr_sec
		CLR " BALJAN" PAUSE_3qtr_sec

		ELSE_IF RUSSIAN
		" \xD1\xCB\xC8\xC2 \xC2" PAUSE_one_sec
		CLR " \xCF\xCE\xC4\xC4\xCE\xCD" PAUSE_one_sec

		ELSE
		" DRAIN" PAUSE_3qtr_sec
		CLR " TO PAN" PAUSE_3qtr_sec
		END_IF

		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

const char menu_item_fill_from_pan_msg[] =
		{                                  //  2007.04.26
		CLR

		//  UP TO 7 CHARACTERS, DISPLAYED AS "1.abcdefg"
		IF FRENCH
		"REMPLIR" PAUSE_3qtr_sec
		CLR " CUVE" PAUSE_3qtr_sec
		CLR " DEPUIS" PAUSE_3qtr_sec
		CLR " BAC" PAUSE_one_and_half_sec

		ELSE_IF GERMAN
		"FETT" PAUSE_3qtr_sec
		CLR "NACHFUL" PAUSE_3qtr_sec
		CLR "AUS" PAUSE_3qtr_sec
		CLR "FLTRWAN" PAUSE_one_and_half_sec

		ELSE_IF SPANISH
		" LLENE" PAUSE_3qtr_sec
		CLR " TINA" PAUSE_3qtr_sec
		CLR " DESDE" PAUSE_3qtr_sec
		CLR "BANDEJA" PAUSE_one_and_half_sec

		ELSE_IF PORTUGUESE
		" ENCHA" PAUSE_3qtr_sec
		CLR " POT DE" PAUSE_3qtr_sec
		CLR "BANDEJA" PAUSE_one_and_half_sec

		ELSE_IF SWEDISH
		" FYLL" PAUSE_3qtr_sec
		CLR " OLJA" PAUSE_3qtr_sec
		CLR " FRAN" PAUSE_3qtr_sec
		CLR " BALJAN" PAUSE_one_and_half_sec

		ELSE_IF RUSSIAN
		" \xC7\xC0\xCB\xC8\xC2" PAUSE_3qtr_sec
		CLR " \xC8\xC7" PAUSE_3qtr_sec
		CLR "\xCF\xCE\xC4\xC4\xCE\xCD\xC0" PAUSE_one_and_half_sec

		ELSE
		" FILL" PAUSE_3qtr_sec
		CLR " POT" PAUSE_3qtr_sec
		CLR " FROM" PAUSE_3qtr_sec
		CLR "DRN PAN" PAUSE_one_and_half_sec
		END_IF

		CLR PAUSE_qtr_sec

		REPEAT_MSG
		};

const char menu_item_quit_msg[] =
		{                                  //  2007.04.26
		CLR

		IF FRENCH
		"QUITTER"

		ELSE_IF SPANISH
		" SALIR"

		ELSE_IF PORTUGUESE
		" PARADO"

		ELSE_IF GERMAN
		"BEENDEN"

		ELSE_IF SWEDISH
		" SLUTA"

		ELSE_IF RUSSIAN
		" \xC2\xDB\xD5\xCE\xC4"

		ELSE
		" QUIT"
		END_IF

		PAUSE_one_sec

		END_MSG
		};

const char menu_exiting_msg[] =
		{                                  //  2007.04.26
		CLR

		IF FRENCH
		"-SORTIE-"

		ELSE_IF SPANISH
		"-SALIDA-"

		ELSE_IF SWEDISH
		"-AVSLUTA"

		ELSE_IF RUSSIAN
		"-\xC2\xDB\xD8\xCB\xC8-"

		ELSE           //  German also uses "-EXIT-"
		" -EXIT-"

		END_IF

		PAUSE_one_sec

		CLR PAUSE_qtr_sec

		END_MSG
		};

// ----------------------  A U T O   F I L T E R   O P E R A T I O N  -------------------

const char ask_filter_now_yes_no_msg[] =
		{
		IF FRENCH
		CLR "FILTRER" PAUSE_one_and_half_sec
		CLR "MAINTENA"

		ELSE_IF GERMAN
		CLR "JETZT" PAUSE_one_and_half_sec
		CLR "FILTERN?"

		ELSE_IF SPANISH
		CLR "FILTRE" PAUSE_one_and_half_sec
		CLR " YA?"

		ELSE_IF PORTUGUESE
		CLR "FILTRO ?"

		ELSE_IF SWEDISH
		CLR "FILTRERA" PAUSE_one_and_half_sec
		CLR " NU?"

		ELSE_IF RUSSIAN			// RUSSIAN ADDED: 7/11/2013	RED
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0\xD3\xC9" PAUSE_one_and_half_sec
			CLR "\xD1\xC5\xC9\xD7\xC0\xD1"

			ELSE
			CLR "FLTR NOW"
			END_IF

			PAUSE_one_and_half_sec//  Common 1-1/2 second pause

			JUMP_TO_YES_NO

			END_MSG
		};

const char open_return_valve_msg[] =
{
  // DO_QUERY_BEEPS
  IF RUSSIAN
  CLR "\xC6\xC5\xCB\xD2\xDB\xC9" PAUSE_one_sec
  CLR "\xCA\xD0\xC0\xCD" PAUSE_one_sec
  CLR "\xD1\xCB\xC8\xC2\xC0" PAUSE_one_sec
  CLR "  \xC3\xCE\xD0\xC8\xDD\xCE\xCD\xD2\xC0\xCB\xDC\xCD\xCE" PAUSE_one_sec

  ELSE
  CLR "OPEN"      PAUSE_one_sec
  CLR "YELLOW"		PAUSE_one_sec
  CLR "RETURN"    PAUSE_one_sec
  CLR "VALVE"     PAUSE_one_sec
  CLR					PAUSE_qtr_sec
  END_IF

  REPEAT_MSG
  END_MSG
};



const char close_purge_valve_msg[] =
{
  CLR "CLOSE"     PAUSE_one_sec
  CLR "BLACK"		PAUSE_one_sec
  CLR "PURGE"     PAUSE_one_sec
  CLR "VALVE"     PAUSE_one_sec
  CLR					PAUSE_qtr_sec

  REPEAT_MSG
  END_MSG
};

const char open_purge_valve_msg[] =
{
  CLR "OPEN"      PAUSE_one_sec
  CLR "BLACK"		PAUSE_one_sec
  CLR "PURGE"     PAUSE_one_sec
  CLR "VALVE"     PAUSE_one_sec
  CLR					PAUSE_qtr_sec

  REPEAT_MSG
  END_MSG
};

const char qf_skim_reminder_msg[] =
		{
		//  Scrolling messages first -- continuous scrolling
			IF SPANISH
			"  CUELE TINA  "//  scrolling

			ELSE_IF GERMAN
			"  ABSCHOEPF  "//  scrolling

			ELSE_IF SWEDISH
			"  SKUMMA AV  "//  scrolling

			ELSE

			CLR PAUSE_qtr_sec

			//    ........,,,,,,,,
			IF FRENCH
			"*ECUMER*"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD8\xD3\xCC\xCE\xC2\xCA\xC0" PAUSE_one_sec

			ELSE
			"SKIM VAT"

			END_IF

			PAUSE_one_and_half_sec//  Common 1-1/2 second pause

			END_IF

			REPEAT_MSG
		};

//  Quick Filter Confirmation message
const char qf_confirm_yes_no_msg[] =
		{
		DO_QUERY_BEEPS

		CLR

		IF FRENCH
		"CONFIRME"

		ELSE_IF GERMAN
		"BESTAETG"

		ELSE_IF SPANISH
		"CONFIRME"

		ELSE_IF PORTUGUESE
		"CONFIRME"

		ELSE_IF SWEDISH
		"BEKRAFTA"

		ELSE_IF RUSSIAN
		"\xD1\xCE\xC3\xCB\xC0\xD1\xC5\xCD"

		ELSE
		"CONFIRM"
		END_IF

		PAUSE_one_and_half_sec   //  Common 1-1/2 second pause

			JUMP_TO_YES_NO

			END_MSG
		};

const char draining_msg[] =
		{
		IF SWEDISH
		"  OLJA TOMS UR BAD  "

		ELSE
		CLR PAUSE_qtr_sec

		IF FRENCH
		"VIDANGER"

		ELSE_IF GERMAN
		"ABLASSEN"

		ELSE_IF SPANISH
		"DRENANDO"

		ELSE_IF PORTUGUESE
		"DRENAGEM"

		ELSE_IF RUSSIAN		// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD1\xCB\xC8\xC2\xC0\xC5\xCC"

			ELSE
			"DRAINING"
			END_IF

			PAUSE_one_sec//  Common 1-second pause

			END_IF

			REPEAT_MSG
		};

// >>> 

const char ask_vat_empty_msg[] =
		{
		CLR

		IF FRENCH
		"CUVE" PAUSE_3qtr_sec
		CLR "VIDEE ?"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_one_sec
		CLR " LEER ?"

		ELSE_IF SPANISH
		"TINA" PAUSE_3qtr_sec
		CLR "VACIA ?"

		ELSE_IF PORTUGUESE
		"VAZIO ?"

		ELSE_IF SWEDISH
		"AR BAD" PAUSE_3qtr_sec
		CLR " TOMT ?"

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC2\xC0\xCD\xCD\xC0" PAUSE_one_sec
			CLR "\xCF\xD3\xD1\xD2\xC0\xDF?"

			ELSE
			CLR " VAT EMPTY CONFIRM"
			END_IF

			PAUSE_one_and_half_sec//  Common 1-1/2 second pause

			// rlhJUMP_TO_YES_NO

			REPEAT_MSG	// rlh END_MSG
 		   END_MSG
		};

const char open_return_valve_to_wash_msg[] =
{
  // DO_QUERY_BEEPS
  IF RUSSIAN
  CLR "\xC6\xC5\xCB\xD2\xDB\xC9" PAUSE_one_sec
  CLR "\xCA\xD0\xC0\xCD" PAUSE_one_sec
  CLR "\xD1\xCB\xC8\xC2\xC0" PAUSE_one_sec
  CLR "  \xC3\xCE\xD0\xC8\xDD\xCE\xCD\xD2\xC0\xCB\xDC\xCD\xCE - " PAUSE_one_sec
  CLR "\xCC\xCE\xC9\xCA\xC0" PAUSE_one_sec

  ELSE
  CLR "OPEN"      PAUSE_one_sec
  CLR "YELLOW"		PAUSE_one_sec
  CLR "RETURN"    PAUSE_one_sec
  CLR "VALVE TO"  PAUSE_one_sec
  CLR "WASH VAT"  PAUSE_one_and_half_sec
  CLR					PAUSE_qtr_sec
  END_IF

  REPEAT_MSG

  END_MSG
};

const char close_return_valve_msg[] =
{
  // DO_QUERY_BEEPS
  IF RUSSIAN
  CLR "\xC6\xC5\xCB\xD2\xDB\xC9" PAUSE_one_sec
  CLR "\xCA\xD0\xC0\xCD" PAUSE_one_sec
  CLR "\xD1\xCB\xC8\xC2\xC0" PAUSE_one_sec
  CLR "  \xC2\xC5\xD0\xD2\xC8\xCA\xC0\xCB\xDC\xCD\xCE" PAUSE_one_sec

  ELSE
  CLR "CLOSE"     PAUSE_one_sec
  CLR "YELLOW"		PAUSE_one_sec
  CLR "RETURN"    PAUSE_one_sec
  CLR "VALVE"     PAUSE_one_sec
  CLR					PAUSE_qtr_sec
  END_IF

  REPEAT_MSG
  END_MSG
};


const char washing_msg[] =
		{
		//  Scrolling messages here (continuous scroll)
			IF GERMAN
			"  FETT ZIRKULIERT   "

			ELSE_IF SWEDISH
			"  OLJAN RENAS   "

			ELSE
		//  Static or sequenced messages here
			CLR PAUSE_qtr_sec

			IF FRENCH
			" LAVAGE"

			ELSE_IF SPANISH
			"LAVANDO"

			ELSE_IF PORTUGUESE
			"LAVAGEM"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD1\xCC\xDB\xC2\xC0\xC5\xCC"

			ELSE
			"WASHING"
			END_IF

			PAUSE_one_sec//  Common pause for 1 second

			END_IF

			REPEAT_MSG
		};


const char filling_msg[] =
		{
		//  Scrolling messages here -- continuous scrolling
			IF FRENCH
			"  REMPLISSAGE  "

			ELSE_IF PORTUGUESE
			"  ENCHIMENTO  "

			ELSE_IF SWEDISH
			"  PAFYLLNING PAGAR   "

		//  Static or sequenced messages here
			ELSE
			CLR PAUSE_qtr_sec

			IF GERMAN
			"FUELLEN"

			ELSE_IF SPANISH
			"LLENANDO"

			ELSE_IF RUSSIAN
			"\xC7\xC0\xCB\xC8\xC2\xC0\xC5\xCC"

			ELSE
			"FILLING"
			END_IF

			PAUSE_one_sec//  Common pause for 1 second

			END_IF

			REPEAT_MSG
		};

/* Not used. cjv.
const char om_filter_err_change_pad_msg[] =
		{
		SET_SIGNAL s1

		CLR

		IF FRENCH
		"CHANGER" PAUSE_one_sec
		CLR "FILTRE"

		ELSE_IF GERMAN
		"FILTR" PAUSE_one_sec
		CLR "WECHSEL"

		ELSE_IF SPANISH
		"CAMBIAR" PAUSE_one_sec
		CLR "FILTRO"

		ELSE_IF SWEDISH
		"BYT UT" PAUSE_one_sec
		CLR "FILTER" PAUSE_one_sec
		CLR "PAD"

		ELSE_IF RUSSIAN
		"\xD1\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_one_sec
		CLR "\xD4\xC8\xCB\xDC\xD2\xD0"

		ELSE
		"CHANGE" PAUSE_one_sec
		CLR "FILTER" PAUSE_one_sec
		CLR "PAD"
		END_IF

		PAUSE_one_sec       //  common 1-second pause

			JUMP_TO_YES_NO

			END_MSG
		};

const char om_filter_err_req_service_msg[] =
		{
		CLR

		IF FRENCH
		"PROBLEME" PAUSE_one_sec
		CLR "CONSTATE" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		"VOIR LE" PAUSE_one_sec
		CLR "TROUBLE-" PAUSE_one_sec
		CLR "SHOOTING" PAUSE_one_sec
		CLR "GUIDE" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		" OUI" PAUSE_two_sec

		ELSE_IF GERMAN
		"SERVICE" PAUSE_one_sec
		CLR "ERFORDER" PAUSE_one_sec
		CLR " -LICH" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		"SIEHE" PAUSE_one_sec
		CLR "HINWEISE" PAUSE_one_sec
		CLR "IM" PAUSE_3qtr_sec
		CLR "FEHLER-" PAUSE_one_sec
		CLR "HANDBUCH" PAUSE_one_and_half_sec
		CLR PAUSE_qtr_sec
		" JA" PAUSE_two_sec

		ELSE_IF SPANISH
		"SE" PAUSE_3qtr_sec
		CLR "REQUIERE" PAUSE_3qtr_sec
		CLR "SERVICIO" PAUSE_3qtr_sec
		CLR "FILTRO" PAUSE_3qtr_sec
		CLR PAUSE_qtr_sec
		"  VEA GUIA DE REPARACION  "
		CLR PAUSE_qtr_sec
		" SI" PAUSE_two_sec

		ELSE_IF SWEDISH
		"FILTER-" PAUSE_3qtr_sec
		CLR "  SYSTEM" PAUSE_3qtr_sec
		CLR "BEHOVER" PAUSE_one_sec
		CLR "SERVICE" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		"  SE FELSOKNINGS GUIDE  "
		CLR PAUSE_qtr_sec
		" JA" PAUSE_two_sec

		ELSE_IF RUSSIAN				// RUSSIAN UPDATED: 9/7/2013	RED
			"\xCD\xD3\xC6\xC5\xCD" PAUSE_one_sec
			CLR "\xD1\xC5\xD0\xC2\xC8\xD1" PAUSE_one_sec
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0\xC0," PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xD1\xCC\xCE\xD2\xD0\xC8" PAUSE_one_sec
			CLR "\xD0\xC0\xC7\xC4\xC5\xCB" PAUSE_one_sec
			CLR "\xCD\xC5\xC8\xD1\xCF\xD0\xC0\xC2" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			" \xC4\xC0" PAUSE_two_sec

			ELSE
			"FILTER" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec
			CLR "REQUIRED" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "SEE" PAUSE_one_sec
			CLR "TROUBLE-" PAUSE_one_sec
			CLR "SHOOTING" PAUSE_one_sec
			CLR "GUIDE" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "YES" PAUSE_two_sec
			END_IF

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

const char om_ask_filter_problem_fixed_msg[] =
		{
		SET_SIGNAL s1

		CLR

		IF FRENCH
		"PROBLEME" PAUSE_one_sec
		CLR "RESOLU ?"

		ELSE_IF GERMAN
		"FILTER-" PAUSE_3qtr_sec
		CLR "   STOER" PAUSE_one_sec
		CLR "BESEITGT"

		ELSE_IF SPANISH
		"SERVICIO" PAUSE_one_sec
		CLR "FILTRO" PAUSE_one_sec
		CLR "COMPLETO"

		ELSE_IF SWEDISH
		"FILTER-" PAUSE_3qtr_sec
		CLR " SYSTEMS" PAUSE_3qtr_sec
		CLR "SERVICE" PAUSE_one_sec
		CLR "UTFORD ?"

		ELSE_IF RUSSIAN 		// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xD0\xCE\xC1\xCB\xC5\xCC\xC0" PAUSE_one_sec
			CLR "\xD4\xC8\xCB\xDC\xD2\xD0\xC0" PAUSE_one_sec
			CLR "\xD3\xD1\xD2\xD0\xCD\xC5\xCD\xC0"

			ELSE
			"FILTER" PAUSE_one_sec
			CLR "PROBLEM" PAUSE_one_sec
			CLR "FIXED ?"
			END_IF

			PAUSE_one_sec//  Common 1-second pause

			JUMP_TO_YES_NO

			END_MSG
		};
*/

// -------------  M A I N T E N A N C E   F I L T E R   O P E R A T I O N  --------------

const char mf_confirm_yes_no_msg[] =
		{
		DO_QUERY_BEEPS

		CLR

		IF FRENCH
		"CONFIRME" PAUSE_one_and_half_sec

		ELSE_IF GERMAN
		"SCHLUSSD" PAUSE_one_sec
		CLR "FILTR ?" PAUSE_one_sec

		ELSE_IF SPANISH
		"MANTMNTO" PAUSE_one_sec
		CLR "FILTRO ?" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		"CONFIRME" PAUSE_one_and_half_sec

		ELSE_IF SWEDISH
		"BEKRAFTA" PAUSE_one_sec
		CLR "MANUELL" PAUSE_one_sec
		CLR "FILTRING" PAUSE_one_sec         //  BEKRAFTA MANUEL FILTERING

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC3\xCB\xCE\xC1\xD4\xCB\xD2\xD0" PAUSE_one_and_half_sec

			ELSE
			"MAN FLTR" PAUSE_one_and_half_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char scrub_vat_msg[] =
          {                             //  2007.04.26
          CLR                      PAUSE_qtr_sec

          IF FRENCH
                   "BROSSAGE"      PAUSE_one_sec

          ELSE_IF GERMAN
                   "BECKEN-"       PAUSE_3qtr_sec
               CLR "  REIN"        PAUSE_3qtr_sec

          ELSE_IF SPANISH
                   "FRIEGUE"       PAUSE_one_sec

          ELSE_IF PORTUGUESE
                   "ESFREGE"       PAUSE_one_sec

          ELSE_IF SWEDISH
                   "SKRUBB-"       PAUSE_3qtr_sec
               CLR "NING"          PAUSE_3qtr_sec

          ELSE_IF RUSSIAN
                   "\xCF\xCE\xD7\xC8\xD1\xD2\xC8\xCB"    PAUSE_half_sec  // + 1 more second below...

          ELSE
                   "SCRUB"         PAUSE_3qtr_sec
               CLR "VAT"           PAUSE_one_sec
          END_IF

          REPEAT_MSG

          END_MSG };

const char ask_scrub_complete_msg[] =
		{                             //  2007.04.26
		CLR

		IF FRENCH
		"BROSSAGE" PAUSE_one_sec
		CLR "TERMINE?"

		ELSE_IF GERMAN
		"BECKEN-" PAUSE_3qtr_sec
		CLR "  REIN" PAUSE_3qtr_sec
		CLR "FERTIG"

		ELSE_IF SPANISH
		"FRIEGUE" PAUSE_one_sec
		CLR "COMPLETO"

		ELSE_IF PORTUGUESE
		"ESFREGE" PAUSE_one_sec
		CLR "COMPLETO"

		ELSE_IF SWEDISH
		"SKRUBB-" PAUSE_3qtr_sec
		CLR "NING" PAUSE_3qtr_sec
		CLR "KLAR"

		ELSE_IF RUSSIAN
		"\xCE\xD7\xC8\xD1\xD2\xCA\xC0" PAUSE_half_sec  // + 1 more second below...
		CLR "\xC2\xC0\xCD\xCD\xDB" PAUSE_half_sec
		CLR "\xCE\xCA\xCE\xCD\xD7\xC5\xCD\xC0" PAUSE_half_sec

		ELSE
		"SCRUBVAT" PAUSE_one_sec
		CLR "COMPLETE"
		END_IF

		PAUSE_one_sec//  Common 1-second pause

		JUMP_TO_YES_NO

		END_MSG
		};

/* Not used. cjv.
const char ask_wash_vat_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"LAVAGE ?" PAUSE_one_and_half_sec

		ELSE_IF GERMAN
		"  ZIRKULIEREN?  " CLR PAUSE_qtr_sec    // ZIRKULIEREN == circulate...

			ELSE_IF SPANISH
			"LAVAR" PAUSE_one_sec
			CLR "TINA ?" PAUSE_one_sec

			ELSE_IF PORTUGUESE
			"LAVAGEM" PAUSE_one_and_half_sec

			ELSE_IF SWEDISH
			"SKOLJA" PAUSE_one_sec
			CLR " BAD ?" PAUSE_one_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD1\xCC\xDB\xC2\xCA\xC0" PAUSE_one_sec// "MOEM" = washing?
			CLR "\xCC\xC0\xD1\xCB\xCE\xCC" PAUSE_one_and_half_sec

			ELSE
			"WASH VAT" PAUSE_one_and_half_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char ask_wash_again_msg[] =
		{
		CLR

		IF FRENCH
		"LAVAGE" PAUSE_3qtr_sec
		CLR "ENCORE ?" PAUSE_one_sec

		ELSE_IF GERMAN
		"  ZIRKULIEREN WIEDERHOL?  " CLR PAUSE_qtr_sec

		ELSE_IF SPANISH
		" LAVAR" PAUSE_3qtr_sec
		CLR "OTRA VEZ" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		"LAVAGEM" PAUSE_3qtr_sec
		CLR "OUTRAVEZ" PAUSE_one_sec       //  Should be OUTRA VEZ (two words)

			ELSE_IF SWEDISH
			"SKOLJA" PAUSE_3qtr_sec
			CLR " IGEN ?" PAUSE_one_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC4\xCE\xCF\xCE\xCB\xCD\xC8\xD2" PAUSE_one_sec
			CLR "\xD1\xCC\xDB\xC2\xCA\xC0" PAUSE_one_sec
			CLR "\xCC\xC0\xD1\xCB\xCE\xCC" PAUSE_one_sec

			ELSE
			" WASH" PAUSE_3qtr_sec
			CLR " AGAIN ?" PAUSE_one_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};
*/

const char rinsing_msg[] =
		{                             //  2007.04.26
		IF RUSSIAN			// RUSSIAN UPDATED: 7/9/2013	RED
		"\xCE\xCF\xCE\xCB\xC0\xD1\xCA." PAUSE_one_sec
		CLR "\xCC\xC0\xD1\xCB\xCE\xCC"

		ELSE_IF SWEDISH
		" FYLLA BAD FOR TOMMA IGEN... "

		ELSE
		CLR PAUSE_qtr_sec

		IF FRENCH
		"RINCAGE"

		ELSE_IF GERMAN
		"AUSPULEN"

		ELSE_IF SPANISH
		"ENJUAGAR"

		ELSE_IF PORTUGUESE
		"ENXAGUAR"

		ELSE "RINSING"

		END_IF

		PAUSE_one_sec//  Common 1-second pause

		END_IF

		REPEAT_MSG
		};

const char ask_rinse_again_msg[] =
		{                             //  2007.04.26
		CLR

		IF FRENCH
		"RINCAGE" PAUSE_3qtr_sec
		CLR "ENCORE ?"

		ELSE_IF GERMAN
		"SPULEN" PAUSE_3qtr_sec
		CLR "WIEDERH?"                     //  Should be "WIEDERHOL"

		ELSE_IF SPANISH
		"ENJUAGAR" PAUSE_3qtr_sec
		CLR "OTRA VEZ"

		ELSE_IF PORTUGUESE
		"ENXAGUAR" PAUSE_3qtr_sec
		CLR "OUTRAVEZ"//  Should be OUTRA VEZ (two words)

		ELSE_IF SWEDISH
		"FYLLA" PAUSE_3qtr_sec
		CLR "BAD" PAUSE_3qtr_sec
		CLR "IGEN ?"

		ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
		"\xC4\xCE\xCF\xCE\xCB\xCD\xC8\xD2" PAUSE_3qtr_sec
		CLR "\xCE\xCF\xCE\xCB\xC0\xD1\xCA." PAUSE_3qtr_sec
		CLR "\xCC\xC0\xD1\xCB\xCE\xCC?"

		ELSE
		" RINSE" PAUSE_3qtr_sec
		CLR " AGAIN ?"
		END_IF

		PAUSE_one_sec//  Common 1-second pause

		JUMP_TO_YES_NO

		END_MSG
		};

/* Not used. cjv.
const char ask_polish_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"LUSTRAGE" PAUSE_one_and_half_sec
		CLR " OUI"

		ELSE_IF GERMAN
		"FETT" PAUSE_3qtr_sec
		CLR "POLIEREN" PAUSE_one_and_half_sec
		CLR " JA"

		ELSE_IF SPANISH
		"PULIR" PAUSE_one_and_half_sec
		CLR " SI"

		ELSE_IF PORTUGUESE
		"LUSTRADR" PAUSE_one_and_half_sec     //need to be LUSTRADOR....too long
			CLR " SIM"

			ELSE_IF SWEDISH
			"POLERA" PAUSE_one_and_half_sec
			CLR " JA"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xCE\xCB\xC8\xD0\xC2\xCA\xC0" PAUSE_3qtr_sec
			CLR "\xCC\xC0\xD1\xCB\xC0" PAUSE_one_and_half_sec
			CLR " \xC4\xC0"//  DA (da)

			ELSE
			CLR "POLISH" PAUSE_one_and_half_sec
			CLR " YES"
			END_IF

			PAUSE_two_sec//  Common pause for YES NO display...

			REPEAT_MSG
		};
*/

const char open_return_valve_to_polish_msg[] =
          	{
			IF RUSSIAN
			CLR "\xC6\xC5\xCB\xD2\xDB\xC9" PAUSE_one_sec
			CLR "\xCA\xD0\xC0\xCD" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2\xC0" PAUSE_one_sec
			CLR "  \xC3\xCE\xD0\xC8\xDD\xCE\xCD\xD2\xC0\xCB\xDC\xCD\xCE -" PAUSE_one_sec
			CLR "  \xCF\xCE\xCB\xC8\xD0\xCE\xC2\xCA\xC0" PAUSE_one_sec

			ELSE
			CLR "OPEN"      PAUSE_one_sec
			CLR "YELLOW"	PAUSE_one_sec
			CLR "RETURN"    PAUSE_one_sec
			CLR "VALVE TO"  PAUSE_one_sec
			CLR "POLISH"    PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec
			END_IF

			REPEAT_MSG
          	};

const char stop_polish_msg[] =
		{
		//  Allow 4 seconds for caller to display time remaining
			SET_SIGNAL s1
			CLR PAUSE_two_sec PAUSE_two_sec
			SET_SIGNAL s0

			CLR PAUSE_qtr_sec

		//  Now display the "STOP POLISH" message
			"  "//  Leading blanks -- common for all
			IF FRENCH
			"CESSEZ LUSTRAGE"

			ELSE_IF GERMAN
			"STOPP POLIEREN"

			ELSE_IF SPANISH
			"PARE PULIR"

			ELSE_IF PORTUGUESE
			"PARE LUSTRADOR"

			ELSE_IF SWEDISH
			"SLUTA POLERA"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xCE\xCB\xC8\xD0\xC2\xCA\xC0 \xD1\xD2\xCE\xCF"

			ELSE
			"STOP POLISH"

			END_IF
			"?   "//  Trailing blanks -- common for all

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

/* Not used. cjv.
const char ask_fill_vat_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"REMPLIR" PAUSE_one_sec
		CLR "CUVE ?" PAUSE_one_sec
		CLR " OUI"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_3qtr_sec
		CLR "WEITER" PAUSE_3qtr_sec
		CLR "AUFFUELL" PAUSE_one_sec
		CLR " JA"

		ELSE_IF SPANISH
		"LLENE" PAUSE_one_sec
		CLR "TINA ?" PAUSE_one_sec
		CLR " SI"

		ELSE_IF PORTUGUESE
		"ENCHA ?" PAUSE_one_and_half_sec         // "encha com o �leo" ==> "fill with oil"
			CLR " SIM"

			ELSE_IF SWEDISH
			"FYLL BAD" PAUSE_one_and_half_sec
			CLR " JA"

			ELSE_IF RUSSIAN
			"\xC7\xC0\xCB\xC8\xC2" PAUSE_one_sec
			CLR "\xCC\xC0\xD1\xCB\xC0?" PAUSE_one_sec
			CLR " \xC4\xC0"//  DA (da)

			ELSE
			"FILL VAT" PAUSE_one_and_half_sec
			CLR " YES"
			END_IF

			PAUSE_two_sec//  Common pause for "YES" display...

			REPEAT_MSG
		};
*/

// ---------------------------  D i s p o s e  -------------------------------

const char dispose_yes_no_msg[] =
		{                                  //  2007.04.26
		IF FRENCH
		CLR "VIDANGE?"

		ELSE_IF GERMAN
		CLR "FETT" PAUSE_3qtr_sec
		CLR "WECHSEL?"

		ELSE_IF SPANISH
		CLR "DESCARTE"

		ELSE_IF PORTUGUESE
		CLR "DISPONHA"

		ELSE_IF SWEDISH
		CLR "OLJE" PAUSE_3qtr_sec
		CLR "TOMNING?"

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/9/2013	RED
		CLR "\xD1\xCB\xC8\xC2 \xC4\xCB\xDF" PAUSE_3qtr_sec
		CLR "\xC7\xC0\xCC\xC5\xCD\xDB?"

		ELSE
		CLR "DISPOSE?"
		END_IF

		PAUSE_one_and_half_sec//  Common 1-1/2 second pause

		JUMP_TO_YES_NO

		END_MSG
		};

//  (I originally had "DRAIN VAT NOW? YES NO" but it sounds too much like a command
//   to drain the vat.  I am changing to "DRAIN VAT? YES NO" so that we get to the
//   YES/NO part quicker and it becomes more obvious that this is a question.)
/* Not used. cjv.
const char drain_vat_yes_no_msg[] =
		{
		CLR

		//  UP TO 8 CHARACTERS
			IF FRENCH
			"VIDANGE" PAUSE_3qtr_sec//  Babelfish:vidangez la cuve maintenant ?
			CLR "LA CUVE?" PAUSE_3qtr_sec

			ELSE_IF GERMAN
			"FETT" PAUSE_3qtr_sec// >>> NEED TO UPDATE
			CLR "ABLASS ?" PAUSE_3qtr_sec

			ELSE_IF SPANISH
			"DRENE" PAUSE_3qtr_sec
			CLR "TINA ?" PAUSE_3qtr_sec

			ELSE_IF PORTUGUESE
			"DRENO A" PAUSE_3qtr_sec//  >>> NEED TO UPDATE
			CLR "BANDEJA?" PAUSE_3qtr_sec

			ELSE_IF SWEDISH
			"TOM I" PAUSE_3qtr_sec//  >>> NEED TO UPDATE
			CLR "BALJAN" PAUSE_3qtr_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCE\xD2\xCA\xD0\xDB\xD2\xDC" PAUSE_3qtr_sec//  >>> NEED TO UPDATE
			CLR "\xD1\xCB\xC8\xC2?" PAUSE_one_sec

			// McDonald's doesnt currently have Greek.
			// ELSE_IF GREEK
			// ALPHA PI OMICRON SIGMA TAU RHO ALPHA GAMMA   PAUSE_3qtr_sec
			// CLR KAPPA ALPHA DELTA OMICRON UPSILON "?"        PAUSE_3qtr_sec

			ELSE
			" DRAIN" PAUSE_3qtr_sec
			CLR " VAT ?" PAUSE_3qtr_sec
			END_IF

			CLR PAUSE_qtr_sec

			JUMP_TO_YES_NO

			END_MSG
		};
*/

const char ask_shuttle_in_place_msg[] =
		{
		DO_QUERY_BEEPS

		CLR

		IF FRENCH
		"  DISPOSITIF  "   // scrolling
			CLR "VIDANGE" PAUSE_one_sec
			CLR "EN PLACE" PAUSE_one_sec

			ELSE_IF GERMAN
			"FETTWAGN" PAUSE_one_sec//  Should be "FETTWAGEN"
			CLR "IN POS ?" PAUSE_one_sec

			ELSE_IF SPANISH
			" EQUIPO" PAUSE_one_sec
			CLR "DESCARTE" PAUSE_one_sec
			CLR " LISTO ?" PAUSE_one_sec

			ELSE_IF SWEDISH
			"AR OLJE-" PAUSE_one_sec// AR OLJETOMNINGS ANORDNING I LAGE
			CLR "TOMNINGS" PAUSE_one_sec
			CLR "ANORDNNG" PAUSE_one_sec
			CLR "I LAGE ?" PAUSE_one_sec

			ELSE_IF RUSSIAN// RUSSIAN ADDED: 7/9/2013	RED
			"ODS \xC4\xCB\xDF" PAUSE_one_sec
			CLR "\xC4\xCB\xDF" PAUSE_3qtr_sec
			CLR "\xD1\xCB\xC8\xC2\xC0 \xCD\xC0" PAUSE_one_sec
			CLR "\xCC\xC5\xD1\xD2\xC5 ?" PAUSE_one_sec

			ELSE
			"   IS" PAUSE_3qtr_sec
			CLR "DISPOSAL" PAUSE_3qtr_sec
			CLR "  UNIT" PAUSE_3qtr_sec
			CLR "IN PLACE" PAUSE_one_sec
			END_IF

			CLR PAUSE_qtr_sec

			JUMP_TO_YES_NO

			END_MSG
		};

const char insert_shuttle_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"INSEREZ" PAUSE_one_sec
		CLR "  DISPOSITIF  "  // scrolling
			CLR "VIDANGE" PAUSE_one_sec

			ELSE_IF GERMAN
			"FETTWAGN" PAUSE_one_sec//  FETTWAGEN
			CLR "EINSETZN" PAUSE_one_sec//  EINSETZEN

			ELSE_IF SPANISH
			"INSERTE" PAUSE_one_sec
			CLR " EQUIPO" PAUSE_one_sec
			CLR "DESCARTE" PAUSE_one_sec

			ELSE_IF SWEDISH
			"SATT IN" PAUSE_one_sec
			CLR "OLJE" PAUSE_one_sec
			CLR "TOMNINGS" PAUSE_one_sec//  TOMMNINGS?
			CLR "ANORDNNG" PAUSE_one_sec//  ANORDNING

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD3\xD1\xD2\xC0\xCD\xCE\xC2\xC8" PAUSE_one_sec
			CLR "ODS" PAUSE_one_sec

			ELSE
			" INSERT" PAUSE_one_sec
			CLR "DISPOSAL" PAUSE_one_sec
			CLR "  UNIT" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char ask_clean_complete_msg[] =   //  (Used when disposing oil)
		{
		IF FRENCH
		CLR "NETTOYAG" PAUSE_one_sec
		CLR "TERMINE?" PAUSE_one_sec

		ELSE_IF GERMAN
		CLR "BECKEN-" PAUSE_3qtr_sec
		CLR "  REIN" PAUSE_3qtr_sec
		CLR "FERTIG?" PAUSE_one_sec

		ELSE_IF SPANISH
		CLR "LIMPIEZA" PAUSE_one_sec
		CLR "COMPLETA" PAUSE_one_sec

		ELSE_IF PORTUGUESE
		CLR "LIMPO " PAUSE_one_sec
		CLR "COMPLETO" PAUSE_one_sec

		ELSE_IF SWEDISH
		CLR "  RENGORNING  "
		CLR "KLAR" PAUSE_one_sec

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xD2\xD9\xC0\xD2\xC5\xCB\xDC\xCD" PAUSE_one_sec
			CLR "\xCE\xD7\xC8\xD1\xD2\xCA\xC0" PAUSE_one_sec
			CLR "\xC2\xC0\xCD\xCD\xDB" PAUSE_one_sec

			ELSE
			CLR "CLN VAT" PAUSE_one_sec
			CLR "COMPLETE" PAUSE_one_sec
			CLR "COMPLETE" PAUSE_one_sec
			CLR "CONFIRM" PAUSE_one_sec
			END_IF

			REPEAT_MSG	// rlh 04-17 JUMP_TO_YES_NO

			END_MSG
		};

const char dispose_manual_fill_msg[] =
		{
		IF FRENCH
		"  REMPLISSAGE MANUEL  "

		ELSE
		CLR PAUSE_qtr_sec

		IF GERMAN
		"BECKEN" PAUSE_one_sec
		CLR "MANUELL" PAUSE_one_sec
		CLR "FUELLEN"

		ELSE_IF SPANISH
		"LLENE" PAUSE_one_sec
		CLR "TINA" PAUSE_one_sec
		CLR "MANUAL"

		ELSE_IF SWEDISH
		"FYLL" PAUSE_one_sec
		CLR "OLJEBDET" PAUSE_one_and_half_sec       //  OLJEBADET
			CLR "MANUELLT"

			ELSE_IF RUSSIAN
			CLR "\xC7\xC0\xCB\xC8\xC2" PAUSE_one_sec
			CLR "\xC2\xD0\xD3\xD7\xCD\xD3\xDE"

			ELSE
			"MANUAL" PAUSE_one_and_half_sec
			CLR "FILL POT"
			END_IF

			PAUSE_one_and_half_sec//  common 1-1/2 second pause
			END_IF

			REPEAT_MSG
		};

// ========  D R A I N   T O   P A N ,   F I L L   F R O M   P A N ,   B U L K  =========

const char drain_to_pan_yes_no_msg[] =
		{
		CLR

		IF FRENCH
		"VIDER"

		ELSE_IF GERMAN
		"FETT" PAUSE_3qtr_sec
		CLR "ABLASS"

		ELSE_IF SPANISH
		"DRENE A" PAUSE_one_sec
		CLR "BANDEJA"

		ELSE_IF PORTUGUESE
		"DRENO"

		ELSE_IF SWEDISH
		"TOM I" PAUSE_3qtr_sec
		CLR "PANNAN"

		ELSE_IF RUSSIAN
		"\xD1\xCB\xC8\xC2 \xC2" PAUSE_one_sec
		CLR "\xCF\xCE\xC4\xC4\xCE\xCD" PAUSE_one_sec

		ELSE
		"DRAIN" PAUSE_3qtr_sec
		CLR "TO PAN"
		END_IF

		PAUSE_one_sec       //  Common 1-second pause

			JUMP_TO_YES_NO

			END_MSG
		};

const char fill_from_pan_yes_no_msg[] =
		{
		CLR

		IF FRENCH
		"REMPLI" PAUSE_3qtr_sec
		CLR "DEPUIS" PAUSE_3qtr_sec
		CLR "BAC ?"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_3qtr_sec
		CLR "FUELLEN" PAUSE_3qtr_sec
		CLR "AUS" PAUSE_3qtr_sec
		CLR "FILTRWAN"

		ELSE_IF SPANISH
		"LLENE" PAUSE_3qtr_sec
		CLR "TINA" PAUSE_3qtr_sec
		CLR "DESDE" PAUSE_3qtr_sec
		CLR "BANDEJA"

		ELSE_IF PORTUGUESE
		"ENCHA" PAUSE_3qtr_sec
		CLR "POT DE" PAUSE_3qtr_sec
		CLR "BANDEJA"

		ELSE_IF SWEDISH
		"FYLL" PAUSE_3qtr_sec       //  fyll olja fran pannan
			CLR "OLJA" PAUSE_3qtr_sec
			CLR "FRAN" PAUSE_3qtr_sec
			CLR "PANNAN"

			ELSE_IF RUSSIAN
			"\xC7\xC0\xCB\xC8\xC2 \xC8\xC7" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xC4\xCE\xCD\xC0"

			ELSE
			"FILL POT" PAUSE_3qtr_sec
			CLR " FROM" PAUSE_3qtr_sec
			CLR "DRN PAN"

			END_IF

			PAUSE_one_sec//  Common 1-second pause

			JUMP_TO_YES_NO

			END_MSG
		};

/* Not used. cjv.
const char fill_from_bulk_yes_no_msg[] =
		{
		CLR

		IF FRENCH
		"REMPLIR" PAUSE_3qtr_sec
		CLR "DEPUIS" PAUSE_3qtr_sec
		CLR "BULK"

		ELSE_IF GERMAN
		"BECKEN" PAUSE_3qtr_sec
		CLR "FUELLEN" PAUSE_3qtr_sec
		CLR "AUS TANK"

		ELSE_IF SPANISH
		"LLENE" PAUSE_3qtr_sec
		CLR "DESDE" PAUSE_3qtr_sec
		CLR "BULK"

		ELSE_IF PORTUGUESE
		"ENCHA" PAUSE_3qtr_sec
		CLR "POT DE" PAUSE_3qtr_sec
		CLR "VOLUME"

		ELSE_IF SWEDISH
		"FYLLOLJA" PAUSE_one_sec
		CLR "FRAN" PAUSE_3qtr_sec
		CLR "BULK"

		ELSE_IF RUSSIAN
		"\xC7\xC0\xCB\xC8\xC2 \xC8\xC7" PAUSE_one_sec
		CLR "\xD6\xC8\xD1\xD2\xC5\xD0\xCD\xDB"

		ELSE
		"FILL POT" PAUSE_3qtr_sec
		CLR " FROM" PAUSE_3qtr_sec
		CLR " BULK"

		END_IF

		PAUSE_one_sec       //  Common 1-second pause

			JUMP_TO_YES_NO

			END_MSG
		};

const char filling_stop_msg[] =
		{
		CLR PAUSE_qtr_sec

		//  Scrolling messages...
			IF FRENCH
			"  REMPLISSAGE  "

			ELSE_IF GERMAN
			"   FUELLHOHE  "

			ELSE_IF PORTUGUESE
			"  ENCHIMENTO  "

			ELSE
			IF SPANISH
			"LLENANDO"

			ELSE_IF SWEDISH
			"FYLL BAD"

			ELSE_IF RUSSIAN// RUSSIAN ADDEd: 7/11/2013	RED
			"\xCD\xC0\xCF\xCE\xCB\xCD-\xC5"

			ELSE "FILLING"

			END_IF

			PAUSE_two_sec

			END_IF

			CLR PAUSE_qtr_sec

			//  S T O P ?  (static)  // (some of these might mean QUIT...)
			IF FRENCH
			"STOPPE ?"

			ELSE_IF GERMAN
			"STOPP ?"

			ELSE_IF SPANISH
			"PARAR ?"

			ELSE_IF PORTUGUESE
			"PARADO?"

			ELSE_IF SWEDISH
			"STANNA ?"

			ELSE_IF RUSSIAN
			"\xD1\xD2\xCE\xCF ?"

			ELSE
			"STOP?"
			END_IF

			//  Common pause for "STOP"
			PAUSE_two_sec

			REPEAT_MSG
		};
*/

// ===============================  D E E P   C L E A N  ================================

const char deep_clean_msg[] =
		{
		IF FRENCH
		CLR "NETTOYER" PAUSE_one_sec
		CLR " A FOND" PAUSE_one_sec
		CLR PAUSE_qtr_sec

		ELSE_IF GERMAN
		CLR "AUSKOCHN" PAUSE_two_sec

		ELSE_IF SPANISH
		CLR "LIMPIEZA" PAUSE_one_sec
		CLR "A FONDO" PAUSE_one_sec
		CLR PAUSE_qtr_sec

		ELSE_IF PORTUGUESE
		CLR "FERVER" PAUSE_two_sec

		ELSE_IF GERMAN
		CLR "AUSK" PAUSE_two_sec

		ELSE_IF SWEDISH
		CLR "DJUP" PAUSE_3qtr_sec       //  djup rengoring
			CLR "RENGORNG" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE_IF RUSSIAN
			"\xC1\xCE\xCB\xDC\xD8\xC0\xDF" PAUSE_one_sec
			CLR "\xD7\xC8\xD1\xD2\xCA\xC0" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE
			CLR "DEEP CLN" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char deep_clean_left_right_msg[] =
		{                                  //  2007.04.26
		IF FRENCH
		CLR " G OU D"

		ELSE_IF GERMAN
		CLR "  L   R"

		ELSE_IF SPANISH
		CLR "IZQ DER"

		ELSE_IF PORTUGUESE
		CLR "LEFTRGHT"

		ELSE_IF SWEDISH
		CLR "VA  HO"

		ELSE_IF RUSSIAN
		CLR "\xCB\xC5\xC2 \xCF\xD0\xC0\xC2"

		ELSE
		CLR "LEFTRGHT"
		END_IF

		PAUSE_two_sec

		END_MSG
		};

const char deep_clean_cant_activate_msg[] =
		{
		IF FRENCH
		CLR "  IMPOSSIBLE  "     // scrolling

			ELSE_IF GERMAN
			CLR "  GEHT NICHT   "// scrolling

			ELSE_IF SPANISH
			CLR "NO PUEDE" PAUSE_two_sec

			ELSE_IF SWEDISH
			CLR "KAN INTE" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			CLR "\xCD\xC5\xCB\xDC\xC7\xDF" PAUSE_two_sec
			ELSE
			CLR "CAN'T" PAUSE_two_sec
			END_IF

			END_MSG
		};

const char clean_out_oil_removed_yes_no_msg[] =
		{                             //  2007.04.26
		CLR

		IF FRENCH
		"CUVE" PAUSE_one_sec
		CLR "VIDE ?" PAUSE_one_sec

		ELSE_IF GERMAN
		"FETT" PAUSE_one_sec
		CLR "ENTFERN?" PAUSE_one_sec

		ELSE_IF SPANISH
		"ACEITE" PAUSE_one_sec
		CLR "REMOVIDO" PAUSE_one_and_half_sec

		ELSE_IF PORTUGUESE
		"VAZIO ?" PAUSE_one_and_half_sec

		ELSE_IF SWEDISH
		"AR OLJA" PAUSE_one_sec
		CLR "TOMD ?" PAUSE_one_and_half_sec

		ELSE_IF RUSSIAN
		" \xCC\xC0\xD1\xCB\xCE" PAUSE_one_sec
		CLR " \xD1\xCB\xC8\xD2\xCE" PAUSE_one_sec

		ELSE
		"OIL RMVD" PAUSE_one_and_half_sec
		END_IF

		JUMP_TO_YES_NO

		END_MSG
		};

//  Boil-out shares a lot of the "dispose" msgs (to drain vat, refill, etc.)

const char clean_out_ask_solution_added_msg[] =
		{
		//  Scrolling messages first -- continuous scrolling
			IF FRENCH
			"  EAU SAVONNEUSE MISE   "// scrolling

			ELSE
			CLR
			IF GERMAN
			"REINIGER" PAUSE_one_sec
			CLR "EINFULL"

			ELSE_IF SPANISH
			"SOLUCION" PAUSE_one_sec
			CLR "AGREGADA"

			ELSE_IF SWEDISH
			"RENGORNG" PAUSE_one_sec// rengorings losning pafylld?
			CLR "LOSNING" PAUSE_one_sec
			CLR "PAFYLLD?"

			ELSE_IF RUSSIAN
			"\xD0\xC0\xD1\xD2\xC2\xCE\xD0" PAUSE_one_sec
			CLR "\xC4\xCE\xC1\xC0\xC2\xCB\xCD?"

			ELSE
			"SOLUTION" PAUSE_one_sec
			CLR " ADDED?"
			END_IF

			PAUSE_one_sec

			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char clean_out_ask_start_clean_msg[] =
		{
		IF FRENCH
		"  COMMENCER NETTOYAGE ?  "  // Scrolling
			CLR PAUSE_eighth_sec

			ELSE
			CLR
			IF GERMAN
			"START" PAUSE_3qtr_sec
			CLR "REIN ?"

			ELSE_IF SWEDISH
			"STARTA" PAUSE_one_sec
			CLR "RENGORNG"

			ELSE_IF RUSSIAN
			" \xCD\xC0\xD7\xC0\xD2\xDC" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xCE\xC3\xD0\xC5\xC2"

			ELSE
			" START" PAUSE_3qtr_sec
			CLR " CLEAN"
			END_IF

			PAUSE_one_sec//  Common 1-second pause

			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char clean_out_ask_quit_msg[] =
		{
		CLR

		//  NOTE: Not continuous scroll -- alternates with "YES NO"
			IF SWEDISH
			"  SLUTA DJUPRENGORING ?  "

			ELSE
			IF FRENCH
			"QUITTER" PAUSE_one_sec
			CLR "NETTOYAG"

			ELSE_IF GERMAN
			"BEENDEN" PAUSE_one_sec
			CLR "AUSKOCH"

			ELSE_IF SPANISH
			"PARE" PAUSE_one_sec
			CLR "LIMPIEZA"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xD0\xC5\xD0\xC2\xC0\xD2\xDC" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xCE\xC3\xD0\xC5\xC2" PAUSE_one_sec
			CLR "\xC4\xC0 \xCD\xC5\xD2"

			ELSE
			"QUIT" PAUSE_one_sec
			CLR "DEEP CLN"
			END_IF

			PAUSE_one_sec//  Common one-second pause

			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char clean_out_cleaning_msg[] =
		{
		//  Alternates with the time remaining display.

		//  Allow 4 seconds for caller to display time remaining
			SET_SIGNAL s1
			CLR PAUSE_two_sec PAUSE_two_sec
			SET_SIGNAL s0

			CLR PAUSE_qtr_sec

		//  Scrolling messages are timed by content length.
		//  Static messages require a specific pause delay.
			IF FRENCH
			"  NETTOYAGE...  "

			ELSE_IF GERMAN
			"REINIG" PAUSE_two_sec

			ELSE_IF SPANISH
			"  LIMPIANDO...  "

			ELSE_IF SWEDISH
			"  RENGORING...  "

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xCE\xC4\xCE\xC3\xD0\xC5\xC2" PAUSE_two_sec

			ELSE
			"CLEANING" PAUSE_two_sec
			END_IF

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};

const char clean_out_cleaning_done_msg[] =
		{
		//  Note: Caller displays this as a 2hz blinking message -- only on for 1/4 sec
			CLR

			IF FRENCH
			"* FIN *"

			ELSE_IF GERMAN
			"REINFERT"

			ELSE_IF SPANISH
			"COMPLETA"

			ELSE_IF SWEDISH
			"*FARDIG*"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCF\xCE\xC4\xCE\xC3\xD0\xC5\xC2" PAUSE_one_sec
			CLR "\xC7\xC0\xCA\xCE\xCD\xD7\xC5\xCD" PAUSE_one_sec

			ELSE
			"CLN DONE"
			END_IF

			END_MSG
		};

const char clean_out_remove_solution_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"VIDER" PAUSE_one_sec
		CLR "LA CUVE"

		ELSE_IF GERMAN
		"ENTFERNN" PAUSE_one_sec
		CLR "REINIGER" PAUSE_one_sec
		CLR "AUS" PAUSE_3qtr_sec
		CLR "BECKEN"

		ELSE_IF SPANISH
		"REMUEVA" PAUSE_one_sec
		CLR "SOLUCION" PAUSE_one_sec
		CLR "DE TINA"

		ELSE_IF SWEDISH
		"TOM" PAUSE_one_sec
		CLR "LOSNING" PAUSE_one_sec
		CLR "FRAN BAD"

		ELSE_IF RUSSIAN
		"\xD3\xC4\xC0\xCB\xC8\xD2\xC5" PAUSE_one_sec
		CLR "\xD0\xC0\xD1\xD2\xC2\xCE\xD0" PAUSE_one_sec
		CLR "\xC8\xC7 \xC2\xC0\xCD\xCD\xDB"

		ELSE
		"REMOVE" PAUSE_one_sec
		CLR "SOLUTION" PAUSE_one_sec
		CLR "FROM VAT"
		END_IF

		PAUSE_one_and_half_sec   //  Common 1-1/2 second pause

			REPEAT_MSG
		};

const char clean_out_rinse_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"RINCER" PAUSE_one_sec
		CLR "LA CUVE" PAUSE_one_sec

		ELSE_IF GERMAN
		"BECKEN" PAUSE_one_sec
		CLR "SPUELEN" PAUSE_one_sec

		ELSE_IF SPANISH
		"ENJUAGUE" PAUSE_one_sec
		CLR "  TINA" PAUSE_one_sec

		ELSE_IF SWEDISH
		" SKOLJ" PAUSE_one_sec
		CLR "  BAD" PAUSE_one_sec

		ELSE_IF RUSSIAN		// RUSSIAN UPDATED: 7/9/2013	RED
			"\xD1\xCF\xCE\xCB\xCE\xD1-" PAUSE_one_sec
			CLR "\xCD\xD3\xD2\xDC" PAUSE_one_sec
			CLR "\xD7\xC8\xD1\xD2\xCE\xC9" PAUSE_one_sec
			CLR "\xC2\xCE\xC4\xCE\xC9" PAUSE_one_sec

			ELSE
			" RINSE" PAUSE_one_sec
			CLR "  VAT" PAUSE_one_sec

			END_IF

			REPEAT_MSG
		};

const char clean_out_ask_rinse_complete_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"RINCAGE" PAUSE_one_sec
		CLR "TERMINE?" PAUSE_one_sec

		ELSE_IF GERMAN
		"SPUELEN" PAUSE_one_sec
		CLR "FERTIG ?" PAUSE_one_sec

		ELSE_IF SPANISH
		"ENJUAGUE" PAUSE_one_sec
		CLR "COMPLETO" PAUSE_one_sec

		ELSE_IF SWEDISH
		"RENGORNG" PAUSE_one_sec
		CLR "FARDIG ?" PAUSE_one_sec

		ELSE_IF RUSSIAN			// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCE\xCF\xCE\xCB\xD1\xCA-\xC5" PAUSE_one_sec
			CLR "\xCA\xCE\xCD\xC5\xD6" PAUSE_one_sec

			ELSE
			" RINSE" PAUSE_one_sec
			CLR "COMPLETE" PAUSE_one_sec
			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

const char ask_vat_dry_msg[] =
		{
		CLR PAUSE_qtr_sec

		IF FRENCH
		"CUVE" PAUSE_3qtr_sec
		CLR "SECHE ?" PAUSE_3qtr_sec

		ELSE_IF GERMAN
		"BECKEN" PAUSE_3qtr_sec
		CLR "TROCK ?" PAUSE_3qtr_sec

		ELSE_IF SPANISH
		"TINA" PAUSE_3qtr_sec
		CLR "SECA ?" PAUSE_3qtr_sec

		ELSE_IF SWEDISH
		"  BAD URTORKAT ?  "
		CLR PAUSE_qtr_sec

		ELSE_IF RUSSIAN		// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC2\xDB\xD2\xC5\xD0\xC5\xD2\xDC" PAUSE_one_sec
			CLR "\xCD\xC0\xD1\xD3\xD5\xCE ?" PAUSE_one_sec

			ELSE
			CLR "VAT DRY?" PAUSE_one_and_half_sec

			END_IF

			JUMP_TO_YES_NO

			END_MSG
		};

/* Not used. cjv.
const char clean_out_purge_port_msg[] =
		{
		CLR PAUSE_qtr_sec

		// >>> NEED TRANSLATIONS, BETTER WORDING!!!
			IF FRENCH//  From Jean Paul Zajda 2009.03.20
			CLR "VIDER" PAUSE_one_sec
			CLR "L'EAU" PAUSE_one_sec
			CLR " SAVONNEUSE  "
			CLR PAUSE_qtr_sec
			CLR "DU" PAUSE_3qtr_sec
			CLR "CIRCUIT" PAUSE_two_sec

			ELSE_IF GERMAN//  Matthias Hartmann 2009.04.01
			CLR "WASSER" PAUSE_one_sec
			CLR " ENTFERNEN  "
			CLR PAUSE_qtr_sec
			"AUS OIL-" PAUSE_one_and_half_sec
			CLR "-LEITUNG" PAUSE_one_and_half_sec

			ELSE_IF SPANISH//  From JP Perdomo 2009.03.16
			CLR "SACAR" PAUSE_one_sec
			CLR "AGUA DE" PAUSE_one_sec
			CLR "TUBERIA" PAUSE_one_sec
			CLR "ACEITE" PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec

			ELSE_IF RUSSIAN
			"\xD3\xC4\xC0\xCB\xC8\xD2\xC5" PAUSE_one_sec
			CLR "\xD0\xC0\xD1\xD2\xC2\xCE\xD0" PAUSE_one_sec
			CLR "\xC8\xC7 \xCC\xC0\xD1\xCB\xCE" PAUSE_one_sec
			CLR "\xCF\xD0\xCE\xC2\xCE\xC4\xC0" PAUSE_one_sec
			CLR PAUSE_qtr_sec

			ELSE
			CLR "CLEAR" PAUSE_one_sec
			CLR "SOLUTION" PAUSE_one_sec
			CLR "FROM OIL" PAUSE_one_sec
			CLR "LINES" PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec

			END_IF

			CLR PAUSE_qtr_sec

			REPEAT_MSG
		};
*/

/*  --------------------------  E R R O R   M E S S A G E S  --------------------------  */

//  They start with the QTR SEC PAUSE at the *beginning* of the message rather than
//  at the end because it looks better when we are displaying a message in -OFF- mode.
const char cpu_too_hot_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		CLR "E-4" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"COMPUTER" PAUSE_3qtr_sec
		CLR "EN SUR" PAUSE_3qtr_sec
		CLR "CHAUFFE"

		ELSE_IF GERMAN
		"CPU" PAUSE_3qtr_sec
		CLR "ZU HEISS"

		ELSE_IF SPANISH
		"CPU" PAUSE_3qtr_sec
		CLR "MUY" PAUSE_3qtr_sec
		CLR "CALIENTE"

		ELSE_IF SWEDISH
		"DATOR" PAUSE_3qtr_sec
		CLR "FOR HET" PAUSE_half_sec      // + 1-second more

			ELSE_IF RUSSIAN
			"\xCF\xC5\xD0\xC5\xC3\xD0\xC5\xC2" PAUSE_one_sec
			CLR "\xCF\xCB\xC0\xD2\xDB" PAUSE_one_sec

			ELSE
			"CPU" PAUSE_3qtr_sec
			CLR "TOO" PAUSE_3qtr_sec
			CLR "HOT"
			END_IF

			PAUSE_one_sec//  Common 1-second pause

			REPEAT_MSG
		};

const char oil_tmp_too_hot_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		CLR "E-5" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"LIMITE" PAUSE_3qtr_sec
		CLR "HAUTE 1" PAUSE_one_sec

		ELSE_IF GERMAN
		"HEISS" PAUSE_one_sec
		CLR "HL-1" PAUSE_one_sec

		ELSE_IF SPANISH
		"ACEITE" PAUSE_3qtr_sec
		CLR "MUY" PAUSE_3qtr_sec
		CLR "CALIENTE" PAUSE_one_sec

		ELSE_IF SWEDISH
		"HET" PAUSE_two_sec

		ELSE_IF RUSSIAN
		"\xCF\xC5\xD0\xC5\xC3\xD0\xC5\xC2" PAUSE_one_sec
		CLR "\xCC\xC0\xD1\xCB\xC0" PAUSE_one_sec

		ELSE
		"HOT" PAUSE_two_sec
		END_IF

		CLR PAUSE_qtr_sec "HI-1/" SUB_0 SUB_1 SUB_2 PAUSE_two_sec

		REPEAT_MSG
		};

const char oil_tmp_sensor_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		CLR "E-6" SUB_0 PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"PANNE DE" PAUSE_one_sec
		CLR "LA SONDE"

		ELSE_IF GERMAN
		"FUEHLER" PAUSE_3qtr_sec
		CLR "DEFEKT"

		ELSE_IF SPANISH
		"FALLA" PAUSE_3qtr_sec
		CLR "SONDA" PAUSE_3qtr_sec
		CLR "TEMP"

		ELSE_IF PORTUGUESE
		"OLEO" PAUSE_3qtr_sec
		CLR "TEMP" PAUSE_3qtr_sec
		CLR "SENSOR" PAUSE_3qtr_sec
		CLR "PROBLEMA"

		ELSE_IF SWEDISH
		"PROBE" PAUSE_3qtr_sec
		CLR "FEL"

		ELSE_IF RUSSIAN
		"\xD1\xC1\xCE\xC9" PAUSE_one_sec
		CLR "\xC4\xC0\xD2\xD7\xC8\xCA\xC0" PAUSE_one_sec
		CLR "\xD2\xC5\xCC\xCF-\xD0\xDB" PAUSE_one_sec

		ELSE
		CLR "PROBE" PAUSE_3qtr_sec
		CLR "FAILURE"
		END_IF

		PAUSE_one_sec       //  Common 1-second pause

			REPEAT_MSG
		};

const char mech_high_limit_error_gas_msg[] =
		{
		CLR PAUSE_qtr_sec
		"E-10 " SUB_0 PAUSE_two_sec

		CLR PAUSE_qtr_sec

		IF FRENCH
		"LIMITE" PAUSE_one_sec
		CLR "HAUTE 2" PAUSE_one_sec
		CLR "ATTEINTE" PAUSE_two_sec
		CLR PAUSE_qtr_sec
		"RESET" PAUSE_3qtr_sec
		CLR "MANUAL" PAUSE_one_sec

		ELSE_IF GERMAN
		"   HL-II AUSGELOST   "
		CLR PAUSE_qtr_sec
		"RESET" PAUSE_one_sec
		CLR "MANUELL" PAUSE_one_sec

		ELSE_IF SPANISH
		"HI LIMIT" PAUSE_one_sec
		CLR "ACTIVO" PAUSE_two_sec
		CLR PAUSE_qtr_sec
		"  RESET MANUALMENTE  "   // scrolling

			ELSE_IF SWEDISH
			"HI-2" PAUSE_one_sec
			CLR "UTLOST" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  MANUEL ATERSTALLNING  "// scrolling

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/11/2013	RED
			"\xCF\xCE\xCC\xCE\xD9\xDC" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"\xD1\xD0\xC0\xC1\xCE\xD2\xC0\xCB" PAUSE_3qtr_sec
			CLR "\xCF\xD0\xC5\xC4\xC5\xCB-\xCA" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xD1\xC1\xD0\xCE\xD1" PAUSE_3qtr_sec
			CLR "\xC2\xD0\xD3\xD7\xCD\xD3\xDE" PAUSE_one_sec

			ELSE
			"HELP" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"HI LIMIT" PAUSE_3qtr_sec
			CLR "TRIPPED" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"MANUAL" PAUSE_3qtr_sec
			CLR "RESET" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char mech_high_limit_error_elec_s100_msg[] =
		{
		//  Series 100 fryers have the high limit resets in the element rotation hubs
			CLR PAUSE_qtr_sec
			"E-10 " SUB_0 PAUSE_two_sec

			CLR PAUSE_qtr_sec

			IF FRENCH
			"LIMITE" PAUSE_one_sec
			CLR "HAUTE 2" PAUSE_one_sec
			CLR "ATTEINTE" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  RESISTANCE INACTIVE  "// scrolling
			CLR PAUSE_qtr_sec
			"RESET" PAUSE_3qtr_sec
			CLR "MANUEL" PAUSE_one_sec

			ELSE_IF GERMAN
			"   HL-II AUSGELOST   "
			CLR PAUSE_qtr_sec
			"RESET" PAUSE_one_sec
			CLR "MANUELL" PAUSE_one_sec

			ELSE_IF SPANISH
			"HI LIMIT" PAUSE_one_sec
			CLR "ACTIVO" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  RESET MANUALMENTE  "// scrolling

			ELSE_IF SWEDISH
			"HI-2" PAUSE_one_sec
			CLR "UTLOST" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  MANUEL ATERSTALLNING I HUB  "// scrolling

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/11/2013	RED
			"\xCF\xCE\xCC\xCE\xD9\xDC" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"\xD1\xD0\xC0\xC1\xCE\xD2\xC0\xCB" PAUSE_3qtr_sec
			CLR "\xCF\xD0\xC5\xC4\xC5\xCB-\xCA" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xD1\xC1\xD0\xCE\xD1" PAUSE_3qtr_sec
			CLR "\xC2\xD0\xD3\xD7\xCD\xD3\xDE" PAUSE_3qtr_sec
			CLR "\xCD\xC0 \xC2\xD2\xCB\xCA\xC5" PAUSE_one_sec

			ELSE
			"HELP" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"HI LIMIT" PAUSE_3qtr_sec
			CLR "TRIPPED" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"MANUAL" PAUSE_3qtr_sec
			CLR "RESET" PAUSE_one_sec
			CLR "IN HUB" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

/* Not used. cjv.
const char mech_high_limit_error_elec_s200_msg[] =
		{
		//  Series 200 fryers have the high limit resets in a panel near the JIB
			CLR PAUSE_qtr_sec
			"E-10 " SUB_0 PAUSE_two_sec

			CLR PAUSE_qtr_sec

			IF FRENCH
			"LIMITE" PAUSE_one_sec
			CLR "HAUTE 2" PAUSE_one_sec
			CLR "ATTEINTE" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  RESISTANCE INACTIVE  "// scrolling
			CLR PAUSE_qtr_sec
			"RESET" PAUSE_3qtr_sec
			CLR "MANUEL" PAUSE_one_sec

			ELSE_IF GERMAN
			"   HL-II AUSGELOST   "
			CLR PAUSE_qtr_sec
			"RESET" PAUSE_one_sec
			CLR "MANUELL" PAUSE_one_sec

			ELSE_IF SPANISH
			"HI LIMIT" PAUSE_one_sec
			CLR "ACTIVO" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  RESET MANUALMENTE CERCA JIB  "// scrolling

			ELSE_IF SWEDISH
			"HI-2" PAUSE_one_sec
			CLR "UTLOST" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"  MANUEL ATERSTALLNING  "// scrolling

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/11/2013	RED
			"\xCF\xCE\xCC\xCE\xD9\xDC" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"\xD1\xD0\xC0\xC1\xCE\xD2\xC0\xCB" PAUSE_3qtr_sec
			CLR "\xCF\xD0\xC5\xC4\xC5\xCB-\xCA" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xD1\xC1\xD0\xCE\xD1" PAUSE_3qtr_sec
			CLR "\xC2\xD0\xD3\xD7\xCD\xD3\xDE" PAUSE_one_sec
			CLR "\xD3 JIB\xE0" PAUSE_one_sec

			ELSE
			"HELP" PAUSE_one_sec
			CLR "HI-2" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			"HI LIMIT" PAUSE_3qtr_sec
			CLR "TRIPPED" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"MANUAL" PAUSE_3qtr_sec
			CLR "RESET" PAUSE_one_sec
			CLR "NEAR JIB" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};
*/

const char fan_sw_stuck_closed_error_msg[] =
		{
		// >>> >>> NEED TRANSLATIONS

			CLR PAUSE_qtr_sec
			CLR "E-20A" PAUSE_two_sec
			CLR PAUSE_qtr_sec

			IF GERMAN
			"VENT" PAUSE_one_sec
			CLR "SENSOR" PAUSE_one_sec
			CLR "FEHLER" PAUSE_one_and_half_sec

			ELSE_IF SPANISH
			"SWITCH" PAUSE_3qtr_sec//  JP Perdomo 2009.09.23
			CLR "DE VACIO" PAUSE_3qtr_sec
			CLR "ESTA" PAUSE_3qtr_sec
			CLR "PEGADO" PAUSE_two_sec

			ELSE_IF RUSSIAN
			"\xC4\xC0\xD2\xD7\xC8\xCA" PAUSE_one_sec
			CLR "\xC2\xC5\xCD-\xD0\xC0" PAUSE_one_sec
			CLR "\xC7\xC0\xCC\xCA\xCD\xD3\xD2" PAUSE_one_sec

			ELSE
			"FAN" PAUSE_one_sec
			CLR "SENSOR" PAUSE_one_sec
			CLR "STUCK ON" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char no_draft_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		CLR "E-20B" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"  VERIF VENTILATEUR  "   // scrolling

			ELSE_IF GERMAN
			"VENTILAT" PAUSE_one_sec
			CLR "PRUEFEN" PAUSE_one_sec

			ELSE_IF SPANISH
			"REVISE" PAUSE_3qtr_sec
			CLR "VENTILDR" PAUSE_one_sec
			CLR "Y SWITCH" PAUSE_one_sec
			CLR "PRESION" PAUSE_one_sec

			ELSE_IF SWEDISH
			"INGET" PAUSE_3qtr_sec
			CLR "VENT" PAUSE_3qtr_sec
			CLR "FLODE" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "  KONTROLLERA VENTILATION  "

			ELSE_IF RUSSIAN
			"\xCD\xC5\xD2 \xD2\xDF\xC3\xC8" PAUSE_one_sec
			CLR "\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_one_sec
			CLR "\xC2\xC5\xCD-\xD0" PAUSE_one_sec

			ELSE
			"NO DRAFT" PAUSE_two_sec
			CLR "CHECK" PAUSE_one_sec
			CLR "FAN" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char ignition_failure_error_msg[] =
		{
		// >>> NEED TRANSLATIONS FOR "CHECK GAS SUPPLY"

			CLR PAUSE_qtr_sec
			CLR "E-20D" PAUSE_two_sec
			CLR PAUSE_qtr_sec

			IF FRENCH
			"PANNE" PAUSE_one_sec
			CLR "ALLUMAGE" PAUSE_one_sec

			ELSE_IF GERMAN
			"ZUEND" PAUSE_one_sec
			CLR "DEFEKT" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "PRUEFEN" PAUSE_one_sec
			CLR "GASVER-" PAUSE_one_sec// "pruefen gasversorgung" = my guess at "examine gas supply"
			CLR " SORGUNG" PAUSE_one_sec

			ELSE_IF SPANISH
			"FALLA" PAUSE_one_sec
			CLR "IGNICION" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "REVISE" PAUSE_one_sec//  2009.09.23 JP Perdomo
			CLR "SI HAY" PAUSE_one_sec
			CLR "GAS" PAUSE_two_sec

			ELSE_IF SWEDISH
			"START" PAUSE_one_sec
			CLR "FEL" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xD1\xC1\xCE\xC9" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xC6\xC8\xC3\xC0" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xC0\xD7\xD3" PAUSE_one_sec
			CLR "\xC3\xC0\xC7\xC0" PAUSE_one_sec

			ELSE
			"IGNITION" PAUSE_one_sec
			CLR "FAILURE" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "CHECK" PAUSE_one_sec
			CLR "GAS" PAUSE_one_sec
			CLR "SUPPLY" PAUSE_two_sec

			END_IF

			REPEAT_MSG
		};

const char recovery_fault_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		CLR "E-21" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"TEMPS" PAUSE_3qtr_sec
		CLR "DE RECUP" PAUSE_3qtr_sec
		CLR "TROP" PAUSE_3qtr_sec
		CLR "LONG" PAUSE_one_sec

		ELSE_IF GERMAN
		"FEHLER" PAUSE_3qtr_sec
		CLR "AUFHEIZ" PAUSE_one_sec

		ELSE_IF SPANISH
		"  FALLA RECUPERACION  "   // scrolling

			ELSE_IF SWEDISH
			"  ATERHAMTNINGS FEL  "// scrolling

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xC2\xD0\xC5\xCC\xDF" PAUSE_one_sec
			CLR "\xC2\xCE\xD1\xD1\xD2\xC0\xCD." PAUSE_one_sec
			CLR "\xCF\xD0\xC5\xC2\xDB\xD8\xC5\xCD" PAUSE_one_sec

			ELSE
			"RECOVERY" PAUSE_one_sec
			CLR "FAULT" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char recovery_fault_call_service_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		CLR "E-21" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"TEMPS" PAUSE_3qtr_sec
		CLR "DE RECUP" PAUSE_3qtr_sec
		CLR "TROP" PAUSE_3qtr_sec
		CLR "LONG" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		CLR "APPELER" PAUSE_one_sec
		CLR "TECH" PAUSE_one_sec

		ELSE_IF GERMAN
		"FEHLER" PAUSE_3qtr_sec
		CLR "AUFHEIZ" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		CLR "SERVICE" PAUSE_one_sec
		CLR "ANRUF" PAUSE_one_sec

		ELSE_IF SPANISH
		"  FALLA RECUPERACION   "   // scrolling
			CLR PAUSE_qtr_sec
			CLR "LLAME" PAUSE_one_sec
			CLR "SERVICIO" PAUSE_one_sec

			ELSE_IF SWEDISH
			"  ATERHAMTNINGS FEL  "// scrolling
			CLR PAUSE_qtr_sec
			CLR "RING" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xC2\xD0\xC5\xCC\xDF" PAUSE_one_sec
			CLR "\xC2\xCE\xD1\xD1\xD2\xC0\xCD." PAUSE_one_sec
			CLR "\xCF\xD0\xC5\xC2\xDB\xD8\xC5\xCD" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xC2\xDB\xC7\xC2\xC0\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xC5\xD0\xC2\xC8\xD1" PAUSE_one_sec

			ELSE
			"RECOVERY" PAUSE_one_sec
			CLR "FAULT" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "CALL" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char recovery_fault_reminder_msg[] =
		{
		//  Same thing as above, but without the Error Code display...

			CLR PAUSE_qtr_sec
			DO_QUERY_BEEPS

			IF FRENCH
			"TEMPS" PAUSE_3qtr_sec
			CLR "DE RECUP" PAUSE_3qtr_sec
			CLR "TROP" PAUSE_3qtr_sec
			CLR "LONG" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "APPELER" PAUSE_one_sec
			CLR "TECH" PAUSE_one_sec

			ELSE_IF GERMAN
			"FEHLER" PAUSE_3qtr_sec
			CLR "AUFHEIZ" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "SERVICE" PAUSE_one_sec
			CLR "ANRUF" PAUSE_one_sec

			ELSE_IF SPANISH
			CLR "  FALLA RECUPERACION   "// scrolling
			CLR PAUSE_qtr_sec
			CLR "LLAME" PAUSE_one_sec
			CLR "SERVICIO" PAUSE_one_sec

			ELSE_IF SWEDISH
			"  ATERHAMTNINGS FEL  "// scrolling
			CLR PAUSE_qtr_sec
			CLR "RING" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xD1\xC1\xCE\xC9" PAUSE_one_sec
			CLR "\xC2\xCE\xD1\xD1\xD2-\xDF" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "\xC2\xDB\xC7\xC2\xC0\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xC5\xD0\xC2\xC8\xD1" PAUSE_one_sec

			ELSE
			CLR "RECOVERY" PAUSE_one_sec
			CLR "FAULT" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "CALL" PAUSE_one_sec
			CLR "SERVICE" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

//  NOTE: This should be rare on Gas fryer -- could have MV wire unplugged
//  from the gas valve?  If the main valve is actually turned off,
//  we would be getting E-20 "failure to ignite" errors...
const char gas_heat_failure_error_msg[] =
		{

		// >>> >>> I have some unofficial "babelfish" translations in this message...

			CLR PAUSE_qtr_sec
			CLR "E-22" PAUSE_two_sec
			CLR PAUSE_qtr_sec

			IF FRENCH
			"PAS" PAUSE_one_sec//  Jean Paul Zajda 2009.08.02
			CLR "CHAUD" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			CLR "VERIFIER" PAUSE_one_sec
			CLR "MV  ET" PAUSE_one_sec
			CLR "BRULEURS" PAUSE_two_sec// babelfish: check the burners = v�rifiez les br�leurs

			ELSE_IF GERMAN//  Matthias Hartmann 2009.08.03
			"  KEIN HAUPTSTROM  "// scrolling
			CLR PAUSE_qtr_sec
			"  MV UND BRENNER UEBERPRUEFEN  "// scrolling    // babelfish

			ELSE_IF SPANISH
			"NO CALOR" PAUSE_two_sec//  JP Perdomo 2009.08.03
			CLR PAUSE_qtr_sec
			CLR "ASEGURE" PAUSE_one_sec
			CLR "MV   Y" PAUSE_one_sec
			CLR "HORNILLA" PAUSE_two_sec// babelfish...

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCD\xC5\xD2 \xCD\xC0\xC3\xD0" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			CLR "\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_one_sec
			CLR "\xC3\xC0\xC7\xCA\xCB\xC0\xCF," PAUSE_one_sec
			CLR "\xC3\xCE\xD0\xC5\xCB\xCA\xC8" PAUSE_two_sec

			ELSE
			"NO HEAT" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			CLR "CHECK" PAUSE_one_sec
			CLR "MV AND" PAUSE_one_sec
			CLR "BURNERS" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char elec_heat_failure_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		CLR "E-22" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		// >>> NEED TRANSLATIONS...

			IF FRENCH//  Jean Paul Zajda 2009.08.02
			"PAS" PAUSE_one_sec
			CLR "CHAUD" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			CLR "VERIFIER" PAUSE_one_sec
			CLR "CABLE" PAUSE_one_sec
			CLR "ET" PAUSE_one_sec
			CLR "DISJONCT" PAUSE_two_sec

			ELSE_IF GERMAN//  Matthias Hartmann 2009.08.03
			"  KEIN HAUPTSTROM  "// scrolling
			CLR PAUSE_qtr_sec
			"  ALLE KABEL UEBERPRUEFEN  "// scrolling   "�berpr�fen"

			ELSE_IF SPANISH//  JP Perdomo 2009.08.03
			"NO CALOR" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			CLR "ASEGURE" PAUSE_one_sec
			CLR "CABLE Y" PAUSE_one_sec
			CLR "BREAKER" PAUSE_two_sec

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/9/2013	RED
			"\xCD\xC5\xD2 \xCD\xC3\xD0\xC2" PAUSE_one_sec
			CLR PAUSE_qtr_sec
			"\xCF\xD0\xCE\xC2\xC5\xD0\xDC" PAUSE_one_sec
			CLR "\xD1\xC5\xD2\xDC" PAUSE_one_sec

			ELSE
			"NO HEAT" PAUSE_two_sec
			CLR PAUSE_qtr_sec
			CLR "CHECK" PAUSE_one_sec
			CLR "PWR CORD" PAUSE_one_sec
			CLR "AND" PAUSE_one_sec
			CLR "BREAKER" PAUSE_two_sec
			END_IF

			REPEAT_MSG
		};

const char elements_are_up_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		"E-31" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		"  ELEMENTS CHAUFFANTS LEVES  "   // scrolling

			ELSE_IF GERMAN
			"HEIZ" PAUSE_one_sec
			CLR "ELEMENTE" PAUSE_one_sec
			CLR "SIND" PAUSE_one_sec
			CLR "OBEN" PAUSE_one_sec

			ELSE_IF SPANISH
			"CALNTDRS" PAUSE_one_sec
			CLR "ESTAN" PAUSE_one_sec
			CLR "ARRIBA" PAUSE_one_sec

			ELSE_IF SWEDISH
			"VARME" PAUSE_one_sec
			CLR "ELEMENT" PAUSE_one_sec
			CLR "I" PAUSE_half_sec
			CLR "UPPFALT" PAUSE_one_sec
			CLR "LAGE" PAUSE_one_sec

			ELSE_IF RUSSIAN
			"\xCD\xC0\xC3\xD0\xC5-\xCB\xDC" PAUSE_one_sec
			CLR "\xCF\xCE\xC4\xCD\xDF\xD2" PAUSE_one_sec

			ELSE
			"HEATING" PAUSE_one_sec
			CLR "ELEMENTS" PAUSE_one_sec
			CLR "ARE UP" PAUSE_one_sec
			END_IF

			REPEAT_MSG
		};

const char sys_data_total_loss_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		" E-41" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF RUSSIAN
		CLR "\xD1\xC8\xD1\xD2\xC5\xCC" PAUSE_3qtr_sec
		CLR "\xC4\xC0\xCD\xCD\xDB\xC5" PAUSE_3qtr_sec
		CLR "\xCF\xCE\xD2\xC5\xD0\xDF\xCD\xDB"

		ELSE
		" SYSTEM" PAUSE_3qtr_sec
		CLR " DATA" PAUSE_3qtr_sec
		CLR " LOST"
		END_IF
		PAUSE_3qtr_sec
		REPEAT_MSG
		};

const char prod_data_total_loss_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		" E-41" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			" -P" SUB_0 SUB_1 SUB_2 PAUSE_3qtr_sec
			CLR "\xC4\xC0\xCD\xCD\xDB\xC5" PAUSE_3qtr_sec
			CLR "\xCF\xD0\xCE\xC4\xD3\xCA\xD2\xC2" PAUSE_3qtr_sec
			CLR "\xCF\xCE\xD2\xC5\xD0\xDF\xCD\xDB"

			ELSE
			//  SUB_0 SUB_1 SUB_2 should hold product number + trailing dash (+blank if 1 dig number)
			//    ie  "1- ",  "2- ",  "3- ",  "4- ",  "5- "  ...
			" -P" SUB_0 SUB_1 SUB_2 PAUSE_3qtr_sec
			CLR " DATA" PAUSE_3qtr_sec
			CLR " LOST"
			END_IF
			PAUSE_3qtr_sec
			REPEAT_MSG
		};

/* Not put in place yet.  >>> cjv.  copied from EEx.
 const char multiple_prod_data_total_loss_error_msg[] =
 {
 CLR 						PAUSE_qtr_sec
 " E-41P"     	PAUSE_two_sec
 CLR  						PAUSE_qtr_sec

 CLR  "  DATA  "		PAUSE_3qtr_sec
 CLR  "  LOST  "		PAUSE_3qtr_sec
 CLR  "MULTIPLE"		PAUSE_3qtr_sec
 CLR  "PRODUCTS"   	PAUSE_3qtr_sec

 REPEAT_MSG
 };
 */

/*
 const char eeprom_write_error_msg[] =
 {
 CLR PAUSE_qtr_sec

 " E-46"      PAUSE_two_sec
 CLR  PAUSE_qtr_sec

 IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
 "\xCE\xD8\xC8\xC1\xCA\xC0"				PAUSE_3qtr_sec
 "\xD5\xD0\xC0\xCD\xC5\xCD\xC8\xDF"		PAUSE_3qtr_sec
 "\xC4\xC0\xCD\xCD\xDB\xD5"

 ELSE
 " DATA"      PAUSE_3qtr_sec
 CLR  " SAVE"      PAUSE_3qtr_sec
 CLR  " FAILED"
 END_IF
 PAUSE_3qtr_sec
 REPEAT_MSG
 };
 */

const char E46W_eepromWriteErrorMsg[] =
		{
		CLR PAUSE_qtr_sec
		" E-46W" PAUSE_two_sec
		CLR PAUSE_qtr_sec
		" DATA" PAUSE_3qtr_sec
		CLR " SAVE" PAUSE_3qtr_sec
		CLR " FAILED" PAUSE_3qtr_sec
		REPEAT_MSG
		};

const char E46C_memoryCardMissingErrorMsg[] =
		{
		CLR PAUSE_qtr_sec
		" E-46C" PAUSE_two_sec
		CLR PAUSE_qtr_sec
		"INTERNAL" PAUSE_3qtr_sec
		CLR "SdMEMORY" PAUSE_3qtr_sec
		CLR "ERROR" PAUSE_3qtr_sec
		REPEAT_MSG
		};

const char E46_eepromErrorMsg[] =
		{
		CLR PAUSE_qtr_sec
		" E-46" PAUSE_two_sec
		CLR PAUSE_qtr_sec
		"INTERNAL" PAUSE_3qtr_sec
		CLR "SdMEMORY" PAUSE_3qtr_sec
		CLR "ERROR" PAUSE_3qtr_sec
		REPEAT_MSG
		};

const char a_to_d_failure_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		"E-47" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF RUSSIAN				// RUSSIAN ADED: 7/10/2013	RED
			"\xCE\xD8\xC8\xC1\xCA\xC0" PAUSE_3qtr_sec
			CLR "\xC0\xCD\xC0\xCB\xCE\xC3" PAUSE_3qtr_sec
			CLR "\xC2\xC2\xCE\xC4\xC0" PAUSE_3qtr_sec
			CLR "\xC8\xCB\xC8 12 \xC2"
			ELSE
			"ANALOG" PAUSE_3qtr_sec
			CLR "SYSTEM" PAUSE_3qtr_sec
			CLR "OR 12V" PAUSE_3qtr_sec
			CLR "FAILED"
			END_IF
			PAUSE_3qtr_sec
			REPEAT_MSG
		};

const char inputs_failure_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		"E-48" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF RUSSIAN
		"\xCE\xD8\xC8\xC1\xCA\xC0" PAUSE_one_sec
		CLR "\xC2\xD5\xCE\xC4\xCD\xCE\xC3\xCE" PAUSE_one_sec
		CLR "\xD1\xC8\xC3\xCD\xC0\xCB\xC0"
		ELSE
		"INPUT" PAUSE_one_sec
		CLR "SYSTEM" PAUSE_one_sec
		CLR "ERROR"
		END_IF
		PAUSE_one_sec
		REPEAT_MSG
		};

const char comm_failed_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		"E-61"      PAUSE_two_sec
		CLR PAUSE_qtr_sec
		CLR  "MOV COMM"  PAUSE_one_sec
		CLR  "FAILED"    PAUSE_one_sec

			REPEAT_MSG
		END_MSG
		};


const char drain_jumper_missing_error_msg[] =
		{
		CLR PAUSE_qtr_sec

		"E-70C" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"\xD1\xC2\xDF\xC7\xDC \xD1\xCE" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2\xCE\xCC" PAUSE_one_sec
			CLR "\xCF\xCE\xD2\xC5\xD0\xDF\xCD\xC0"
			ELSE
			"DRAIN" PAUSE_one_sec
			CLR "JUMPER" PAUSE_one_sec
			CLR "MISSING"
			END_IF
			PAUSE_one_sec
			REPEAT_MSG
		};

const char drain_open_error_msg[] =
		{
		CLR PAUSE_qtr_sec
		"E-15" PAUSE_two_sec
		CLR PAUSE_qtr_sec

		IF FRENCH
		" DRAIN" PAUSE_one_sec
		CLR "IS OPEN"

		ELSE_IF GERMAN
		" DRAIN" PAUSE_one_sec
		CLR "IS OPEN"

		ELSE_IF SPANISH
		"DRENAJE" PAUSE_one_sec
		CLR "ESTA" PAUSE_one_sec
		CLR "ABIERTO"

		ELSE_IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"\xD1\xCB\xC8\xC2" PAUSE_one_sec
			CLR "\xCE\xD2\xCA\xD0\xDB\xD2"

			ELSE
			" DRAIN" PAUSE_one_sec
			CLR "IS OPEN"
			END_IF
			PAUSE_one_sec
			REPEAT_MSG
		};

/* No reference to this message in the code. cjv.
 const char unknown_error_msg[] =
 {
 CLR PAUSE_qtr_sec

 CLR  "UNKNOWN" PAUSE_3qtr_sec
 CLR  " ERROR" PAUSE_3qtr_sec
 CLR  " CODE ?" PAUSE_3qtr_sec

 REPEAT_MSG
 };
 */

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
const char open_manual_drain_msg[] =
		{
		CLR PAUSE_qtr_sec
		DO_ATTENTION_BEEPS

		IF FRENCH
		"*OUVRIR*" PAUSE_one_sec       // Jean Paul: OUVRIR VIDANGE
			CLR " VIDANGE"		PAUSE_one_sec
			CLR " ROUGE  "

			ELSE_IF SPANISH
			"*ABRA*" PAUSE_one_sec// JP: ABRA DRENAJE
			CLR "DRENAJE"		PAUSE_one_sec
			CLR " ROJA  "

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCE\xD2\xCA\xD0\xDB\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2"

			ELSE
			"*OPEN*" PAUSE_one_sec
			CLR "* RED *" 		PAUSE_one_sec
			CLR "*DRAIN*"		PAUSE_one_sec
			CLR "*VALVE*"

			END_IF
			PAUSE_one_sec

			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

//  This message is used when we want the user to open the drain
//  but we cannot read the drain switch because the high limit is tripped.
//  We want user to press the YES button when he has opened the drain
//  as instructed, then we'll manually update the drain status to "open".
const char open_manual_drain_yes_msg[] =
		{
		CLR PAUSE_qtr_sec
		DO_ATTENTION_BEEPS

		IF FRENCH
		"*OUVRIR*" PAUSE_one_sec       // Jean Paul: OUVRIR VIDANGE
			CLR " VIDANGE" PAUSE_one_sec
			CLR " ROUGE  " PAUSE_one_sec
			CLR "OUI ?"

			ELSE_IF SPANISH
			"*ABRA*" PAUSE_one_sec// JP: ABRA DRENAJE
			CLR "DRENAJE" PAUSE_one_sec
			CLR " ROJA  "	PAUSE_one_sec
			CLR "SI ?"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xCE\xD2\xCA\xD0\xDB\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2" PAUSE_one_sec
			CLR "\xC4\xC0?"

			ELSE
			"*OPEN*" PAUSE_one_sec
			CLR "* RED *" 		PAUSE_one_sec
			CLR "*DRAIN*" PAUSE_one_sec
			CLR "YES ?"
			END_IF
			PAUSE_two_sec
			REPEAT_MSG
		};

const char close_manual_drain_msg[] =
		{
		CLR PAUSE_qtr_sec
		DO_ATTENTION_BEEPS

		IF FRENCH
		"-FERMER-" PAUSE_one_sec       // Jean Paul: FERMER VIDANGE
			CLR " VIDANGE"		PAUSE_one_sec
			CLR " ROUGE  "

			ELSE_IF SPANISH
			"-CIERRE-" PAUSE_one_sec// JP Perdomo: CIERRE DRENAJE
			CLR " DRENAJE"		PAUSE_one_sec
			CLR "  ROJA  "

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xC7\xC0\xCA\xD0\xDB\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2"

			ELSE
			"-CLOSE-" PAUSE_one_sec
			CLR "- RED -" 		PAUSE_one_sec
			CLR "-DRAIN-" 		PAUSE_one_sec
			CLR "-VALVE-"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

//  This message is used when we want the user to close the drain
//  but we cannot read the drain switch because the high limit is tripped.
//  We want user to press the YES button when he has closed the drain
//  as instructed, then we'll manually update the drain status to "closed".
const char close_manual_drain_yes_msg[] =
		{
		CLR PAUSE_qtr_sec
		DO_ATTENTION_BEEPS

		IF FRENCH
		"-FERMER-" PAUSE_one_sec       // Jean Paul: FERMER VIDANGE
			CLR " VIDANGE" PAUSE_one_sec
			CLR " ROUGE  "		PAUSE_one_sec
			CLR "OUI ?"

			ELSE_IF SPANISH
			"-CIERRE-" PAUSE_one_sec// JP Perdomo: CIERRE DRENAJE
			CLR " DRENAJE" PAUSE_one_sec
			CLR " ROJA  "		PAUSE_one_sec
			CLR "SI ?"

			ELSE_IF RUSSIAN// RUSSIAN UPDATED: 7/10/2013	RED
			"\xC7\xC0\xCA\xD0\xDB\xD2\xDC" PAUSE_one_sec
			CLR "\xD1\xCB\xC8\xC2" PAUSE_one_sec
			CLR "\xC4\xC0?"

			ELSE
			"-CLOSE-" PAUSE_one_sec
			CLR "- RED -" 		PAUSE_one_sec
			CLR "-DRAIN-" PAUSE_one_sec
			CLR "YES ?"
			END_IF
			PAUSE_two_sec
			REPEAT_MSG
		};

// ===============================================================================

const char canceled_msg[] =
		{
		IF RUSSIAN			// RUSSIAN UPDATED: 7/10/2013	RED
			CLR "\xCE\xD2\xCC\xC5\xCD\xC5\xCD\xCE" "\xCE\xD2\xCC\xC5\xCD\xC5\xCD\xCE"
			ELSE
			CLR " X  CANCELED  X"
			END_IF
			PAUSE_one_sec
			END_MSG
		};

/* ----------------------- S P E C I A L   P R O G R A M   M O D E ----------------------------- */

const char sp_prog_mode_intro_msg[] =
		{
		IF RUSSIAN
		CLR "*\xD1\xCF\xC5\xD6.* *\xCF\xD0\xCE\xC3\xD0* "
		ELSE
		CLR "  *SPCL**PROG*"
		END_IF
		PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char sp_sys_init_msg[] =
		{
			"  DO SYSTEM INIT   "
			CLR
			END_MSG
		};

const char sp_second_language_code_msg[] =
		{
		CLR "2ND" PAUSE_one_sec
		CLR "LANGUAGE" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char sp_second_spkr_vol_msg[] =
		{
		CLR "2ND" PAUSE_one_sec
		CLR "VOLUME" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char sp_alarm_auto_cancel_enabled_msg[] =
		{
		CLR "DUTY" 		PAUSE_3qtr_sec
		CLR "AUTO" 		PAUSE_3qtr_sec
		CLR "CANCEL" 	PAUSE_3qtr_sec
		CLR "ENABLED?" PAUSE_one_and_half_sec
		END_MSG };

const char sp_alarm_auto_cancel_seconds_msg[] =
		{
		CLR "DUTY" 		PAUSE_3qtr_sec
		CLR "AUTO" 		PAUSE_3qtr_sec
		CLR "CANCEL" 	PAUSE_3qtr_sec
		CLR "SECONDS" 	PAUSE_one_and_half_sec
		END_MSG };

const char sp_idle_mode_enabled_msg[] =            // IDLE ADDED: 1/10/2013 JLD
		{
		IF RUSSIAN					// RUSSIAN ADDED: 7/11/2013	RED
			CLR "\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6" PAUSE_3qtr_sec
			CLR "\xC4\xCE\xD1\xD2\xD3\xCF\xC5\xCD" PAUSE_one_and_half_sec
			ELSE
			CLR "IDLE" PAUSE_3qtr_sec// IDLE ADDED: 1/10/2013 JLD
			CLR "MODE" PAUSE_3qtr_sec// IDLE ADDED: 1/10/2013 JLD
			CLR "ENABLED?" PAUSE_one_and_half_sec// IDLE ADDED: 1/10/2013 JLD
			END_IF
			END_MSG };                        // IDLE ADDED: 1/10/2013 JLD

const char sp_idle_btn_enabled_msg[] =            // IDLE ADDED: 1/10/2013 JLD
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/11/2013	RED
			CLR "'0' \xC4\xCB\xDF" PAUSE_one_sec
			CLR "\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6" PAUSE_one_sec
			ELSE
			CLR "USE '0'" PAUSE_one_sec// IDLE ADDED: 1/10/2013 JLD
			CLR "FOR IDLE" PAUSE_one_sec// IDLE ADDED: 1/10/2013 JLD
			END_IF
			END_MSG };                        // IDLE ADDED: 1/10/2013 JLD

const char sp_idle_tmp_setpt_f_msg[] =            // IDLE ADDED: 1/10/2013 JLD
		{
		IF RUSSIAN				// RUSSIAN ADDEd: 7/11/2013	RED
			CLR "\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6"
			CLR "\xD2\xC5\xCC\xCF\xC5-\xD0\xC0"
			ELSE
			CLR "IDLE" PAUSE_3qtr_sec// IDLE ADDED: 1/10/2013 JLD
			CLR "SETPT" PAUSE_one_sec// IDLE ADDED: 1/10/2013 JLD
			END_IF
			END_MSG };                        // IDLE ADDED: 1/10/2013 JLD

const char sp_auto_idle_minutes_msg[] =            // IDLE ADDED: 1/10/2013 JLD
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xC2\xDB\xD5\xCE\xC4 \xC2" PAUSE_one_sec
			CLR "\xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6" PAUSE_one_sec
			CLR "\xCF\xCE\xD1\xCB\xC5" PAUSE_one_sec
			CLR "\xD1\xD2\xCE\xCF \xCC\xC8\xCD" PAUSE_one_sec
			ELSE
			CLR "AUTOIDLE" PAUSE_one_sec// IDLE ADDED: 1/10/2013 JLD
			CLR "MINUTES" PAUSE_one_sec// IDLE ADDED: 1/10/2013 JLD
			END_IF
			END_MSG };                        // IDLE ADDED: 1/10/2013 JLD

const char sp_manual_drain_valve_msg[] =
		{
		CLR "DRAIN" PAUSE_one_sec
		CLR "VALVE" SUB_0 PAUSE_one_sec      //  Sub0 holds "S" for plural, else " "
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char sp_melt_cycle_option_msg[] =
		{
			CLR "MELT" 		PAUSE_one_sec
			CLR "CYCLE" 	PAUSE_one_sec
			CLR "SELECT"	PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char sp_recovery_test_limit_secs_msg[] =
		{
			"  RECOVERY TEST LIMIT  "
			END_MSG
		};

const char misc_usr_polish_enabled_msg[] =		// RLH
		{
			CLR "USER " PAUSE_one_sec
			CLR "POLISH" PAUSE_one_sec
			CLR "ENABLED?"
			PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char sp_ok_to_skip_skim_msg[] =
		{
			CLR "OK TO" 		PAUSE_one_sec
			CLR "SKIP" 			PAUSE_one_sec
			CLR "\"SKIM\"?"	PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

#if LOW_TMP_LOCKOUT_FEATURE
const char sp_low_tmp_lockout_enabled_msg[] =
		{
			CLR "LO-TMP."   PAUSE_one_sec
			CLR "LOCK-OUT"  PAUSE_one_sec
			CLR "ENABLED?"  PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};
#endif // LOW_TMP_LOCKOUT_FEATURE

const char misc_heat_err_enabled_msg[] =
		{
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xC4\xCE\xD1\xD2\xD3\xCF \xCA" PAUSE_one_sec
			CLR "\xD1\xC1\xCE\xDF\xCC" PAUSE_one_sec
			CLR "\xCD\xC0\xC3\xD0\xC5\xC2\xC0?"
			ELSE
			CLR "HEAT ERR" PAUSE_one_sec
			CLR "ENABLED?"
			END_IF
			PAUSE_one_and_half_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char sp_quick_config_msg[] =
		{
		CLR "QUICK" PAUSE_3qtr_sec
		CLR "CONFIG?" PAUSE_3qtr_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char sp_quick_config_done_msg[] =
		{
		CLR " CONFIG" PAUSE_3qtr_sec
		CLR " *DONE*" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char sp_polish_secs_msg[] =
		{
		CLR
		IF FRENCH
		"LUSTRAGE"

		ELSE_IF GERMAN
		"POLIEREN"

		ELSE_IF SPANISH
		"PULIR"

		ELSE_IF PORTUGUESE
		"LUSTRADR"         //need to be LUSTRADOR....too long

			ELSE_IF SWEDISH
			"POLERA"

			ELSE_IF RUSSIAN
			"\xCF\xCE\xCB\xC8\xD0\xD3\xC5\xCC"

			ELSE
			"POLISH"
			END_IF

			PAUSE_two_sec//  Common pause

			END_MSG
		};

const char sp_old_down_up_layout_msg[] =
		{
			"  DECAL LAYOUT ?  "
			END_MSG
		};

const char sp_deep_clean_tmp_setpt_f_msg[] =
		{
		CLR
		" DEEP CLEAN TMP "
		END_MSG
		};

/*
const char sp_change_filter_pad_reminder_hrs_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/11/2013	RED
			"  \xCD\xC0\xCF\xCE\xCC\xCD\xD2\xDC \xD1\xCC\xC5\xCD\xC8\xD2\xDC \xD4\xC8\xCB\xDC\xD2\xD0  "
			ELSE
			"  'CHANGE PAD' REMINDER  "
			END_IF
			END_MSG
		};

const char sp_pan_out_changed_pad_secs_msg[] =
		{
			"  PAN OUT = CHANGED PAD  "
			END_MSG
		};

const char sp_rtd_delta_assert_full_msg[] =
		{
			"  OIL FULL IF DELTA ABOVE..."
			END_MSG
		};

const char sp_rtd_delta_assert_low_msg[] =
		{
			"  OIL LOW IF DELTA BELOW..."
			END_MSG
		};
*/

const char sp_oil_drain_secs_msg[] =
		{
			"  OIL DRAIN TIME  "
			END_MSG
		};

const char sp_oil_wash_secs_msg[] =
		{
			"  OIL WASH TIME  "
			END_MSG
		};

const char sp_oil_fill_secs_msg[] =
		{
			"  OIL FILL TIME  "
			END_MSG
		};

/*
const char sp_oil_rinse_secs_msg[] =
		{
			"  OIL RINSE TIME  "
			END_MSG
		};

const char sp_oil_repeat_fill_secs_msg[] =
		{
			"  REPEAT FILL TIME  "
			END_MSG
		};

const char sp_rtd_air_cool_deg_f_per_sec_8f_msg[] =
		{
			"  RTD AIR COOLING  "
			END_MSG
		};

const char sp_rtd_cold_oil_surround_deg_f_per_sec_8f_msg[] =
		{
			"  RTD COLD OIL SURROUND  "
			END_MSG
		};

const char sp_rtd_hot_oil_surround_deg_f_per_sec_8f_msg[] =
		{
			"  RTD HOT OIL SURROUND  "
			END_MSG
		};

const char sp_level_rtd_air_cool_deg_f_per_sec_8f_msg[] =
		{
			"  LEVEL RTD AIR COOLING  "
			END_MSG
		};

const char sp_level_rtd_oil_surround_deg_f_per_sec_8f_msg[] =
		{
			"  LEVEL RTD OIL SURROUND  "
			END_MSG
		};

const char sp_always_ask_is_pot_filled_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xC2\xD1\xC5\xC3\xC4\xC0 \xD1\xCF\xD0\xC0\xD8\xC8\xC2\xC0\xD2\xDC '\xC2\xC0\xCD\xCD\xC0 \xC7\xC0\xCF\xCE\xCB\xCD\xC5\xCD\xC0?'  "
			ELSE
			"  ALWAYS ASK 'IS POT FILLED'?  "
			END_IF
			END_MSG
		};

const char sp_heat_during_fill_enabled_msg[] =
		{
		IF RUSSIAN 			// RUSSIAN ADDED:	7/11/2013	RED
			"  \xCC\xCE\xC6\xCD\xCE \xC3\xD0\xC5\xD2\xDC \xCF\xD0\xC8 \xC7\xC0\xCB\xC8\xC2\xC5?  "
			ELSE
			"  HEAT ALLOWED DURING FILL?  "
			END_IF
			END_MSG
		};

const char sp_oil_fill_top_plus_x_secs_msg[] =
		{
			"  REACH TOP, PLUS X SECS  "
			END_MSG
		};

// --------------------------------------------------------------------------------------
//     A u t o - F i l t e r   P r o g r a m m i n g   M s g s

const char sp_max_new_pad_fill_secs_msg[] =
		{
			"  NEW PAD - MAX FILL TIME  "
			END_MSG
		};

const char sp_max_old_pad_fill_secs_msg[] =
		{
			"  OLD PAD - MAX FILL TIME  "
			END_MSG
		};

const char sp_max_fill_to_top_secs_msg[] =
		{
			"  FILL TO TOP TIME  "
			END_MSG
		};

const char sp_fill_to_empty_pan_secs_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED:	7/11/2013	RED
			"  \xC2\xD0\xC5\xCC\xDF \xC7\xC0\xCB\xC8\xC2\xC0 \xC2\xC0\xCD\xCD\xDB (\xD1\xC5\xCA)  "
			ELSE
			"  FILL UNTIL PAN EMPTY  "
			END_IF
			END_MSG
		};

const char sp_af_oil_tmp_x_above_min_f_msg[] =
		{
			IF RUSSIAN
			CLR "  \xCC\xC8\xCD \xD0\xC0\xC7\xCD\xC8\xD6\xC0 \xD2-\xD0\xDB \xC4\xCB\xDF \xC4\xC0\xD2\xD7\xC8\xCA\xC0 \xD3\xD0\xCE\xC2\xCD\xDF  "
			ELSE
			CLR "  TMP PROBE 'X ABOVE MIN'  "
			END_IF
			CLR
			END_MSG
		};

const char sp_af_oil_tmp_x_above_min_hit_limit_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			CLR "  \xCC\xC8\xCD \xD0\xC0\xC7\xCD\xC8\xD6\xC0 \xD2\xC5\xCC-\xD0\xDB \xC4\xCB\xDF \xC4\xC0\xD2\xD7\xC8\xCA\xC0 \xD2\xC5\xCC-\xD0\xDB  "
			ELSE
			CLR "  'X ABOVE MIN' HIT LIMIT  "
			END_IF
			CLR
			END_MSG
		};

const char sp_valve_auto_cycle_minutes_msg[] =
		{
		CLR "  VALVE AUTO-CYCLE PERIOD  "
		CLR
		END_MSG
		};

const char sp_pilot_during_filter_ok_msg[] =
		{
		CLR "  PILOT DURING FILTER  "
		CLR
		END_MSG
		};

const char sp_low_heat_on_secs_msg[] =
		{
		CLR "  FILLING - LOW HEAT ON  "
		CLR
		END_MSG
		};

const char sp_low_heat_off_secs_msg[] =
		{
		CLR "  FILLING - LOW HEAT OFF  "
		CLR
		END_MSG
		};

const char sp_dispose_requires_pwd_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDEd: 7//11/2013	RED
			CLR "\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec
			CLR "\xCD\xC0 \xD1\xCC\xC5\xCD\xD3" PAUSE_one_sec
			CLR "\xCC\xC0\xD1\xCB\xC0?"
			ELSE
			CLR "DISPOSE" PAUSE_one_sec
			CLR "REQUIRES" PAUSE_one_sec
			CLR "CODE ?"
			END_IF
			PAUSE_two_sec
			END_MSG
		};

const char sp_dev_info_enabled_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/11/2013	RED
			CLR "  \xC4\xCE\xD1\xD2\xD3\xCF\xCD\xDB R&D \xC4\xC8\xD1\xCF\xCB\xC5\xC8  "
			ELSE
			CLR "  ENABLE R&D DISPLAYS ?  "
			END_IF
			CLR
			END_MSG
		};
*/

//  NOTE: These two messages still used by MFG MODE...

const char sp_deg_f_c_msg[] =
		{
		CLR "  TEMP. UNITS  "
		END_MSG
		};

const char sp_language_msg[] =
		{
		IF RUSSIAN
		CLR "\xDF\xC7\xDB\xCA"
		ELSE
		CLR "LANGUAGE"
		END_IF
		PAUSE_two_sec
		END_MSG
		};

/* ----------------------- C L O C K   S E T   P R O G R A M   M O D E ----------------------------- */

const char cs_set_date_and_time_intro_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			"*\xD3\xD1\xD2\xC0\xCD-\xCA\xC0 \xD7\xC0\xD1\xCE\xC2*" PAUSE_one_sec
			ELSE
			CLR " *CLOCK**SET*" PAUSE_one_sec
			END_IF
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char cs_hour_msg[] =
		{
		CLR
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
			CLR "\xD7\xC0\xD1"
			ELSE
			"SET" PAUSE_one_sec
			CLR "HOUR"
			END_IF
			PAUSE_two_sec PAUSE_two_sec
			END_MSG
		};

const char cs_minute_msg[] =
		{
		CLR
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
			CLR "\xCC\xC8\xCD\xD3\xD2\xDB"
			ELSE
			"SET" PAUSE_one_sec
			CLR "MINUTE"
			END_IF
			PAUSE_two_sec PAUSE_two_sec
			END_MSG
		};

const char cs_month_msg[] =
		{
		CLR
		IF RUSSIAN
		"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
		CLR "\xCC\xC5\xD1\xDF\xD6"
		ELSE
		"SET" PAUSE_one_sec
		CLR "MONTH"
		END_IF
		PAUSE_two_sec PAUSE_two_sec
		END_MSG
		};

const char cs_date_msg[] =
		{
		CLR
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
			CLR "\xC4\xC0\xD2\xD3"
			ELSE
			"SET" PAUSE_one_sec
			CLR "DATE"
			END_IF
			PAUSE_two_sec PAUSE_two_sec
			END_MSG
		};

const char cs_year_msg[] =
		{
		CLR
		IF RUSSIAN 		// RUSSIAN ADDED: 7/10/2013	RED
			"\xC2\xC2\xC5\xD1\xD2\xC8" PAUSE_one_sec
			CLR "\xC3\xCE\xC4"
			ELSE
			"SET" PAUSE_one_sec
			CLR "YEAR"
			END_IF
			PAUSE_two_sec PAUSE_two_sec
			END_MSG
		};

const char cs_misc_24hr_clock_msg[] =
		{
		CLR "TIME" PAUSE_one_and_half_sec
		CLR "FORMAT" PAUSE_one_and_half_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

/*
const char cs_misc_ddmmyy_date_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/8/2013
			CLR "\xD4\xCE\xD0\xCC\xC0\xD2" PAUSE_one_and_half_sec
			CLR "\xC4\xC0\xD2\xDB" PAUSE_one_and_half_sec
			CLR
			ELSE
			CLR "DATE" PAUSE_one_and_half_sec
			CLR "FORMAT" PAUSE_one_and_half_sec
			CLR
			END_IF
			PAUSE_qtr_sec
			END_MSG
		};
*/

const char cs_begin_new_day_twosec_msg[] =
		{
		IF RUSSIAN		// RUSSIAN ADDED: 10/7/2013	RED
			CLR "  \xCD\xC0\xD7\xC0\xCB\xCE \xCD\xCE\xC2\xCE\xC3\xCE \xC4\xCD\xDF  "
			ELSE
			CLR "  BEGIN NEW DAY  "
			END_IF
			END_MSG
		};

/* -------------------  D A T A   C O M M   P R O G R A M M I N G  ------------------------ */

const char dc_prog_mode_intro_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013
			CLR "  \xCE\xC1\xCC\xC5\xCD \xC4\xC0\xCD\xCD\xDB\xCC\xC8 "
			ELSE
			CLR "  *DATA**COMM*"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char dc_dataLogOutput_msg[] =
		{
			"  DATA LOG OUTPUT  "
			CLR
			END_MSG
		};

//const char dc_using_rs485_msg[] =
// {
// 	"  USING RS-485?  "
//    CLR
//    END_MSG 
// };

const char dc_my_ctrl_posn_id_msg[] =
		{
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCC\xC5\xD1\xD2\xCE \xCA\xCE\xCD\xD2\xD0-\xD0\xC0 (1-4)  "
			ELSE
			// "   CTRL POSN  "
			CLR "CONTROL"	PAUSE_one_sec
			CLR "POSITION"	PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_IF
			CLR
			END_MSG
		};

const char dc_my_alt_device_id_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xC0\xCB\xDC\xD2\xC5\xD0. \xC0\xC4\xD0\xC5\xD1 \xCA\xCE\xCD\xD2\xD0-\xD0\xC0  "
			ELSE
			"   ALT DEVICE ADDR  "
			END_IF
			CLR
			END_MSG
		};

const char dc_dataLoggingEnabled_msg[] =
		{
			"   DATALOG ENABLED? "
			CLR
			END_MSG

		};

const char dc_datalog_content_msg[] =
		{
			"   DATALOG CONTENT "
			CLR
			END_MSG
		};

const char dc_autoMondayReport_msg[] =
		{
		CLR "MONDAY" PAUSE_one_sec
		CLR "REPORT?" PAUSE_two_sec
		CLR
		END_MSG
		};

/* Not used. cjv.
const char dc_datalog_trigger_msg[] =
		{
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"  \xD2\xD0\xC8\xC3\xC3\xC5\xD0  "
			ELSE
			"   TRIGGER  "
			END_IF
			CLR
			END_MSG
		};
*/

const char dc_datalog_period_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xC2\xD0\xC5\xCC\xDF \xD1\xC5\xCA. \xC8\xC7\xCC\xC5\xCD-\xDF \xC4\xC0\xCD\xCD\xDB\xD5  "
			ELSE
			"  TIMED LOG <SECONDS>  "
			END_IF
			CLR
			END_MSG
		};

const char dc_removeUSB_msg[] =
		{
		CLR "REMOVE" PAUSE_one_sec
		CLR "USB?" PAUSE_two_sec
		CLR
		END_MSG
		};

const char dc_ok_to_remove_usb_msg[] =
		{
			"   OK TO REMOVE USB...  "
			REPEAT_MSG
		};

const char dc_com_stats_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCE\xC1\xCC\xC5\xCD \xD1\xD2\xC0\xD2-\xCA\xCE\xC9"
			ELSE
			"  COMM STATS  "
			END_IF
			CLR
			END_MSG
		};

const char dc_enableLonWorks_msg[] =
		{
			"   LONWORKS ENABLED? "
			CLR
			END_MSG
		};

const char show_lonworks_info_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xD1\xD2\xC0\xD2\xD3\xD1" PAUSE_one_sec
			CLR "\xCF\xD0\xCE\xD2\xCE\xCA\xCE\xCB" PAUSE_one_sec
			CLR "\xCE\xC1\xCC\xC5\xCD\xC0" PAUSE_one_sec
			CLR "\xC4\xC0\xCD\xCD\xDB\xCC\xC8"
			ELSE
			CLR "COMM" PAUSE_one_sec
			CLR "STATUS"
			END_IF
			PAUSE_one_sec
			END_MSG
		};

/* Not used on MOV.  cjv.
const char showUSBMemory_msg[] =
		{
		CLR "USB" PAUSE_one_sec
		CLR "MEMORY" PAUSE_one_sec
		END_MSG
		};
*/

const char commInterface_msg[] =
		{
		CLR PAUSE_one_sec
		CLR "COMM INTERFACE" PAUSE_half_sec
		CLR
		END_MSG
		};

/* ----------------- P C   H E A T   C O N T R O L   P R O G R A M M I N G ----------------- */

const char hc_prog_mode_intro_msg[] =
		{
		IF RUSSIAN					// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xD3\xCF\xD0\xC0\xC2-\xC8\xC5 \xCD\xC0\xC3\xD0\xC5\xC2\xCC"
			ELSE
			CLR "  *HEAT**CTRL*"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_qtr_sec
			END_MSG
		};

const char hc_not_cooking_pc_factor_msg[] =
		{
		IF RUSSIAN					// RUSSIAN ADDED: 7/10/2013	RED
			"  \xD0\xD1 \xD4\xC0\xCA\xD2\xCE\xD0 \xCF\xC5\xD0\xC5\xC4 \xC3\xCE\xD2\xCE\xC2\xCA\xCE\xC9  "
			ELSE
			"  PC FACTOR - NOT COOKING  "
			END_IF
			CLR
			END_MSG
		};

const char hc_at_setpt_pcnt_msg[] =
		{
		IF RUSSIAN		// RUSSIAN ADDED: 7/10/2013	RED
			"  \xD0\xC5\xC3\xD3\xCB\xC8\xD0\xCE\xC2\xCA\xC0 \xCD\xC0\xC3\xD0\xC5\xC2\xC0 \xCF\xD0\xC8 \xC7\xC0\xC4\xC0\xCD\xCD\xCE\xC9 \xD2\xCC\xCF\xC5\xD0\xC0\xD2\xD3\xD0\xC5  "
			ELSE
			"  HEAT DUTY AT SETPT  "
			END_IF
			CLR
			END_MSG
		};

const char hc_not_cooking_rise_adj_msg[] =
		{
			"  RATE OF RISE ADJ  "
			CLR
			END_MSG
		};

const char hc_not_cooking_cycle_time_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			"  \xC2\xD0\xC5\xCC\xDF \xC2\xCE\xC7\xC2\xD0 \xC8\xC7 \xCD\xC5\xD0\xC0\xC1\xD0\xC5\xC6  "
			ELSE
			"  IDLE HEAT CYCLE   "
			END_IF
			CLR
			END_MSG
		};

const char hc_cooking_cycle_time_msg[] =
		{
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCD\xC0\xC3\xD0\xC5\xC2 \xD1\xD0\xC0\xC7\xD3 \xD1\xC5\xCA.  "
			ELSE
			"  COOKING HEAT CYCLE   "
			END_IF
			CLR
			END_MSG
		};

const char hc_energy_save_enabled_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xDD\xCA\xCE\xCD\xCE\xCC\xC8\xDF" PAUSE_3qtr_sec
			CLR "\xDD\xCD\xC5\xD0\xC3\xC8\xC8" PAUSE_3qtr_sec
			CLR "\xC2\xCA\xCB\xDE\xD7?"
			ELSE
			CLR "ENERGY" PAUSE_3qtr_sec
			CLR "SAVE" PAUSE_3qtr_sec
			CLR "ENABLED?"
			END_IF
			PAUSE_two_sec
			END_MSG
		};

// -------------------------  T E C H   R E S E T S   M O D E  --------------------------

const char tech_resets_mode_intro_msg[] =
		{
		CLR " *TECH* *RESETS*" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char reset_recovery_fault_msg[] =
		{
		//  common
			IF RUSSIAN// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xCF\xD0\xC5\xC2\xDB\xD8\xC5\xCD" PAUSE_3qtr_sec
			CLR "\xC2\xD0\xC5\xCC\xDF" PAUSE_3qtr_sec
			CLR "\xC2\xCE\xD1\xD1\xD2\xC0\xCD-\xDF" PAUSE_one_sec
			ELSE
			CLR "RECOVERY" PAUSE_3qtr_sec
			CLR "FAULTS" PAUSE_3qtr_sec
			END_IF

			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

const char reset_passwords_msg[] =
		{
		//  common
			IF RUSSIAN// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xD1\xC1\xD0\xCE\xD1" PAUSE_3qtr_sec
			CLR "\xC2\xD1\xC5\xD5" PAUSE_3qtr_sec
			CLR "\xCF\xC0\xD0\xCE\xCB\xC5\xC9"
			ELSE
			CLR "RESET" PAUSE_3qtr_sec
			CLR "ALL" PAUSE_3qtr_sec
			CLR "PASSWRDS"
			END_IF
			PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};

// --------------------------- P A S S W O R D   R O U T I N E S -----------------------------------

const char pw_change_mgr_code_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
		CLR "\xD1\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_one_sec
		CLR "\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec
		CLR "\xCC\xC5\xCD\xC5\xC4\xC6" PAUSE_one_sec
		CLR "1 = \xC4\xC0"
		ELSE
		CLR "CHANGE" PAUSE_one_sec
		CLR " MGR" PAUSE_one_sec
		CLR " CODE ?" PAUSE_one_sec
		CLR "1 = YES"
		END_IF
		PAUSE_one_and_half_sec
		END_MSG
		};

const char pw_change_tech_code_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN 				// RUSSIAN ADDED: 7/10/2013	RED
		CLR "\xD1\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_one_sec
		CLR "\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec
		CLR "\xC8\xCD\xC6\xC5\xCD\xC5\xD0\xC0" PAUSE_one_sec
		CLR "1 = \xC4\xC0"
		ELSE
		CLR "CHANGE" PAUSE_one_sec
		CLR " TECH" PAUSE_one_sec
		CLR " CODE ?" PAUSE_one_sec
		CLR "1 = YES"
		END_IF
		PAUSE_one_and_half_sec
		END_MSG
		};

const char pw_change_usage_code_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN					// RUSSIAN ADDEd: 7/10/2013	RED
		CLR "\xD1\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_one_sec
		CLR "\xCF\xC0\xD0\xCE\xCB\xDC" PAUSE_one_sec
		CLR "\xC8\xD1\xD2\xCE\xD0\xC8\xC8" PAUSE_one_sec
		CLR "\xC3\xCE\xD2\xCE\xC2\xCE\xCA" PAUSE_one_sec
		CLR "1 = \xC4\xC0"
		ELSE
		CLR "CHANGE" PAUSE_one_sec
		CLR "USAGE" PAUSE_one_sec
		CLR "CODE ?" PAUSE_one_sec
		CLR "1 = YES"
		END_IF
		PAUSE_one_and_half_sec
		END_MSG
		};

const char pw_enter_new_code_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN 				// RUSSIAN ADDED: 7/10/2013	RED
		CLR "  \xC2\xC2\xC5\xC4\xC8\xD2\xC5 \xCD\xCE\xC2\xDB\xC9 \xCF\xC0\xD0\xCE\xCB\xDC  "
		CLR PAUSE_eighth_sec "P=\xC3\xCE\xD2\xCE\xC2" PAUSE_one_and_half_sec
		CLR PAUSE_eighth_sec "I=\xCA\xCE\xCD\xC5\xD6"
		ELSE
		CLR "    ENTER NEW CODE   "
		CLR PAUSE_eighth_sec " " sCHAR_CHECKMARK "=DONE" PAUSE_one_and_half_sec
		CLR PAUSE_eighth_sec " X=QUIT"
		END_IF
		PAUSE_one_and_half_sec
		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char pw_repeat_new_code_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
		CLR "  \xCF\xCE\xC2\xD2\xCE\xD0 \xCD\xCE\xC2\xCE\xC3\xCE \xCF\xC0\xD0\xCE\xCB\xDF  "
		CLR PAUSE_eighth_sec " " sCHAR_CHECKMARK "=\xC3\xCE\xD2\xCE\xC2" PAUSE_one_and_half_sec
		CLR PAUSE_eighth_sec " \xD5=\xCA\xCE\xCD\xC5\xD6"
		ELSE
		CLR "    REPEAT NEW CODE   "
		CLR PAUSE_eighth_sec " " sCHAR_CHECKMARK "=DONE" PAUSE_one_and_half_sec
		CLR PAUSE_eighth_sec " X=QUIT"
		END_IF
		PAUSE_one_and_half_sec
		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char pw_checkmark_done_x_quit_msg[] =
		{     //   "xxxxxxxx"
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
		CLR " " sCHAR_CHECKMARK "=\xC3\xCE\xD2\xCE\xC2" PAUSE_two_sec
		CLR PAUSE_eighth_sec "\xD5=\xCA\xCE\xCD\xC5\xD6"
		ELSE
		CLR " " sCHAR_CHECKMARK "=DONE" PAUSE_two_sec
		CLR PAUSE_eighth_sec " X=QUIT"
		END_IF
		PAUSE_one_and_half_sec
		CLR PAUSE_qtr_sec
		REPEAT_MSG
		};

const char pw_accept_new_code_msg[] =
		{     //   "xxxxxxxx    xxxxxxxx"
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013	RED
		CLR "*\xCF\xC0\xD0\xCE\xCB\xDC* \xC7\xC0\xCC\xC5\xCD\xC5\xCD"
		ELSE
		CLR " *CODE* " "CHANGED*"
		END_IF
		PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char pw_reject_new_code_msg[] =
		{     //   "xxxxxxxx    xxxxxxxx"
		IF RUSSIAN					// RUSSIAN ADDED: 7/10/2013	RED
		CLR "  \xCD\xC5 \xD1\xCE\xC2\xCF\xC0\xC4\xC0\xC5\xD2  " PAUSE_two_sec
		CLR "  \xCD\xC5 \xC7\xC0\xCC\xC5\xCD\xC5\xCD  "
		ELSE
		CLR " DID NOT" " MATCH " PAUSE_two_sec
		CLR "   NOT  " "CHANGED"
		END_IF
		PAUSE_two_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char pw_cancel_new_code_msg[] =
		{     //   "xxxxxxxx    xxxxxxxx"
		IF RUSSIAN 					// RUSSIAN ADDED: 7/10/2013	RED
		CLR "\xD5 \xCE\xD2\xCC\xC5\xCD\xC0\xD5 \xCE\xD2\xCC\xC5\xCD\xC0"
		ELSE
		CLR "X CANCEL" "X CANCEL"
		END_IF
		PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

//....................................................................................

/* -------------------------------- S T A T S   M O D E ----------------------------- */

const char stats_mode_intro_msg[] =
		{
		CLR " *STATS**MODE*" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char stats_last_reset_msg[] =
		{
			"  STATS LAST RESET ON...   "
			CLR
			END_MSG
		};

const char stats_pwr_live_hours_msg[] =
		{
			"  TOTAL RUNNING HRS   "
			CLR
			END_MSG
		};

const char stats_draft_fan_on_hours_msg[] =
		{
			"  DRAFT FAN 'ON' HRS   "
			CLR
			END_MSG
		};

const char stats_gas_modules_on_hours_msg[] =
		{
			"  IGN MOD 'ON' HRS   "
			CLR
			END_MSG
		};

const char stats_heat_on_hours_msg[] =
		{
			"  HEAT 'ON' HRS   "
			CLR
			END_MSG
		};

const char stats_melt_hours_msg[] =
		{
			"  MELT HRS   "
			CLR
			END_MSG
		};

const char stats_cook_hours_msg[] =
		{
			"  COOK HRS   "
			CLR
			END_MSG
		};

const char stats_idle_hours_msg[] =
		{
			"  IDLE HRS   "
			CLR
			END_MSG
		};

const char stats_filter_hours_msg[] =
		{
			"  FILTER HRS   "
			CLR
			END_MSG
		};

/* LOV does not support filter lockout.  cjv.
 const char stats_filter_lockout_hours_msg[] =
 {
 "  FILTER LOCKOUT HRS   "
 CLR
 END_MSG
 };
 */

const char stats_highest_left_oil_tmp_msg[] =
		{
			"  HIGHEST LEFT OIL TMP   "
			CLR
			END_MSG
		};

const char stats_highest_right_oil_tmp_msg[] =
		{
			"  HIGHEST RIGHT OIL TMP   "
			CLR
			END_MSG
		};

const char stats_highest_cpu_tmp_msg[] =
		{
			"  HIGHEST CPU TMP   "
			CLR
			END_MSG
		};

const char stats_pwr_up_cnt_msg[] =
		{
			"  POWER-UP'S CNT  "
			CLR
			END_MSG
		};

/*  G a s   I g n i t i o n   S t a t i s t i c s   */
const char stats_pilot_try_cnt_msg[] =
		{
			"  PILOT TRY CNT   "
			CLR
			END_MSG
		};

const char stats_pilot_success_cnt_msg[] =
		{
			"  PILOT SUCCESS CNT   "
			CLR
			END_MSG
		};

const char stats_xxxx_dropout_cnt_msg[] =
		{
			/*  msg_sub_digit[0]..[3] should identify dropout: FAN, MOD, etc.  */
			"  " SUB_0 SUB_1 SUB_2 SUB_3 " DROPOUT CNT   "
			CLR
			END_MSG
		};

/* Not used. cjv.
const char stats_reset_ign_mod_cnt_msg[] =
		{
			"  IGN MOD RESET CNT   "
			CLR
			END_MSG
		};

const char stats_esave_hours_msg[] =
		{
			"  E-SAVE HRS   "
			CLR
			END_MSG
		};
*/

const char stats_last_load_msg[] =
		{
			"   LAST LOAD   "
			CLR
			END_MSG
		};

/*
const char stats_actual_time_msg[] =
		{
		//  common
			IF RUSSIAN// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xC2\xD0\xC5\xCC\xD4\xC0\xCA\xD2"
			ELSE
			//  common
			CLR "ACTUAL" PAUSE_3qtr_sec
			CLR " TIME"
			END_IF
			PAUSE_3qtr_sec
			CLR PAUSE_qtr_sec
			REPEAT_MSG
		};
*/

const char stats_daily_stats_msg[] =
		{
		CLR "DAILY" PAUSE_one_sec
		CLR "STATS" PAUSE_one_sec
		END_MSG
		};

const char stats_review_usage_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xC8\xD1\xD2\xCE\xD0\xC8\xDF" PAUSE_one_sec
			CLR "\xC3\xCE\xD2\xCE\xC2\xCE\xCA"
			ELSE
			CLR "REVIEW" PAUSE_one_sec
			CLR "USAGE"
			END_IF
			PAUSE_one_sec
			END_MSG
		};

const char stats_reset_usage_pwd_msg[] =
		{
		IF RUSSIAN			// RUSSIAN ADDED: 7/9/2013	RED
			CLR "  \xD1\xC1\xD0\xCE\xD1 \xD3\xD7\xC5\xD2\xC0 \xC3\xCE\xD2\xCE\xC2\xCE\xCA  "
			ELSE
			CLR "  RESET USAGE  "
			END_IF

			END_MSG
		};
//  Note: the "ENTER CODE" part of the prompt is supplied
//  separately by the "enter_code_msg" defined above.

const char stats_usage_was_reset_msg[] =
		{
		CLR " *USAGE RESET*" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char stats_prod_usage_cnts_msg[] =
		{
			"  COOK CNTS  "
			CLR
			END_MSG
		};

const char stats_cook_stop_cnts_msg[] =
		{
			"  STOP CNTS  "
			CLR
			END_MSG
		};

const char stats_error_cnt_msg[] =
		{
			"  ERRORS CNT  "
			CLR
			END_MSG
		};

const char stats_error_log_msg[] =
		{
			"   ERROR LOG   "
			CLR
			END_MSG
		};

/*
const char stats_pwr_up_log_msg[] =
		{
			"   PWR UP LOG   "
			CLR
			END_MSG
		};
*/

const char stats_xxxx_ram_fade_cnt_msg[] =
		{
			/*  msg_sub_digit[0]..[3] should identify RAM: SYS, COOK, PROD, etc.  */
			"  " SUB_0 SUB_1 SUB_2 SUB_3 " RAM-FADE CNT   "
			CLR
			END_MSG
		};

const char stats_ram_data_trashed_cnt_msg[] =
		{
			"  RAM DATA ERROR CNT  "
			CLR
			END_MSG
		};

const char stats_data_total_loss_cnt_msg[] =
		{
			"  DATA TOTAL LOSS CNT  "
			CLR
			END_MSG
		};

const char stats_user_init_cnt_msg[] =
		{
			"  USER INIT'S CNT  "
			CLR
			END_MSG
		};

const char stats_auto_init_cnt_msg[] =
		{
			"  AUTO INIT'S CNT  "
			CLR
			END_MSG
		};

const char stats_activity_log_msg[] =
		{
			"   ACTIVITY LOG   "
			CLR
			END_MSG
		};

const char stats_reset_all_stats_id_msg[] =
		{
			"  RESET ALL STATS   "
			CLR
			END_MSG
		};

/* -------------------------------- T E C H   M O D E ---------------------------------------- */

const char tech_mode_intro_msg[] =
		{
		CLR "  *TECH**MODE*" PAUSE_one_sec
		CLR PAUSE_qtr_sec
		END_MSG
		};

const char tech_software_id_msg[] =
		{
			"   SOFTWARE   "
			CLR
			END_MSG
		};

const char tech_fryer_type_msg[] =
		{
			"   FRYER TYPE   "
			CLR
			END_MSG
		};

const char tech_heat_outputs_test_msg[] =
		{
		CLR "OUTPUTS" PAUSE_two_sec
		CLR
		END_MSG
		};

//  Analog inputs

/* Not used. cjv.
const char tech_left_oil_tmp_coh_msg[] =
		{
			"  LEFT OIL TEMP -- CALIB/OFFSET/HIGHEST   "
			CLR
			END_MSG
		};

const char tech_right_oil_tmp_coh_msg[] =
		{
			"  RIGHT OIL TEMP -- CALIB/OFFSET/HIGHEST   "
			CLR
			END_MSG
		};

const char tech_rtd_i_2pt_cal_msg[] =
		{
		CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 PAUSE_one_and_half_sec
		CLR "2PT CAL" PAUSE_one_and_half_sec
		CLR
		END_MSG
		};
*/

const char tech_rtd_i_ofs_cal_msg[] =
		{
		CLR SUB_0 SUB_1 SUB_2 SUB_3 SUB_4 SUB_5 SUB_6 PAUSE_one_and_half_sec
		CLR "OFST CAL" PAUSE_one_and_half_sec
		CLR
		END_MSG
		};

const char tech_left_safety_circuit_msg[] =
		{
			"  LEFT SAFETY CIRCUIT   "
			CLR
			END_MSG
		};

const char tech_right_safety_circuit_msg[] =
		{
			"  RIGHT SAFETY CIRCUIT   "
			CLR
			END_MSG
		};

const char tech_cpu_tmp_coh_msg[] =
		{
			"  CPU" sCHAR_DEGREE " -- CONTROL TEMP -- CALIB/OFFSET/HIGHEST   "
			CLR
			END_MSG
		};

const char tech_ad_ch_x_msg[] =
		{
			"  VIEW A-D CHANNEL  "
			CLR
			END_MSG
		};

/* Not used on MOV.  cjv.
const char tech_aif_info_msg[] =
		{
		CLR
		"AIF INFO" PAUSE_one_and_half_sec
		CLR
		END_MSG
		};
*/

const char tech_dig_inputs_msg[] =
		{
		CLR
		"INPUTS" PAUSE_one_and_half_sec
		CLR
		END_MSG
		};

const char tech_all_on_test_msg[] =
		{
			"  ALL-ON DISPLAY TEST   "
			CLR
			END_MSG
		};

const char tech_seg_test_msg[] =
		{
			"  SEGMENTS TEST   "
			CLR
			END_MSG
		};

const char tech_digit_test_msg[] =
		{
			"  DIGITS TEST   "
			CLR
			END_MSG
		};

const char tech_dec_pt_test_msg[] =
		{
			"  DECIMAL PTS TEST   "
			CLR
			END_MSG
		};

const char tech_led_test_msg[] =
		{
			"  LED'S TEST   "
			CLR
			END_MSG
		};

const char tech_pushbutton_test_msg[] =
		{
			"  PUSH-BUTTON TEST   "
			CLR
			END_MSG
		};

/* Not used. cjv.
const char tech_left_right_prod_init_msg[] =
		{
		CLR "L/R" PAUSE_3qtr_sec
		CLR "PROD" PAUSE_3qtr_sec
		CLR "INIT" PAUSE_3qtr_sec
		CLR
		END_MSG
		};
*/

const char tech_total_init_id_msg[] =
		{
		CLR "  DO TOTAL INIT   "
		CLR
		END_MSG
		};

/* --------------------------- M F G   T E S T   M O D E ------------------------------------ */

const char mfg_pwd_msg[] =
		{
		/*  Note: the "ENTER CODE" part of the prompt is supplied  */
		/*  separately by the "enter_code_msg" defined above.      */
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013
			CLR "\xD4\xC0\xC1\xD0\xC8\xCA\xC0"
			ELSE
			CLR "MFG"
			END_IF
			PAUSE_two_sec
			END_MSG
		};

const char mfg_mode_intro_msg[] =
		{
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013	RED
			CLR " \xD0\xC0\xC7\xC4\xC5\xCB \xD4\xC0\xC1\xD0\xC8\xCA\xC0 "
			ELSE
			CLR "  - MFG MODE -"
			END_IF
			PAUSE_one_sec
			CLR PAUSE_half_sec
			END_MSG
		};

const char prog_fryer_serial_num_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			"\xC8\xC7\xCC\xC5\xCD\xC8\xD2\xDC" PAUSE_two_sec
			CLR "\xD1\xC5\xD0.\xCD\xCE\xCC."
			ELSE
			CLR "S/N" PAUSE_two_sec
			CLR sCHAR_CHECKMARK "EDIT"
			END_IF
			PAUSE_two_sec
			CLR
			END_MSG
		};

const char mfg_calibrate_all_six_probes_msg[] =
		{
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			CLR "\xCA\xC0\xCB\xC8\xC1-\xCA\xC0" PAUSE_half_sec
			CLR "\xC4\xC0\xD2\xD7\xC8\xCA\xCE\xC2" PAUSE_half_sec
			CLR "\xCA\xC0\xD7\xC5\xD1\xD2\xC2\xC0" PAUSE_half_sec
			CLR "\xCC\xC0\xD1\xCB\xC0"
			ELSE
			CLR "CALIB." PAUSE_half_sec
			CLR " ALL" PAUSE_half_sec
			CLR "PROBES"
			END_IF
			PAUSE_half_sec
			END_MSG
		};

/* Not used. cjv.
const char mfg_left_oil_tmp_2pt_cal_msg[] =
		{
		CLR
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCA\xC0\xCB\xC8\xC1\xD0\xCE\xC2\xC0\xD2\xDC \xCB\xC5\xC2\xD3\xDE \xD6\xC5\xCF\xDC \xD2\xC5\xCC\xCF\xC5\xD0\xC0\xD2\xD3\xD0\xDB \xCC\xC0\xD1\xCB\xC0  "
			ELSE
			"  LEFT OIL TEMP CIRCUIT CAL  "
			END_IF
			CLR
			END_MSG
		};

const char mfg_right_oil_tmp_2pt_cal_msg[] =
		{
		CLR
		IF RUSSIAN				// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCA\xC0\xCB\xC8\xC1\xD0\xCE\xC2\xC0\xD2\xDC \xCF\xD0\xC0\xC2\xD3\xDE \xD6\xC5\xCF\xDC \xD2\xC5\xCC\xCF\xC5\xD0\xC0\xD2\xD3\xD0\xDB \xCC\xC0\xD1\xCB\xC0  "
			ELSE
			"  RIGHT OIL TEMP CIRCUIT CAL  "
			END_IF
			CLR
			END_MSG
		};
*/

const char mfg_audio_test_msg[] =
		{
		IF RUSSIAN				// RUSIAN ADDED: 7/10/2013	RED
			CLR "  \xD2\xC5\xD1\xD2 \xD1\xCF\xC8\xCA\xC5\xD0\xC0  "
			ELSE
			CLR "  AUDIO TEST   "
			END_IF
			END_MSG
		};

/* Not used. cjv.
const char mfg_drain_and_return_valves_msg[] =
		{
		CLR
		IF RUSSIAN 			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xD2\xC5\xD1\xD2 \xD1\xCB\xC8\xC2\xCD\xDB\xD5 \xC8 \xCE\xC1\xD0\xC0\xD2\xCD\xDB\xD5 \xCA\xCB\xC0\xCF\xC0\xCD\xCE\xC2  "
			ELSE
			"  DRAIN VALVES "
			END_IF
			END_MSG
		};

const char mfg_fryer_run_test_msg[] =
		{
		CLR
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xD2\xC5\xD1\xD2 \xCD\xC0\xC3\xD0\xC5\xC2\xC0  "
			ELSE
			"  FRYER HEAT TEST   "
			END_IF
			END_MSG
		};

const char mfg_drain_vats_msg[] =
		{
		CLR
		IF RUSSIAN			// RUSSIAN ADDED: 7/10/2013	RED
			"  \xCA\xCB\xC0\xCF\xC0\xCD\xC0 \xD1\xCB\xC8\xC2\xC0 \xC2\xD1\xC5\xD5 \xC2\xC0\xCD\xCD  "
			ELSE
			"  DRAIN VATS   "
			END_IF
			END_MSG
		};
*/

/* ++++++++++  e n d   o f   M s g C o n s t    c o n s t s e g  +++++++++++ */

/*      V I R T U A L   D I S P L A Y   D A T A   S T R U C T U R E

 *  This data structure is used as a local work area to perform all the
 *  messaging functions for scrolling messages, message sequences, etc.
 *  The simplest way to understand this data structure is to picture it
 *  as a small, one-line display module -- like a vacuum fluorescent or
 *  lcd display module.
 *
 *  We generally work with only the leftmost N chars of the module -- as
 *  indicated by the "dest_width" (destination width) parameter of the
 *  subroutine call.  The module provides basic display funtions -- clear
 *  line, cursor positioning, character scrolling, etc.
 *
 *  Characters are fetched from the message and processed as follows:
 *
 *    If the next character is a displayable character:
 *
 *         if room to display it, put it into current digit
 *              and increment the cursor to the next position
 *
 *         else if no room to display it (ie cursor already at
 *              the right edge of the display), then pause for
 *              a scroll delay, then when the delay is over
 *              shift everything left one position and scroll
 *              the next character in at right.
 *
 *    Else if the next character is a command code
 *
 *         Process the command code.  Some commands, like cursor
 *              positioning, delay requests, etc, may be followed
 *              by a parameter byte (ie delaycode, delayvalue )
 *
 *  Characters are fetched and processed repeatedly until either a
 *  scroll delay, a requested delay (delay command code), or a
 *  "message end" code is encountered, at which point the Messager
 *  routine returns to the caller.  Delays are performed using calls
 *  to the Messager routine as a time base.  For example, if a one-second
 *  delay is required, and the Messager is called 8 times per second,
 *  then the delay is accomplished by counting the next 8 calls to
 *  the Messager routine before moving on to the next character in the message.
 *
 *  Messages which are to run one time through should be terminated
 *  with the "message end" command.  Once the end of the message is reached,
 *  the virtual display will assume the "Done" state, which can be
 *  tested for by a call to the "msg_is_done" routine.  For example,
 *  to display the message "invalid number, try again" one time, and
 *  then return to data entry mode:
 *
 *              if (entry_mode = invalid)
 *                   {
 *
 *                   / display the "invalid" message /
 *                   disp_msg( invalid_msg, &alpha_digit[0], 10 );
 *
 *                   / if message is done, return to normal entry mode /
 *                   if (msg_is_done( invalid_msg ) )
 *                        entry_mode = normal;
 *                   }
 *
 *
 *  A message which is to automatically repeat should be terminated with
 *  the "repeat" command -- no "message end" is required.  An auto-repeating
 *  message will never be "done".
 *
 *  Note: a repeating message which has no delays and is too short to
 *  generate an automatic scroll delay can result in an infinite loop here.
 *
 *  Once we have performed the appropriate message functions, and have
 *  a message or part of a message displayed in the virtual display
 *  module, we copy those message characters from the virtual display
 *  digits into the indicated destination display digits.  These
 *  destination digits are generally the actual LED display digits
 *  on the target system display board.

 - */

#define VD_INIT          0
#define VD_READY         1
#define VD_SCROLL_DELAY  2
#define VD_PAUSE_DELAY   3
#define VD_MSG_DONE      4

/*  At start (init) of each message, we set default scroll rate:  */
#define DEFAULT_SCROLL_TICKS  2   /* 2 ticks = 2/8ths ec = 1/4 sec */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/*---------------------------------------------------------------------------------------
 *  p u _ i n i t _ m s g _ s y s                   (called BEFORE interrupts are enabled)
 *
 *  This routine takes care of initializing all messaging parameters.
 *
 *--------------------------------------------------------------------------------------*/
void pu_init0_msg_sys(void)
{
	//  First of all, reset all of our messaging structures
	reset_all_msg_disp();

	//  Assign some valid value here...
	msg_mgr_ptr = &left_msg_mgr;
}

/*-----------------------------------------------------------------------------
 *  r e s e t _ a l l _ m s g _ d i s p   (Reset Message Display)  Function
 *
 *  This routine simply resets Messager1's (*msg_mgr_ptr).state to VD_INIT.
 *
 *  Input:
 *
 *  Output:
 *
 *  Create Date:         2 May 95
 *  Revision Record:     A - 2 May 95 - Original
 *-----------------------------------------------------------------------------*/

void reset_all_msg_disp(void)
{

	left_msg_mgr.state = VD_INIT;
	right_msg_mgr.state = VD_INIT;
}

/*-----------------------------------------------------------------------------
 *  r e s e t _ m s g _ d i s p   (Reset Message Display)  Function
 *
 *  This routine simply resets the appropriate msg mgr to the "init" state
 *
 *  Input:
 *
 *  Output:
 *
 *  Create Date:         2 May 95
 *  Revision Record:     A - 2 May 95 - Original
 *-----------------------------------------------------------------------------*/

void reset_msg_disp(const char *dest_ptr)
{

	//  L e f t   S i d e   o r   R i g h t   S i d e ?
	//  If the destination address (display digits address) is on right side
	//  of the display, we'll use right-side message manager.  Otherwise, we'll
	//  use left-side message manager.  Note that for "global" messages, i.e. in
	//  prog modes, etc., left-msg stuff can spill over into right half of display.
	if (dest_ptr >= &main_disp.digit[8])
		msg_mgr_ptr = &right_msg_mgr;
	else
		msg_mgr_ptr = &left_msg_mgr;

	(*msg_mgr_ptr).state = VD_INIT;
	(*msg_mgr_ptr).displayed_cnt = 0;
}

/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */
/* -------------------------------------------------------------------------- */

static char token; /*  Command byte from the message script  */
static char token_parm; /*  Parameter following the command byte  */

static char nest_count; /*  Used for "scan ahead" actions in "IF" processing  */

static const char *skip_ptr;      //  Used by "skip" routines below

/*-----------------------------------------------------------------------------
 *  s k i p _ t o _ E N D _ I F
 *
 *  This routine parses the current message script up to the END_IF token
 *  on the same level as the current execution level (exe_level).
 *
 *-----------------------------------------------------------------------------*/

static const char* skip_to_END_IF(const char *msg_ptr)
{
	/*  Note: token assignments specifically allocate values in order:   */
	/*   all other tokens < IF < ELSE_IF < ELSE < END_IF < REPEAT < END  */

	skip_ptr = msg_ptr;

	/*  Reset the "nest" count.  This variable tracks "IF" structure     */
	/*  levels relative to the starting level, to assure we don't stop   */
	/*  on an END_IF token that belongs to the wrong IF...               */
	nest_count = 0;

	/*  Scan through until we find ELSE_IF, ELSE, or END_IF on the same  */
	/*  nesting level that we are currently on.                          */
	do
	{
		/*  Speed ahead here until we encounter    */
		/*  an IF, ELSE_IF, ELSE, or END_IF token. */
		while (*skip_ptr < IF_token)
			skip_ptr++;
		/*  Grab the token and advance the pointer.    */
		/*  (If it turns out this is where we need to  */
		/*  stop, we'll back the pointer up again...)  */
		token = *(skip_ptr)++;

		/*  If we hit END_IF on nest count 0, then back  */
		/*  the pointer up -- we've found our target.    */
		if ((token >= END_IF_token) && (nest_count == 0))
		{
			skip_ptr--;
		}
		/*  Else we stopped on IF, or on nested ELSE_IF, ELSE, or END_IF.  */
		/*  Use IF and END_IF's to track nesting count, then destroy the   */
		/*  token so the exit code below will not use it to exit...        */
		else
		{
			/*  Track the nesting levels  */
			if (token == IF_token)
				nest_count++;
			else if (token == END_IF_token)
				nest_count--;
			/*  Destroy this token  */
			token = 0;
		}

	} while (token < END_IF_token);

	return (skip_ptr);
}

/*-----------------------------------------------------------------------------
 *  s k i p _ p a s t _ t h i s _ i n d e n t
 *
 *  This routine parses the current message script up to the next
 *  ELSE_IF, ELSE, or END_IF token at the current "if_token_indent" level.
 *
 *-----------------------------------------------------------------------------*/

static const char* skip_past_this_indent(const char *msg_ptr)
{
	/*  Note: token assignments specifically allocate values in order:   */
	/*   all other tokens < IF < ELSE_IF < ELSE < END_IF < REPEAT < END  */

	skip_ptr = msg_ptr;

	/*  Reset the "nest" count.  This variable tracks "IF" structure     */
	/*  levels relative to the starting level, to assure we don't stop   */
	/*  on an ELSE_IF or END_IF, etc, that belongs to the wrong IF...    */
	nest_count = 0;

	/*  Scan through until we find ELSE_IF, ELSE, or END_IF on the same  */
	/*  nesting level that we are currently on.                          */
	do
	{
		/*  Speed ahead here until we encounter    */
		/*  an IF, ELSE_IF, ELSE, or END_IF token. */
		while (*skip_ptr < IF_token)
			skip_ptr++;
		/*  Grab the token and advance the pointer.    */
		/*  (If it turns out this is where we need to  */
		/*  stop, we'll back the pointer up again...)  */
		token = *(skip_ptr)++;

		/*  If we hit ELSE_IF, ELSE, or END_IF on nest count 0,  */
		/*  then back the pointer up -- we've found our target.  */
		if ((token >= ELSE_IF_token) && (nest_count == 0))
		{
			skip_ptr--;
		}
		/*  Else we stopped on IF, or on nested ELSE_IF, ELSE, or END_IF.  */
		/*  Use IF and END_IF's to track nesting count, then destroy the   */
		/*  token so the exit code below will not use it to exit...        */
		else
		{
			/*  Track the nesting levels  */
			if (token == IF_token)
				nest_count++;
			else if (token == END_IF_token)
				nest_count--;
			/*  Destroy this token  */
			token = 0;
		}

	} while (token < ELSE_IF_token);

	return (skip_ptr);
}

/*-----------------------------------------------------------------------------
 *  d i s p _ m s g    (Display Message)  Function
 *
 *  This routine displays the message passed here.
 *
 *  Input:
 *
 *  Output:
 *
 *  Create Date:         24 Apr 95
 *  Revision Record:     A - 24 Apr 95 - Original
 *-----------------------------------------------------------------------------*/

void disp_msg(const char *p_msg_start_ptr, char *p_dest_ptr, uint8_t p_dest_width)
{
	/*  These variables are used in processing the message data  */
	static uint8_t i;
	static char next_char;

	static char *dest_ptr; /* Local static copies of dest_ptr and  */
	static uint8_t dest_width; /*  dest_width make code faster...      */

	uint8_t this_call_already_did_repeat;

	//  L e f t   S i d e   o r   R i g h t   S i d e ?
	//  If the destination address (display digits address) is on right side
	//  of the display, we'll use right-side message manager.  Otherwise, we'll
	//  use left-side message manager.  Note that for "global" messages, i.e. in
	//  prog modes, etc., left-msg stuff can spill over into right half of display.
	if (p_dest_ptr >= &main_disp.digit[8])
		msg_mgr_ptr = &right_msg_mgr;
	else
		msg_mgr_ptr = &left_msg_mgr;

	//  Copy parameters into local static variables
	dest_width = p_dest_width;
	dest_ptr = p_dest_ptr;

	//  TO PREVENT INFINITE LOOPS FROM MALFORMED MESSAGES:
	//  Make sure we only allow ONE "repeat msg" per call here.  If the message is
	//  malformed -- missing END_IF, improper nesting, etc. -- it was possible to get
	//  an infinite loop here in this routine until watchdog timer reset the control.
	//  By blocking multiple repeats in the same call we prevent infinite loops.
	this_call_already_did_repeat = FALSE;

	/* First of all, see if we need to auto-initialize.  If the Virtual Display   */
	/* is now being assigned a different message than before, re-init everything. */
	if ((*msg_mgr_ptr).msg_start_ptr != p_msg_start_ptr)
		(*msg_mgr_ptr).state = VD_INIT;

	/* Now see if we need to initialize, due to auto-init or user requested init */
	if ((*msg_mgr_ptr).state == VD_INIT)
	{
		(*msg_mgr_ptr).msg_start_ptr = p_msg_start_ptr;
		(*msg_mgr_ptr).msg_ptr = p_msg_start_ptr;
		(*msg_mgr_ptr).scroll_ticks = DEFAULT_SCROLL_TICKS;
		(*msg_mgr_ptr).ticker = 0;
		(*msg_mgr_ptr).cursor = 0;
		(*msg_mgr_ptr).state = VD_READY;
		/*  Reset the "signal" code to 0  */
		(*msg_mgr_ptr).signal_code = 0;
		/*  Reset the "IF" statement parsing counts  */
		(*msg_mgr_ptr).exe_indent = 0;
		(*msg_mgr_ptr).if_token_indent = 0;
		/*  Reset the "message displayed" count  */
		(*msg_mgr_ptr).displayed_cnt = 0;
	}

	/*  Else did we leave last time due to a scroll delay?  */
	/*  If so, decrement the ticker.  If the scroll delay   */
	/*  has expired, perform the scroll now... (resume)     */
	else if ((*msg_mgr_ptr).state == VD_SCROLL_DELAY)
	{
		(*msg_mgr_ptr).ticker--;
		if ((*msg_mgr_ptr).ticker == 0)
		{
			/* Shift all the digits over one position   */
			/*  for (I=0;I<=9;I++)                      */
			/*     (*msg_mgr_ptr).digit[I] = (*msg_mgr_ptr).digit[I+1]; */
			/* ------ HARDCODED FOR EFFICIENCY! ------- */
			memmove(&((*msg_mgr_ptr).digit[0]), &((*msg_mgr_ptr).digit[1]), 15);

			(*msg_mgr_ptr).cursor--;
			(*msg_mgr_ptr).state = VD_READY;
		}
	}

	/*  Else did we leave last time due to a requested "Pause" delay?  */
	/*  If so, see if the delay has expired.                           */
	else if ((*msg_mgr_ptr).state == VD_PAUSE_DELAY)
	{
		(*msg_mgr_ptr).ticker--;
		if ((*msg_mgr_ptr).ticker == 0)
			(*msg_mgr_ptr).state = VD_READY;
	}

	/*    M e s s a g e    P r o c e s s i n g   L o o p :                         */
	/*  If we are now "Ready", fetch and process characters until "blocked" again  */

	while ((*msg_mgr_ptr).state == VD_READY)
	{
		/*  Get the next "token" or character from the current pointer location,  */
		/*  and advance the pointer.  In most cases, we "consume" this character  */
		/*  immediately, either by displaying it or by executing the command it   */
		/*  represents.  If it turns out we cannot process this character because */
		/*  it is a display character and we need to wait for a scroll delay,     */
		/*  then we'll back the pointer up again, so it points to the same place  */
		/*  when we come back after the scroll delay expires.                     */
		next_char = *((*msg_mgr_ptr).msg_ptr);
		(*msg_mgr_ptr).msg_ptr++;

		if (next_char <= MAX_DISPLAYABLE_CHAR)
		{
			/*  Displayable character  */
			if ((*msg_mgr_ptr).cursor < dest_width)
			{
				/*  If cursor is in displayable area, put character  */
				/*  at cursor digit and then advance the cursor.     */
				/*  (Note: Substitution characters handled below...) */
				(*msg_mgr_ptr).digit[(*msg_mgr_ptr).cursor] = next_char;
				(*msg_mgr_ptr).cursor++;
			}
			else
			{
				/*  Else we need to execute a scroll delay before   */
				/*  we can use the new character.  Put msg_ptr back */
				/*  where it was -- we'll use character later...    */
				(*msg_mgr_ptr).msg_ptr--;
				(*msg_mgr_ptr).state = VD_SCROLL_DELAY;
				(*msg_mgr_ptr).ticker = (*msg_mgr_ptr).scroll_ticks;
			}
		}

		else
		{
			/*  The current character is a command "token" -- grab it and advance the pointer.  */
			token = next_char;

			/*  Handle the command token.  Pointer is already advanced to next byte past the command.  */
			switch (token)
			{
			case END_MSG_token:
				/*  If we have found the end, signal "Done"  */
				(*msg_mgr_ptr).state = VD_MSG_DONE;
				/*  Increment the "msg displayed count".  This count is incremented every time
				 *  we hit the end of a message -- whether we repeat it or not.  The count
				 *  is automatically reset at start of a new message, and may also be reset by
				 *  the caller, if desired.  This lets caller count number of message iterations
				 *  -- useful in sounding a beep every 4th message, etc.  */
				(*msg_mgr_ptr).displayed_cnt++;
				break;

			case REPEAT_MSG_token:
				/*  Increment the "msg displayed count".  This count is incremented every time
				 *  we hit the end of a message -- whether we repeat it or not.  The count
				 *  is automatically reset at start of a new message, and may also be reset by
				 *  the caller, if desired.  This lets caller count number of message iterations
				 *  -- useful in sounding a beep every 4th message, etc.  */
				(*msg_mgr_ptr).displayed_cnt++;
				/*  Repeat (restart) the message  */
				(*msg_mgr_ptr).msg_ptr = p_msg_start_ptr;
				(*msg_mgr_ptr).scroll_ticks = DEFAULT_SCROLL_TICKS;
				/*  Reset the "signal" code to 0  */
				(*msg_mgr_ptr).signal_code = 0;
				/*  Reset the "IF" statement parsing counts  */
				(*msg_mgr_ptr).exe_indent = 0;
				(*msg_mgr_ptr).if_token_indent = 0;

				//  Guard against infinite loops from malformed msgs.
				//  Should never have multiple "repeats" executed in the
				//  same function call here.
				if (this_call_already_did_repeat)
				{
					//  Exit out now and enforce a 2-second "pause" delay
					(*msg_mgr_ptr).state = VD_PAUSE_DELAY;
					(*msg_mgr_ptr).ticker = 16;
				}
				else
					this_call_already_did_repeat = TRUE;

				break;

			case IF_token:
				/*  If we're parsing this IF token, it must be at the   */
				/*  same indent level as the msg code we are executing. */
				(*msg_mgr_ptr).if_token_indent = (*msg_mgr_ptr).exe_indent;

				/*  Current token is "IF": get the language code parameter  */
				token_parm = *((*msg_mgr_ptr).msg_ptr);
				(*msg_mgr_ptr).msg_ptr++;

				/*  If parameter matches current language setting, then    */
				/*  take this path & move exec over to next indent level.  */
				/*  Pointer is already pointing at next part of message.   */
				if (language_code == token_parm)
				{
					/*  TRUE: take this path  */
					(*msg_mgr_ptr).exe_indent++;
				}
				else
				{
					/*  FALSE: Scan ahead to next ELSE-IF, ELSE, or END-IF   */
					/*  in the current IF structure. (ie scan past msg code  */
					/*  we would have executed if the condition was true.)   */
					(*msg_mgr_ptr).msg_ptr = skip_past_this_indent((*msg_mgr_ptr).msg_ptr);
					/* on return, points to ELSE_IF, ELSE, END_IF */
				}

				break;

			case ELSE_IF_token:
				/*  "ELSE_IF" has a language code parameter. Grab it now and advance ptr  */
				token_parm = *((*msg_mgr_ptr).msg_ptr)++;

				/*  If token_indent < exe_indent, then the "ELSE_IF" terminates  */
				/*  the indented message code we are currently executing.        */
				/*  Come back from indent code & discard rest of current IF.     */
				if ((*msg_mgr_ptr).if_token_indent < (*msg_mgr_ptr).exe_indent)
				{
					/*  Move execution back out one level  */
					(*msg_mgr_ptr).exe_indent--;
					/*  Discard the rest of the current IF structure  */
					/*  by skipping ahead to matching END_IF          */
					(*msg_mgr_ptr).msg_ptr = skip_to_END_IF((*msg_mgr_ptr).msg_ptr);
				}
				/*  Else if we are parsing and hit ELSE-IF on same indent we are  */
				/*  currently executing, then we haven't had any hits yet in the  */
				/*  current "IF" structure.  See if we should take this path.     */
				else
				{
					/*  If parameter matches current language setting, then    */
					/*  take this path & move exec over to next indent level.  */
					/*  Pointer is already pointing at next part of message.   */
					if (language_code == token_parm)
					{
						/*  TRUE: take this path  */
						(*msg_mgr_ptr).exe_indent++;
					}
					else
					{
						/*  FALSE: Scan ahead to next ELSE-IF, ELSE, or END-IF   */
						/*  in the current IF structure. (ie scan past msg code  */
						/*  we would have executed if the condition was true.)   */
						(*msg_mgr_ptr).msg_ptr = skip_past_this_indent((*msg_mgr_ptr).msg_ptr);
					}
				}
				break;

			case ELSE_token:
				/*  If token_indent < exe_indent, then the "ELSE" terminates  */
				/*  the indented message code we are currently executing.     */
				/*  Come back from indent code & discard rest of current IF.  */
				if ((*msg_mgr_ptr).if_token_indent < (*msg_mgr_ptr).exe_indent)
				{
					/*  Move execution back out one level  */
					(*msg_mgr_ptr).exe_indent--;
					/*  Discard the rest of the current IF structure  */
					/*  by skipping ahead to matching END_IF          */
					(*msg_mgr_ptr).msg_ptr = skip_to_END_IF((*msg_mgr_ptr).msg_ptr);
				}
				/*  Else if we are parsing and hit ELSE, then we haven't had   */
				/*  any hits yet in current "IF" structure, so we need to take */
				/*  this path.  Move execution over into the "else" indent...  */
				else
				{
					(*msg_mgr_ptr).exe_indent++;
				}
				break;

			case END_IF_token:
				/*  If token_indent < exe_indent, then the "END_IF" terminates  */
				/*  the indented message code we are currently executing.       */
				if ((*msg_mgr_ptr).if_token_indent < (*msg_mgr_ptr).exe_indent)
				{
					/*  Move execution back out one level  */
					(*msg_mgr_ptr).exe_indent--;
				}

				/*  Now back out one level of IF token nesting  */
				(*msg_mgr_ptr).if_token_indent--;
				break;

			case CLR_token:
				case CLR_XEND_token:
				/*  Clear line (all blanks), set cursor at beginning or at end  */
				memset(&(*msg_mgr_ptr).digit[0], ' ', 16);
				if (token == CLR_token)
					(*msg_mgr_ptr).cursor = 0;
				else
					(*msg_mgr_ptr).cursor = dest_width - 1;
				break;

			case JUMP_TO_YES_NO_token:
				//  We often want the current message to end with YES NO display,
				//  then repeat at start of original message.  To avoid a lot of
				//  redundant YES NO text in the messages, this feature will let
				//  us jump the working pointer to a standard YES NO message, 
				//  which ends with a "repeat" message, which takes us back to
				//  the start of the *original* message.
				(*msg_mgr_ptr).msg_ptr = yes_no_then_blanks_and_repeat_msg;
				break;

			case SET_SCROLL_token:
				/*  Set Scroll Rate -- next byte is scroll delay rate   */
				/*  "SetScroll, 0" ==> set rate to System Default rate  */
				(*msg_mgr_ptr).scroll_ticks = *((*msg_mgr_ptr).msg_ptr);
				(*msg_mgr_ptr).msg_ptr++;
				if ((*msg_mgr_ptr).scroll_ticks == 0)
					(*msg_mgr_ptr).scroll_ticks = DEFAULT_SCROLL_TICKS;
				break;

			case SET_XPOSN_token:
				/*  Set cursor Position -- next byte is cursor position.     */
				/*  If Requested Position > dest_width, cursor = dest_width. */
				(*msg_mgr_ptr).cursor = *((*msg_mgr_ptr).msg_ptr);
				(*msg_mgr_ptr).msg_ptr++;
				if ((*msg_mgr_ptr).cursor > dest_width)
					(*msg_mgr_ptr).cursor = dest_width;
				break;

			case SET_SIGNAL_token:
				/*  Set "signal" value equal to byte that follows...      */
				/*  The signal is used to communicate message progress,   */
				/*  etc, back to the application code.  This can be used  */
				/*  to coodinate led or audio activity with the message.  */
				(*msg_mgr_ptr).signal_code = *((*msg_mgr_ptr).msg_ptr);
				(*msg_mgr_ptr).msg_ptr++;

				break;

			case DO_QUERY_BEEPS_token:
				//  Sound the "query beeps" song (lo-hi beeps), unless
				//  some other song is already playing
				if (SongIsPlaying == FALSE)
					start_song(query_song);
				break;

			case DO_ATTENTION_BEEPS_token:
				//  Sound the "attention beeps" song (lo-hi beeps), unless
				//  some other song is already playing
				if (SongIsPlaying == FALSE)
					start_song(attention_song);
				break;

			default:
				//  Is this one of the single-byte "Pause" commands?
				if ((token >= FIRST_PAUSE_X_token) && (token <= LAST_PAUSE_X_token))
				{
					//  Requested Pause -- pause delay is in low 4 bits.
					//  Add 1/8th to low 4 bits: 0xE0 is pause 1/8th,
					//  0xEF is pause 16/8ths (ie pause two seconds).
					(*msg_mgr_ptr).state = VD_PAUSE_DELAY;
					(*msg_mgr_ptr).ticker = (token & 0x0F) + 1;
				}
				//  Else ignore the token...
				break;

			} /*  end of switch(token)  */

		}

	} /*  end of while loop  */

	/*  Finally, copy the Virtual Display Line into the Destination digits --     */
	/*  checking for "substitution characters" as we go.  We do the substitution  */
	/*  here (performed each time we call this routine) in order to get a real-   */
	/*  time update in the substitution digits.  If we performed substitution in  */
	/*  the loop above, the character value would be fixed as soon as we put it   */
	/*  into the virtual display.                                                 */
	for (i = 0;i < dest_width;i++)
	{
		/*  Get the next character from the virtual display  */
		next_char = (*msg_mgr_ptr).digit[i];
		/*  Check for substition character...  */
		if (next_char <= MAX_MSG_SUB_DIGIT)
			next_char = msg_sub_digit[(int)next_char];
		/*  Copy character into destination display digit  */
		(*dest_ptr++) = next_char;
	}

}

/*-----------------------------------------------------------------------------
 *  m s g _ i s _ d o n e  (Message Is Done)  Function
 *
 *  This routine lets the caller check to see if the current message is done
 *
 *  THIS ROUTINE AUTOMATICALLY EXAMINES WHATEVER MSG_MGR DATA STRUCTURE
 *  (left_msg_mgr or right_msg_mgr) WAS MOST RECENTLY ACCESSED BY THE
 *  DISP_MSG() ROUTINE!
 *
 *  Input:
 *
 *  Output:
 *
 *  Create Date:         2 May 95
 *  Revision Record:     A - 2 May 95 - Original
 *
 *   29 Jan 97:  This routine used to require the message pointer as a parameter.
 *                 i.e. " if ( msg_is_done(hello_msg) ) exit_flag = TRUE; "
 *
 *               I changed this routine to NOT require any parameter at all.
 *               This routine is virtually always called just after a call to
 *               the "disp_msg()" routine, which then guarantees that the
 *               message being displayed is the one we're asking about...
 *-----------------------------------------------------------------------------*/

uint8_t msg_is_done(void)
{
	/*  Message is done if and only if:        */
	/*     (*msg_mgr_ptr).state = VD_MSG_DONE  */
	return ((*msg_mgr_ptr).state == VD_MSG_DONE);
}

/*  end of file  */

