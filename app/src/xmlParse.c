/*
//  xmlparse.c                          (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  PROJECT:   Zebra Control - HC11
//  AUTHOR:    Tim Landwehr/Bob Stirling, Henny Penny Corporation
//  PROCESSOR: Motorola 68HC11E1
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  This file contains functions that allow data to be read from a USB drive,
//  xml parsed, and then written to the control product parameter area.
//
// ***************************************************************************
//
//  LIMITATIONS/RESTRICTIONS:
//
// >>> ONLY ASCII CHARS 0..127 (0x7F) ARE PROPERLY SUPPORTED IN THE FILE. 
//     UTF-8 HANDLING OF CHARS >= 0x80 SHOULD BE IMPLEMENTED, BUT ISN'T YET.
//     When saving a file, content chars >=0x80 ARE escaped as "&x80;", etc.
//
//
// ***************************************************************************
//
//  REVISIONS:
//
//   RWS - 2012.10.XX: Released.
//
// ***************************************************************************
*/

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "xmlParse.h"

#if 0
#include <stdio.h>
// #include <stdlib.h>
// #include "spkrctrl.h"
#endif

#ifndef TRUE
	#define TRUE (1)
#endif
#ifndef FALSE
	#define FALSE (0)
#endif

//  X M L 
//  XML is a markup language, like HTML, but XML is designed to record or transmit data content,
//  whereas HTML is designed to simply manage data presentation.  This module provides the
//  features needed to parse data read from an XML file, analyze and extract the data content,
//  and update the appropriate variables or settings in this control.
//
//  We use XML files to store and retrieve programmable settings, like product cook info.
//
//  See #XML TUTORIAL at the bottom of this file for further details.


//  T y p i c a l   I n t e r f a c e 
//  The caller holds a block of xml data in memory -- either just read from a file or just about
//  to be written to a file -- and passes a pointer to that block of data to the xml processing
//  routine.  The processing routine scans through the data, interprets its contents as XML data,
//  and updates variables accordingly.  The blocks of data may be split arbitrarily, such that
//  an xml item might start at the end of one block and continue at the start of the next block.
//
//  In most implementations, the processing of the file is abandoned (by the caller) as soon as
//  any error is detected: unmatched tag, invalid number format, invalid checksum, etc.
//
//  Typical "read file" interface with caller (simplified example):
//  
//      open xml file, start at beginning
//
//      statusCode = xmlInitProcessing(processingMode);
//
//      while ( !(end of file) && (statusCode == xsc_OK) )
//      {
//         read data block into buffer, add '\0' to mark end of data
//         statusCode = xmlProcessData( &buffer[0] );
//      }
//
//      if ( statusCode == xsc_OK )
//          statusCode = xmlFinishProcessing();
//
//      close xml file
//
//  When you call the "xmlInitProcessing()" routine, you must pass it a code that indicates
//  what amount of processing you want: CRC Only, Validate, or Update.  In most cases when
//  *reading* a file, you would make two passes through the file: the first pass validates the
//  data (navigate and verify the xml tree, range-check all values, verify the checksum), and
//  if the first pass completes without error then the second pass requests "update" mode -- 
//  which repeats the first pass but this time actually updates the program settings.
//
//  The xml processing routine automatically calculates a checksum value for the data read
//  from the file, but it is up to the caller to capture the CheckSum itself from the xml data
//  and signal an error (if desired) if the read-in checksum and calulated checksums don't agree.
//
//  To calculate the CheckSum while *writing* a file, the interface is very similar to what is
//  shown above for the "read file" interface.  The caller inits the processing mode for 
//  "CRC Only" mode, then repeatedly writes a block of data into a file buffer and calls the
//  "xmlProcessData" routine.  The xml processing routine examines the data in the buffer and 
//  calculate a checksum for the data being written, but don't actually do any processing of the
//  content.  
//
//  Just before the closing </HennyPenny> tag, the caller must write the <CheckSum>xxxx</CheckSum>
//  element into the file.  However, the checksum element must be written as the start of a new
//  block of data.  The last block of real data must already have been processed, so that it will
//  have been added to the checksum calculation before the routine is called to print the checksum.
//


//#pragma memory=constseg(XML_RESULT_Const)

//  Description text for the Xml Result Code enums.
//  Each description must fill up all 16 text chars.
//  MUST EXACTLY MATCH THE ORDER OF ENUMS IN THE xmlParse.h FILE!
const char xmlStatusText16[xsc_MAX_VALUE+1][xml_STATUS_TEXT_CHARS+1] =
{
   //  ................
   [xsc_OK] =
   "DATA SUCCESS    ",

    [xsc_TAG_NAME_MISSING]=
    "TAGNAME MISSING ",

    [xsc_MAX_PARSE_LEVEL_EXCEEDED]=
      "MAX LVL EXCEEDED",

    [xsc_INVALID_NODE_ID]=
      "INVALID NODE ID ",

    [xsc_VARIABLE_ELEMENT_CANT_HAVE_CHILD]=
      "VAR HAS CHILD   ",

    [xsc_CANT_ASSIGN_VALUE_TO_CONTAINER]=
      "CONTAINR HAS VAL",

    [xsc_MISMATCHED_END_TAG]=
      "ENDTAG MISMATCH ",

    [xsc_UNEXPECTED_END_OF_FILE]=
      "UNEXPECTED EOF  ",

    [xsc_INVALID_NUMBER_FORMAT]=
      "INV NUMERIC CHAR",

    [xsc_NUMBER_OUT_OF_RANGE]=
      "NUM OUT OF RANGE",

    [xsc_INVALID_TEXT_CHAR]=
      "INVAL TEXT CHAR ",

    [xsc_INVALID_VALUE]=
      "INVALID VALUE   ",

    [xsc_INDEX_MISSING]=
      "INDEX MISSING   ",

    [xsc_VERSION_MISSING]=
      "VERSION MISSING ",

  [xsc_CANT_LOAD_OLDER_VERSION]=
      "OLDER VERSION   ",
      
    [xsc_CANT_LOAD_ALTERED_VERSION]=
      "UNAPPROVED VERS ",

    [xsc_CHECKSUM_MISSING]=
      "CHECKSUM MISSING",

    [xsc_CHECKSUM_INVALID]=
      "CHECKSUM INVALID",

    [xsc_NO_HENNYPENNY_SECTION]=
      "NO HP DATA FOUND",

    [xsc_UNMATCHED_HENNYPENNY_TAG]=
      "UNMATCHED HP TAG",

    [xsc_NO_SECTION_FOR_THIS_MODEL]=
      "NO DATA FOUND   ",

    [xsc_UNKNOWN_ERROR]=
      "UNKNOWN ERROR   "
};

//#pragma memory=default





//  R e q u i r e d   N o d e s :
const XmlNodeId nid_UNKNOWN = 0;
const XmlNodeId nid_HENNYPENNY = 1;


// X M L   p a r s i n g   l i m i t a t i o n s :
// The xml parser is a minimal implementation that meets our needs and is not a 100% conforming 
// parser.  See #XML PARSING LIMITATIONS comments at bottom of this file for further details.

//  XML whitespace chars: In the xml spec, only TAB, CR, LF, and SPACE are valid whitespace chars.
//  All other chars < SPACE are invalid in xml.  We will relax things and will simply treat ANY
//  char <= SPACE as whitespace (except NUL -- '\0' -- marks the end of the xml data block).
#define WHITESPACE (' ')

//  Char array for parsing item from the xml data block -- *may* include "<", "</", etc.
//  We can generally parse an item longer than this -- like a very long comment, or a tag
//  with long attributes, etc. -- but can only retain 80 chars for processing or display.
#define ITEM_TEXT_MAX_LENGTH 80      //  80 chars for "item" text (not counting NUL)

//  Max length of processed tagName -- does NOT include "<", "</", "/>".  Tag names longer than
//  this can be parsed successfully, but parser only uses the first 30 characters of the name.
#define TAG_NAME_MAX_LENGTH 30      //  Tag name up to 30 chars (not counting NUL)




//#pragma codeseg( XMLParse_Code )

//#pragma function=banked


//  x m l . i t e m 
//  Used to extract one "item" at a time from the xml data: a tag, content, a comment, other 
//  markup, etc.  Each time we set about getting the next "item" from the xml data, we discard 
//  whitespace until we find a non-whitespace character.  If first non-whitespace char is '<',
//  we've found the start of markup, else we've found the start of content.

typedef enum 
{ 
   xit_NOTHING_YET,     //  Haven't found start of anything yet
   xit_MARKUP,          //  Found initial '<', but don't know type of markup/tag yet
   xit_START_TAG,       //  <Product> -- beginning of an object/structure
   xit_END_TAG,         //  </Product> -- end of an object/structure
   xit_EMPTY_TAG,       //  <Alarms/> -- like start tag & end tag all in one
   xit_PROC_INSTRUCTION,//  <?aaa bbbbb?> -- xml "processing instruction" tag
   xit_DECLARATION,     //  <!DOCTYPE, <!ELEMENT, etc. -- must end at *matching* '>'
   xit_COMMENT,         //  <!-- anything here including <, >, etc -->
   xit_CDATA,           //  <![CDATA[xxxxxx any text including <, >, etc xxx]]>
   xit_CONTENT          //  "FRIES", "350", etc -- content/value to assign to an object
} XmlItemType;

// NOTES: 
// - "MARKUP" status exists only until 2nd character is examined, then we can determine
//   if start of markup "<x" looks like START_TAG, END_TAG, INSTRUCTION, DECLARATION, etc.  
//
// - Items can continue to change as additional chars are examined:
//   "<!" starts out as MARKUP when we've only seen the '<' first character, changes to
//   DECLARATION once we've seen the '!' second char, but could be "<!--" and become COMMENT
//   after 4th char, or could be "<![CDATA[" and change to CDATA after the 9th character.
//
// - CDATA markup <![CDATA[xxxxx]]>" gets converted to normal CONTENT "xxxxx" when complete.

typedef struct
{
   XmlItemType type;       // Nothing yet, start tag, end tag, empty tag, content, comment, etc.

   uint8_t     complete;   // Set TRUE when parsing of this item is complete.  
                           // (Item might start in one file block and end in another.)

   char        text[ITEM_TEXT_MAX_LENGTH+1];   
                           // If Content: unescaped when complete: "&amp;" --> '&', etc.
                           // If Start/End/Empty tags: just the TagName (no '<', '>', etc).
                           // Declaration, Comments, etc.: raw input, including "<!xxxxx>".
                           // (All are null-terminated when parsing is complete)
   
   uint8_t     charCount;  // Number of chars in text array (not counting NUL)

   uint16_t    lostChars;  // Number of chars lost/discarded after text array filled

   char        prevChar;      // Immediately previous char, and the one before that:
   char        prevPrevChar;  // - Used to find closing sequences: "?>", "/>", "-->", etc.
                              // (Can't check text[i] because markup can be longer than max_text)

   uint8_t     foundNameEnd;  
                           // TRUE ==> name done, ignore/discard rest of tag; look for closing '>'.
                           // Name done early if we hit whitespace, fill up max name length, etc.
   
   uint16_t    nestCount;  // For "declaration" markup ("<!DOCTYPE", "<!ELEMENT", etc):
                           //  track nesting of <<<>>> and terminate markup on *matching* '>'.

} XmlItemInfo;             // NOTE: Not all vars here are maintained by all the various item types!




//  x m l . e l e m e n t L i s t [ ]
//  "Elements" are the items we read from the XML file that correspond to the start tags
//  we encounter.  Each element corresponds to a node in the XML data space, but an element
//  actually includes everything read in from its start tag to its end tag, including all
//  nested tags and values.
//
//  We keep track of our navigation through the xml tree by keeping a list of the elements
//  we find.  As start tags are encountered and we drill down into the XML, the list grows
//  longer.  As end tags are encountered and we return to parent nodes, the list grows shorter.
//  Only tags (nodes) get added to the elementList.  Content (value text) does not.
//
//  Theoretically this list would only need to track the Node Id of each element we traverse.
//  However, we may encounter unknown element tags along the way, and we want to continue
//  to navigate the unknown nodes in such a branch, down to the end and back up, so we must 
//  keep track of the actual tagNames (from the file) for each element we encounter.  This
//  let's us match up the end tags for the unknown elements, to traverse back up the tree.
//
//  See #ELEMENT LIST at the bottom of this file for additional details.

typedef struct
{
   char        tagName[TAG_NAME_MAX_LENGTH+1];  // Just the tagName "Product", with NUL.
                                                // (Does not include '<', '>', etc.)

   XmlNodeId   nodeId;                          // Node index to locate info in table

} Element;





//  x m l   p r o c e s s i n g   v a r i a b l e s

//  These variables are used for the overall xml processing operation.
//  The caller passes us a pointer to the table of "xml node information" that we are to
//  use for parsing and processing the xml data.  We keep track of line numbers, etc.,
//  for diagnostic information.  If we encounter an error, we can indicate what line of
//  the file it was found on.  Processing halts when the first error is found, and the
//  state variables are left as is in order to identify the cause of the error.

#define MAX_PARSE_LEVEL 10    //  How many levels deep can the containers go? 

#define LOOKING_FOR_HENNY_PENNY (-1)      // -1 = Looking for <HennyPenny> section
#define HENNY_PENNY_ROOT_LEVEL 0          //  0 = just inside <HennyPenny>, etc.

struct
{
   XmlProcessingCode processingCode; //  xpc_CRC_ONLY, xpc_VALIDATE, xpc_UPDATE
               
   XmlStatus   status;           //  Current processing status: "OK", else status error code

   const char  *charPtr;         //  char ptr used to step through the data we're given

   uint16_t    lineNumber;       //  Number of line we are on: 1..N (based on counting '\n's)

   //  Extract one "item" at a time from the xml data stream & process it: 
   XmlItemInfo item;             //  next item = <tag>?, </tag>?, content?, <!--comment-->?, etc.

   //  We only care about the stuff inside the <HennyPenny> .... </HennyPenny> sections.
   //  Items outside of the HennyPenny section are read in as xml items but are largely ignored.
   uint8_t     scanningHennyPenny;  
                                 //  Set TRUE when <HennyPenny> start tag is found.
                                 //  Reset to FALSE when </HennyPenny> end tag is found.

   uint8_t     hennyPennySectionsCount;
                                 //  How many <HennyPenny> sections have been found?

//GJS   uint16_t nodeIdModel;	// This is the node ID of the tag that determines we've gotten the
   										// desired model for this piece of equipment.  Used to report a specific
   										// error that appropriate settings were not found in the file.

//GJS   uint8_t isModelTagFound;	// Determines if the tag defined by nodeIdModel has been found in the
   									// current XML parsing pass.

   //  Keep a history of the nodes/elements we encounter as we traverse down the tree & back up
   Element     elementList[MAX_PARSE_LEVEL+1];     //  Note 1

   int8_t      parseLevel;       // (<-- must be signed!)

   Element     *currentElement;  //  Points to elementList[parseLevel] -- the current element/node.
                                 //  Pointer not valid if parseLevel == -1 (outside <HennyPenny>).

   //  Caller supplies the node info table, which describes the xml tree structure
   const XmlNodeInfo 
               (*nodeInfoTable)[];  //  Pointer to the "xml node info" table we're using

   uint16_t    nodeInfoMaxIndex;    //  Last slot in the table
   
} xml;


//  Note 1: "Element list" array keeps track of elements/nodes as we navigate into the xml tree.
//          We don't map the entire tree/file -- only keep track of the branch we are on.
//          List grows longer as <StartTags> are encountered and we navigate to child element.
//          List grows shorter as </EndTags> are encountered and we return to parent element.




//  x m l   c r c   ( c h e c k s u m )   p r o c e s s i n g 
//  These variables are used for performing the crc/checksum validation of the xml data.
//  The checksum is used both for detection of changes to the file data (intentional or not) and
//  for authentication of the source of the data.  By keeping the CRC start value secret and using
//  different start values for different customers, the checksum will come out correct ONLY if
//  the file was created with the appropriate CRC start value.  Therefore, this scheme provides
//  a good measure of authentication.  If only CFA Corporate knows the starting value for their
//  fryer controls, then only CFA Corporate would be able to create a file with a valid checksum.
//  (Note: The checksum is actually a Fletcher's Checksum and not a true polynomial CRC.)
//
//  See #CHECKSUM CALCULATION and #CHECKSUM CALCULATION STRATEGIES at the bottom of this file 
//  for further details.
struct
{
   XmlCrc      mainCrc;          //  Main CRC working value used to calculate crc w/ each char

   uint32_t    startValue;       //  Starting "seed" value for the CRC calculation.  Passed to us
                                 //  by caller.  Could be unique for customer or for equipment, etc.

   uint32_t    sum1;             //  Checksum is actually Fletcher-32 algorithm (not polynomial CRC)
   uint32_t    sum2;

   char        prevChar;         //  What char was most recently added to the CRC?


   XmlCrc      preMarkupCrc;     //  Copy of mainCrc saved at start ('<') of any markup item.
                                 //  Some markup items need to be kept out of CRC, but we won't
                                 //  know that until several characters into the markup.

   XmlCrc      preContentCrc;    //  Copy of mainCrc saved at start of any "content" item.
                                 //  Some content items need to be kept out of CRC calculation.

   XmlCrc      lastNonWhiteSpaceCrc;
                                 //  We want to keep trailing whitespace out of the crc calc for
                                 //  start tags and for content, but we can't know if ws is trailing
                                 //  or not until later.  Keep a copy of crc at last non-whitespace
                                 //  char, so we can revert to it if current w.s. chars = trailing.

   uint8_t     scanningCheckSum; //  Set TRUE when <CheckSum> start tag found (inside HP section).
                                 //  Reset to FALSE when </CheckSum> end tag is found.

} crc;




// ================================================================================================


//  r e s e t M a i n C r c C a l c 
//  Called to reset calc variables when we want to start a brand new crc calculation.  
//  The internal sums (for the Fletcher's checksum calc) are reset to the specified start values,
//  then the 32-bit mainCrc is contructed by placing Sum2 into the top 16-bits and Sum1 into
//  the low 16-bits.
//
//  inputs:  none
//
//  updates: crc.mainCrc, crc.sum1, crc.sum2
//
//  returns: none
static void resetMainCrcCalc( void )
{
   crc.sum2 = (crc.startValue >> 16) & 0x0000FFFF;
   crc.sum1 = crc.startValue & 0x0000FFFF;

   crc.mainCrc = (crc.sum2 << 16) | crc.sum1;
}

//  c r c R e v e r t T o
//  Called to reset calc variables when we want to return to a previous crc value.  
//
//  inputs:  none
//
//  updates: crc.mainCrc, crc.sum1, crc.sum2
//
//  returns: none
static void crcRevertTo( XmlCrc prevCrc )
{
   crc.sum2 = (prevCrc >> 16) & 0x0000FFFF;
   crc.sum1 = prevCrc & 0x0000FFFF;

   crc.mainCrc = (crc.sum2 << 16) | crc.sum1;
   crc.lastNonWhiteSpaceCrc = crc.mainCrc;
}


//  r e s e t C r c B l o c k I n f o
//  Called when we've found the <HennyPenny> start tag during the CRC pass.  Initialize as needed
//  in preparation for calculating the CRC over the items within the HennyPenny section.
//
//  inputs:  none
//
//  updates: crc.mainCrc, crc.lastNonWhiteSpaceCrc, crc.preMarkupCrc, etc
//
//  returns: none
static void resetCrcBlockInfo( void )
{
   resetMainCrcCalc();   //  CRC starts out at value specified by caller

   crc.lastNonWhiteSpaceCrc = crc.mainCrc;
   crc.preMarkupCrc = crc.mainCrc;
   crc.preContentCrc = crc.mainCrc;

   crc.scanningCheckSum = FALSE;
}


//  a d d C h a r T o M a i n C r c
//  Adds the indicated character to the currently-in-progress CRC calculation.  At any instant
//  we may need to save a copy of the mainCrc as "last non-whitespace crc" or "pre-markup crc",
//  etc.  Consequently, we have to essentially "finish" the checksum every time we come here -- 
//  i.e. perform modulo reduction on the sums and then combine the sums into the mainCrc variable
//  each time we add a character to the checksum.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    crc.mainCrc -- the primary CRC calculation 
//
//  returns: none

static void addCharToMainCrc( const char ch )
{
   //  Update the Fletcher sums and perform immediate Modulo Reduction (Note 1).
   crc.sum1 += ch;
   if ( crc.sum1 & 0x00010000 )
   {                                      //  Note 2: We know top half is 0x0001, bottom <= 0x00FE.
      crc.sum1 = crc.sum1 + 0xFFFF0001;   //  - Adding 0xFFFF to top half will roll it to 0000's
   }                                      //  - Adding 0x0001 to bottom never carries into top half
      
   crc.sum2 += crc.sum1;
   if ( crc.sum2 & 0x00010000 )           
   {                                      //  Note 3:  We know top half is 0x0001, bottom <= 0xFFFE.
      crc.sum2 = crc.sum2 + 0xFFFF0001;   //  - Adding 0xFFFF to top half will roll it to 0000's
   }                                      //  - Adding 0x0001 to bottom never carries into top half
 
   //  Finally, construct the 32-bit CRC by placing Sum2 in the top half and Sum1 in the lower half
   //  (Mod Reduction above assures that each sum is no more than a 16-bit value)
   crc.mainCrc = (crc.sum2 << 16) | crc.sum1;
   
   //  For special markup handling, keep track of each char added into the CRC.
   //  For markup, multiple consecutive whitespace chars are added to CRC as a single SPACE char.
   crc.prevChar = ch;

}

// Note 1:  Modulo reduction: Fletcher32 maintains sums mod 65535, but a special optimization
//          considers the sequence as being from 1..65535 (not 0..65534). If count goes over 65535
//          those "carry out" bits need to be added back into the low-16 bits of the sum.
//
// Note 2:  If there are any 1 bits in the top 16-bits of sum1, remove them and add them back into 
//          the lower 16 bits of sum1.  Since we perform this reduction EVERY SINGLE CALL HERE we
//          know that AT MOST we can have a single '1' bit in the upper half:  If we arrive here 
//          with sum1 = 0x0000FFFF, the most we can add to it (a single char) is 0xFF, for a new
//          sum1 value of (0x0000FFFF + 0xFF) ==> 0x000100FE.  Therefore, if the top half is > 0
//          it can only be 0x0001, so a single increment in the bottom half will ALWAYS complete
//          the modulo reduction, and the "bottom half + 1" (0x00FE + 1) will not have a carry out.
//
//          What we want can be accomplished by "crc.sum2 = (crc.sum2 + 1) & 0x0000FFFF;".  
//          However, this compiles very inefficiently on the HC11, so the alternate method shown
//          above is used: adding 0xFFFF to 0x0001 in the top half will cause it to roll to 0x0000.
//
// Note 3:  Similar to Note 2, except sum2 gets sum1 added to it, so at most we could add 0xFFFF
//          to it.  If we arrive here with sum2 = 0x0000FFFF and sum1 = 0x0000FFFF, the new sum2
//          value is (0x0000FFFF + 0x0000FFFF) ==> 0x0001FFFE.  Therefore, since the top half can
//          only be 0x0001, a single increment in the bottom half will ALWAYS complete the modulo 
//          reduction, and the "bottom half + 1" (0xFFFE + 1) will not have a carry out.
//



//  a d d C o n t e n t C h a r T o C r c ( )
//  Examines the character passed here, and based on "content" rules updates the mainCrc
//  appropriately.  If this is a non-whitespace char, the newly calculated CRC is also saved
//  into the "last non-whitespace crc" variable.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    crc.mainCrc -- the primary CRC calculation 
//           crc.lastNonWhiteSpaceCrc -- mainCrc saved at each non-whitespace char
//
//  returns: none

static void addContentCharToCrc( const char ch )
{
   addCharToMainCrc( ch );

   if ( ch > WHITESPACE )                 //  If NON-whitespace: save a copy of the CRC to revert to
   {                                      //  in case rest of content is just trailing whitespace.
      crc.lastNonWhiteSpaceCrc = crc.mainCrc;
                                          //  Won't know that until we find end of content -- which
   }                                      //  is indicated by finding start of next markup.
}



//  a d d M a r k u p C h a r T o C r c ( )
//  Examines the character passed here, and based on "markup" rules updates the mainCrc
//  appropriately.  If this is a non-whitespace char, the newly calculated CRC is also saved
//  into the "last non-whitespace crc" variable.
//
//  Special Handling for WhiteSpace inside of Markup:
//  Within "<...>" markup items, strings of consecutive whitespace characters are added to the CRC
//  as though the entire string of whitespace was a single SPACE character.  If a single space 
//  exists between non-whitespace chars, a single SPACE char is added to the CRC.  If there are 
//  five spaces in a row, only a single SPACE char is added to the CRC.  If a CR-LF combination
//  is encountered, a single SPACE char is added to the CRC (even if the whitespace group doesn't 
//  actually contain a SPACE character).
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    crc.mainCrc -- the primary CRC calculation 
//           crc.lastNonWhiteSpaceCrc -- mainCrc saved at each non-whitespace char
//
//  returns: none

static void addMarkupCharToCrc( const char ch )
{
   if ( ch > WHITESPACE )                 //  New char is NON-whitespace: 
   {                                      //  Add to main CRC, then save a copy of the CRC to revert
      addCharToMainCrc( ch );             //  to in case rest of markup is just trailing whitespace.
      crc.lastNonWhiteSpaceCrc = crc.mainCrc;         
   }                                      //  Can't recognize trailing ws until end of markup found.

   else                                   
   {                                      //  New char IS Whitespace:
      if ( crc.prevChar > WHITESPACE )    //  Inside markup, any string of consecutive whitespace
      {                                   //  chars is factored into the CRC calc as though it was
         addCharToMainCrc( ' ' );         //  a single SPACE char.  Add SPACE only if this is the
      }                                   //  first WS char after non-WS char.  Else ignore.
   }
}


//  c r c A d d I t e m C h a r T o C r c ( )
//  We are currently extracting an "item" from the xml data stream, building it one char at a time.
//  Caller passes the char just retrieved and processed by the "xmlGetItem()" routine.  This routine
//  decides how (and if) to add the character to the current checksum calculation.
//
//  The received char has already been processed and appended to the "item" we are currently
//  extracting from the file data.  If this char was the start of a new item, we have already
//  transitioned the item type from "nothing" to "markup" or "content".  If this char just
//  completed the current item (i.e. closing '>', etc.) the xml.item.complete flag = TRUE.
//
//  inputs:  ch -- the next char from the file data; already applied to the current item.
//
//  uses:    xml.item -- the data structure that holds the item we are extracting
//           crc.mainCrc, etc. -- updated as appropriate
//
//  returns: none

static void crcAddItemCharToCrc( const char ch )
{
      
   switch ( xml.item.type )
   {
      case xit_NOTHING_YET:         // Haven't found start of anything yet
         // Whitespace chars *in-between* items don't get added to the CRC.
         break;
         
      case xit_MARKUP:              // Found '<', but don't know specific type of markup/tag yet
         addMarkupCharToCrc( ch );
         break;
         
      case xit_START_TAG:           // <Product> -- marks beginning of an object/structure
         if ( xml.item.complete )
         {
            // Remove trailing whitespace (just before '>') from crc, by reverting to saved crc.
            crcRevertTo( crc.lastNonWhiteSpaceCrc );
            addMarkupCharToCrc( ch );  // Still need to add closing '>' to the adjusted crc
         }
         else
         {
            addMarkupCharToCrc( ch );  // Else still parsing -- add next char to the crc
         }
         break;
         
      case xit_END_TAG:             // </Product> -- end of an object/structure
         addMarkupCharToCrc( ch );
         break;
         
      case xit_PROC_INSTRUCTION:    // <?aaa bbbbb?> -- special "processing instruction" tag
         addMarkupCharToCrc( ch );
         break;
         
      case xit_DECLARATION:         // <!DOCTYPE, <!ELEMENT, etc. -- must end at *matching* '>'
         addMarkupCharToCrc( ch );
         break;
         
      case xit_COMMENT:             // <!-- anything here including <, >, &, etc -->
         // Comment chars are not added to the CRC.  Comments should have no affect on CRC value.
         // However, we didn't know this was a comment until we were 4 characters into it.
         // Started out as "markup", then transitioned to "declaration", then to "comment".
         // First 4 chars got added to CRC, so when comment done we revert to "pre-markup" crc.
         if ( xml.item.complete )
         {
            crcRevertTo( crc.preMarkupCrc );
         }
         break;
         
      case xit_CDATA:               // <![CDATA[xxxxxx any text including <, >, etc xxx]]>
         // When we arrive here we are processing the actual CDATA *content*.
         // Add every char to the CRC as though it was content -- even though inside markup.
         addContentCharToCrc( ch );
         break;
         
      case xit_CONTENT:             // "FRIES", "350", etc -- content/value to assign to an object
         // If now 'complete', we just now found the '<' that marks start of *next* markup item. 
         // Remove content trailing whitespace from CRC by reverting to last non-ws CRC value.
         // DON'T add the '<' char to CRC -- it will be processed next time as start of next item.
         if ( xml.item.complete )
         {
            crcRevertTo( crc.lastNonWhiteSpaceCrc );
         }
         // Else still parsing/extracting this content.  Add each char to the CRC.
         else
         {
            addContentCharToCrc( ch );
         }
         // (FYI: content chars are added to CRC as they are in the file -- *before* un-escape)
         break;
   }
   
} 

// ================================================================================================


//  x m l R e s e t I t e m ( )
//  Resets the xml.item data structure in preparation for retrieving the *next* item from the 
//  xml data block
//
//  inputs: none
//
//  updates: xml.item
//
//  returns: none
//
static void xmlResetItem( void )
{
   xml.item.type = xit_NOTHING_YET;
   xml.item.complete = FALSE;
   xml.item.charCount = 0;
   xml.item.lostChars = 0;
   xml.item.prevChar = 0;
   xml.item.prevPrevChar = 0;
   xml.item.foundNameEnd = FALSE;
   xml.item.nestCount = 0;
}



//  c h a r E s c V a l u e
//  User passes a pointer to the third character of a Character Escape sequence: "&#....;"
//  The '&' and '#' must have already been verified, and on arrival here the escPtr is pointing
//  the the char immediately following the '#'.
//
//  Escape may be hex ("&#xnnn;") or may be decimal ("&#nnn;").  The number of chars in the
//  "nnn" portion is not fixed, but must contain at least one valid digit in order to return
//  a value.  "&#;" or "&#x;" or "&#xyz;", etc, will return the -1 error status value.
//
//  inputs:  escPtr -- points to third char of the Character Escape sequence
//
//  updates: 
//
//  returns: numeric value of the character escape, else returns -1 if error encountered.

static int charEscValue( const char * escPtr )
{
   char     ch;
   uint8_t  escIsHex;      // TRUE ==> char escape is hex format: "&#xnn;"
   uint8_t  digitFound;    // Found at least one valid digit while scanning
   uint16_t value;         // The value we are constructing, char by char

   enum { SCANNING, GOOD, ERROR } escStatus;    // Status of the char escape conversion
            
   //  NOTE: On arrival here, the "&#" starting chars of the Char Escape Sequence have already
   //  been confirmed, and the escPtr is pointing to the char immediately following the '#'.

   //  Is the char escape hex ("&#xnnn;") or decimal ("&#nnn;")?
   if ( *escPtr == 'x' )
   {
      escIsHex = TRUE;
      escPtr++;
   }
   else
   {
      escIsHex = FALSE;
   }

   //  Retrieve chars from the sequence and construct the numeric value until ';' marking the
   //  end of the escape sequence is found, or NUL encountered, or invalid numeric char found.
   escStatus = SCANNING;
   value = 0;
   digitFound = FALSE;
      
   while ( escStatus == SCANNING )
   {
      ch = *escPtr++;               //  Get the next char from the escape sequence

      if ( ch == '\0' )
      {
         escStatus = ERROR;         //  Invalid -- hit end of string without closing ';'
      }
   
      else if ( ch == ';' )
      {
         if ( digitFound == TRUE )
         {
            escStatus = GOOD;       //  Good -- found at least one digit, plus the closing ';'
         }
         else
         {
            escStatus = ERROR;      //  Error -- found ';' before we ever found a digit
         }
      }
   
      else if ( escIsHex )
      {
         if ( (ch >= '0') && (ch <= '9') )
         {
            value = 16*value + (ch - '0');
            digitFound = TRUE;
         }
         else if ( (ch >= 'a') && (ch <= 'f') )
         {
            value = 16*value + (ch - 'a' + 10);
            digitFound = TRUE;
         }
         else if ( (ch >= 'A') && (ch <= 'F') )
         {
            value = 16*value + (ch - 'A' + 10);
            digitFound = TRUE;
         }
         else
         {
            escStatus = ERROR;      //  Char was not a valid hex digit
         }
      }

      else
      {
         if ( (ch >= '0') && (ch <= '9') )
         {
            value = 10*value + (ch - '0');
            digitFound = TRUE;
         }
         else
         {
            escStatus = ERROR;      //  Char was not a valid decimal digit
         }
      }
         
   }

   if ( escStatus == GOOD )
   {
      return value;        //  return the numeric value of the escape sequence
   }
   else 
   {
      return -1;           //  -1 is an error code: invalid format, invalid char, etc.
   }

}

//  x m l I t e m U n E s c a p e T e x t 
//  Content in an xml file needs to be "character escaped" in order to convey content characters
//  that match the characters reserved for markup.  For example, a '<' in the content data must 
//  be sent as "&lt;".  A '>' must be sent as "&gt;".  An '&' must be sent as "&amp;".  etc.
//  This routine examines the data in the NUL-terminated xml.item.text[] array and converts
//  character escape sequences like "&amp;" back to single characters like '&'.
//
//  Numeric char escapes like "&#xFF;" are also handled by this routine.  Since we only deal
//  with single-byte escapes, only values 0x00 through 0xFF are acceptable.  Char escapes
//  with value > 0xFF will NOT be replaced and instead will remain intact in the unescaped text.
//
//  Example: text[] = "HAM&amp;BEANS" would be returned as "HAM&BEANS".  
//           text[] = "ABC&#68;EFG" would be returned as "ABCDEFG".
//           text[] = "ABC&#456;EFG" would be returned as "ABC&#456;EFG" 
//           charCount is also updated.
//
//  inputs:  none
//
//  updates: xml.item.text, xml.item.charCount 
//
//  returns: none

static void xmlItemUnEscapeText( void )
{
   char * src;       //  what we are looking at in the string
   char * dest;      //  where the un-escaped chars are going (ie earlier in the string)

   src = &(xml.item.text[0]);                         //  Note 1
   dest = &(xml.item.text[0]);
   
   while ( (*src != '\0') && (*src != '&') )          //  Note 2
   {
      src++;
      dest++;
   }
   
   while ( *src != '\0' )                             //  Note 3
   {
      if ( *src == '&' )
      {
         // Look ahead for Char Escapes like "&#255;" (decimal) or "&#xFF;" (hex)
         if ( *(src+1) == '#' )
         {
            int16_t escValue;
         
            escValue = charEscValue( src+2 );  //  Ret -1 if invalid digit, or ';' not found, etc.
            
            if ( (escValue >= 0) && (escValue <= 255) )
            {
               *dest++ = escValue;           //  Valid char escape value
               while ( *src++ != ';' );      //  Scan ahead to just *past* the "&#nnn;"
            }
            else                             // Else something wrong with this "&#..." text:
            {                                // - Copy the '&' char at src ptr just as it is.
               *dest++ = *src++;             // - Successive chars will be copied with each pass.
            }                                // (Text passed on just as it is in source file)
         }
         // Else look ahead to see if it matches one of the five predefined Entity Escapes:
         else if ( memcmp(src,"&amp;",5) == 0 )
         {
            *dest++ = '&';
            src += 5;
         }
         else if ( memcmp(src,"&lt;",4) == 0 )
         {
            *dest++ = '<';
            src += 4;
         }
         else if ( memcmp(src,"&gt;",4) == 0 )
         {
            *dest++ = '>';
            src += 4;
         }
         else if ( memcmp(src,"&quot;",6) == 0 )
         {
            *dest++ = '"';
            src += 6;
         }
         else if ( memcmp(src,"&apos;",6) == 0 )
         {
            *dest++ = '\'';
            src += 6;
         }
         // Else copy the '&' char just as it is.  Malformed escapes passed on to application.
         else
         {
            *dest++ = *src++;
         }
      }
      else
      {
         *dest++ = *src++;
      }
   }
   
   if ( dest != src )
   {
      xml.item.charCount = dest - &(xml.item.text[0]);
      *dest++ = '\0';
   }
   
}

// Note 1:  Since the embedded escape sequences are multiple characters long and are always
//          converted to single characters, the "un-escaped" text will always be shorter than
//          the original text (if a replacement has occurred).  Therefore the replacement can be
//          performed in the actual xml.item.text[] array -- no need to copy to a temp array.
//
// Note 2:  src ptr scans ahead in the string looking for "&xx;" sequences.  If no sequence has
//          been encountered yet, no copying or transformation is needed, and the src and dest
//          pointers simply advance together (both pointing to same char).
//
// Note 3:  Once the src finds a "&xx;" sequence, the equivalent char "X" is placed into the 
//          dest and the dest ptr is bumped by 1. The src ptr is then incremented past the end
//          of the sequence.  At this point the src and dest pointers diverge (src ptr out ahead
//          of dest ptr), so every regular (non-sequence) char found at the src ptr must be copied
//          to the dest ptr.




//  x m l I t e m L o o k F o r S t a r t C h a r ( )
//  Each call here examines the single character passed to the routine.
//  Discard whitespace chars until a non-whitespace character is found.
//  If non-ws character is "<" it is the start of markup (tag, comment, etc.).
//  If non-ws character is anything else, it is the start of content.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemLookForStartChar( char ch )
{
   if ( ch == '<' )
   {
      xml.item.type = xit_MARKUP;
      xml.item.text[0] = ch;
      xml.item.charCount = 1;
   }
   else if ( ch > WHITESPACE )
   {
      xml.item.type = xit_CONTENT;
      xml.item.text[0] = ch;
      xml.item.charCount = 1;
   }
}


//  x m l I t e m H a n d l e C o n t e n t C h a r ( )
//  Each call here examines the single character passed to the routine.
//  "Content" (value text) is always terminated by encountering the next '<'.
//  Capture content into the xml.item.text[] array, at least until it is full.
//  If text[] array full, keep scanning and discarding chars until '<' is found.
//  When '<' is found, strip trailing whitespace from the captured text, add a NUL,
//  un-escape any "&lt;"-type markup, and mark the "content" item as complete.
//
//  NOTE: WE RETURN THE '<' CHAR TO THE DATA STREAM BY DECREMENTING THE xml.charPtr!
//  The '<' signifies the end of *this* item by indicating the start of the next item.
//  Upon return from this routine, the xml.charPtr will be pointing at the '<', so the
//  next call to xmlGetItem() will see the '<' and begin capturing the markup item.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.charPtr -- decr by 1 to return to '<' when start of next markup found
//           xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleContentChar( char ch )
{
   if ( ch == '<' )
   {
      xml.charPtr--;    //  <-- RETURN THE '<' CHAR TO THE DATA BUFFER!
                        //  Put the char back (via decr charPtr) so that the '<' is still
                        //  there next time we come back to the xmlGetItem() routine.

      while( xml.item.text[xml.item.charCount-1] <= WHITESPACE )  
      {
         xml.item.charCount--;
      }
      xml.item.text[xml.item.charCount] = '\0';
      xmlItemUnEscapeText();
      xml.item.complete = TRUE;
   }
   else
   {
      if ( xml.item.charCount < ITEM_TEXT_MAX_LENGTH )
      {
         xml.item.text[xml.item.charCount] = ch;
         xml.item.charCount++;
      }
      else
      {
         xml.item.lostChars++;
      }
   }
}


//  x m l I t e m H a n d l e M a r k u p C h a r ( )
//  Each call here examines the single character passed to the routine.
//  We have already captured the first '<' character indicating the start of a markup item.
//  The char passed here is now the second character of the markup item, which we'll analyze
//  to determine what kind of item we are parsing (start tag, end tag, comment, etc.)
//
//  If markup is either a start tag "<Xyz>" or an end tag "</Xyz>", we reset the xml.item.text[]
//  array and charCount so that the tagName Xyz will be stored at the *beginning* of the text[] 
//  array, overwriting the "<"' or "</" that might be already stored there. When done with either 
//  of these tags, the text[] should contain just the tagName itself, without any '<' or '>', etc.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleMarkupChar( char ch )
{
   xml.item.text[xml.item.charCount] = ch;
   xml.item.charCount++;
   
   if ( xml.item.text[1] == '?' )
   {
      xml.item.type = xit_PROC_INSTRUCTION;
   }
   else if ( xml.item.text[1] == '!' )
   {
      xml.item.type = xit_DECLARATION;
      xml.item.nestCount = 1;                         // Note 1
   }
   else if ( xml.item.text[1] == '/' )
   {
      xml.item.type = xit_END_TAG;
      xml.item.charCount = 0;
   }
   else if ( xml.item.text[1] == '>' )                //  "<>"
   {
      xml.item.type = xit_START_TAG;
      xml.item.complete = TRUE;
      if ( xml.scanningHennyPenny )
      {
         xml.status = xsc_TAG_NAME_MISSING;
      }
   }
   else                                               // Note 2
   {
      xml.item.type = xit_START_TAG;
      xml.item.text[0] = xml.item.text[1];
      xml.item.charCount = 1;
   }
}

// Note 1:   The "!DECLARATION" markup handler uses nestCount to track <,<,>,>, nesting inside.
//
// Note 2:   It would definitely be better to test for a valid tagname start char here!
//           Only certain letters and symbols are legal for tag names.  Can't start with number.
//           As is, our code would treat "<@XL&>" as a start tag with tagName = "@XL&".




//  x m l I t e m H a n d l e S t a r t T a g C h a r ( )
//  Each call here examines the single character passed to the routine.
//  General form of a start tag is "<Name Attr="value" Attr2='val2' >".
//  Our parser completely ignores and discards attribute information.
//
//  Capture Name into the xml.item.text[] array (starting at [0]), until we encounter the end '>',
//  until we encounter a whitespace char, or until the max tagName length is captured.  If name
//  is complete but we haven't found '>' yet, continue retrieving and discarding characters until
//  the closing '>' is found.  If the char immediately before '>' is a '/', change this start tag
//  to an "empty tag": i.e. "<Name/>".  An empty tag is like a start tag and end tag all in one.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleStartTagChar( char ch )
{
   if ( ch == '>' )                                       //  Note 1
   {
      if ( xml.item.foundNameEnd == FALSE )
      {
         xml.item.text[xml.item.charCount] = '\0';
         xml.item.foundNameEnd = TRUE;
      }
      if ( xml.item.prevChar == '/' )
      {
         xml.item.type = xit_EMPTY_TAG;
      }   
      xml.item.complete = TRUE;

      if ((xml.scanningHennyPenny) && (xml.item.charCount == 0))
      {
         xml.status = xsc_TAG_NAME_MISSING;
      }
   }
   else if ( xml.item.foundNameEnd == FALSE )
   {
      if ( (ch <= WHITESPACE) || (ch == '/') )
      {
         xml.item.text[xml.item.charCount] = '\0';
         xml.item.foundNameEnd = TRUE;
      }
      else if ( xml.item.charCount < TAG_NAME_MAX_LENGTH )
      {
         xml.item.text[xml.item.charCount] = ch;
         xml.item.charCount++;
         if ( xml.item.charCount == TAG_NAME_MAX_LENGTH )
         {
            xml.item.text[xml.item.charCount] = '\0';
            xml.item.foundNameEnd = TRUE;
         }
      }
      else
      {
         xml.item.lostChars++;
      }
   }

}

//  Note 1: The start tag parsing is very minimal.  We do not use and do not expect attributes,
//          but we will be able to handle (and ignore) basic attributes.  However, if the
//          quoted attribute text contains a '>', we will misinterpret that as the closing '>'
//          for the tag:  <Xyz Attr="<smile>" >.  This could be improved by monitoring whether
//          we are inside or outside of quotes, and we could ignore everything in quotes.


//  x m l I t e m H a n d l e E n d T a g C h a r ( )
//  Each call here examines the single character passed to the routine.
//  General form of an end tag is "</Name>".  Capture Name into the xml.item.text[] array
//  (starting at [0]), until we encounter the end '>', until we encounter a whitespace char, or 
//  until the max tagName length is captured.  If name is complete but we haven't found '>' yet,
//  continue retrieving and discarding characters until the closing '>' is found.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleEndTagChar( char ch )
{
   if ( ch == '>' )
   {
      if ( xml.item.foundNameEnd == FALSE )
      {
         xml.item.text[xml.item.charCount] = '\0';
         xml.item.foundNameEnd = TRUE;
      }
      xml.item.complete = TRUE;

      if ((xml.scanningHennyPenny) && (xml.item.charCount == 0))
      {
         xml.status = xsc_TAG_NAME_MISSING;
      }
   }
   else if ( xml.item.foundNameEnd == FALSE )
   {
      if ( ch <= WHITESPACE )
      {
         xml.item.text[xml.item.charCount] = '\0';
         xml.item.foundNameEnd = TRUE;
      }
      else if ( xml.item.charCount < TAG_NAME_MAX_LENGTH )
      {
         xml.item.text[xml.item.charCount] = ch;
         xml.item.charCount++;
         if ( xml.item.charCount == TAG_NAME_MAX_LENGTH )
         {
            xml.item.text[xml.item.charCount] = '\0';
            xml.item.foundNameEnd = TRUE;
         }
      }
      else
      {
         xml.item.lostChars++;
      }
   }
}


//  x m l I t e m H a n d l e P r o c I n s t r u c t i o n C h a r ( )
//  Each call here examines the single character passed to the routine.  General form of a 
//  Processing Instruction tag is "<?PITarget Content?>".  Capture entire markup into the
//  xml.item.text[] array (including "<?"), until we encounter the end '?>' or until the max
//  item text length is captured.  If item text is full but we haven't found '?>' yet, 
//  continue retrieving and discarding characters until closing '?>' is found.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleProcInstructionChar( char ch )
{
   if ( xml.item.charCount < ITEM_TEXT_MAX_LENGTH )
   {
      xml.item.text[xml.item.charCount] = ch;
      xml.item.charCount++;
   }
   else
   {
      xml.item.lostChars++;
   }
   
   if ( (xml.item.prevChar == '?') && (ch == '>') )
   {
      xml.item.text[xml.item.charCount] = '\0';
      xml.item.complete = TRUE;
   }

}



//  x m l I t e m H a n d l e D e c l a r a t i o n C h a r ( )
//  Each call here examines the single character passed to the routine.  General form of a
//  "declaration" markup is "<!xxxx>", though comments and CDATA markup also start with "<!".
//
//  Capture entire markup into the xml.item.text[] array (including "<!"), until we encounter the
//  end '>' or until the max item text length is captured.  If item text is full but we haven't
//  found '>' yet, continue retrieving and discarding characters until closing '>' is found.
//
//  When we've captured the first 4 characters of the markup, test for "<!--", which is the
//  start of an xml Comment.  If we find the "<!--", change the xml item type to COMMENT.
//  Likewise, after 9 chars test for "<![CDATA[" and change to CDATA markup type if found.
//
//  Since some <!xxxx> markup, like the DOCTYPE definition, can contain nested '<' and '>' chars,
//  we need to track the depth of <> nesting and complete the tag only on the matching '>'.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleDeclarationChar( char ch )
{
   if ( xml.item.charCount < ITEM_TEXT_MAX_LENGTH )
   {
      xml.item.text[xml.item.charCount] = ch;
      xml.item.charCount++;
      
      if ( (xml.item.charCount == 4) && (xml.item.text[2] == '-') && (xml.item.text[3] == '-') )
      {
         xml.item.type = xit_COMMENT;
      }
      else if ( (xml.item.charCount == 9) && (memcmp(xml.item.text,"<![CDATA[",9) == 0) )
      {
         xml.item.type = xit_CDATA;
         xml.item.charCount = 0;                      // Note 1
      }
   }
   else
   {
      xml.item.lostChars++;
   }

   if ( ch == '<' )                                   // Note 2
   {
      xml.item.nestCount++;
   }
   else if ( ch == '>' )
   {
      xml.item.nestCount--;
      if ( xml.item.nestCount == 0 )
      {
         xml.item.text[xml.item.charCount] = '\0';
         xml.item.complete = TRUE;
      }
   }
}

// Note 1:  CDATA markup handler will capture the embedded text beginning back at the start 
//          of the item.text[] array -- overwriting the "<![CDATA[" markup already there.
//
// Note 2:  Some of these <!xxx> markups can have nested '<' and '>', so we use nestCount to track
//          the nesting level of the "<>" enclosures and exit only on final, outer '>'.




//  x m l I t e m H a n d l e C d a t a C h a r ( )
//  Each call here examines the single character passed to the routine.  General form of a
//  CDATA markup is "<![CDATA[ any text <here> & 'here' ]]>".  When the "<![CDATA[" markup was
//  recognized by the "Declaration" char processing routine, it reset the xml.item.charCount 
//  back to 0.  Capture only the data content into the xml.item.text[] array (starting at [0]),
//  until we encounter the end "]]>" or until the max item text length is captured.  If item text
//  is full but we haven't found "]]>" yet, continue retrieving and discarding characters until
//  closing "]]>" is found.  When the closing "]]>" is found, change this CDATA item to normal 
//  CONTENT item type.
//
//  NOTE: We DO NOT un-escape the cdata text after we capture it.  The whole point of having the
//  cdata markup is to allow it to pass characters just as they are, without having to escape them.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleCdataChar( char ch )
{
   if ( xml.item.charCount < ITEM_TEXT_MAX_LENGTH )
   {
      xml.item.text[xml.item.charCount] = ch;
      xml.item.charCount++;
   }
   else
   {
      xml.item.lostChars++;                  //  Note 1
   }


   if ( (xml.item.prevPrevChar == ']') && (xml.item.prevChar == ']') && (ch == '>') )
   {
      if ( xml.item.lostChars < 3 )          //  Note 1
      {
         xml.item.charCount -= (3-xml.item.lostChars);
      }
      
      xml.item.text[xml.item.charCount] = '\0';
      xml.item.type = xit_CONTENT;
      xml.item.complete = TRUE;
   }

}

// Note 1:  At end, when we've found closing "]]>", we'll need to remove the "]]>" from the
//          end of the text[] array.  However... if we received more chars than we could save
//          into text[], maybe the "]]>" were never saved there and don't need to be removed?
//          Or maybe just "]" got saved and "]>" lost, or just "]]" got saved and '>' lost. 
//
//          We'll use "lostChars" to keep track of how many chars are lost after we fill up
//          the text[] array.  If we receive 47 chars and can only save 40, lostChars = 7.
//
//          When done:
//          if lostChars = 0:  All 3 chars "]]>" were saved (none lost) so 3 must be removed.
//          if lostChars = 1:  "]]" were saved, '>' lost, so 2 must be removed.
//          if lostChars = 2:  "]" was saved, "]>" lost, so 1 must be removed.
//          if lostChars >= 3: none saved, "]]>" all lost, so none must be removed.
//
//          Removing X chars from the end of the text[] array is accomplished by simply reducing
//          charCount by X.  The terminating NUL is then added to mark the end of the text.




//  x m l I t e m H a n d l e C o m m e n t C h a r ( )
//  Each call here examines the single character passed to the routine.  General form of a comment
//  markup is "<!-- any &#@x comment <here>>> -->". 
//
//  Capture entire comment into the xml.item.text[] array (including "<!--"), until we encounter the
//  end '-->' or until the max item text length is captured.  If item text is full but we haven't
//  found '-->' yet, continue retrieving and discarding characters until closing '-->' is found.
//
//  Note: Closing of the comment markup is solely based on the "-->" pattern.  No attempt is made
//  to balance '<' and '>' nesting.  The comment could be commenting out bad or partial blocks of
//  XML data, with any number of tags or markup items, malformed xml constructs, etc.
//
//  inputs:  ch -- the next character from the xml data input stream
//
//  uses:    xml.item -- the data structure that holds the extracted item
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlItemHandleCommentChar( char ch )
{
   if ( xml.item.charCount < ITEM_TEXT_MAX_LENGTH )
   {
      xml.item.text[xml.item.charCount] = ch;
      xml.item.charCount++;
   }
   else
   {
      xml.item.lostChars++;
   }

   if ( (xml.item.prevPrevChar == '-') && (xml.item.prevChar == '-') && (ch == '>') )
   {
      xml.item.text[xml.item.charCount] = '\0';
      xml.item.complete = TRUE;
   }
}

/**
 * x m l C l e a r B u f f e r ( )
 * 
 * @brief Clears the text buffer in the xml data structure. This is done to prevent
 *       any leftover text from a previous item from being included in the next item.
 * 
 */
static void xmlClearBuffer( void )
{
   for ( int i = 0; i <= ITEM_TEXT_MAX_LENGTH; i++ )
   {
      xml.item.text[i] = '\0';
   }
}

//  x m l G e t I t e m ( )
//  Attempts to retrieve the next item from the xml data block.  xml.charPtr is used to step
//  through the xml data one char at a time.  A NUL char marks the end of the xml data buffer.
//
//  As chars are retrieved they may be added to the CRC calculation using the appropriate
//  rules for how markup chars are added, how content chars are added, etc.
//
//  Returns when an item (tag, content, markup, etc.) has been encountered and fully extracted, or
//  when the xml.charPtr has reached the end of the data block, or when an error has occurred.
//
//  If the end of the data block is reached, a partially extracted item remains in the xml.item
//  data structure, and extraction resumes when we return here with the next block of data.
//
//  For example, we might retrieve "<Prod" and then encounter the NUL marking the end of the
//  data from the XML file.  We exit here (xml.item.complete == FALSE), the caller reads
//  another block of data from the file, we return here, and presumably the next block of data
//  begins with "uct>", which completes the start tag for a "Product" element.
//
//  inputs:  none
//
//  uses:    xml.charPtr -- points to current parsing location in the xml data block
//           xml.item -- the data structure that holds the extracted item
//           xml.status -- set initially to OK, then updated if error found
//
//  returns: none

static void xmlGetItem( void )
{

   xmlClearBuffer();

   char         ch;
   XmlItemType  prev_item_type; 

   xml.status = xsc_OK;

   while ( (xml.item.complete == FALSE) && (xml.status == xsc_OK) && (*xml.charPtr != '\0') )
   {  
      //  Pull another char from the file data and apply it to the current item.
      //  Each routine below processes the new char and consumes it EXCEPT that if we are
      //  processing "content" and encounter the '<' char, we terminate the content and 
      //  push the '<' back to the data block (via "charPtr--") so that the '<' is still there
      //  the next time we come back here.  At that time we'll see it as the start of new markup.
      ch = *xml.charPtr++;
      if ( ch == '\n' )
      {
         xml.lineNumber++;
      }
      
      prev_item_type = xml.item.type;

      switch ( xml.item.type )
      {
         case xit_NOTHING_YET:      //  Haven't found start of anything yet
            xmlItemLookForStartChar( ch );   //  (Can transition to Markup or Content)
            break;
         
         case xit_MARKUP:           //  Found initial '<', but don't know type of markup/tag yet
            xmlItemHandleMarkupChar( ch );
            break;
         
         case xit_START_TAG:        //  <Product> -- beginning of an object/structure
            xmlItemHandleStartTagChar( ch );  //  (START_TAG --> EMPTY_TAG if it ends with "/>")
            break;
         
         case xit_END_TAG:          //  </Product> -- end of an object/structure
            xmlItemHandleEndTagChar( ch );
            break;
         
         case xit_PROC_INSTRUCTION: //  <?aaa bbbbb?> -- special "processing instruction" markup
            xmlItemHandleProcInstructionChar( ch );
            break;
         
         case xit_DECLARATION:      //  <!DOCTYPE, <!ELEMENT, etc. -- must end at *matching* '>'
            xmlItemHandleDeclarationChar( ch );  //(Declaration may transition to Comment or Cdata)
            break;
         
         case xit_COMMENT:          //  <!-- anything here including <, >, &, etc -->
            xmlItemHandleCommentChar( ch );
            break;
         
         case xit_CDATA:            //  <![CDATA[xxxxxx any text including <, >, etc xxx]]>
            xmlItemHandleCdataChar( ch );
            break;
         
         case xit_CONTENT:          //  "FRIES", "350", etc -- content/value to assign to an object
            xmlItemHandleContentChar( ch );  // ('<' sent here will get pushed back to data stream)
            break;
         
         default:                   //  Invalid item type?  How did that happen? (Error out...)
            xml.status = xsc_UNKNOWN_ERROR;
      }

      // If we JUST NOW found the start of new Markup or Content: save a "pre-markup" or
      // "pre-content" copy of the current CRC -- before this character is added into it.
      if ( prev_item_type == xit_NOTHING_YET )
      {
         if ( xml.item.type == xit_MARKUP )   
         {                                         
            crc.preMarkupCrc = crc.mainCrc;       
         }                                         
         else if ( xml.item.type == xit_CONTENT )   
         {                                         
            crc.preContentCrc = crc.mainCrc;       
         }                                         
      }

      //  Call the "Item Char" CRC routine to see how (or if) this char should be added to the CRC.
      crcAddItemCharToCrc( ch );          //  Note 1

      //  Remember this char, and the char before it
      xml.item.prevPrevChar = xml.item.prevChar;
      xml.item.prevChar = ch;
   }
} 


// Note 1:  Call the "Item Char" CRC routine to see how (or if) this character should be added
//          to the CRC.  Some items get special processing when item is completed.  For example,
//          at end of a comment we revert to the "pre-markup" CRC because comments should be kept
//          out of the crc.  At the '>' that completes a start tag, we remove trailing whitespace 
//          just ahead of the '>' from the crc before adding the closing '>' itself to the crc.





// ==================================================================================================

//  g e t N o d e I d O f C h i l d T a g ( )
//  Using the indicated "child list" array, this routine checks for a tagName match to any of
//  the specificied child nodes.  If a match is found, the corresponding NodeId index is returned.
//  If no match is found, the "Unknown" NodeId index is returned.
//
//  inputs:  childListPtr: pointer to an array of child nodeId's, with an additional array element
//                         with value = 0 marking the end of the list.
//
//           tagName: pointer to a NUL-terminated char array[] holding the tagName we are to match
//                    The tagName is just the name and does not include the '<' or '>' chars, etc.
//
//  returns: nodeId of the appropriate child node if a match is found, else returns nid_UNKNOWN


static XmlNodeId getNodeIdOfChildTag( const XmlNodeId (*childListPtr)[], char* tagName )
{
   const XmlNodeId *nodeIdPtr;
   uint8_t         foundMatch;
   
   //  childListPtr points to the first Node Id in an array of Node Id values.
   //  A 0 value in the array marks the end of the list.
   foundMatch = FALSE;
   nodeIdPtr = &((*childListPtr)[0]);
   //   nodeIdPtr = (const XmlNodeId *)childListPtr;   <-- alternate form?
   
   while ( (foundMatch == FALSE) && (*nodeIdPtr != 0) )
   {
      if ( strcmp(tagName,(*xml.nodeInfoTable)[*nodeIdPtr].tagName) == 0 )
      {
         foundMatch = TRUE;
      }
      else
      {
         nodeIdPtr++;
      }
   }
   
   if ( foundMatch )
   {
      return *nodeIdPtr;
   }
   else
   {
      return nid_UNKNOWN;
   }
}



//  x m l E l e m e n t L i s t A p p e n d C h i l d ( )
//  The elementList is extended by incrementing the parseLevel and the currentElement pointer,
//  filling in the element details using the tagName and NodeId, and retrieving other details
//  from the elementInfo table.
//  
//  inputs:  tagName -- null-terminated string, max text = TAGNAME_MAX_LENGTH, plus NUL
//           NodeId -- node ID code identifying the data object associated with this element
//
//  uses:    parseLevel, currentElement, elementList
//           xml.status -- updated if error found (else no change)
//
//  returns: none

static void xmlElementListAppendChild( char* tagName, XmlNodeId nodeId )
{
   if ( xml.parseLevel >= MAX_PARSE_LEVEL )
   {
      xml.status = xsc_MAX_PARSE_LEVEL_EXCEEDED;
   }
   else if ( nodeId > xml.nodeInfoMaxIndex )
   {
      xml.status = xsc_INVALID_NODE_ID;
   }
   else
   {
      xml.parseLevel++;
      xml.currentElement = &xml.elementList[xml.parseLevel];
      
      strncpy( xml.currentElement->tagName, tagName, TAG_NAME_MAX_LENGTH+1 );
      xml.currentElement->tagName[TAG_NAME_MAX_LENGTH] = '\0';      //  Note 1
      
      xml.currentElement->nodeId = nodeId;
   }
}

//  Note 1:  Add a NUL at very end, just to be safe.  ie if max text length = 30, tagName[30] = NUL.
//  Could have text in [0]..[29], with forced NUL in [30], or could have shorter text w/ orig NUL
//  wherever it is located, in which case the NUL in [30] isn't really doing anything.



//  x m l E l e m e n t L i s t R e t u r n T o P a r e n t ( )
//  The elementList is reduced one level by decrementing the parseLevel and the currentElement
//  pointer.  The currentElement then points to the previous "parent" element, which must already
//  have valid values for tagName, nodeId, etc.
//  
//  If we drop below the <HennyPenny> root level -- i.e. below level 0 -- the parseLevel is 
//  specifically set to "LOOKING_FOR_HENNY_PENNY" (-1) and the currentElement ptr is undefined.
//
//  inputs: none
//
//  updates: xml.parseLevel, xml.currentElement
//
//  returns: none

static void xmlElementListReturnToParent( void )
{
   if ( xml.parseLevel > HENNY_PENNY_ROOT_LEVEL )
   {
      xml.parseLevel--;
      xml.currentElement = &(xml.elementList[xml.parseLevel]);
   }
   else
   {
      xml.parseLevel = LOOKING_FOR_HENNY_PENNY;
      // currentElement pointer undefined -- should not access
   }
}



//  p r o c e s s H e n n y P e n n y S t a r t T a g ( )
//  Called when we've found the <HennyPenny> start tag.  Initialize as needed in preparation
//  for processing data from this section.  Outside of HennyPenny sections we simply discard
//  everything we encounter.
//
//  inputs:  none
//
//  updates: xml.charPtr, xml.item, parseLevel, currentElement, elementList, various object variables
//           xml.status -- updated if error found (else no change)
//
//  returns: none
static void processHennyPennyStartTag( void )
{
   //  <HennyPenny> tag always starts at the root level.  HennyPenny is = parse level 0.
   xml.parseLevel = LOOKING_FOR_HENNY_PENNY; // -1 = Looking for <HennyPenny> section

   xmlElementListAppendChild( xml.item.text, nid_HENNYPENNY );

   if ( xml.status == xsc_OK )
   {
      if ( (*xml.nodeInfoTable)[xml.currentElement->nodeId].initObject != NULL )
      {
         xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].initObject();
      }
   }
}


//  p r o c e s s H e n n y P e n n y E n d T a g ( )
//  Called when we've found the <HennyPenny> end tag.  Call the "finish object" routine (i.e. finish
//  the <HennyPenny> section) if such a routine exists, then update the Element List to show we
//  are now outside the <HennyPenny> section.
//
//  Typically, the "hennyPenny_finish()" routine

//  inputs:  none
//
//  updates: xml.charPtr, xml.item, parseLevel, currentElement, elementList, various object variables
//           xml.status -- updated if error found (else no change)
//
//  returns: XmlStatus
static void processHennyPennyEndTag( void )
{
   //  Handle like any other End Tag: should match current element; call "finish" routine.
   if ( strcmp(xml.item.text,xml.currentElement->tagName) == 0 )
   {
      if ( (*xml.nodeInfoTable)[xml.currentElement->nodeId].finishObject != NULL )
      {
         xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].finishObject();
      }
      if ( xml.status == xsc_OK )
      {
         xmlElementListReturnToParent();
      }
   }
   else
   {
      xml.status = xsc_MISMATCHED_END_TAG;
   }
}


//  x m l P r o c e s s I t e m ( )
//  Processes the item currently in the xml.item data structure.
//  Start tags, End tags, and Content are processed to navigate the xml data tree and to possibly 
//  update values of programmable variables.  All other xml items -- comments, processing
//  instructions, special markup, etc., are ignored and discarded.
//
//  inputs: pointer to null-terminated block of character data from xml file
//
//  updates: xml.charPtr, xml.item, parseLevel, currentElement, elementList, various object variables
//           xml.status -- updated if error found (else no change)
//
//  returns: none
static void xmlProcessItem( void )
{
   const XmlNodeId  (*childListPtr)[];
   XmlNodeId        nodeId;

   //  See if the currentElement has a "child list" (list of nodeIds for child nodes).
   //  If the child list != NULL, the current element is a container element.
   childListPtr = (*xml.nodeInfoTable)[xml.currentElement->nodeId].childListPtr;

	/* WARN: Compiler complains the other enumerator types are not handled, but we want to ignore them,
	 * so we can also ignore these warnings.
	 */
   switch ( xml.item.type )
   {
      case xit_START_TAG:
         if ( xml.currentElement->nodeId == nid_UNKNOWN )
         {
            //  Unknown element: add any child tags we find, but mark them also as unknown
            xmlElementListAppendChild( xml.item.text, nid_UNKNOWN );
         }
         else if ( childListPtr != NULL )  //  "Has child list" ==> is a container element
         {
            nodeId = getNodeIdOfChildTag( childListPtr, xml.item.text ); // (Child could be unknown)

            xmlElementListAppendChild( xml.item.text, nodeId );
            if ( xml.status == xsc_OK )
            {
               if ( (*xml.nodeInfoTable)[xml.currentElement->nodeId].initObject != NULL )
               {
                  xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].initObject();
               }
            }
         }
         else
         {
            xml.status = xsc_VARIABLE_ELEMENT_CANT_HAVE_CHILD;
         }
         break;
         
      case xit_CONTENT:
         if ( xml.currentElement->nodeId == nid_UNKNOWN )
         {
            //  Unknown element -- ignore this content, but don't give error
         }
         else if ( childListPtr != NULL )  
         {
            xml.status = xsc_CANT_ASSIGN_VALUE_TO_CONTAINER;
         }
         else if ( (*xml.nodeInfoTable)[xml.currentElement->nodeId].setValue != NULL )
         {
            xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].setValue(xml.item.text);
         }
         break;
         
      case xit_END_TAG:
         if ( strcmp(xml.item.text,xml.currentElement->tagName) == 0 )
         {
            if ( (*xml.nodeInfoTable)[xml.currentElement->nodeId].finishObject != NULL )
            {
               xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].finishObject();
            }
            if ( xml.status == xsc_OK )
            {
               xmlElementListReturnToParent();
            }
         }
         else
         {
            xml.status = xsc_MISMATCHED_END_TAG;
         }
         break;
         
      case xit_EMPTY_TAG:
         if ( childListPtr == NULL )
         {
            xml.status = xsc_VARIABLE_ELEMENT_CANT_HAVE_CHILD;
         }
         break;
         
      default:
         //  All other items -- comments, processor instructions, doctype, etc. -- ignored

         break;
   }

}


// ================================================================================================


//  x m l I n i t P r o c e s s i n g ( )
//  Initializes variables as needed before the start of parsing XML data.
//
//  When reading a file, we can do a CRC_ONLY pass, a VALIDATE pass, or an UPDATE pass.
//  For CRC-Only processing, the Node tbl ptr and max index can be 0.
//
//  When outputting a file, we can do CRC_ONLY, VALIDATE, or UPDATE, though UPDATE hardly makes
//  sense.  If CRC_ONLY, the Node Tbl ptr and max index can be 0.  However, if the "write tag"
//  routines are being used, the Node Tble ptr must be specified and must be valid!
//
//  inputs:  processing mode: xpc_CRC_ONLY, xpc_VALIDATE, xpc_UPDATE
//           crc start value: customer specific seed value for crc calculation
//           pointer to table of xmlNodeInfo for the current xml data set
//           max index of the xmlNodeInfo table 
// 
//  updates: xml processing variables, parseLevel, currentElement, xml.item
//
//  returns: XmlStatus -- (at this point always returns xsc_OK)

XmlStatus xmlInitProcessing(XmlProcessingCode processingCode,
                            XmlCrc crcStartValue,
                            XmlNodeInfo const (*nodeInfoTable)[],
                            uint16_t nodeInfoMaxIndex)
{
   xml.processingCode = processingCode;      // xpc_CRC_ONLY, xpc_VALIDATE, or xpc_UPDATE

   xml.nodeInfoTable = nodeInfoTable;        // Pointer to TABLE of nodeInfo
   xml.nodeInfoMaxIndex = nodeInfoMaxIndex;

   xml.lineNumber = 1;                       // Always start out on "line #1"
   xml.parseLevel = LOOKING_FOR_HENNY_PENNY; // -1 = Looking for <HennyPenny> section
   xml.hennyPennySectionsCount = 0;
   xml.scanningHennyPenny = FALSE;

   xml.currentElement = &xml.elementList[0]; // assign to valid element for safety, but should NOT
                                             // be accessing elementList if parseLevel = -1.

//   xml.isModelTagFound = FALSE;
//   xml.nodeIdModel = nodeIdModel;

   xmlResetItem();

   crc.startValue = crcStartValue;
   crc.scanningCheckSum = FALSE;
   resetCrcBlockInfo();

   xml.status = xsc_OK;

   return xml.status;
}


//  x m l P r o c e s s D a t a ( )
//  A block of XML data is passed here via a pointer.  The end of the data block is marked with
//  a NUL.  This routine parses the data and extracts and processes xml items from it, until the
//  NUL is encountered or an error is detected.
//
//  The amount of processing done depends on the value of xml.processingCode:
//
//       xpc_CRC_ONLY:     Calculates CRC for items within the <HennyPenny> section,
//                         but does not attempt to navigate or validate the xml tree or 
//                         validate/range-check any of the xml content values.
//
//       xpc_VALIDATE:     Calculates CRC, navigates/validates the xml tree (looks for balanced
//                         tags, etc.), performs validation and range checking on content values,
//                         but does not actually update any program settings.
//
//       xpc_UPDATE:       Calculates CRC, navigates/validates the xml tree (looks for balanced
//                         tags, etc.), performs validation and range checking on content values,
//                         and in addition actually updates the program settings.
// 
//  The process continues until the end of the block is reached or an error occurs, at which
//  point this routine returns to its caller.  If there is more data left in the xml file, and
//  we haven't thrown an error, the caller should read/write another block of data into the buffer
//  and call this routine again.  This sequence repeats until the entire file has been processed or
//  until an error result is returned.
//
//  inputs: pointer to null-terminated block of character data from xml file
//
//  updates: xml.charPtr, xml.item, parseLevel, currentElement, elementList, various object variables
//           crc variables, etc.
//
//  returns: XmlStatus

XmlStatus xmlProcessData( const char *charPtr )
{
   xml.charPtr = charPtr;
   xml.status = xsc_OK;
   
   while ( (*xml.charPtr != '\0') && (xml.status == xsc_OK) )
   {
      //  Try to retrieve another "item" (markup, tag, content) from the file data.
      //  xmlGetItem() adds non-comment items to the CRC checksum as it is extracting them.
      xmlGetItem();     

      //  If we got an item, process it now.  
      if ( (xml.item.complete) && (xml.status == xsc_OK) )
      {
         // 1. Special handling for <HennyPenny> -- start of HennyPenny section
         if ( (xml.item.type == xit_START_TAG) && (strcmp(xml.item.text,"HennyPenny") == 0) )
         {
            if ( xml.scanningHennyPenny == FALSE )
            {
               xml.hennyPennySectionsCount++;      // Found good start of <HennyPenny> section
               xml.scanningHennyPenny = TRUE;
               resetCrcBlockInfo();

               if ( xml.processingCode != xpc_CRC_ONLY )
               {
                  processHennyPennyStartTag();     // Restart the xml element list, etc.
               }                                   //  call "init object()" routine.
            }
            else                                   // Error: Found a second <HennyPenny> while
            {                                      // already inside a HennyPenny section.
               xml.status = xsc_UNMATCHED_HENNYPENNY_TAG;
            }
         }

         // 2. Special handling for </HennyPenny> -- end of HennyPenny section
         else if ( (xml.item.type == xit_END_TAG) && (strcmp(xml.item.text,"HennyPenny") == 0) )
         {
            if ( xml.scanningHennyPenny == TRUE )
            {
               //  </HennyPenny> tag must stay out of the CRC (want to stop CRC just before it).
               //  Revert to the CRC value that was saved just before start of this tag.
               crcRevertTo( crc.preMarkupCrc );

               if ( (xml.status == xsc_OK) && (xml.processingCode != xpc_CRC_ONLY) )
               {
                  processHennyPennyEndTag();       // Update the xml element list, etc.
               }                                   //  Call "finish object()" routine.
               xml.scanningHennyPenny = FALSE;
            }
            else                                   // Error: Found a </HennyPenny> end tag while 
            {                                      // NOT inside a HennyPenny section.
               xml.status = xsc_UNMATCHED_HENNYPENNY_TAG;
            }
         }

         //  3. Else if INSIDE a <HennyPenny> ... </HennyPenny> section, process this item.
         //  (Outside of HennyPenny sections we ignore xml items that we encounter.)
         else if ( xml.scanningHennyPenny )
         {
            //  Special Handling: "<CheckSum> nnnn </Checksum>" elements must stay out of the CRC!
            //  (ANY tag starting w/"CheckSum" is excluded: CheckSum, CheckSum1, CheckSumZ, etc.)
            //  (Nesting of tags inside a <CheckSum> .... </CheckSum> section is NOT allowed!)
            if ( (xml.item.type == xit_START_TAG) && (memcmp(xml.item.text,"CheckSum",8) == 0) )
            {
               crcRevertTo( crc.preMarkupCrc );   // Revert to chksum saved before start of this tag
               crc.scanningCheckSum = TRUE;
            }
            else if ( (crc.scanningCheckSum == TRUE) && (xml.item.type == xit_CONTENT) )
            {
               crcRevertTo( crc.preContentCrc );  // Revert to chksum saved before start of this content
            }
            else if ( ((xml.item.type == xit_END_TAG) || (xml.item.type == xit_EMPTY_TAG))
                              && (memcmp(xml.item.text,"CheckSum",8) == 0) )
            {
               crcRevertTo( crc.preMarkupCrc );   // Revert to chksum saved before start of this tag
               crc.scanningCheckSum = FALSE;
            }

            //  Process the current item: Start or End tag?  Content for current element?
            //  If Start or End tag, update the element tree, call initObj(), finishObj(), etc.
            //  If Content, convert text to value (if necessary) and validate, etc.
            //  For Validation pass, don't actually save values.  For Update pass, save them.
            if ( xml.processingCode != xpc_CRC_ONLY )
            {
               xmlProcessItem();
            }   
            
         }

         //  Reset the "item" variables and prepare to read the next one
         if ( xml.status == xsc_OK )      //  <-- If error, DON'T reset "item".  Leave as is
         {                                //      so we can display details with error message.
            xmlResetItem();
         }
      }
      
   }

   return xml.status;

}


//  x m l F i n i s h P r o c e s s i n g ( )
//  Finishes / updates variables as needed at the end of processing XML data -- i.e. when the
//  xml file "End-of-File" has been found and all data from the file has already been sent to the 
//  parseXmlData() routine.  One last chance to generate an error code.  For example, if the
//  file ended in the middle of a tag, or ended without closing the <HennyPenny> section, we can
//  generate an error.
//
//  inputs: none
//
//    uses:
//
//  updates: none
//
//  returns: XmlStatus

XmlStatus xmlFinishProcessing( void )
{
   if ( xml.scanningHennyPenny )
   {                                               //  File should never end without first properly
      xml.status = xsc_UNEXPECTED_END_OF_FILE;     //  closing the <HennyPenny> section.
   }
   else if ( xml.hennyPennySectionsCount == 0 )    //  Else error if no <HennyPenny> section found
   {
      xml.status = xsc_NO_HENNYPENNY_SECTION;
   }

   return xml.status;
   
}




// ================================================================================================


//  x m l G e t L i n e N u m b e r ( )
//  Returns the line number (1..N) of the current line in the xml file data, based on counting
//  the number of '\n' newline chars.  The lineNumber is reset to 1 when the "xmlInitProcessor()"
//  function is called.  The number is then incremented each time a '\n' newline char is found
//  in the data stream.
//
//  inputs: none
//
//  returns: xml.lineNumber

uint16_t xmlGetLineNumber( void )
{
   return xml.lineNumber;
}



//  x m l G e t H e n n y P e n n y S e c t i o n s C o u n t ( )
//  Returns the number of <HennyPenny> sections found in the xml data.  The count is incremented
//  each time a <HennyPenny> section start tag is recognized when the parser is looking for the
//  start of such a section.  A <HennyPenny> tag nested inside another <HennyPenny> section would
//  not get counted -- but such a situation generates an error anyway.  A count = 0 at the end of
//  parsing a file indicates that no <HennyPenny> sections were found in the file, and therefore
//  no data was extracted.
//
//  inputs: none
//
//  returns: xml.hennyPennySectionsCount

uint16_t xmlGetHennyPennySectionsCount( void )
{
   return xml.hennyPennySectionsCount;
}



//  x m l G e t P r o c e s s i n g C o d e ( )
//  Returns the current xml.processingCode variable, indicating xpc_CRC_ONLY, xpc_VALIDATE,
//  or xpc_UPDATE.  This variable indicates, for example, whether the caller should only be
//  processing the content for validation purposes (range checking, etc.) or whether it should
//  actually be updating the settings as indicated.
//
//  inputs: none
//
//  returns: xml.processingCode;

XmlProcessingCode xmlGetProcessingCode( void )
{
   return xml.processingCode;
}



//  x m l G e t S t a t u s ( )
//  Returns the current xml.status variable, indicating either "OK" or indicating an error
//  if one has been encountered: mismatched end tag, invalid number format, etc.
//
//  inputs: none
//
//  returns: xml.status

XmlStatus xmlGetStatus( void )
{
   return xml.status;
}


#if 0
//  x m l S e t S t a t u s ( )
//  Lets the caller set the value of the xml.status variable, provided the specified value is
//  not out of range.
//
//  inputs: new value for xml.status
//
//  returns: xml.Status (the value just assigned, else prev value if assignment rejected)
XmlStatus xmlSetStatus( XmlStatus xmlStatus )
{
   if (xmlStatus <= xsc_MAX_VALUE)
   {
      xml.status = xmlStatus;
   }  
   return xml.status;
}
#endif


//  x m l C o p y S t a t u s T e x t ( )
//  Caller sends a pointer to a char array and a length.  The char array must be at least
//  "length" chars long.  This routine DOES NOT add a NUL terminator to the result.
//
//  This routine copies the text that describes the current xml.status into the destination
//  pointed to by the char ptr.  Only "length" chars are copied.  If the text is shorter than
//  length characters, it is padded out with blanks to the full "length".
//
//  inputs: charPtr to destination array;
//          length: number of chars to copy there (pad with blanks if needed)
//
//  returns: none

void xmlCopyStatusText( char * charPtr, uint8_t length )
{
   uint8_t  n;    //  Number of chars to copy from statusText[] (n <= length)
   uint8_t  i;    //  Index for doing the copying

   if ( length <= xml_STATUS_TEXT_CHARS )
   {
      n = length;
   }
   else
   {
      n = xml_STATUS_TEXT_CHARS;
   }

   for ( i=0; i<n; i++ )
   {
      *charPtr++ = xmlStatusText16[xml.status][i];
   }   
   
   while ( i < length )          //  Pad remaining chars with blanks
   {
      *charPtr++ = ' ';
      i++;
   }

}



//  x m l C o p y I t e m T e x t ( )
//  Caller sends a pointer to a char array and a length.  The char array must be at least
//  "length" chars long.  This routine DOES NOT add a NUL terminator to the result.
//
//  This routine copies the text of the current or most recent "xml item" to the char array
//  pointed to by the char ptr.  In general, this would be the first N characters of the
//  item read from the xml data, like a start tag, end tag, comment, etc.
//
//  Only "length" chars are copied.  If the item text is shorter than length characters, it
//  is padded out with blanks to the full "length".
//
//  This function may be called even while parsing is in progress and the current item text
//  is still being extracted.  (i.e. perhaps before NUL added to end of item text.)
//
//  inputs: charPtr to destination array;
//          length: number of chars to copy there (pad with blanks if needed)
//
//  returns: none

void xmlCopyItemText( char * charPtr, uint8_t length )
{
   uint8_t  n;

   
   if ( length < xml.item.charCount )     //  First, get number of chars to copy from itemText[]
   {                                      //  (n <= length)
      n = length;
   }
   else
   {
      n = xml.item.charCount;
   }

   strncpy( charPtr, &(xml.item.text[0]), n );
   charPtr += n;

   while ( n < length )                   //  Pad remaining chars with blanks
   {
      *charPtr++ = ' ';
      n++;
   }

}





//  x m l G e t C a l c u l a t e d C r c ( )
//  Returns the current value of the crc.mainCrc variable.
//
//  inputs: none
//
//  returns: xml.mainCrc

XmlCrc xmlGetCalculatedCrc( void )
{
   return crc.mainCrc;
}



// ================================================================================================




//  x m l W r i t e M a r k u p S t a r t T a g ( )
//  Prints the indicated node as a <TagName> start tag.
//
//  inputs:  Node ID of the element to be printed in the start tag. MUST BE A VALID NODE ID!
//
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//           NOTE: Caller must assure there is room for the tag at the destination char array!
//
//  returns: none

void xmlWriteMarkupStartTag( XmlNodeId xmlNodeId, char * volatile *ptrDestPtr )
{
   char const *srcPtr;
   char *destPtr;


   destPtr = *ptrDestPtr;

   *destPtr++ = '<';

   srcPtr = &((*xml.nodeInfoTable)[xmlNodeId].tagName[0]);

   while ( *srcPtr != '\0' )
   {
      *destPtr++ = *srcPtr++;
   }

   *destPtr++ = '>';

   //  Update the original "bufPtr" or "put_ptr", etc.
   *ptrDestPtr = destPtr;

}


//  x m l W r i t e M a r k u p E n d T a g ( )
//  Prints the indicated node as a </TagName> end tag.
//
//  inputs:  Node ID of the element to be printed in the end tag. MUST BE A VALID NODE ID!
//
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//           crc.mainCrc
//
//  returns: none

void xmlWriteMarkupEndTag( XmlNodeId xmlNodeId, char * volatile *ptrDestPtr )
{
   char const *srcPtr;
   char *destPtr;

   
   destPtr = *ptrDestPtr;

   *destPtr++ = '<';

   *destPtr++ = '/';

   srcPtr = &((*xml.nodeInfoTable)[xmlNodeId].tagName[0]);
   while ( *srcPtr != '\0' )
   {
      *destPtr++ = *srcPtr++;   
   } 

   *destPtr++ = '>';
   
   //  Update the original "bufPtr" or "put_ptr", etc.
   *ptrDestPtr = destPtr;
   
}



//  x m l W r i t e M a r k u p T e x t ( )
//  Copies the indicated text content to the specified output location.  The destination is a 
//  pointer to a char*.  For example, if we are working with a "bufPtr" or "put_ptr" to locate
//  where the output should go, then we need to pass &bufPtr or &put_ptr into this routine.  
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  Caller should assure that the markup is syntactically correct, with no improper whitespace,
//  etc.  This routine does not remove leading or trailing whitespace.
//
//  inputs:  textPtr -- pointer to NUL-terminated content text
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//           crc.mainCrc
//
//  returns: none

void xmlWriteMarkupText( const char *textPtr, char * volatile *ptrDestPtr )
{
   char *destPtr;
   
   destPtr = *ptrDestPtr;
   
   //  Copy text and add to CRC
   while ( *textPtr != '\0' )
   {
      *destPtr++ = *textPtr++;
   }
   
   //  Update the original "bufPtr" or "put_ptr", etc.
   *ptrDestPtr = destPtr;

}



//  g e t E n c o d e d C h a r s 
//  Receives a single "content" character to be written as XML data, and returns a pointer to
//  a NUL-terminated string of characters indicating what character or sequence of characters
//  should be written.
//
//  For MOST characters, no encoding is needed and the returned pointer points to a char array
//  with the original "ch" in slot[0] and a NUL ('\0') in slot[1].  This results in the "write"
//  routine simply emitting the original character.
//
//  For any of the five "entity escape" characters (&, <, >, ", and ') the returned pointer
//  points to a pre-established sequence of characters that should be emitted in place of the
//  original character: "&amp;", "&lt;", "&gt;", "&quot;", and "&apos;".  The "write" routine
//  should write these characters instead, and add each to the checksum.
//
//  For chars < SPACE or chars > 0x80, the routine returns a pointer to numeric character escape
//  sequence that represents the original character.  For example, passing a single character
//  ch = 165 (i.e 0xA5) here would return a pointer to the string "&#A5;"
//
//  inputs:  ch -- a character to be written as content data into an XML file
//
//  returns: *encodedCharsPtr -- points to NUL-terminated string of encoded char(s) to be written

const char hexChar[] = "0123456789ABCDEF";

static const char* getEncodedChars( char ch )
{
   static char encodedChars[10];

   if ( ch == '&' )   
   {
      return "&amp;";
   }
   else if ( ch == '<' )
   {
      return "&lt;";
   }
   else if ( ch == '>' )
   {
      return "&gt;";
   }
   else if ( ch == '"' )
   {
      return "&quot;";
   }
   else if ( ch == '\'' )
   {
      return "&apos;";
   }
   else if ( (ch < ' ') || (ch >= 0x80) )
   {
      //  For char > 0x80 (or less than space), encode as hex char escape: "&#x80;", "&#xAA;", etc.
      //  NOTE: Text encoded this way is SIX TIMES BIGGER than original text!
      encodedChars[0] = '&';
      encodedChars[1] = '#';
      encodedChars[2] = 'x';
      encodedChars[3] = hexChar[(ch >> 4) & 0x0F];    //  Hex of top half of byte
      encodedChars[4] = hexChar[ch & 0x0F];           //  Hex of bottom half of byte
      encodedChars[5] = ';';
      encodedChars[6] = '\0';
      return &encodedChars[0];
   } 
   else
   {
      encodedChars[0] = ch;         //  Nothing special: return a NUL-terminated sequence that
      encodedChars[1] = '\0';       //  consists only of a single character -- the original ch.
      return &encodedChars[0];
   }
}


//  x m l W r i t e C o n t e n t T e x t N ( )
//  Strips leading and trailing whitespace from the indicated text content then encodes it and
//  copies it to the specified output location.  This routine processes the N characters at the 
//  specified textPtr.  The input does not need to be NUL terminated.  If a NUL appears in the
//  first N chars it will be handled as a whitespace character and will not be interpretted as
//  the end of the data.
//
//  Characters that need to be encoded ('<' ==> "&lt;", char >= 0x80 ==> "&#x80;") are encoded
//  automatically by this routine.  Consequently, the number of chars written to the target
//  destination may be significantly larger than the number of chars passed here in the textPtr.
//
//  The destination is a pointer to a char*.  For example, if we are working with a "bufPtr" or
//  "put_ptr" to locate where the output should go, then we need to pass &bufPtr or &put_ptr into
//  this routine.  
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  textPtr -- pointer to content text (not necessarily NUL-terminated)
//           n -- number of chars to copy from the textPtr (but lead/trail w.s. will be removed)
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//           Chars are ESCAPE ENCODED where necessary!  '>' ==> "&gt;", etc.
//
//  returns: none

void xmlWriteContentTextN( const char *textPtr, uint8_t n, char * volatile *ptrDestPtr )
{
   char *destPtr;
   char ch;
   const char *encodedCharsPtr;
   
   destPtr = *ptrDestPtr;

   //  Skip leading whitespace by advancing ptr and reducing N for each leading whitespace found
   while ( (*textPtr <= WHITESPACE) && (n > 0) ) 
   {
      textPtr++;
      n--;
   }

   //  Strip trailing whitespace by reducing N for each trailing whitespace found
   while ( (*(textPtr+n-1) <= WHITESPACE) && (n > 0) ) 
   {
      n--;
   }

   //  Copy remaining text over to destination, expanding chars into escape sequences as needed.  
   //  Check every single char to see if it needs to be "escaped" -- i.e. replaced with a special
   //  encoding sequence: '&' ==> "&amp;", '<' ==> "&lt;", etc. or with char escape "&#xC0;", etc.
   while ( n > 0 )
   {
      ch = *textPtr++;
                                                // Encoding: For most regular chars: returns array
      encodedCharsPtr = getEncodedChars( ch );  // with orig 'ch' followed by NUL; else returns a
                                                // replacement sequence: ch '<' ==> "&lt;", etc.
      while ( *encodedCharsPtr != '\0' )
      {
         *destPtr++ = *encodedCharsPtr++;
      }
      
      n--;
   }
   
   //  Update the original "bufPtr" or "put_ptr", etc.
   *ptrDestPtr = destPtr;
}



//  x m l W r i t e C o n t e n t T e x t ( )
//  Strips leading and trailing whitespace from the indicated text content then encodes it and
//  copies it to the specified output location.  The "textPtr" input must point to a NUL-terminated
//  text item.
//
//  Characters that need to be encoded ('<' ==> "&lt;", char >= 0x80 ==> "&#x80;") are encoded
//  automatically by this routine.  Consequently, the number of chars written to the target
//  destination may be significantly larger than the number of chars passed here in the textPtr.
//
//  The destination is a pointer to a char*.  For example, if we are working with a "bufPtr" or
//  "put_ptr" to locate where the output should go, then we need to pass &bufPtr or &put_ptr into
//  this routine.  
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  textPtr -- pointer to NUL-terminated content text
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//           Chars are ESCAPE ENCODED where necessary!  '>' ==> "&gt;", etc.
//
//  returns: none

void xmlWriteContentText( const char *textPtr, char * volatile *ptrDestPtr )
{
   const char  *charPtr;
   
   //  Count chars up to the NUL-terminator, then call the "write text N" routine.
   //  The "write text N" routine will strip leading and trailing whitespace from the text,
   //  and will encode special characters as necessary ('&' ==> "&amp;").
   
   charPtr = textPtr;

   while ( *charPtr != '\0' ) charPtr++;

   xmlWriteContentTextN( textPtr, (charPtr-textPtr), ptrDestPtr );
}



//  x m l W r i t e C o n t e n t B o o l e a n ( )
//  Copies "true" or "false" to the specified output location.  The destination is a pointer to
//  a char*.  For example, if we are working with a "bufPtr" or "put_ptr" to locate where the 
//  output should go, then we need to pass &bufPtr or &put_ptr into this routine.  
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  booleanValue -- 0 ==> "false", non-0 ==> "true"
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//
//  returns: none

void xmlWriteContentBoolean( const uint8_t booleanValue, char * volatile *ptrDestPtr )
{
   
   if ( booleanValue == 0 )
   {
      xmlWriteContentTextN( "false", 5, ptrDestPtr );
   }
   else 
   {
      xmlWriteContentTextN( "true", 4, ptrDestPtr );
   }
}



//  x m l W r i t e C o n t e n t U i n t ( )           (32-bit version)
//  Writes the indicated numeric content to the specified output location.  The number is left-
//  justified, using only as many characters as needed to express the value, with an optional 
//  decimal point inserted as indicated.
//
//  Specify decPlaces = 0 for normal integer output: "123", "45", "350", etc.
//
//  Else specify decPlaces > 0 for fixed point integer: 
//          123 w/decPlaces=4  ==>  "0.123"
//          1234567 w/decPlaces=2  ==>  "12345.67".
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  uintNumber -- 32-bit UNsigned format 
//                        (can accomodate values 0 to +4,294,967,295)
//
//           decPlaces -- where to insert the optional decimal point (0..9 decPlaces)
//
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//
//  returns: none

void xmlWriteContentUint( uint32_t uintNumber, uint8_t decPlaces, char * volatile *ptrDestPtr )
{  
   // Biggest "printed" signed 32-bit number result is  "4294967295" -- 10 chars total
   // With option for a decimal point: 4294967.295" -- 11 chars total
   #define NUM_TEXT_CHARS 11 
   #define MAX_TEXT_INDEX (NUM_TEXT_CHARS-1)
   // Limit text to 11-char total "x.xxxxxxxxx" ==> limit DecPlaces to "11 - 2" (lead dig & dec pt)
   #define MAX_DEC_PLACES (NUM_TEXT_CHARS-2)

   char     tempText[NUM_TEXT_CHARS];  
   uint8_t  digCount;   // Number of *digits* deposited into text result (not incl '.')
   uint8_t  i;

   if ( decPlaces > MAX_DEC_PLACES ) decPlaces = MAX_DEC_PLACES;

   //  We construct number from the RIGHT to LEFT -- Least Significant Digit first -- so we can 
   //  bail out once our "left side remaining" is 0.  For example, for number 123 we quit after
   //  three loops.  Most of our numbers will probably be only 1 to 4 digits ==> 1 to 4 loops.

   i = MAX_TEXT_INDEX;  //  Start right justified in last slot of the text array
   digCount = 0;

   while ( (uintNumber > 0) || (digCount < (decPlaces+1)) )  // 3 dec places ==> need 4 digits: 0.123
   {
      /*
      // ....................................................
      //  >>> stdlib.h "ldiv()" function = Mod & div in one.
      ldiv_t x;
      x = ldiv( uintNumber, 10 );       //  12345 ldiv 10 ==> quot 1234, rem 5

      tempText[i--] = '0' + x.rem;     //  text[i] = least sig digit: 12345 --> '5'
      uintNumber = x.quot;              //  decimal shift: 12345 --> 1234
      */
      
      // ....................................................
      //  >>> Orig Code
      tempText[i--] = '0' + (uintNumber % 10);   //  text[i] = least sig digit: 12345 --> '5'
      uintNumber = uintNumber / 10;              //  decimal shift: 12345 --> 1234
      // ....................................................

      digCount++;
      
      if ( digCount == decPlaces )              //  insert dec point after Xth digit from right
      {                                         //  (if decPlaces == 0, this code never executes)
         tempText[i--] = '.';
      }
   } 

   i++;  //  bump 'i' back to start of number (i.e. last char we copied -- most significant digit)


   //  Send result to the XML data area.
   //  text[i] is start of number (i = 0..10).  11-i = num of chars in final result.
   xmlWriteContentTextN( &tempText[i], NUM_TEXT_CHARS-i, ptrDestPtr );

   #undef NUM_TEXT_CHARS
   #undef MAX_TEXT_INDEX
   #undef MAX_DEC_PLACES
}


//  x m l W r i t e C o n t e n t I n t ( )           (32-bit version)
//  Writes the indicated numeric content to the specified output location.  The number is left-
//  justified, using only as many characters as needed to express the value, with an optional 
//  decimal point inserted as indicated.
//
//  This routine writes a leading '-' sign for negative numbers.  No sign character is written
//  for 0 or for positive numbers.  (There is no option to create an explicit '+' sign.)
//
//  Specify decPlaces = 0 for normal integer output: "123", "-45", "350", etc.
//
//  Else specify decPlaces > 0 for fixed point integer: 
//          123 w/decPlaces=4  ==>  "0.123"
//          -1234567 w/decPlaces=2  ==>  "-12345.67".
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  intNumber -- 32-bit SIGNED format 
//                        (can accomodate values -2,147,483,648 to +2,147,483,647)
//
//           decPlaces -- where to insert the optional decimal point (0..9 decPlaces)
//
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//
//  returns: none

void xmlWriteContentInt( int32_t intNumber, uint8_t decPlaces, char * volatile *ptrDestPtr )
{  
   // If number is negative, we write the '-' here then call the Write Uint routine
   // to write the unsigned version of the number.
   if ( intNumber < 0 )
   {
      xmlWriteContentTextN( "-", 1, ptrDestPtr );
      xmlWriteContentUint( -intNumber, decPlaces, ptrDestPtr );
   }
   else
   {
      xmlWriteContentUint( intNumber, decPlaces, ptrDestPtr );
   }

}



/* ************************************************************************************************
//  x m l W r i t e C o n t e n t F l o a t ( )
//  Writes the indicated numeric content to the specified output location.  The number is left-
//  justified, using only as many characters as needed to express the value, with an optional 
//  decimal point inserted as indicated.
//
//  Specify decPlaces = 0 for normal integer output: "123", "-45", "350", etc.
//
//  Else specify decPlaces > 0 for fixed point integer: 
//          123 w/decPlaces=4  ==>  "0.123"
//          -1234567 w/decPlaces=2  ==>  "-12345.67".
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  floatNumber -- float format
//           decPlaces -- number of decimal places to print -- MAX OF 9 DEC PLACES SUPPORTED!
//
//           ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//
//  returns: none

const float multiplier[] = { 1, 10, 100, 1000, 10000, 
                             100000L, 1000000L, 10000000L, 100000000L, 1000000000L };

void xmlWriteContentFloat( float floatNumber, uint8_t decPlaces,  char * volatile *ptrDestPtr )
{  
   //  METHOD: Convert the float to an int and call the "xmlWriteContentInt()" routine.
   //  0 decPlaces:  int = float;         654.321 ==> 654.321 ==> 654      ==> "654"
   //  1 decPlaces:  int = 10*float;      654.321 ==> 6543.21 ==> 6543     ==> "654.3"
   //  2 decPlaces:  int = 100*float;     654.321 ==> 65432.1 ==> 65432    ==> "654.32"
   //  3 decPlaces:  int = 1000*float;    654.321 ==> 654321.0 ==> 654321  ==> "654.321"
   //  (Float to Int conversion will perform proper rounding, so 1234.56 ==> 1235)

   int32_t  tempInt32;

   if ( decPlaces > 9 )  decPlaces = 9;

   floatNumber = multiplier[decPlaces] * floatNumber;    //  Decimal shift before int conv
   
   if ( floatNumber < 0 )
   {
      tempInt32 = (int32_t) ( floatNumber - 0.5 );
   }
   else
   {
      tempInt32 = (int32_t) ( floatNumber + 0.5 );
   }

   xmlWriteContentInt( tempInt32, decPlaces, ptrDestPtr );

}

************************************************************************************************ */



//  x m l W r i t e C h e c k S u m V a l u e W i t h T a g s( )
//  "Prints" the current crc.mainCrc value to the output location specified, in the format.
//  "<CheckSum>123456</CheckSum>".  This is a convenience operation, but could probably be
//  accomplished through the normal write-tag and write-content routines.
//
//  On return, the original pointer now points to the first char *after* the chars we just wrote.
//  This routine does NOT add a NUL terminator to the output.
//
//  inputs:  ptrDestPtr -- pointer to a pointer-to-char; on return, the orig pointer is updated 
//                      to point to the character immediately after the last character we wrote.
//
//  updates: **ptrDestPtr -- chars written to the location pointed to by the original destPtr
//
//  returns: none

#define CHECKSUM_START_TAG "<CheckSum>"
#define CHECKSUM_END_TAG "</CheckSum>"

void xmlWriteCheckSumWithTags( char * volatile *ptrDestPtr )
{  
   char *destPtr;
   
   destPtr = *ptrDestPtr;
   
   strcpy( destPtr, CHECKSUM_START_TAG );
   destPtr += sizeof(CHECKSUM_START_TAG)-1;

   //  Print number into temp string, left-justified
   xmlWriteContentUint( crc.mainCrc, 0, &destPtr );
   
   strcpy( destPtr, CHECKSUM_END_TAG );
   destPtr += sizeof(CHECKSUM_END_TAG)-1;

   //  Update the original "bufPtr" or "put_ptr", etc.
   *ptrDestPtr = destPtr;
}



// =================================================================================================
//
//            O N L Y   D O C U M E N T A T I O N   B E L O W   T H I S   L I N E !
// 
//       N O   C O D E   O R   D E C L A R A T I O N S   B E Y O N D   T H I S   P O I N T !
//
// =================================================================================================


//  #XML TUTORIAL
//
//  XML is a markup language, like HTML, but XML is designed to record or transmit data content,
//  whereas HTML is designed to simply manage data presentation.
//
//  An XML file consists solely of "printable" characters, and as a consequence could be opened
//  and viewed in a simple text editor like NotePad.  All data items are conveyed in "printable"
//  form -- i.e. the number 123 would generally consist of three printable characters '1' (0x31),
//  '2' (0x32), and '3' (0x33).  Binary data values (i.e. saving 123 as a single byte 0x7B) are
//  not possible.
//
//  The normal character encoding for an XML file is UTF-8, which means all ASCII characters up
//  to 127 may be written and read just as they are, while characters 128 and higher must be 
//  written as multi-byte sequences.  When reading a file, bytes with the 0x80 bit == 0 may be
//  used just as they are, while bytes with the 0x80 bit == 1 indicate bytes which are part of
//  a multi-byte sequence and which must be decoded back to their original value.
//
//  An XML file consists of three kinds of items: content, markup, and whitespace.
//
//         ---------------------------------------------
//         <?xml version="1.0" encoding="UTF-8" ?>
//
//         <!-- Sample XML file -->
//         <RootTag>
//            <Person>
//               <Name> John Smith </Name>
//               <Age> 25 </Age>
//               <YearsAtJob> &lt; 5 years </YearsAtJob>
//            </Person>
//         </RootTag>
//         ---------------------------------------------
//
//  C o n t e n t
//  "Content" is the actual payload data of the file -- the data that is to be saved or 
//  transmitted.  Content can represent text data, numeric values, boolean values, enumerated
//  values, etc., but in the xml file itself all such items are conveyed as text, and creating or
//  interpeting the content is up to the application software that is processing it.  In the file
//  example above, "age" -- a numeric value -- is stored as a printable '2' character followed by
//  a printable '5' character.
//  
//  M a r k u p
//  "Markup" items are special character sequences in the file which serve to deliver metadata
//  about the content (like the hierarchical structure and reference names for the data values),
//  convey parsing or processing details to the parser or receiving application, or which encode
//  the content (payload data) for proper handling.
//
//  The first type of markup item begins with '<' and ends with '>'.  Additional characters
//  within the <> brackets further distinguish the type and purpose of the markup.
//
//  "<?xml...?>", "<RootTag>", and "</Name>" are all examples of this type of markup.
//  "<!-- Sample XML file -->" is an example of markup that constitutes a comment.
//
//  Note that not all "<xxxx>" items are called "tags".  Tags are specifically the markup items
//  that are used to identify or name the data.  "<Person>" and "<Name>" are examples of tags.
//  Specifically, these are the "start tags" that mark the beginning of a data element.  
//  Likewise, </Name> and </Person> are the end tags that mark the end of those elements.
//  "<?xml ... ?>" is markup, but it is not a "tag".
//
//  The second type of markup are the "entity escape" and "character escape" sequences.  Escape 
//  sequences are sometimes needed to encode content text so that it isn't misinterpreted as 
//  xml markup.  For example, all '<' and '&' characters in the content itself should be encoded
//  as "&lt;" and "&amp;" so that they aren't misinterpretted as the start of a "<xxx>" or "&xxx;"
//  markup item.  An example of this can be seen in the "YearsAtJob" item above, where the '<' in
//  the "< 5 years" response has been encoded as "&lt;".
//
//  The "&lt;" types of escape markup are called "entity escapes" because they consist solely
//  of items from a list of five predefined entities: 
//
//       "&lt;" (<),   "&gt;" (>),   "&amp;" (&),   "&quot;" ("),   "&apos;" (')
//
//  The other type of escape markup is the "character escape" option, which allows most any 
//  character code to be encoded as "&#nnn;" or "&#xnn;", where the "nnn" characters are printable
//  decimal or hex digits, respectively.  For example, the '<' character could be encoded
//  as "&#x3C;".  ASCII 248 character could be encoded as "&#248;"
//
//  W h i t e s p a c e
//  "Whitespace" refers generally to the blank spaces and line breaks in the XML file.
//  Legal XML whitespace consists solely of the characters TAB, LF, CR, and SPACE.  
//
//  Whitespace within the payload data might or might not be strictly preserved.  For example,
//  it is pretty important to keep the space in "John Smith" when reading the Name content, but
//  the spaces before and after "John Smith" might be discarded.
//
//  Whitespace between markup items, however, is generally not needed and can be discarded.  For
//  example, the separate line feeds and the indenting in the sample file shown above are solely 
//  for the convenience of a human reader.  An XML parsing program would produce the same results
//  if all the items were crammed together, all on one line, with virtually no whitespace at all.
//  For efficiency and reduced file size, that would actually be the most reasonable approach.


//..................................................................................................


//  #XML PARSING LIMITATIONS
//
//  Our XML processing system has the following limitations:
//
//  1. NUL (ASCII 0) may not be included in the parse data as it is used to mark the end of
//     the file buffer each time we retrieve data from the file.  (NUL is illegal in XML documents
//     anyway.)  If a NUL appears in the XML file, the results are hard to predict.  The parser
//     will ignore characters from the NUL to the end of that block of data, but will continue
//     parsing successive blocks of data until the end of file is encountered.
// 
//  2. Any character <= SPACE (ASCII 32) is considered a whitespace character.  No test is made
//     for legitimate XML whitespace characters (SPACE, TAB, CR, LF) vs. BEL, ACK, ESC, etc.
//     In XML documents, TAB, CR, and LF are the only chars < SPACE that are legal.
//     Our parser treats illegal chars < SPACE as whitespace rather than throwing an error.
//
//  3. Element "attributes" are not supported in any way.  All tag names are scanned until the 
//     first whitespace, '/', or '>' character is encountered, marking the end of the name.
//     Characters from that point to the closing '>' are then ignored and discarded, except that
//     a '/' immediately before the '>' is retained ("<xxx/>" signifies an empty element tag).
//
//     EXAMPLE:  
//     Parsing "<SomeTag Attr='xyz' ErrX />" results in recognizing the tagname "SomeTag" and
//     recognizing the item as an empty element tag.  The "Attr='xyz'" text is completely ignored and
//     discarded.  The "ErrX" text is completely ignored and discarded even though it is improper
//     syntax (it is not an Attr='Value' pair) and should throw an error.  Parser behavior in this 
//     example would be identical to parsing "<SomeTag/>".
//
//  4. No attempt is made to verify valid characters in tag names.  For example, legal tag names
//     must start with an alpha character or a valid symbol character but may not start with a
//     numeric digit.  The parser does not validate this and accepts "<12345>" as a start tag with 
//     tagname "12345".  Likewise, the tag "<,&;;>" is accepted with tagname ",&;;", even though
//     those characters are not allowed in a legal XML tag name.
//
//  5. A maximum tagname length of XX characters is supported.  If a tagname is longer than XX
//     characters, only the first XX characters are used and the remaining characters are discarded.
//     Tagnames longer than XX characters are still properly parsed and handled, provided the 
//     first XX characters are enough to uniquely identify the tag.
//
//  6. When the xml file is opened, the parser scans and discards items until a "<HennyPenny>" 
//     start tag is found.  The parser then processes elements and requires properly balanced 
//     syntax until a matching "</HennyPenny> end tag is found.  Subsequent to that, the parser
//     continues scanning the file and discarding items to see if another <HennyPenny> section
//     is found.  Multiple "<HennyPenny>" sections are allowed in the same file, and each will
//     be processed by the parser.
//
//  7. XML items outside the "<HennyPenny> sections are mostly ignored.  For example, if a section
//     starting with "<OtherMfr>" is found, all tags and comments are routinely discarded with no
//     attempt to validate balanced tags (i.e. no attempt is made to verify that each start tag has
//     a matching end tag), etc.  However, individual items must still be "content" or must be
//     properly closed xml markup, as even outside the <HennyPenny> section the parser is still
//     looking at each as an "xml item".  For example, an unclosed comment ahead of the <HennyPenny>
//     markup would prevent the <HennyPenny> start tag from being recognized.
//
//  8. No attempt is made to assure that a single root element exists in the xml file.  The
//     <HennyPenny> tag *could* be the root element, or it could be nested inside another, 
//     enclosing element.  Multiple <HennyPenny> sections could exist in the file and not be
//     nested inside an outer, enclosing root element and the parser will not object, though 
//     such a file violates XML standards.
//    
//  9. Element content text is stripped of leading and trailing whitespace.  Embedded whitespace
//     is preserved.  A maximum of XX characters are captured for the value text.  If the value
//     text is longer than XX characters, only the first XX characters are retained.  The parser
//     properly parses value text which exceeds XX characters in length, but only the first XX
//     characters are used.
//
//     EXAMPLE:  
//     Parsing "<ProdName>   W FRIES     </ProdName>" results in passing the value text "W FRIES"
//     to the application.  The leading and trailing whitespace have been stripped, but the 
//     embedded whitespace (the SPACE between the 'W' and the 'F') has been retained.
//
//     EXAMPLE:  Assuming that the XX limit is 40 characters:
//     Parsing "<SomeName>      This is a VERY long name that exceeds the limit </SomeName>"
//     results in passing the text "This is a VERY long name that exceeds th" to the application.
//     Note that leading whitespace is skipped and does not count against the XX character limit.
//
//
// >>> WE MIGHT BE ABLE TO IMPROVE #10 -- TO MONITOR AND DECODE ESCAPES *WHILE* CAPTURING CONTENT.
//
// 10. Entity and character escapes are not normalized until after the value text is captured.
//     Each character in the original escape sequence ("&lt;", "&gt;", "&amp;", "&apos;", "&quot", 
//     "&#xC4", etc.) counts against the XX character limit on content input.
//
//     EXAMPLE:  
//     Parsing "<MenuName> &lt;1.&gt; &quot;-MAIN MENU-&quot; </MenuName>" results in capturing the
//     intermediate value text "&lt;1&gt; &quot;-MAIN MENU-&q" (example 30 char limit), which is
//     then converted to '<1> "-MAIN MENU-&q' before being passed to the application.  Note that
//     the second quote escape sequence was cut off in the XX limit text, resulting in a mangled value.
//
// 11. Comments and other markup of any length are properly parsed and ignored.  The parser
//     captures the first XX characters of the markup item (comment, declaration, proc instr, etc)
//     for possible diagnostic purposes, but the processor ends up ignoring those items.
//
//     Entire sections of the xml file, including element stacks of any length, may be enclosed 
//     in a comment and subsequently ignored.
//
//     EXAMPLE:
//     "<!-- any comment goes here, even with embedded <tagname> stuff -->"
//     
//     "<!--  Entire block below is commented out and ignored
//      <HennyPenny> 
//         <Ofx34x>
//            etc....
//         </Ofx34x> 
//      </HennyPenny>
//      -->"
//
//  NOTE:
//  Comments may appear within the <HennyPenny> block and may be added manually after the
//  block checksum element has been created because the contents of the comments are not
//  sent to the CRC.  However, comments cannot be used to manually comment out *portions* of
//  the HennyPenny data block if the HennyPenny section is protected by a checksum.  Since the
//  CRC was originally calculated using *all* the data, and the commented-out data will not be
//  fed to the CRC when the control reads the file, the CRC check will fail and the entire 
//  HennyPenny block will be rejected.
//

//..................................................................................................

//  #ELEMENTS AND NODES 
//
//  Elements correspond to the start tags found when parsing the XML tree.  An element is not
//  quite the same thing as a "node" because a node describes the relationships and structure
//  of the data items, while an "element" is the actual data read from the xml file.  An element
//  includes everything from that element's start tag to its closing tag (inclusive).
//
//  Refering to the XML sample file shown earlier:
//
//          <Person> 
//             <Name> John Smith </Name>
//             <Age> 25 </Age> 
//             <YearsAtJob> &lt; 5 years </YearsAtJob>
//          </Person>
//
//  The "Name" element = <Name> John Smith </Name>
//
//  The "Person" element = <Person> <Name> John Smith </Name> <Age> 25 </Age> 
//                                  <YearsAtJob> &lt; 5 years </YearsAtJob> </Person>
//
//  Each time we encounter a new start tag we add that new element (tag) to the end of the 
//  elementList.  Each time we find a matching end tag, we remove the last element from the list
//  and we back up to the previous element (the end tag's parent element).
//
//  Since elements correspond directly to a node in the XML tree, we can use the XmlNodeInfo
//  table to describe the element and to indicate what should be done when processing each node.
//
//  For each node in the XML data space, the xmlNodeInfo table specifies:
//
//    - Optional pointer to an "initObject()" routine that can be called automatically
//      when the node's start tag is encountered.  Set to NULL if not needed.
//
//    - Optional pointer to a "finishObject()" routine that can be called automatically
//      when the node's end tag is encountered.  Set to NULL if not needed.
//
//    - For "variable" elements, optional pointer to a "setValue(*text)" routine that can
//      be called to interpret the content text, validate it and range-check the value,
//      and set the data object to the specified value.
//
//    - For "container" elements, required pointer to a "child list" array that lists the
//      nodeId's for all known children of this container element.  Having a non-NULL pointer
//      to a "child list" is what identifies a node as a container node.  (If a node is known
//      to be a container node but its children have not yet been implemented, the child list
//      itself can be empty but the node.childList pointer should point to that empty list.)
// 
//  For the function pointers, a NULL value for the pointer indicates no such function exists
//  and no function call is necessary.  Most objects will have empty init & finish pointers.
//
//  I n i t   O b j e c t 
//  initObject(void): Can be called for any object, container or not.  Called as soon as an
//  object's start tag is found.  At the start tag for a product record, for example, the
//  initObject() function might reset the entire record to default values, zero out the number
//  of intervals, set prodIndex to a dummy value (in case prod index element never found), etc.
//
//  At the start tag of most ordinary items, however, like a time or temperature value, there is
//  generally nothing special to do and the initObject() function pointer will probably be null.
//
//  F i n i s h   O b j e c t
//  finishObject(void): Can be called for any object, container or not.  Called as soon as an
//  object's end tag is found.  At the closing end tag for a product record, for example, the
//  finishObject() function might sort the intervals into proper order, check for and validate
//  various other issues (alarm time set higher than overall time?), calculate a checksum for
//  the new product record, copy the product record into the real product array, and set the
//  flag that indicates the product needs to be saved to eeprom storage.
//
//  Most objects do not need any special actions when their end tag is encountered and 
//  consequently will have a null for the finishObject() function pointer.
//
//  S e t   V a l u e 
//  setValue(char*): Called for variable objects (ints, text, etc.) to extract the information
//  from the content text, validate it and convert it as necessary, and copy the value into
//  the actual object variable.  Invalid "value" text results in an error return code.
//  For example, content = "abc" for an integer object ==> error.  However, we eventually
//  hope to be lenient on numeric value inputs: text "1.23" for an int would be accepted
//  as the value "1".  (>>> this extra flexibility not implemented yet)
//
//  Container nodes cannot have values and should have a null for the setValue() function pointers.
//  Encountering "content" text for a container node will return an error code.
//
//  C h i l d   L i s t 
//  Container nodes must specify a pointer to an array listing the nodeIds of all known children.
//  This child list is variable length, depending on how many children are listed, and must have
//  one additional 0 value to mark the end of the list.
//
//  When a start tag is encountered within a container element, the new tag name is compared to 
//  the tag names of all the child elements listed in the current node's child list.  If a match
//  is found the corresponding nodeId is returned and the tagName/nodeId combo is entered as the
//  next element in the elementList.  If a match is not found, the tagName is entered into the
//  elementList with the special "Unknown" nodeId.
//
//  An "unknown" parent element *always* returns "unknown" for every child tag -- even if the
//  tag itself is recognized in other contexts.  If the parent is unknown, then everything
//  included in that parent branch is likewise unknown and must be skipped.
//
//  Only container elements can have children.  The childList pointer must be null for all
//  non-container objects (like ints, floats, text, etc.).  Encountering a child tag in a 
//  non-container element (i.e. a node with childList ptr = null) results in an error return
//  code.
//

//..................................................................................................

//  #ELEMENT LIST:
//
//  This list keeps track of the element (object) at each node of the xml branch we are 
//  currently parsing.  parseLevel = -1 is a dummy value representing the world outside of
//  the <HennyPenny> section.  parseLevel 0 / elementList[0] always represents the <HennyPenny> 
//  element once we have found it -- until we find </HennyPenny> and return to parseLevel = -1.
//
//  As element start tags are encountered and we drill down into the XML, the list grows longer.
//  As end tags are encountered and we return to parent nodes, the list grows shorter.
//
//  START OF FILE:                     PARSE LEVEL -- ELEMENT LIST
//  --------------                     ------------------------------------------------
//  <?xml version-"1.0"?>              -1 (looking for <HennyPenny>)
//
//  <!-- misc comment here -->         -1 (looking for <HennyPenny>)
//
//  <TagX>                             -1 (looking for <HennyPenny>)
//
//    <SomeTag>                        -1 (looking for <HennyPenny>)
//      <SomeItem>1892</SomeItem>      -1 (looking for <HennyPenny>)
//    </SomeTag>                       -1 (looking for <HennyPenny>)
//
//    <HennyPenny>                     level 0 -- HennyPenny
//
//      <Product>                      level 1 -- HennyPenny, Product
//
//        <Index>3</Index>             level 2 -- HennyPenny, Product, Index
//                                     level 1 -- HennyPenny, Product
//        <Name>FRIES</Name>           level 2 -- HennyPenny, Product, Name
//                                     level 1 -- HennyPenny, Product
//        <TempF>320</TempF>           level 2 -- HennyPenny, Product, TempF
//                                     level 1 -- HennyPenny, Product
//      </Product>                     level 0 -- HennyPenny
//
//    </HennyPenny>                    -1 (looking for <HennyPenny>)
//
//  </TagX>                            -1 (looking for <HennyPenny>)
//
//
//  NOTE: The "parse level" in this list DOES NOT necessarily match the element depth in the XML
//  file.  This list is always set up so that "<HennyPenny>" represents level 0 (elementList[0]).
//  If <HennyPenny> was three or four levels deep in the XML file, it would still be level 0
//  in the elementList array.  Outside of our <HennyPenny> section, we discard all tags we
//  encounter and we do not keep track of nesting levels in any way.
//
//  ALSO: Only *tags* get added to the elementList.  The content-text at the end of a chain -- 
//  i.e. the leaf of that branch -- is handled specifically as a value item and is not added to the
//  element list.  Instead, the value is assigned (if valid) to the element/object currently at the 
//  end of the element list.

//..................................................................................................

//  #CHECKSUM CALCULATION
//
//  Each <HennyPenny> data section in the XML file includes a checksum value calculated over the
//  data within that specific section.  
//
//  The checksum serves two purposes:
//
//  1. Detect situations where the data content of the file has been intentionally or 
//     accidentally changed from its original values.
// 
//  2. Authenticate the source of the data, such that only data deployed by an approved authority
//     will be accepted by the control.
//
//  The authentication aspect of the design is accomplished by using a "secret" starting value
//  for the checksum calculation.  Only the legitimate, approved authority and the control software
//  know this secret value, which can be any unsigned 32-bit number from 0 to 4,294,967,295.  This 
//  starting code can be simply thought of as a 9-digit or 10-digit authentication code (though if
//  10 digits long, the code must end up less than or equal to the maximum value shown above).
//
//  The authority creating the XML file uses a utility program and the secret starting value
//  to generate the CRC value to be stored in the file.  Since the control software uses this same
//  starting value for its calcuation (it is hardcoded into the software), its checksum will match 
//  the checksum in the file -- assuming none of the data has been altered.  If the externally 
//  calculated checksum used a different starting value, the checksum calculated by the control
//  would not agree and the data would be rejected.
//
//  The checksum calculation itself is a 32-bit Fletcher's Checksum.  The 32-bit checksum value
//  is a composite of two 16-bit sums: Sum1 in the low 16 bits and Sum2 in the high 16 bits.
//  Sum1 is the simple sum of all characters added to the calculation, and Sum2 is the sum of
//  the Sum1 values as each character is added.  Each sum is maintained as a 16-bit value by taking
//  all bits that carry out of the top end and adding them back into the low end.
//
//  In order to avoid nuisance errors, the checksum calculation is generally tolerant of changes
//  to the file that don't affect the real data content.  For example, changes in whitespace 
//  generally don't affect the checksum value, so if during user handling or transmission of the 
//  XML file all linefeeds get replaced with linefeed carriage-return pairs, the checksum
//  calculation will still produce the same value, and the controller will still accept the data.
//
//  Likewise, comments in the xml file are specifically omitted from the checksum calculation.
//  The approved authority could create an xml file and supply a proper checksum value for it.
//  After that, someone could open the file and add an xml comment ("<!-- Got this from Corp -->")
//  and the checksum calculation would be unaffected.  The new xml file, with the new comment,
//  would still be accepted by the control because none of the data content has been changed.
//
//  Note, however, that comments generally cannot be used to comment out just a portion of the
//  data in a <HennyPenny> section.  If the section is protected by a checksum, that checksum 
//  would have been calculated over all the data within the HennyPenny section.  If a portion of
//  that data is later commented out, the commented-out data will be omitted from the control's 
//  checksum calculation, so the control's checksum value will not match the original checksum
//  value stored in the file.
//
//  The xml parse routines in this module take care of automatically *calculating* the checksum
//  as the file data is parsed, but actual rejection of data because of a bad checksum is a 
//  function of the application routine.  For example, an application *could* decide to accept
//  data even if the checksum was bad or missing.  Or it might decide to accept the data if the
//  checksum is missing -- provided the user enters some special password on the control panel.
//  Typically, however, encountering a </HennyPenny> end tag results in calling an application
//  routine "hennyPenny_finish()" (or similar), and that routine will kick out an error code if
//  no CheckSum was found in the HennyPenny section, or if a checksum was found but it doesn't
//  match the value that the parse routine just calculated.
//
//  The basic checksum rules are as follows:
//
//  1. Only data within the "<HennyPenny> ... </HennyPenny>" section is relevent for the checksum.
//     The <HennyPenny> start tag causes the checksum calculation to be reset to the starting
//     value, so the <HennyPenny> tag itself is not included in the checksum.  Likewise, the
//     </HennyPenny> end tag is omitted from the checksum calculation, but encountering this
//     end tag is usually what triggers the checksum validation comparison by the application.
//
//  2. Comments "<-- Some comment here -->" are completely ommitted from the checksum calculation
//     and their addition to or removal from a file has no affect on the checksum.
//
//  3. Whitespace between <markup> items is completely ignored and discarded:
//
//     "<TagOne>    <TagTwo>" produces the same checksum calculation as "<TagOne><TagTwo>".
// 
//     Official XML whitespace includes SPACE, TAB, LF, and CR:
//
//     "<TagOne> [CR] [LF] [TAB] [TAB] <TagTwo>" still produces the same checksum 
//     calculation as "<TagOne><TagTwo>".
//
//           (where "[CR]" represents the Carriage Return character, 0x0D, etc.)
//
//     NOTE: In our parser, ALL characters less than or equal to the SPACE character are
//     treated as whitespace characters.
//
//  4. Where "content" text appears, leading and trailing whitespace is completely ignored
//     and discarded, while embedded whitespace within the content is retained and is added
//     to the checksum:
//
//     "<Temp>   350   </Temp>" produces the same checksum calculation as "<Temp>350</Temp>".
//
//     "<Name>  AB CD   </Name>" produces the same checksum calculation as "<Name>AB CD</Name>".
//
//     "<Name>  AB CD   </Name>" produces a DIFFERENT checksum calculation than "<Name>ABCD</Name>".
//
//  5. Within a non-comment "<Markup>" item (including tags, processing instructions, declarations,
//     etc.) sequences of one or more whitespace characters are added to the checksum
//     calculation as though the entire sequence was replaced by a single SPACE character.
//
//     "<StartTag [CR][LF][TAB] Attr='Xyz'>" produces the same checksum as "<StartTag Attr='Xyz'>".
//
//     Note that the whitespace sequence is treated as a single SPACE character even if the
//     original source doesn't even include a SPACE character.
//
//     "<StartTag[CR]Attr='Xyz'>" produces the same checksum as "<StartTag Attr='Xyz'>".
//     
//  6. Within a "<StartTag>" markup item specifically: trailing whitespace characters just before
//     the closing '>' character are discarded before the checksum calculation, so any sequence of
//     whitespace characters found here is the same as no whitespace at all:
//
//     "<StartTag    >" produces the same checksum as "<StartTag>".
//
//     "<StartTag Attr='Xyz'   >" produces the same checksum as "<StartTag Attr='Xyz'>".
//
//  7. Within any "<![CDATA[xxxx]]>" markup, all characters within the CDATA brackets 
//     (i.e illustrated as "xxxx" here) are treated as *content* characters (not markup)
//     and all are added to the checksum just as they are.  Leading and trailing whitespace
//     characters are *not* discarded in this situation, and are added to the checksum just
//     as they are.  
//
//     The distinction between adding characters as "content" or adding them as "markup" is 
//     important here because markup characters have the special handling feature that sequences
//     of one or more whitespace characters are added to the checksum as though the sequence 
//     consisted of a single SPACE character.  Content characters, on the other hand, have no
//     such exception, so three consecutive spaces in a CDATA section would indeed result in adding
//     three separate space characters to the checksum value.  Changing the source file to two 
//     spaces or four spaces would result in corresponding changes in the checksum calculation.
//
//  8. Character Escapes ("&#123;") and Entity Escapes ("&lt;") are added to the checksum as
//     they appear in the file itself -- before they are un-escaped.  For example, encountering
//     "&#123;" in the content data results in adding those six characters to the checksum,
//     even though after the sequence is un-escaped it is converted to a single character
//     with decimal value 123.
//
//     "<ID>&#65;&#66;&#67;</ID>" produces a DIFFERENT checksum than "<ID>ABC</ID>", even
//     though the effective data content is the same in the end (i.e. ID gets set = "ABC").
//
//  9. CheckSum tags and CheckSum values (content) are completely omitted from the checksum
//     calculation.  If the parser encounters any tag that starts with "CheckSum" in its first
//     8 characters, that tag and its associated content are kept out of the checksum calculation.
//     This lets a checksum calculation utility program calculate a "new" checksum on a file even
//     if the old, pre-edit "<CheckSum>xxx</CheckSum>" element has been left in the file.
//
//     Note that multiple such CheckSum tags can be encountered and ignored: "<CheckSum>", 
//     "<CheckSumA>",  "<CheckSumZZZ>", etc.  If a new type of checksum calculation is implemented
//     in the future, this functionality would let the XML file declare several different checksum
//     values for each HennyPenny section, and the application could reference the appropriate
//     version of the checksum in order to determine the validity of the data.
//
// 10. To create an XML file for distribution, the normal procedure would be to manually update 
//     the XML file data as needed, then submit it to the checksum calculation utility.  The
//     utility prompts the user to enter the secret authentication code, then calculates the
//     appropriate checksum over the submitted data and displays it to the user.  The user then
//     enters the calculated checksum into the XML file, using the appropriate tags.
//
//     If the <CheckSum> tags are already present in the file, the user can simply replace the
//     checksum content in between the tags with the new checksum value.  If the checksum element 
//     did not already exist in the submitted file, the user must also enter the start and end tags
//     as illustrated above.
//
//     The "<CheckSum>xxx</CheckSum>" element may appear anywhere in the <HennyPenny> section,
//     provided it is structured as a child of the <HennyPenny> node.  It seems most logical to
//     specify the checksum just before the </HennyPenny> end tag, but in reality the parsing
//     routine captures the CheckSum value wherever it is found, and performs the test against
//     its own, calculated checksum when the </HennyPenny> end tag is found.
//     

//..................................................................................................

//  #CHECKSUM CALCULATION STRATEGIES
//
//  XML items are extracted from the data stream and reconstructed one character at a time.  
//  Likewise, the associated checksum calculation is updated one character at a time, as the
//  individual characters are retrieved from the data stream.  
//
//  The reason for doing it this way -- instead of submitting the fully assembled, extracted item
//  to the checksum -- is that we have limited data space to hold the item.  We are able to parse 
//  items of indefinite length, but can only hold onto the first XX characters.
//
//  For example, we may have only 40 characters to hold the item we are parsing.  If the item from
//  the file turns out to be 50 characters long, it is still properly parsed but the last 10 
//  characters are lost.  However, those 10 lost characters *were* part of the checksum when the
//  original file was created, so they must be added to the control's checksum calculation in order
//  to get a matching result.  Therefore, we need to update the checksum on a character-by-character
//  basis as we are extracting and constructing the item -- we don't have the luxury of waiting
//  until the item is complete before submitting it to the checksum.
//
//  EXEMPTED MARKUP
//  Frequently, items which should be omitted from the checksum aren't recognized as such until
//  we are several characters into the item, which means we have already added characters to the
//  checksum that we need to take back out.  For example, a comment starts with the pattern
//  "<!--".  It isn't until we retrieve the fourth character of the item that we can recognize
//  the markup item as a comment.  By then, we've already added at least three characters to the
//  checksum.
//
//  Likewise, <CheckSum> and </CheckSum> tags are supposed to be omitted from the checksum, but
//  we don't recognize these tags for certain until we've read the first 9 or 10 characters of the
//  tag, and by then we've already added those 9 or 10 characters into the checksum calculation.
//
//  The way we handle these items -- taking things back out of the checksum that we just realized
//  shouldn't be in there -- is to save a copy of the checksum at the start of each markup item
//  and the start of each content item.  As we parse the item and eventually realize it should 
//  not be included in the checksum, we can revert to the checksum value that was saved before the
//  start of that particular item.
//
//  For example, as soon as we find the '<' that signals the start of a markup item, we auto-
//  matically save a "pre-markup' copy of the checksum.  As we construct the markup item we may 
//  eventually realize -- at the fourth character of the item -- that this particular markup item
//  is a comment (starts with "<!--") and that we need to take those four characters back out of 
//  the checksum.  We do this by simply reverting back to the saved "pre-markup" copy of the 
//  checksum value -- setting the checksum calculation state back to the way it was just before 
//  we added the initial '<' into the sum.
//
//  Likewise, a <CheckSum>'s *content* value is to be omitted from the checksum calculation itself.
//  When we parse content that belongs to a <CheckSum> tag, we remove that content from the checksum
//  calculation by reverting to the saved, "pre-content" copy of the checksum.
//
//  TRAILING WHITESPACE
//  For content items, we want to ignore and discard leading and trailing whitespace, but keep
//  (and add to the checksum) all embedded whitespace.  
//
//  Leading whitespace is easy to ignore: once we complete a content or markup item, we simply
//  ignore and discard all subsequent whitespace characters until the first non-whitespace 
//  character is found, marking the start of the next content or markup item.
//
//  Dealing with trailing whitespace, however, is a little more complicated.  While parsing a 
//  content or markup item, we are updating the checksum on a character-by-character basis and 
//  can't recognize that whitespace is "trailing" whitespace until we locate the next non-whitespace 
//  character in the data.  
//
//  If parsing content, for example, and we have been encountering whitespace characters and have
//  been adding them to the checksum: if the next non-whitespace character is a '<', we've found 
//  the start of the next markup item and the whitespace we've just been parsing (and adding to the
//  checksum) is indeed trailing whitespace.  On the otherhand, if the next non-whitespace character
//  we find is not a '<', then that character signals continuation of the content and the whitespace
//  we've just been parsing is *embedded* whitespace, needs to be retained, and does indeed belong
//  in the checksum.
//
//  Similar to what we do with comments, we take trailing whitespace back out of the checksum
//  by reverting to a saved copy of the checksum that was saved just before the whitespace was 
//  encountered.  As we are adding characters into the checksum, we automatically save a copy of
//  the checksum each time we add a non-whitespace character into it.  If we are adding in a 
//  whitespace character, the "last non-whitespace checksum" is frozen and retains its previous
//  value.  If we have been adding whitespace characters to the main checksum, then encounter a
//  '<' character and suddenly understand that we were just parsing *trailing* whitespace, we
//  simply revert to that saved, "last non-whitespace" checksum.  The status of the checksum is
//  then just as if those trailing whitespace characters had never been added to it.
//

//..................................................................................................


//  end of file
