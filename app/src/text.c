/* *********************************************************************** */
/*                                                                         */
/*                               T e x t . C                               */
/*                                                                         */
/*  This file supplies general-use text display routines, which display    */
/*  static text (not scrolling, etc) into destination DigType variables.   */
/*                                                                         */
/* *********************************************************************** */

#include "MyDefs.h"

#include "Display.h"
#include "Products.h"
#include "Put.h"
#include "SysParms.h"    /* Language support  */


/*    T E X T   D E F I N I T I O N S          */

/* General use: */

/*  NOTE: the numbers at the end of the label indentify how many characters   */
/*  the text string will occupy when printed into a display or comm line.     */
/*  For example, "dashes_text5" would print exactly 5 dashes.                 */


// +++++++++++++++++++++++++++++ c o n s t s e g   T e x t _ C o n s t ++++++++++++++++++++++++++++++++++++++

/*  A n a l o g   I n p u t   S t a t u s   V a l u e s   */
/* This text array must match the defined AINP_XXX status codes. */
/* These values are set up for 4-digit display formats.          */
const char ainp_status_text5[][6] = { "-OK- ", "-LO- ", "-HI- ", "---- ",
                                      "FAIL ", "OPEN ", "SHRTD" };
                                     


//  These are the definitions used here for language support...

// #define  LCODE_ENGLISH             0
// #define  LCODE_FRENCH              1
// #define  LCODE_CANADIAN_FRENCH     2
// #define  LCODE_SPANISH             3
// #define  LCODE_PORTUGUESE          4
// #define  LCODE_GERMAN              5
// #define  LCODE_SWEDISH             6
// #define  LCODE_RUSSIAN             7


// ......................................................................................
//  L C o d e   K e y    T e x t
//  The strings here display a language_code setting with an abbreviated
//  language name (used when setting the lcode value in S.Prog).
//  NOTE:  This array MUST match the "define" values of sys.language_code!
const char lcode_key_text8[MAX_LCODE+1][9] =
               { "ENGLISH ", "FRANCAIS", "CAN FREN", "ESPANOL ", 
                 "PORTUG. ", "DEUTSCHE", "SVENSKA ", 
                 /* "RUSSIAN " */  "\xD0\xD3\xD1\xD1\xCA\xC8\xC9" };  //  ~"PYCCKNN" -- last N should have arc above it
                                                                      //  Note: Can't use ASCII chars - N's need to be backward N's

//  NOTE: This item **MUST** immediately follow the lcode_key_text8[] array!
//  When programming the 2nd language option, we let the prog data value step to 
//  MAX_LCODE+1 to select the "none" option.  This is just for programming convenience,
//  however.  A "None" setting for second language is actually stored as 0xFF.
const char second_language_none_text[9] = { "-NONE-  " };
// ......................................................................................
                                                         



//  V a t   i s   O F F  
const char lcoded_vat_is_off_text8[MAX_LCODE+1][9]=
	//   English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
	{ "  -OFF- ",  " -ARRET-",  " -ARRET-",  "APAGADO ",  "-DESLIG-",  "  -AUS- ",  "AVSTANGD",  "\xC2\xDB\xCA\xCB\xDE\xD7\xC5\xCD" };

// 5/4/2018:  Changed by Eric Raderer, Max Chen and Sam Bailey.  KFC doesn't use these.
#ifndef KFC_MOV

//  L O W   T E M P   (two-step text sequence)
const char lcoded_low_temp_1_text8[MAX_LCODE+1][9]=
  //  English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
   { "  LOW   ",  " BASSE  ",  " BASSE  ",  "  TEMP  ",  " TEMP   ",  "  TEMP  ",  "  LAG   ",  "\xCD\xC8\xC7\xCA\xC0\xDF  " };
     
const char lcoded_low_temp_2_text8[MAX_LCODE+1][9]=
  //  English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
   { "  TEMP  ",  " TEMP   ",  " TEMP   ",  "  BAJA  ",  " BAIXA  ",  " NIEDRIG",  "  TEMP  ",  "\xD2\xC5\xCC\xCF-\xD0\xC0 " };

#endif

//  A l a r m   D i s p l a y s  
const char lcoded_alarm_text4[MAX_LCODE+1][5]=
               {  "DUTY",   //  English
                  "AGIT",   //  French
                  "AGIT",   //  Can-French
                  "DEBR",   //  Spanish
                  "DUTY",   //  Portuguese
                  "DUTY",   //  German
                  "SKAK",   //  Swedish      //  Should be "SKAKA"
                  "\xC2\xD1\xD2\xD0" };      //  Russian

const char lcoded_alarm_text5[MAX_LCODE+1][9]=
               {  "MAX DUTY",   //  English
                  "MAX AGIT",   //  French
                  "MAX AGIT",   //  Can-French
                  "MAX DEBR",   //  Spanish
                  "MAX DUTY",   //  Portuguese
                  "MAX DUTY",   //  German
                  "MAX SKAK",   //  Swedish      //  Should be "SKAKA"
                  "\xC2\xD1\xD2\xD0" };      //  Russian

//  C o o k   E O C     (for end of cook cycle)
#ifdef	McDONALDS_MOV  // was McDONALDS (now McDONALDS_MOV) which was never defined before.
const char lcoded_cook_eoc_text4[MAX_LCODE+1][5]=
  // English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
   { "PULL",    "PRET",    "PRET",    "SACA",    "RETI",    "ENTN",    "LYFT",    "\xC3\xCE\xD2\xC2"    };
#else
const char lcoded_cook_eoc_text4[MAX_LCODE+1][5]=
  // English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
  { "DONE",    "PRET",    "PRET",    "SACA",    "RETI",    "ENTN",    "LYFT",    "\xC3\xCE\xD2\xC2"    };
#endif

//  Q T   E O C     (for end of quality timer)
const char lcoded_qt_eoc_text4[MAX_LCODE+1][5]=
  // English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
   { "QUAL",    "QUAL",    "QUAL",    "CALD",    "QUAL",    "QUAL",    "KAST",    "\xCA\xD7\xD1\xD2"  };
                                                                // should be "KASTA"
                                                                                             
//  " Y E S "  (parameter setting)
const char lcoded_yes_text4[MAX_LCODE+1][5] =
            //   English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
               { " YES",    " OUI",    " OUI",    " SI ",    " SIM",    " JA ",    " JA ",    " \xC4\xC0 "  };
                 
//  " N O "    (parameter setting)
const char lcoded_no_text4[MAX_LCODE+1][5]=
            //   English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
               { " NO ",    " NON",    " NON",    " NO ",    " NAO",    "NEIN",    " NEJ",    " \xCD\xC5\xD2"  };
  

//  E n a b l e d  
const char lcoded_enabled_text8[MAX_LCODE+1][9]=
               {  "ENABLED ",   //  English
                  "ACTIVE  ",   //  French
                  "ACTIVE  ",   //  Can-French
                  "ACTIVO  ",   //  Spanish
                  "ENABLED ",   //  Portuguese
                  "FREIG'BN",   //  German
                  "OK      ",   //  Swedish
                  "\xC4\xCE\xCF\xD3\xD1\xD2\xCC\xCE" }; //  Russian

//  D i s a b l e d  
const char lcoded_disabled_text8[MAX_LCODE+1][9]=
               {  "DISABLED",   //  English
                  "DESACTIV",   //  French
                  "DESACTIV",   //  Can-French
                  "INACTIVO",   //  Spanish
                  "DISABLED",   //  Portuguese
                  "GESPERRT",   //  German
                  "EJ OK   ",   //  Swedish
                  "\xCD\xC5\xC4\xCE\xD1\xD2\xD3\xCF" }; //  Russian Updated: 7/8/2013	RED


//  English:    month, day (date), year
//  French:     mois, jour (date), ann�e
//  Spanish:    mes, d�a (fecha), a�o
//  Portuguese: m�s, dia (data), ano
//  German:     Monat, Tag (datum), Jahr
//  Swedish:    m�nad, dygn (datum), �r
//  Russian:    MECRU, DEHb, GOD   (R = backwards R, D = chair-like character, G = "gamma")

//  " M M - D D - Y Y "    Month-Day-Year date format
const char lcoded_mmddyy_text8[MAX_LCODE+1][9]=
        //  English     French     CanFrench   Spanish     Portuguese   German     Swedish     Russian
         { "MM-DD-YY", "MM-DD-YY", "MM-DD-YY", "MM-DD-AA", "MM-DD-AA", "MM-TT-JJ", "MA-DA-AR", "\xCC\xCC-\xC4\xC4-\xC3\xC3" };

//  " D D - M M - Y Y "    Day-Month-Year date format
const char lcoded_ddmmyy_text8[MAX_LCODE+1][9]=
        //  English     French     CanFrench   Spanish     Portuguese   German     Swedish     Russian
         { "DD-MM-YY", "DD-MM-YY", "DD-MM-YY", "DD-MM-AA", "DD-MM-AA", "TT-MM-JJ", "DA-MA-AR", "\xC4\xC4-\xCC\xCC-\xC3\xC3" };


const char lcoded_seconds_text3[MAX_LCODE+1][4] =      //  seconds (full heat 20 sec)
               {  "SEC",       //  English
                  "SEC",       //  French
                  "SEC",       //  Can-French
                  "SEG",       //  Spanish
                  "SEG",       //  Portuguese
                  "SEK",       //  German
                  "SEK",       //  Swedish
                  "\xD1\xC5\xCA" };     //  Russian


const char lcoded_hours_text3[MAX_LCODE+1][4] =        //  hours (change pad 25 hrs)
               {  "HRS",       //  English
                  "HRS",       //  French
                  "HRS",       //  Can-French
                  "HRS",       //  Spanish
                  "HRS",       //  Portuguese
                  "STD",       //  German
                  "TIM",       //  Swedish
                  "\xD7\xC0\xD1" };     //  Russian


const char lcoded_day_of_the_week_text3[MAX_LCODE+1][8][4] =   //  Last slot used for "Mon-Fri" abbrev
   {  { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT", "M-F" },     //  English
      { "DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM", "L-V" },     //  French
      { "DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM", "L-V" },     //  Can-French
      { "DOM", "LUN", "MAR", "MIE", "JUE", "VIE", "SAB", "L-V" },     //  Spanish
      { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT", "M-F" },     //  Portuguese
      { "SON", "MON", "DIE", "MIT", "DON", "FRI", "SAM", "M-F" },     //  German
      { "SON", "MAN", "TIS", "ONS", "TOR", "FRE", "LOR", "M-F" },     //  Swedish
      { "\xC2\xD1\xCA", "\xCF\xCD ", "\xC2\xD2 ", "\xD1\xD0 ",
            "\xD7\xD2 ", "\xCF\xD2 ", "\xD1\xC1 ", "\xCF-\xCF" } };   //  Russian


const char lcoded_12hr_text6[MAX_LCODE+1][7] =        //  ie 12-hour = "AM/PM" time
               {  "12-HR ",      //  English
                  "12-HR ",      //  French
                  "12-HR ",      //  Can-French
                  "12-HR ",      //  Spanish
                  "12-HR ",      //  Portuguese
                  "12-STD",      //  German
                  "12-TIM",      //  Swedish
                  "12-\xD7\xC0\xD1" };    //  Russian
                                                                                             
const char lcoded_24hr_text6[MAX_LCODE+1][7] =        //  ie 12-hour = "AM/PM" time
               {  "24-HR ",      //  English
                  "24-HR ",      //  French
                  "24-HR ",      //  Can-French
                  "24-HR ",      //  Spanish
                  "24-HR ",      //  Portuguese
                  "24-STD",      //  German
                  "24-TIM",      //  Swedish
                  "24-\xD7\xC0\xD1" };    //  Russian
                                                                                             

const char lcoded_elec_text7[MAX_LCODE+1][8] =        //  fryer type = Electric
               {  "ELEC   ",     //  English
                  "ELEC   ",     //  French
                  "ELEC   ",     //  Can-French
                  "ELEC   ",     //  Spanish
                  "ELEC   ",     //  Portuguese
                  "ELEKTRO",     //  German
                  "ELEKT  ",     //  Swedish           // elektrisk
                  "\xDD\xCB\xC5\xCA\xD2\xD0\xCE" };    //  Russian
                                                                                             
const char lcoded_gas_text3[MAX_LCODE+1][4] =        //  fryer type = Gas
               {  "GAS",        //  English
                  "GAZ",        //  French
                  "GAZ",        //  Can-French
                  "GAS",        //  Spanish
                  "GAS",        //  Portuguese
                  "GAS",        //  German
                  "GAS",        //  Swedish
                  "\xC3\xC0\xC7" };      //  Russian
                                                                                             


const char lcoded_split_text8[MAX_LCODE+1][9] =        //  vat type = Split
               {  "SPLIT   ",   //  English
                  "DEMI    ",   //  French
                  "DEMI    ",   //  Can-French
                  "DIVIDA  ",   //  Spanish
                  "SPLIT   ",   //  Portuguese
                  "GETEILT ",   //  German
                  "DELAD   ",   //  Swedish
                  "\xD0\xC0\xC7\xC4\xC5\xCB\xC5\xCD" };    //  Russian
                                                                                             
const char lcoded_full_text6[MAX_LCODE+1][7] =        //  vat type = Full
               {  "FULL  ",     //  English
                  "GRANDE",     //  French
                  "GRANDE",     //  Can-French
                  "FULL  ",     //  Spanish
                  "FULL  ",     //  Portuguese
                  "VOLL  ",     //  German
                  "FULL  ",     //  Swedish
                  "\xC5\xC4\xC8\xCD\xC0\xDF" };     //  Russian
                                                                                             


const char lcoded_bulk_text8[MAX_LCODE+1][9] =        //  oil system = Bulk
               {  "BULK    ",   //  English
                  "BULK    ",   //  French
                  "BULK    ",   //  Can-French
                  "BULK    ",   //  Spanish
                  "BULK    ",   //  Portuguese
                  "TANK    ",   //  German
                  "TANK    ",   //  Swedish
                  "\xD6\xC5\xCD\xD2\xD0\xA8\xCC\xCA" };     //  Russian RUSSIAN UPDATED: 7/8/2013	RED
                                                                                             
const char lcoded_jib_text8[MAX_LCODE+1][9] =        //  oil system = JIB
               {  "JIB     ",   //  English
                  "JIB     ",   //  French
                  "JIB     ",   //  Can-French
                  "JIB     ",   //  Spanish
                  "JIB     ",   //  Portuguese
                  "KANISTER",   //  German
                  "JIB     ",   //  Swedish
                  "\xA8\xCC\xCA-JIB " };      //  Russian   "EMK-JIB"
                                                                                             

                                                         
                                                          

//  " D O N E "   o r   " E N D "   e t c 
//  We polish for a certain time, then "done" display "0:00 DONE" for a few seconds
const char lcoded_polish_done_text4[MAX_LCODE+1][5]=
  //   English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
     { "DONE",    "FIN ",    "FIN ",    "FIN ",    "STOP",    "ENDE",    "STOP",    "\xD1\xD2\xCE\xCF" };




//  R e c o v e r y   (timed heat-up from 250�F to 300�F)
const char lcoded_recovery_text4[MAX_LCODE+1][5]=
  // English    French    CanFrench   Spanish   Portuguese   German    Swedish    Russian
   { "REC ",    "REC ",    "REC ",    "REC ",    "REC ",    "REC ",    "ATER",   "\xC2\xD0\xC5\xCC"  };


const char lcoded_user_polish_text8[MAX_LCODE+1][9] =
					{	"POLISH  ",  //  English
                  "LUSTRAGE",   //  French
                  "FILTRAGE",   //  Can-French
                  "PULIR   ",   //  Spanish
                  "LUSTRADR",   //  Portuguese
                  "POLIEREN",   //  German  - no room for "FETT"
                  "POLERA   ",   //  Swedish
                  "\xCF\xCE\xCB\xC8\xD0\xC2\xCA\xC0" }; //  Russian

const char lcoded_filter_text8[MAX_LCODE+1][9] =       //  ie CONTINUE FILTER?  YES NO
               {  "FILTER  ",   //  English
                  "FILTRAGE",   //  French
                  "FILTRAGE",   //  Can-French
                  "FILTRADO",   //  Spanish
                  "FILTRAR ",   //  Portuguese
                  "FILTERN ",   //  German
                  "FILTER  ",   //  Swedish
                  "\xD4\xC8\xCB\xDC\xD2\xD0  " }; //  Russian

const char lcoded_dispose_text8[MAX_LCODE+1][9] =       //  ie CONTINUE DISPOSE?  YES NO
               {  "DISPOSE ",   //  English
                  "JETER   ",   //  French
                  "JETER   ",   //  Can-French
                  "DESCART ",   //  Spanish
                  "DISPOSE ",   //  Portuguese
                  "WECHSEL ",   //  German        "fett wechsel" = "fat change"
                  "KASSERA ",   //  Swedish
                  "\xD1\xCB\xC8\xC2    " }; //  Russian
                                                                                             
const char lcoded_clean_out_text8[MAX_LCODE+1][9] =       //  ie CONTINUE BOIL-OUT?  YES NO
               {  "DEEP CLN",   //  English
                  "NETTOYAG",   //  French
                  "NETTOYAG",   //  Can-French
                  "LIMPIEZA",   //  Spanish
                  "FERVER  ",   //  Portuguese
                  "AUSKOCH ",   //  German
                  "KOKA UR ",   //  Swedish
                  "\xD7\xC8\xD1\xD2\xCA\xD3  " }; //  Russian
                                                                                             
const char lcoded_fill_text8[MAX_LCODE+1][9] =        //  ie CONTINUE FILLING?  YES NO
               {  "FILLING ",   //  English
                  "REMPLIR ",   //  French
                  "REMPLIR ",   //  Can-French
                  "LLENE   ",   //  Spanish
                  "ENCHA   ",   //  Portuguese
                  "FUELLEN ",   //  German
                  "FYLL    ",   //  Swedish
                  "\xC7\xC0\xCB\xC8\xC2   " }; //  Russian
                                                                                             
const char lcoded_drain_text8[MAX_LCODE+1][9] =        //  ie CONTINUE DRAIN?  YES NO
               {  "DRAINING",   //  English
                  "VIDANGER",   //  French
                  "VIDANGER",   //  Can-French
                  "DRENE   ",   //  Spanish
                  "DRENO   ",   //  Portuguese
                  "ABLASSEN",   //  German
                  "TOM     ",   //  Swedish
                  "\xD1\xCB\xC8\xC2    " }; //  Russian
                                                                                             

const char lcoded_caution_text8[MAX_LCODE+1][9] =    //  ie "Caution" or "Warning" or similar
               {  "CAUTION ",   //  English
                  "ATTENT'N",   //  French        "attention" (9 chars)
                  "ATTENT'N",   //  Can-French
                  " ALERTA ",   //  Spanish       from JP Perdomo 2009.03.05
                  "CUIDADO ",   //  Portuguese    "cuidado" = "care"
                  "ACHTUNG ",   //  German        from Matthias Hartmann 2009.04.01
                  "VARNING ",   //  Swedish       (warning)
                  "\xC2\xCD\xC8\xCC\xC0\xCD\xC8\xC5" }; //  Russian

/* Not currently used.  cjv.
const char lcoded_clogged_text8[MAX_LCODE+1][9] =     //  filter pad clogged
               {  " CLOGGED",   //  English
                  " OBSTRUE",   //  French        <--- Babelfish  2008.04.15
                  " OBSTRUE",   //  Can-French    <--- Babelfish  2008.04.15
                  "OBSTRUID",   //  Spanish       <--- JP Perdomo 2008.04.22 "obstruido"
                  " CLOGGED",   //  Portuguese
                  "VERSTOPF",   //  German        <--- Babelfish  2008.04.22 "verstopft"
                  " CLOGGED",   //  Swedish
                  "\xC7\xC0\xCA\xD3\xCF\xCE\xD0 " }; //  Russian <-- Babelfish 2009.12.14 "3AKYnOPEHO" --> abbrev "3AKYnOP"
                                                     //            (where "n" = "pi" = Russian letter for "P" sound)
*/

const char lcoded_left_text2[MAX_LCODE+1][3] =        //  Left (i.e. left side, vs. right)
               {  "L ",       //  English
                  "G ",       //  French
                  "G ",       //  Can-French
                  "I ",       //  Spanish
                  "L ",       //  Portuguese
                  "L ",       //  German          // Link
                  "VA",       //  Swedish         // vanster
                  "\xCB " };  //  Russian
                                                                                             
const char lcoded_right_text2[MAX_LCODE+1][3] =       //  Right (i.e. left side, vs. right)
               {  "R ",       //  English
                  "D ",       //  French
                  "D ",       //  Can-French
                  "D ",       //  Spanish
                  "R ",       //  Portuguese
                  "R ",       //  German          // Recht
                  "HO",       //  Swedish         // hoger
                  "\xCF " };  //  Russian
                                                                                             
const char lcoded_quit_text8[MAX_LCODE+1][9] =        //  ie press "QUIT" button to exit fill mode
               {  "    EXIT",   //  English
                  " QUITTER",   //  French
                  " QUITTER",   //  Can-French
						"   SALIR",   //  Spanish
                  "  PARADO",   //  Portuguese
                  " BEENDEN",   //  German
                  "   SLUTA",   //  Swedish
                  "   \xC2\xDB\xD5\xCE\xC4" /* , //  Russian
                  "  " EPSILON XI OMICRON DELTA OMICRON SIGMA */ }; //  Greek < currently not supported.



//  2009.07.23 "Too Low" / "Too High" Translations approved: 
//  French: Jean Paul Zajda; Spanish: JP Perdomo; German: Matthias Hartman

//  " T O O   L O W "  (data entry -- value rejected, too low)
const char lcoded_too_low_text8[MAX_LCODE+1][9]=
  //  English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
   { "TOO LOW ",  "TROP BAS",  "TROP BAS",  "MUY BAJO",  " BAIXA  ",  "NIEDRIG ",  "  LAG   ",  "\xCD\xC8\xC7\xCA\xC0\xDF  " };
     
//  " T O O   H I G H "  (data entry -- value rejected, too high)
const char lcoded_too_high_text8[MAX_LCODE+1][9]=
  //  English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
   { "TOO HIGH",  "TROPHAUT",  "TROPHAUT",  "MUY ALTO",  "  ALTO  ",  "ZU HOCH ",  "TOO HIGH",  "TOO HIGH" };

   // French should be "TROP HAUTE"...  "TROP BASSE"...

/* Currently not used but retain for future use.
// " R E A D Y " (ready temp reached )
const char ready_msg_text8[MAX_LCODE+1][9]=
	//  English     French       CanFrench    Spanish    Portuguese   German        Swedish     Russian
	{"  READY ", "  PRET  ",  "  PRET  ",  "  LISTO ", " PRONTO ",  " FERTIG ",  "  REDO  ", "  READY " };
*/

// " R E A D Y " (ready temp reached )
const char short_ready_msg_text4[MAX_LCODE+1][5]=
	// Eng    Fr       FrCan    Es      Prtgs    Dtch     Swdsh   Ru
	{"RDY ", "PRET",  "PRET",  "LSTO", "PNTO",  "FRTG",  "REDO", "RDY " };

/* ******************************************************
//  " I N V A L I D "  (data entry -- value rejected, invalid format)
const char lcoded_invalid_text8[MAX_LCODE+1][9]=
  //  English      French       CanFrench     Spanish     Portuguese    German       Swedish     Russian
   { "INVALID ",  "INADMISS",  "INADMISS",  "INVALIDO",  "INVALIDO",  "INVALID ",  "INVALID ",  "INVALID " };
                 //  French should be "inadmissable"     
   ****************************************************** */



//  " O N "    (parameter setting)
//const char lcoded_on_text4[MAX_LCODE+1][5] =
//            //   English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
//               { " ON ",    " ON ",    " ON ",    " ON ",    " ON ",    " ON ",    " ON ",    " ON "  };
                
//  " O F F "  (parameter setting)
//const char lcoded_off_text4[MAX_LCODE+1][5]=
//            //   English    French    CanFrench   Spanish   Portuguese  German     Swedish    Russian
//               { " OFF",    " OFF",    " OFF",    " OFF",    " OFF",    " OFF",    " OFF",    " OFF"  };


// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++


const char lcoded_edit_text4[MAX_LCODE+1][5]=
  //  English   French    CanFrench    Spanish   Portuguese  German   Swedish   Russian
   { "EDIT",    "EDIT",    "EDIT",     "EDIT",    "EDIT",   "EDIT",   "EDIT",   "EDIT" };


/*  end of file  */
