/*
//  xmlparse.h                          (c) 2012 Henny Penny Corp. - Eaton, OH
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
// >>> ONLY ASCII CHARS 0..127 (0x7F) ARE PROPERLY SUPPORTED IN THE FILE. 
//     UTF-8 HANDLING OF CHARS >= 0x80 SHOULD BE IMPLEMENTED, BUT ISN'T YET.
//     When saving a file, content chars >=0x80 ARE escaped as "&x80;", etc.
//
// ***************************************************************************
//
//  LIMITATIONS/RESTRICTIONS:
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

#ifndef XMLPARSE_H
#define XMLPARSE_H

#include <stdint.h>

//#include "RTC_public.h"

//  X M L 
//  XML is a markup language, like HTML, but XML is designed to record or transmit data content,
//  whereas HTML is designed to simply manage data presentation.  This module provides the
//  features needed to parse data read from an XML file, analyze and extract the data content,
//  and update the appropriate variables or settings in this control.
//
//  We use XML files to store and retrieve programmable settings, like product cook info.
//
//  See #XML TUTORIAL at the bottom of the xmlParse.C file for further details.
//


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


//  X m l P r o c e s s i n g C o d e
//  Identifies the level of processing that should be performed on this pass through the data.
//
//  Specify xpc_CRC_ONLY to tell the processing routine it only needs to go through the data and
//  calculate a checksum value, without building or verifying the xml element tree, without 
//  converting and range-checking content values, etc.  This is useful when we are WRITING the
//  XML file and we want the processing routine to calculate the checksum as we go, so we can
//  write the proper checksum value into the file just before the </HennyPenny> tag.
//
//  Specify xpc_VALIDATE to tell the processing routine to do the CRC calculation while also
//  building and verifying the xml element tree, and converting and range-checking content data,
//  etc., but without actually saving any of the data read from the file.  This mode is used as
//  a first pass when reading the setpoints file.  Any errors in the file itself will be found
//  during this validation pass.
//
//  NOTE: The "validate" pass *calculates* the checksum on the incoming data, but doesn't actually
//  verify it against the checksum value in the file.  It is up to the application code to capture
//  the checksum value from the file (normally done by the setValue handler for the <CheckSum> node)
//  and to verify that the *calculated* checksum matches the checksum value read from the file 
//  (normally done by the </HennyPenny> end tag "finish object" handler).
//
//  Specify xpc_UPDATE to tell the processing routine to do it all: calculate the checksum, build 
//  the xml tree, validate and range-check all the content values, and update the actual program 
//  settings as required.  This is generally used as a second pass when reading the setpoints file.
//  If any errors were going to pop up, they should have been caught on the "validate" first pass.
//  If we made it through the validate pass with no errors, we should be 100% confident of making
//  it all the way through the actual "update" pass with no problems.

typedef uint8_t XmlProcessingCode;

enum XmlProcessingCodes
{
   xpc_CRC_ONLY = 0,          //  Calculate CRC only -- don't process xml node tree, etc.
   xpc_VALIDATE,              //  Do CRC plus build tree, validate content values, etc.
   xpc_UPDATE,                //  CRC + Validate + actually update the variables

   xpc_DUMMY_LAST_VALUE        //  <-- Dummy value 
};
#define xpc_MAX_VALUE (xpc_DUMMY_LAST_VALUE-1)



//  X m l C r c
//  Typedef for all CRC values associated with the XML parser.
typedef uint32_t XmlCrc;



enum XmlStatusCode
{
   xsc_OK = 0,                                  // 0
   xsc_TAG_NAME_MISSING,                        // 1
   xsc_MAX_PARSE_LEVEL_EXCEEDED,                // 2
   xsc_INVALID_NODE_ID,                         // 3
   xsc_VARIABLE_ELEMENT_CANT_HAVE_CHILD,        // 4
   xsc_CANT_ASSIGN_VALUE_TO_CONTAINER,          // 5
   xsc_MISMATCHED_END_TAG,                      // 6
   xsc_UNEXPECTED_END_OF_FILE,                  // 7
   xsc_INVALID_NUMBER_FORMAT,                   // 8
   xsc_NUMBER_OUT_OF_RANGE,                     // 9
   xsc_INVALID_TEXT_CHAR,                       // 10
   xsc_INVALID_VALUE,                           // 11
   xsc_INDEX_MISSING,                           // 12
   xsc_VERSION_MISSING,                         // 13
   xsc_CANT_LOAD_OLDER_VERSION,                 // 14
   xsc_CANT_LOAD_ALTERED_VERSION,               // 15
   xsc_CHECKSUM_MISSING,                        // 16
   xsc_CHECKSUM_INVALID,                        // 17
   xsc_NO_HENNYPENNY_SECTION,                   // 18
   xsc_UNMATCHED_HENNYPENNY_TAG,                // 19
   xsc_NO_SECTION_FOR_THIS_MODEL,               // 20
   xsc_UNKNOWN_ERROR,                           // 21
   NUM_XMLSTATUSCODE
};

#define xsc_MAX_VALUE (NUM_XMLSTATUSCODE-1)

//  X m l S t a t u s
//  Most of the functions in this file return a status code that is 0 when all is good, else
//  return an error code as defined by the xml error code list.  This typedef is used to make
//  it easy to consistently declare these resultCodes all the same size.
typedef enum XmlStatusCode XmlStatus;


//  NUL-terminated character text describing each enum value above.
#define xml_STATUS_TEXT_CHARS 16

extern const char xmlStatusText16[xsc_MAX_VALUE+1][xml_STATUS_TEXT_CHARS+1];



//  X m l N o d e I n f o
//  Nodes, or elements, correspond roughly to the start tags found when parsing the XML.
//  Each element can either be a container element or a variable element (int, float, text, etc.).
//  Container elements can link to child elements but cannot themselves link to a value (content).
//  Variable elements can link to a value (content) but cannot link to child elements.
//
//  Each time we encounter the start tag for a new element, we may wish to execute some 
//  "initObject" routine for it.  For example, when <Product> is found, its initObject routine 
//  might reset the product record to default values, reset the interval index to 0, etc.
//
//  When we encounter the closing end tag for the current element, we can execute a "finishObject" 
//  routine.  For </Product> we might sort the cook intervals, validate other details, calculate 
//  a chksum, copy the product into the real product array, and set a flag indicating it needs 
//  to be saved to permanent storage.

typedef uint8_t XmlNodeId;


//  R e q u i r e d   N o d e s :
//  nid_UNKNOWN = 0;
//  nid_HENNYPENNY = 1;


typedef struct
{
   const char  *tagName;               // null-terminated string giving tagName for this node: 
                                       // "Product", "Cook", "TimeSecs", etc. (no '<', '>', ...)

   XmlStatus   (*initObject)(void);    // Called when start tag found

   XmlStatus   (*finishObject)(void);  // Called when end tag found

   XmlStatus   (*setValue)(char*);     // Pass content text in.  Converts to numeric, if necessary, 
                                       // validates, etc.  Sets object to value, else error code.

   const XmlNodeId (*childListPtr)[];  //  If Container: Pointer to a list of child NodeIds.
                                       //  Else must be NULL ==> this is not a container element.
} XmlNodeInfo;

//  NOTES FOR NODES: 
//  For the function pointers, a NULL value for the pointer indicates no such function exists
//  and no function call is necessary.  Most objects will have empty init & finish pointers.
//
//  See #ELEMENTS AND NODES at the bottom of the xmlParse.C file for additional details.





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
//  returns: XmlStatus -- should always return xsc_OK

XmlStatus xmlInitProcessing(XmlProcessingCode processingCode,
                            XmlCrc crcStartValue,
                            XmlNodeInfo const (*nodeInfoTable)[],
                            uint16_t nodeInfoMaxIndex);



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

XmlStatus xmlProcessData( const char *charPtr );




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

XmlStatus xmlFinishProcessing( void );




// ==================================================================================================


//  x m l G e t L i n e N u m b e r ( )
//  Returns the line number (1..N) of the current line in the xml file data, based on counting
//  the number of '\n' newline chars.  The lineNumber is reset to 1 when the "xmlInitProcessor()"
//  function is called.  The number is then incremented each time a '\n' newline char is found
//  in the data stream.
//
//  inputs: none
//
//  returns: xml.lineNumber

uint16_t xmlGetLineNumber( void );



//  x m l G e t H e n n y P e n n y S e c t i o n s C o u n t ( )
//  Returns the number of <HennyPenny> sections found in the xml data.  The count is incremented
//  each time a <HennyPenny> section start tag is recognized when the parser is looking for the
//  start of such a section.  A <HennyPenny> tag nested inside another <HennyPenny> section would
//  not get counted.  A count = 0 at the end of parsing a file indicates that no <HennyPenny>
//  sections were found in the file, and therefore no data was extracted.
//
//  inputs: none
//
//  returns: xml.hennyPennySectionsCount

uint16_t xmlGetHennyPennySectionsCount( void );



//  x m l G e t P r o c e s s i n g C o d e ( )
//  Returns the current xml.processingCode variable, indicating xpc_CRC_ONLY, xpc_VALIDATE,
//  or xpc_UPDATE.
//
//  inputs: none
//
//  returns: xml.status

XmlProcessingCode xmlGetProcessingCode( void );



//  x m l G e t S t a t u s ( )
//  Returns the current xml.status variable, indicating either "OK" or indicating an error
//  if one has been encountered: mismatched end tag, invalid number format, etc.
//
//  inputs: none
//
//  returns: xml.status

XmlStatus xmlGetStatus( void );


#if 0
//  x m l S e t S t a t u s ( )
//  Lets the caller set the value of the xml.status variable, provided the specified value is
//  not out of range.
//
//  inputs: new value for xml.status
//
//  returns: xml.Status (the value just assigned, else prev value if assignment rejected)
XmlStatus xmlSetStatus( XmlStatus xmlStatus );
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

void xmlCopyStatusText( char * charPtr, uint8_t length );



//  x m l C o p y I t e m T e x t ( )
//  Caller sends a pointer to a char array and a length.  The char array must be at least
//  "length" chars long.  This routine DOES NOT add a NUL terminator to the result.
//
//  This routine copies the text of the current or most recent "xml item" to the char array
//  pointed to by the char ptr.  In general, this would be the first N characters of the
//  item read from the xml data, like a start tag, end tag, comment, etc.
//
//  Only "length" chars are copied.  If the item text is shorter than length characters, it
//  is padded out with blanks to the full "length".  A NUL is NOT added!
//
//  This function may be called even while parsing is in progress and the current item text
//  is still being extracted.  (i.e. perhaps before NUL added to end of item text.)
//
//  inputs: charPtr to destination array;
//          length: number of chars to copy there (pad with blanks if needed)
//
//  returns: none

void xmlCopyItemText( char * charPtr, uint8_t length );



//  x m l G e t C a l c u l a t e d C r c ( )
//  Returns the current value of the crc.mainCrc variable.
//
//  inputs: none
//
//  returns: xml.status

XmlCrc xmlGetCalculatedCrc( void );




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

void xmlWriteMarkupStartTag( XmlNodeId xmlNodeId, char * volatile *ptrDestPtr );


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

void xmlWriteMarkupEndTag( XmlNodeId xmlNodeId,  char * volatile *ptrDestPtr );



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

void xmlWriteMarkupText( const char *textPtr, char * volatile *ptrDestPtr );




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

void xmlWriteContentTextN( const char *textPtr, uint8_t n, char * volatile *ptrDestPtr );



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

void xmlWriteContentText( const char *textPtr, char * volatile *ptrDestPtr );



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

void xmlWriteContentBoolean( const uint8_t booleanValue, char * volatile *ptrDestPtr );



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

void xmlWriteContentUint( uint32_t uintNumber, uint8_t decPlaces, char * volatile *ptrDestPtr );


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

void xmlWriteContentInt( int32_t intNumber, uint8_t decPlaces, char * volatile *ptrDestPtr );

/* ************************************************************************************************
// x m l C l e a r B u f f e r ( )
// Clears the xml buffer by setting all bytes to \0.  This is done to ensure that the buffer is
// empty before we start reading in a new block of data from the xml file.  The buffer is used
// to hold the data read from the file, and the data is processed one character at a time.
************************************************************************************************ */

static void xmlClearBuffer( void );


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

void xmlWriteContentFloat( float floatNumber, uint8_t decPlaces,  char * volatile *ptrDestPtr );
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

void xmlWriteCheckSumWithTags( char * volatile *ptrDestPtr );



#endif //XMLPARSE_H

//  end of file
