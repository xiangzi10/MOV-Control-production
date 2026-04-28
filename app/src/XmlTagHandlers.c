/*
//  readWriteSetpts.c                          (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  PROJECT:   MOV Control - ARM
//  AUTHOR:    Tim Landwehr/Bob Stirling/Craig Vagedes, Henny Penny Corporation
//  PROCESSOR: STM32F205ZGT
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  This file contains functions that allow (USB) file data to be verified
//  prior to being written to the control product parameter area.
//
//  Software architecture:  (CJV - thank me later for adding this description)
//
//  XML Functions are listed in a function pointer table:
//  XmlNodeInfo const movNodeInfoTable[].
//  Node IDs are used as the index into the function pointer table.
//  Functions are indexed by (Node ID) parameter and grouped by function type.
//  Function type i.e. init, finish, set x parameter.
//  The function grouping and order is the same for all parameters.
//  However, each function is uniquely for that parameter.
//  i.e. init x value, set x value, init y value, set y value, etc.
//  NULL or 0 is in the table for a function that is not supported or needed.
//
//  Set Function:
//
//  In regard to the set value function, the passed parameter char* text is handled
//  by the XML "library".
//  Search for these key words in the code base:
//  Function:  void xmlProcessItem( void )
//  Switch:  case xit_CONTENT:
//  The line that executes the pointed to set value function is:
//  xml.status = (*xml.nodeInfoTable)[xml.currentElement->nodeId].setValue(xml.item.text);
//  xml.item.text is the passed text buffer for the currently processed xml item.
//
//  Finish Function:
//
//  Finish functions are used to complete things like saving a product when all
//  of the product data has been read (and range checked) from a file.
//  Calculating a checksum or similar on data is a common finish function as well.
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
//   RWS - 2012.08.XX: Released.
//   
// ***************************************************************************
*/

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "api_fat.h"

#include "MyDefs.h"

#include "Defxxxxx.h"
#include "Display.h"
#include "Products.h"
#include "ProdProg.h"
#include "Prog.h"
#include "Put.h"
#include "xmlParse.h"
#include "XmlTagHandlers.h"

#ifdef DEBUG_
	#define BACKDOOR_CHECKSUM_ENABLED (TRUE)
#endif

//static uint8_t writeSetPointStep;

char fileData[FILE_DATA_SZ+1];
char *FileDataPtr;
uint16_t FilePosn;
uint16_t FileSize;
uint16_t remainingReadBytes;
uint8_t XmlProcessIndex;
int16_t ProcessNumber;
uint8_t ul_product_index;
uint16_t XmlProcessErrorCnt;

//  Each <HennyPenny> section is protected by a checksum value.  
//  When we encounter the <CheckSum>xxx</CheckSum> element in the data, we'll capture
//  the actual checksum value xxx.  When we encounter the </HennyPenny> tag, we'll
//  compare the calculated sum to the value we read from the file.  If they don't match
//  we'll signal an error.  If we get to the </HennyPenny> tag and no checksum value
//  was specified, we'll signal a "checksum missing" error.
uint8_t  gotCheckSumFromData;
XmlCrc   checkSumFromData;
uint8_t  isModelSectionTagFound;


// >>> This was used by CFA project.  Would like something like this called
// >>> "date exported".  >>> cjv.
//char settings_version_from_data[SETTINGS_VERSION_SIZE];
//uint8_t  got_settings_version_from_data;

#ifdef COOK_INTERVALS_SUPPORTED
// For ease of code two indexes are applied.  This will allow data to be out of order and still work.
// For instance cook times and then cook temps could be in the XML file vs. the preferred format of
// cook time 1: cook temp 1: cook time 2:  cook temp 2, etc.
uint8_t cookIntervalTimeIndex;
uint8_t cookIntervalTempIndex;
// For support of old USB data with 1 cook interval.
uint8_t numCookIntvlsTagFound;
#endif
uint8_t alarmIndex;
int16_t loadCompReferenceF;

uint8_t menuChange;
uint8_t menuBuffer[NUM_PROD_BTNS]; // <-- Currently only used for reading in temporary product button assignments.
uint8_t buttonIndex;
#define INVALID_BTN 0xFF


/*---------------------------------------------------------------------------------
*  C o n v e r t T e x t T o N u m b e r 
*
*  This routine takes the passed text and tries to convert it to a number
*  It checks for invalid number chars and sets an error flag if one is found
*--------------------------------------------------------------------------------*/

XmlStatus ConvertTextToNumber( char* textPtr, int16_t* processNumber)
{   
   //>>>  we may need to check for overflow (number larger than int)
   uint8_t minusSignFound = FALSE;
   
   XmlStatus resultCode = xsc_OK;
   
   // allow negative numbers (and accept "signs" in the first character)
   if (*textPtr == '-')
   {
      minusSignFound = TRUE;
      textPtr++;
   }
   else if (*textPtr == '+')
   {
      textPtr++;
   }
         
   *processNumber = 0;  //clear the number initially
   while ( (*textPtr != '\0') && (resultCode == xsc_OK) )
   {
      if ((*textPtr < '0') || (*textPtr > '9')) 
      {
          resultCode = xsc_INVALID_NUMBER_FORMAT;
      }
      else
      {
          *processNumber = (10 * *processNumber) + (*textPtr - '0');
          textPtr++;
      }
   }
   if (minusSignFound) *processNumber = -(*processNumber);

   return ( resultCode );
}                

/*---------------------------------------------------------------------------------
*  C o n v e r t T e x t T o F l o a t  
*
*  This routine takes the passed text and tries to convert it to a float
*  It checks for invalid number chars and sets an error flag if one is found
*--------------------------------------------------------------------------------*/

XmlStatus ConvertTextToFloat( char* textPtr, float* processNumber)
{   
   //>>>  we may need to check for overflow (number larger than int)
   
   XmlStatus resultCode = xsc_OK;
   uint8_t   decPointFound = FALSE;
   uint8_t   decPlaces = 0;
   uint16_t  tmpNumber = 0;
   
   tmpNumber = 0;  //clear the number initially
   while ( (*textPtr != '\0') && (resultCode == xsc_OK) )
   {
      if ((*textPtr >= '0') && (*textPtr <= '9')) 
      {
          tmpNumber = (10 * tmpNumber) + (*textPtr - '0');
          textPtr++;
          if (decPointFound)
          {
            decPlaces++;
          }  
      }
      else if ( (*textPtr == '.') && (decPointFound == FALSE) )
      {
         decPointFound = TRUE;
         textPtr++;
      }
      else 
      {
         resultCode = xsc_INVALID_NUMBER_FORMAT;
      }
   }
   // calculate number to put into the float result
   *processNumber = tmpNumber;
   while (decPlaces > 0)
   {
      *processNumber = *processNumber / 10;
      decPlaces--;
   }   
      
   return ( resultCode );
}                


//.......................................................................................
XmlStatus hennyPenny_init( void )
{
   checkSumFromData = 0;
   gotCheckSumFromData = FALSE;
   

   return ( xsc_OK );
}

XmlStatus hennyPenny_finish( void )
{
   XmlStatus resultCode;
   /*
	if ( gotCheckSumFromData == FALSE )
   {
      resultCode = xsc_CHECKSUM_MISSING;
   }
   else if ( checkSumFromData != xmlGetCalculatedCrc() )
   {
      //  Just reached the </HennyPenny> tag. Validate the checksum for this section.
      resultCode = xsc_CHECKSUM_INVALID;
   }
   else
   {
      resultCode = xsc_OK;
   }
	*/
   resultCode = xsc_OK;
	return( resultCode );
}

XmlStatus mov_init( void )
{
   isModelSectionTagFound = TRUE;
/*
	got_settings_version_from_data = FALSE;
   if (xmlGetProcessingCode() == xpc_UPDATE)
   {
      // Save version number with X in last character to show update not complete
//      memcpy(sys.settings_version, settings_version_from_data, sizeof(sys.settings_version));
      sys.settings_version[SETTINGS_VERSION_SIZE-1] = 'X'; 
      finish_sys_edit_and_save(0);
   }   
 */  
   return ( xsc_OK );
}

XmlStatus mov_finish( void )
{
   XmlStatus resultCode = xsc_OK;

/* Will use as "date exported" in EEx. >>> cjv
	if ( got_settings_version_from_data == FALSE )
   {
      resultCode = xsc_VERSION_MISSING;
   }
   else if (xmlGetProcessingCode() == xpc_UPDATE)
   {
      // Save version number with REAL last character to show update is complete
      memcpy(sys.settings_version, settings_version_from_data, sizeof(sys.settings_version));
      finish_sys_edit_and_save(0);
   }   
*/
	
   return ( resultCode );
} 



XmlStatus product_init( void )
{
    erase_prod_record(&prog_prod, 99); //start with "blank" product record (minimums)
    prog_prod_idx = 99;

#ifdef COOK_INTERVALS_SUPPORTED
    cookIntervalTimeIndex = 0;
    cookIntervalTempIndex = 0;
    // Old XML data 1 cook interval support.  Doesn't have num_of_intvls variable or tags.
    numCookIntvlsTagFound = FALSE;
#endif

    alarmIndex = 0;
    loadCompReferenceF = 0;

    return ( xsc_OK );
}

XmlStatus product_finish( void )
{
   XmlStatus resultCode = xsc_OK;

	// If load comp reference available and product set point available, calculate load comp offset.
	// Product set point is initialized to 350; so, should always have a valid value even if 
	// nothing was received from XML file.
	if (loadCompReferenceF != 0) // loadCompReferenceF is initialized to zero, then range checked when received. 
	{
#ifdef COOK_INTERVALS_SUPPORTED
     // Calculate load comp offset using the programmed product's first interval set point temperature.
		prog_prod.load_comp_ofs_f = loadCompReferenceF - prog_prod.intvl[0].oil_tmp_setpt_f;
#else
		prog_prod.load_comp_ofs_f = loadCompReferenceF - prog_prod.oil_tmp_setpt_f;
#endif
	}		

#ifdef COOK_INTERVALS_SUPPORTED
    // If a product has been read in and that product did not have the num of cook intervals value included,
    // assume this is an old product record with 1 cook interval and set num of cook intervals = 1.
    if ( !numCookIntvlsTagFound )
    {
        // Don't have to worry about range check as already done on read, only need to know if non zero.
        if (prog_prod.intvl[0].secs > 0) // If valid time in first interval.
        {
            // Good cook interval without a number of intervals value.  Default to 1 cook interval.
            prog_prod.num_of_intvls = 1;
        }
    }
#endif
	
    if (prog_prod_idx > MAX_PROD_INDEX)
    {
        resultCode = xsc_INDEX_MISSING;  //Product Number never specified
    }
    else if ( xmlGetProcessingCode() == xpc_UPDATE )
    {
        save_prog_prod();  //Save the product record -- but ONLY if we are doing "update" pass
    }

    return ( resultCode );
} 

XmlStatus cookMenu_init( void )
{
	menuChange = FALSE;	
	
	// Get product button assignment:
	memcpy(menuBuffer, sys3.buttonToProductIdx, NUM_PROD_BTNS);
	
	return ( xsc_OK );
}

XmlStatus cookMenu_finish( void )
{
	if (menuChange) 
	{	
		// Get new values.
		memcpy(sys3.buttonToProductIdx, menuBuffer, NUM_PROD_BTNS);
		menuChange = FALSE;	
		// Currently sys3 is only sys record changed in the menu area.
		finish_sys3_edit_and_save(0);
	}
		
	return ( xsc_OK );
}

XmlStatus button_init( void )
{
	buttonIndex = INVALID_BTN;	
	return ( xsc_OK );
}

XmlStatus button_finish( void )
{
	return ( xsc_OK );
}


//.......................................................................................

XmlStatus product_id_setValue( char* text )
{
   int16_t prodNum;

   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &prodNum);

   if (resultCode == xsc_OK)
   {
      if ((prodNum >  NUM_PRODS && prodNum != 256) || (prodNum < 1))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod_idx = prodNum-1;     //save the product index for the finishing routine
      }    
   }
   return (resultCode);
}      


//.......................................................................................

XmlStatus product_name_long_setValue( char* textPtr )
{
   uint8_t i=0;

   XmlStatus resultCode = xsc_OK;

   memset(&prog_prod.name[0],' ',PROD_NAME_NUM_CHARS);  // set to all blanks
   
   //>>>  should we give an error for a blank LONG name???  OR just fix when saving product (give default)

   while ( (*textPtr != '\0') && (resultCode == xsc_OK) && (i < PROD_NAME_NUM_CHARS) )
   {
      if (*textPtr < ' ')  
      {
          resultCode = xsc_INVALID_TEXT_CHAR;
      }
      else
      {
          prog_prod.name[i] = *textPtr;
          i++;
          textPtr++;
      }
   }
   return ( resultCode );
}

//.......................................................................................

XmlStatus product_name_short_setValue( char* textPtr )
{
   uint8_t i=0;

   XmlStatus resultCode = xsc_OK;
                                                 
   memset(&prog_prod.abbrev[0],' ',PROD_ABBREV_NUM_CHARS);  // set to all blanks
   
   //>>>  should we give an error for a blank ABBREVIATION ???  OR just fix when saving product (give default)

   while ( (*textPtr != '\0') && (resultCode == xsc_OK) && (i < PROD_ABBREV_NUM_CHARS) )
   {
      if (*textPtr < ' ')  
      {
          resultCode = xsc_INVALID_TEXT_CHAR;
      }
      else
      {
          prog_prod.abbrev[i] = *textPtr;
          i++;
          textPtr++;
      }
   }
   return ( resultCode );
}

//.......................................................................................

#ifdef COOK_INTERVALS_SUPPORTED
// Set function for number of cook intervals.  i.e. value = 0-5.
XmlStatus product_num_cook_intervals_setValue( char* text )
{
    int16_t numCookIntervals;

    XmlStatus resultCode = xsc_OK;

    // If here the num_cook_intvls tag was found.
    // Support of old USB data with 1 cook interval per product.
    numCookIntvlsTagFound = TRUE;

    resultCode = ConvertTextToNumber( text, &numCookIntervals);

    if (resultCode == xsc_OK)
    {
        if ((numCookIntervals >  PROD_REC_NUM_INTVLS) || (numCookIntervals < 0))
        {
            resultCode = xsc_NUMBER_OUT_OF_RANGE;
        }
        else
        {
            prog_prod.num_of_intvls = numCookIntervals;
        }
    }
    return (resultCode);
}
#endif

//.......................................................................................

XmlStatus product_cook_timeSecs_setValue( char* text )
{
    int16_t cookTimeSecs;

    XmlStatus resultCode = xsc_OK;

#ifdef COOK_INTERVALS_SUPPORTED
    // When the "next" product is encountered in the XML file the cook interval time index
    // is reset to 0 by the product init function.  Range check the index value here to
    // make sure file doesn't have more cook intervals than possible for control to program.
    // This is not an error, it just prevents writing past a product memory cook interval boundary.
    if ( cookIntervalTimeIndex > PROD_REC_MAX_INTVL_INDEX)
    {
        return(resultCode);
    }
#endif

    resultCode = ConvertTextToNumber( text, &cookTimeSecs);

    if (resultCode == xsc_OK)
    {
        if ((cookTimeSecs >  max_cook_secs) || (cookTimeSecs < 0))
        {
            resultCode = xsc_NUMBER_OUT_OF_RANGE;
        }
        else
        {
#ifdef COOK_INTERVALS_SUPPORTED
            // Set product's interval time values.
            prog_prod.intvl[cookIntervalTimeIndex].secs = cookTimeSecs;
            cookIntervalTimeIndex++;

#else
            prog_prod.cook_secs = cookTimeSecs;
#endif
        }
    }
    return (resultCode);
}



//.......................................................................................

XmlStatus product_cook_tmpF_setValue( char* text )
{
    int16_t cookTmpF;

    XmlStatus resultCode = xsc_OK;

#ifdef COOK_INTERVALS_SUPPORTED
    // When the "next" product is encountered in the XML file the cook interval temp index
    // is reset to 0 by the product init function.  Range check the index value here to
    // make sure file doesn't have more cook intervals than possible for control to program.
    // This is not an error, it just prevents writing past a product memory cook interval boundary.
    if ( cookIntervalTempIndex > PROD_REC_MAX_INTVL_INDEX)
    {
        return(resultCode);
    }
#endif

    resultCode = ConvertTextToNumber( text, &cookTmpF);

    if (resultCode == xsc_OK)
    {
#ifdef COOK_INTERVALS_SUPPORTED
        // Allow values of zero and in setpoint range only.
        if ( (cookTmpF != 0) &&
             ((cookTmpF > max_setpt_tmp_f) || (cookTmpF < min_setpt_tmp_f)) )
#else
        if ((cookTmpF > max_setpt_tmp_f) || (cookTmpF < min_setpt_tmp_f))
#endif
        {
            resultCode = xsc_NUMBER_OUT_OF_RANGE;
        }
        else
        {
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the product's interval cook set point.
            prog_prod.intvl[cookIntervalTempIndex].oil_tmp_setpt_f = cookTmpF;
            cookIntervalTempIndex++;
#else
            prog_prod.oil_tmp_setpt_f = cookTmpF;
#endif
        }
    }
    return (resultCode);
}


//.......................................................................................

XmlStatus product_alarm_timeSecs_setValue( char* text )
{
   int16_t alarmSecs;
   
	XmlStatus resultCode = xsc_OK;

   //if (prog_prod.num_of_alarms < PROD_REC_NUM_ALARMS)  //don't give an error if too many alarms encountered.  Could be allowed in another version firmware.
   if ( alarmIndex > PROD_REC_NUM_ALARMS )
	{
      return(resultCode);
   }
   resultCode = ConvertTextToNumber( text, &alarmSecs);

   if (resultCode == xsc_OK)
   {
#ifdef COOK_INTERVALS_SUPPORTED
	  // Check alarms against the programmed product's interval cook time.
	  if ((alarmSecs > prog_prod.intvl[0].secs) || (alarmSecs < 0))   //can't have alarms outside the total cook time
#else
	  if ((alarmSecs > prog_prod.cook_secs) || (alarmSecs < 0))   //can't have alarms outside the total cook time
#endif
	  {
            resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
         prog_prod.alarm[alarmIndex].secs = alarmSecs;
         alarmIndex++;
       }
   }
   return (resultCode);
}


//.......................................................................................

XmlStatus product_qualTmrSecs_setValue( char* text )
{
   int16_t qualTmrSecs;
   
   XmlStatus resultCode = xsc_OK;
                                                
   resultCode = ConvertTextToNumber( text, &qualTmrSecs);

      if (resultCode == xsc_OK)
      {
         if ((qualTmrSecs >  max_quality_secs) || (qualTmrSecs < 0))
         {
             resultCode = xsc_NUMBER_OUT_OF_RANGE; 
         }    
         else
         {
             prog_prod.quality_secs = qualTmrSecs;
         }    
      }
      return (resultCode);
}      


XmlStatus product_hpLdCmp_setValue( char* text )
{
   int16_t hpLdCmp;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &hpLdCmp);

      if (resultCode == xsc_OK)
      {
         if ((hpLdCmp >  max_load_comp) || (hpLdCmp < 0))
         {
             resultCode = xsc_NUMBER_OUT_OF_RANGE; 
         }    
         else
         {
             prog_prod.load_comp = hpLdCmp;
         }    
      }
      return (resultCode);
}      


//.......................................................................................

XmlStatus product_lcRefTmpF_setValue( char* text )
{
   int16_t lcRefTmpF;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &lcRefTmpF);

   if (resultCode == xsc_OK)
   {
      loadCompReferenceF = lcRefTmpF;
   }
   return (resultCode);
}
      
//.......................................................................................

XmlStatus product_fullHeatSeconds_setValue( char* text )
{
   int16_t fullHeatSeconds;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &fullHeatSeconds);

   if (resultCode == xsc_OK)
   {
      // Load anticipation in software is known as full heat to the user.
		if ((fullHeatSeconds >  max_load_anticip_secs) || (fullHeatSeconds < min_load_anticip_secs))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
         
			prog_prod.load_anticip_secs = fullHeatSeconds;    
      }    
   }
   return (resultCode);
}

//.......................................................................................

XmlStatus product_cookingPcFactor_setValue( char* text )
{
   int16_t cookingPcFactor;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &cookingPcFactor);

   if (resultCode == xsc_OK)
   {
      if ((cookingPcFactor >  max_cooking_pc_factor) || (cookingPcFactor < min_cooking_pc_factor))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
         
			prog_prod.cooking_pc_factor = cookingPcFactor;    
      }    
   }
   return (resultCode);
}


XmlStatus product_aifDisableFlag_setValue( char* text )
{
   XmlStatus resultCode = xsc_OK;
   if (strcmp(text, "true") == 0)
   {
      prog_prod.product_flags |= PRODUCT_FLAG_AIF_DISABLE;
   }
   else if (strcmp(text, "false") == 0)
   {
      prog_prod.product_flags &= ~PRODUCT_FLAG_AIF_DISABLE;
   }
   else
   {
      resultCode = xsc_INVALID_VALUE;
   }
   return (resultCode);
}

XmlStatus product_inputQuantityRequiredFlag_setValue( char* text )
{
   XmlStatus resultCode = xsc_OK;
   if (strcmp(text, "true") == 0)
   {
      prog_prod.product_flags |= PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
   }
   else if (strcmp(text, "false") == 0)
   {
      prog_prod.product_flags &= ~PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED;
   }
   else
   {
      resultCode = xsc_INVALID_VALUE;
   }
   return (resultCode);
}



XmlStatus button_id_setValue( char* text )
{
	int16_t btnNum;
	
	XmlStatus 	resultCode = xsc_OK;

	resultCode = ConvertTextToNumber( text, &btnNum);

   if (resultCode == xsc_OK)
   {
      if ((btnNum > NUM_PROD_BTNS) || (btnNum < 1))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          buttonIndex = btnNum - 1;
      }    
   }
   return (resultCode);
}	


XmlStatus button_linkToProd_setValue( char* text )
{
   int16_t prodNum;

   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &prodNum);

   if (resultCode == xsc_OK)
   {
      // If invalid product number or button index...
		// Empty product (unassigned button) is valid and checked by using NUM_PRODS+1.
	   if ((prodNum >  (NUM_PRODS) && (prodNum != 256)) || (prodNum < 1) || (buttonIndex >= NUM_PROD_BTNS))
	   	   {
			   resultCode = xsc_NUMBER_OUT_OF_RANGE;
	   	   }
	   else
	   {
			menuChange = TRUE;      
			menuBuffer[buttonIndex] = prodNum-1;     //save temporary product number for the finishing routine
	   }
   }
   return (resultCode);
	
}	


/*WARN: textPtr not needed in this function, but is needed as a parameter to follow the format of
 * function pointers to which this function must conform.
 */
XmlStatus generator_setValue( char* textPtr )
{
      XmlStatus resultCode = xsc_OK;
      return (resultCode);
}

XmlStatus checkSum_setValue( char* textPtr )
{
   XmlStatus resultCode;
   XmlCrc    tempCrc;
   uint8_t   gotDigits;

   resultCode = xsc_OK;
   tempCrc = 0;
   gotDigits = FALSE;

   while ( (*textPtr != '\0') && (resultCode == xsc_OK) )
   {
      if ( ((*textPtr) >= '0') && ((*textPtr) <= '9') )
      {
         tempCrc = (10*tempCrc) + (*textPtr - '0');
         gotDigits = TRUE;
         textPtr++;
      }
      else
      {
         resultCode = xsc_INVALID_NUMBER_FORMAT;
      }
   }

   if ( gotDigits )
   {
      checkSumFromData = tempCrc;
      gotCheckSumFromData = TRUE;
   }
   return (resultCode);
}


//  X M L   N O D E S 
//  Every node in the xml tree definition must have a node id (index) and must appear in the
//  xmlNodeInfo table.  Nodes which don't appear here will be treated as "unknown" objects,
//  and all the children and descendents of that node will similarly be considered unknown.
//
//  NOTE: We use *Node ID* instead of Object ID because an Object Id (OID) is often something
//  that is published and retains a permanent value even as new objects are added to the 
//  data set.  In our case, our xmlNodeIds are essentially hidden numbers and may freely
//  rearrange and renumber themselves as items are added or removed from the data set.
//
//  Also, an Object ID typically refers to a specific instance of data: Product #1 and 
//  Product #2 would probably have different OIDs.  Our Node IDs, however, refer only to
//  the structure of the XML data tree and not to a specific instance of data.

enum XmlNodeIds
{
   nid_UNKNOWN = 0,           //  <-- Always keep "unknown" as node id 0

   nid_HENNYPENNY = 1,        //  <-- Always keep "hennyPenny" as node id 1
   nid_FILESOURCE,
   nid_GENERATOR,
   nid_VERSION,
   nid_CHECKSUM,
   nid_MOV,

   nid_PRODUCT,
   nid_PRODUCT_ID,
   nid_PRODUCT_NAME,
   nid_PRODUCT_NAME_LONG,
   nid_PRODUCT_NAME_ABBREV,
#ifdef COOK_INTERVALS_SUPPORTED
   nid_PRODUCT_COOKINTERVALS,	// Number of cook intervals per product.
#endif
   nid_PRODUCT_COOKSECS,
   nid_PRODUCT_OILTEMPSETPTF,
   nid_PRODUCT_LOADCOMP,
   nid_PRODUCT_LOADCOMPOFSF,
	nid_PRODUCT_LOADANTICIPSECS,
	nid_PRODUCT_COOKINGPCFACTOR,
   nid_PRODUCT_ALARM_TIMESECS,
   nid_PRODUCT_QUALTMRSECS,
   nid_PRODUCT_PRODUCTFLAGS,
   nid_PRODUCT_AIFDISABLEFLAG,
   nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG,

	nid_COOKMENU,
	nid_BUTTON,							
	nid_BUTTON_ID,						// Button (1-10).
	nid_BUTTON_LINKTOPROD,			// Product (1-40) assigned to button
	
	nid_DUMMY_LAST_ELEMENT     //  <-- Always keep this just before closing brace
};

#define nid_MAX_VALUE (nid_DUMMY_LAST_ELEMENT-1)

const XmlNodeId movMaxNodeId = nid_MAX_VALUE;


//  C h i l d   L i s t s  --  R e q u i r e d   f o r   e a c h   c o n t a i n e r   n o d e !
//  For each container element, list the NodeIds of all children, then add a final '0' to
//  mark the end of the array.  Since these are variable length arrays, the parser needs a
//  0 value to detect the end of the list.  The order the children are listed is the order they
//  will be explored when a child tag is found for the indicated parent element.
//
//  (Note: 0 is the "unknown" NodeId and therefore couldn't be used as a real child id)



const XmlNodeId hennyPenny_children[] = 
   { nid_MOV, nid_FILESOURCE, nid_GENERATOR, nid_CHECKSUM, 0 };

const XmlNodeId MOV_children[] = 
   { nid_VERSION, nid_PRODUCT, nid_COOKMENU, 0 };

#ifdef COOK_INTERVALS_SUPPORTED
// Multiple cook intervals, so number of cook intervals added as item.
const XmlNodeId product_children[] =
   {  nid_PRODUCT_ID, nid_PRODUCT_NAME, nid_PRODUCT_COOKINTERVALS, nid_PRODUCT_COOKSECS, nid_PRODUCT_OILTEMPSETPTF,
      nid_PRODUCT_LOADCOMP, nid_PRODUCT_LOADCOMPOFSF, nid_PRODUCT_LOADANTICIPSECS,
      nid_PRODUCT_COOKINGPCFACTOR, nid_PRODUCT_ALARM_TIMESECS,
      nid_PRODUCT_QUALTMRSECS, nid_PRODUCT_PRODUCTFLAGS, 0 };
#else
// One cook interval only, so no need to list number of cook intervals.
const XmlNodeId product_children[] = 
   {  nid_PRODUCT_ID, nid_PRODUCT_NAME, nid_PRODUCT_COOKSECS, nid_PRODUCT_OILTEMPSETPTF, 
      nid_PRODUCT_LOADCOMP, nid_PRODUCT_LOADCOMPOFSF, nid_PRODUCT_LOADANTICIPSECS,
      nid_PRODUCT_COOKINGPCFACTOR, nid_PRODUCT_ALARM_TIMESECS,
      nid_PRODUCT_QUALTMRSECS, nid_PRODUCT_PRODUCTFLAGS, 0 };
#endif

const XmlNodeId product_flags_children[] = 
   { nid_PRODUCT_AIFDISABLEFLAG, nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, 0 };

const XmlNodeId product_name_children[] = 
   { nid_PRODUCT_NAME_LONG, nid_PRODUCT_NAME_ABBREV, 0 };

const XmlNodeId cookMenu_children[] = 
	{nid_BUTTON, 0};

const XmlNodeId button_children[] = 
	{ nid_BUTTON_ID, nid_BUTTON_LINKTOPROD, 0 };  



//  x m l N o d e I n f o   T a b l e 
//  Table is indexed by XmlNodeId.  Table entry must be provided for EVERY node in the xml tree!

XmlNodeInfo const movNodeInfoTable[] =
    {
        //	   <TagName>			initFunction(), finishFunction(), setValueFunction(), childList[]

        [nid_UNKNOWN] =
            {"(Unknown)", NULL, NULL, NULL, //  NOTE: "Unknown" elements have special handling!
             NULL},                         //         We don't actually use these values.

        [nid_HENNYPENNY] =
            {"HennyPenny", hennyPenny_init, hennyPenny_finish, NULL,
             &hennyPenny_children},

        // variablefileSource_setValue - removed from [nid_FILESOURCE] set value slot
        // until control has storage location for this information.  >>> cjv.
        [nid_FILESOURCE] =
            {"FileSource", NULL, NULL, NULL,
             NULL},
        [nid_GENERATOR] =
            {"Generator", NULL, NULL, generator_setValue,
             NULL},

        // version_setValue could be called to set a "date exported" field on EEX.  >>> cjv.

        [nid_VERSION] =
            {"Version", NULL, NULL, NULL,
             NULL},

        [nid_CHECKSUM] =
            {"CheckSum", NULL, NULL, checkSum_setValue,
             NULL},

        [nid_MOV] =
            {"MOV", mov_init, mov_finish, NULL,
             &MOV_children},

        [nid_PRODUCT] =
            {"Product", product_init, product_finish, NULL,
             &product_children},

        [nid_PRODUCT_ID] =
            {"ID",   NULL, NULL, product_id_setValue,
                     NULL},


         [nid_PRODUCT_NAME] =
               {"Name", NULL, NULL, NULL,
               &product_name_children},

        [nid_PRODUCT_NAME_LONG] =
            {"Long", NULL, NULL, product_name_long_setValue,
             NULL},
        [nid_PRODUCT_NAME_ABBREV] =
            {"Short", NULL, NULL, product_name_short_setValue,
             NULL},

#ifdef COOK_INTERVALS_SUPPORTED
        [nid_PRODUCT_COOKINTERVALS] =
            {"CookIntvls", NULL, NULL, product_num_cook_intervals_setValue, NULL},
#endif

        [nid_PRODUCT_COOKSECS] =
            {"TimeSecs", NULL, NULL, product_cook_timeSecs_setValue,
             NULL},

        [nid_PRODUCT_OILTEMPSETPTF] =
            {"TmpF", NULL, NULL, product_cook_tmpF_setValue,
             NULL},

        [nid_PRODUCT_LOADCOMP] =
            {"LoadComp", NULL, NULL, product_hpLdCmp_setValue,
             NULL},

        [nid_PRODUCT_LOADCOMPOFSF] =
            {"LCRefTmpF", NULL, NULL, product_lcRefTmpF_setValue,
             NULL},

        [nid_PRODUCT_LOADANTICIPSECS] =
            {"LoadAnticipSecs", NULL, NULL, product_fullHeatSeconds_setValue,
             NULL},

        [nid_PRODUCT_COOKINGPCFACTOR] =
            {"CookingPcFactor", NULL, NULL, product_cookingPcFactor_setValue,
             NULL},

        [nid_PRODUCT_ALARM_TIMESECS] =
            {"AlarmTimeSecs", NULL, NULL, product_alarm_timeSecs_setValue,
             NULL},

        [nid_PRODUCT_QUALTMRSECS] =
            {"QualTmrSecs", NULL, NULL, product_qualTmrSecs_setValue,
             NULL},

        [nid_PRODUCT_PRODUCTFLAGS] =
            {"ProdFlags", NULL, NULL, NULL,
             &product_flags_children},

        [nid_PRODUCT_AIFDISABLEFLAG] =
            {"AIFDisableFlag", NULL, NULL, product_aifDisableFlag_setValue,
             NULL},

        [nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG] =
            {"InputQuantityRequiredFlag", NULL, NULL, product_inputQuantityRequiredFlag_setValue,
             NULL},

        [nid_COOKMENU] =
            {"CookMenu", cookMenu_init, cookMenu_finish, NULL,
             &cookMenu_children},

        [nid_BUTTON] =
            {"Button", button_init, button_finish, NULL,
             &button_children},

        [nid_BUTTON_ID] =
            {"Id", NULL, NULL, button_id_setValue,
             NULL},

        [nid_BUTTON_LINKTOPROD] =
            {"LinkToProd", NULL, NULL, button_linkToProd_setValue,
             NULL},

        //	[] =
        //	{ "",    				NULL, NULL, _setValue,
        //                        NULL },

};


/*   V A R I A B L E   D E C L A R A T I O N S    */


/*  " L o c a l "   V a r i a b l e s   */
/*  These variables are declared "static" to hide them from other     */
/*  routines, and to let us use simple names without fear of conflict  */
/*  from other routines.                                               */


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/*------------------------------------------------------------------------------------------------------------------
*   w r i t e _ s e t p o i n t s _ i n f o
*
*
*  Write another piece of the xml output file -- typically from 1 to 3 lines or so each call here. 
*  
*  Caller must set dl_step = 0 before first call here.  dl_step is used to sequence the data.
*  Each time this routine is called it writes another piece of the file into the comm_xmit_data 
*  memory buffer.  When the entire file has been written, this routine returns with dl_step = 
*  DL_FINISHED, indicating there is no more data after the just completed block.
*------------------------------------------------------------------------------------------------------------------*/
 
uint32_t write_setpoints_info(char *buffer, FN_FILE *fileSetPoints)
{
    uint8_t  prodIndex;
    uint8_t  i;

    //  EACH CALL HERE WRITES A LINE OR A FEW LINES OF DATA INTO THE COMM_XMIT_DATA ARRAY.
    //  The data in the memory buffer is terminated with a NUL character, and the number of bytes
    //  just written into the buffer is also set appropriately.

    //  When all the data has been written, the routine returns with dl_step = DL_FINISHED.

    put_ptr = buffer;

    //  Begin writing the xml data into the buffer

    // >>> Replace line below with this one, to be more proper.  cjv.
    // xmlWriteMarkupText("<?xml version=\"1.0\" encoding=\"US-ASCII\"?>", &put_ptr);

    put_text("<?xml version=\"1.0\" encoding=\"US-ASCII\"?>");
    put_text( sCRLF );

    xmlWriteMarkupStartTag( nid_HENNYPENNY, &put_ptr );
    put_text( sCRLF );
    //>>> xmlResetOutputCrc(MOV_CRC_SEED);

    xmlWriteMarkupStartTag( nid_FILESOURCE, &put_ptr );
    xmlWriteContentTextN( sys1.fryer_serial_num, sizeof(sys1.fryer_serial_num), &put_ptr ) ;
    xmlWriteMarkupEndTag( nid_FILESOURCE,  &put_ptr );
    put_text( sCRLF );

    xmlWriteMarkupStartTag( nid_GENERATOR, &put_ptr );
    xmlWriteContentText( "Ctrl Save to USB", &put_ptr );
    xmlWriteMarkupEndTag( nid_GENERATOR, &put_ptr );
    put_text( sCRLF );

    xmlWriteMarkupStartTag( nid_MOV, &put_ptr );
    put_text( sCRLF sCRLF );

    *put_ptr = '\0'; //  Add the NUL terminator
    f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);

    for ( prodIndex = 0; prodIndex <= MAX_PROD_INDEX; prodIndex++)
    {
        put_ptr = buffer;

        xmlWriteMarkupStartTag( nid_PRODUCT, &put_ptr );
        put_text( sCRLF );

        xmlWriteMarkupStartTag( nid_PRODUCT_ID, &put_ptr );
        xmlWriteContentUint( prodIndex+1, 0, &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_ID, &put_ptr );
        put_text(sCRLF);

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        xmlWriteMarkupStartTag( nid_PRODUCT_NAME, &put_ptr );

        // Long Name
        xmlWriteMarkupStartTag( nid_PRODUCT_NAME_LONG, &put_ptr );
        xmlWriteContentTextN( prod[prodIndex].name, PROD_NAME_NUM_CHARS, &put_ptr ) ;
        xmlWriteMarkupEndTag( nid_PRODUCT_NAME_LONG, &put_ptr );

        // Short Name
        xmlWriteMarkupStartTag( nid_PRODUCT_NAME_ABBREV, &put_ptr );
        xmlWriteContentTextN( prod[prodIndex].abbrev, PROD_ABBREV_NUM_CHARS, &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_NAME_ABBREV, &put_ptr );

        xmlWriteMarkupEndTag( nid_PRODUCT_NAME, &put_ptr );
        put_text( sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator.
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

#ifdef COOK_INTERVALS_SUPPORTED

        // Number of cook intervals.
        xmlWriteMarkupStartTag( nid_PRODUCT_COOKINTERVALS, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].num_of_intvls, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_COOKINTERVALS, &put_ptr );
        put_text( sCRLF );

        // Copied the concept from alarms by using the same start and end tag for each cook
        // time and temperature.  Print out 1 interval (time:temp) per line.
        for (uint8_t i=0; i<= PROD_REC_MAX_INTVL_INDEX; i++)
        {
            // Cook Time.
            xmlWriteMarkupStartTag( nid_PRODUCT_COOKSECS, &put_ptr );
            xmlWriteContentUint( prod[prodIndex].intvl[i].secs, 0,  &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_COOKSECS, &put_ptr );

            // Cook Temp.
            xmlWriteMarkupStartTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
            xmlWriteContentUint( prod[prodIndex].intvl[i].oil_tmp_setpt_f, 0, &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
            put_text( sCRLF );

            // Since write buffer is of size 200 bytes, flush after every interval.
            *put_ptr = '\0'; //  Add the NUL terminator.
            f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
            put_ptr = buffer;
        }
#else // 1 cook interval format (time:temp):
        xmlWriteMarkupStartTag( nid_PRODUCT_COOKSECS, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].cook_secs, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_COOKSECS, &put_ptr );

        xmlWriteMarkupStartTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].oil_tmp_setpt_f, 0,  & put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
        put_text( sCRLF );

        // Since write buffer is of size 200 bytes, flush after every interval.
        *put_ptr = '\0'; //  Add the NUL terminator.
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;
#endif

        for ( i = 0; i <= PROD_REC_MAX_ALARM; i++)
        {
            xmlWriteMarkupStartTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );
            xmlWriteContentUint( prod[prodIndex].alarm[i].secs, 0,  &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );
        }

        put_text( sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        xmlWriteMarkupStartTag( nid_PRODUCT_QUALTMRSECS, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].quality_secs, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_QUALTMRSECS, &put_ptr );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        put_text( sCRLF );

        xmlWriteMarkupStartTag( nid_PRODUCT_LOADCOMP, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].load_comp, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_LOADCOMP, &put_ptr );

        put_text( sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        xmlWriteMarkupStartTag( nid_PRODUCT_LOADCOMPOFSF, &put_ptr );
#ifdef COOK_INTERVALS_SUPPORTED
        // Add in load comp reference value based on interval temperature set point.
        xmlWriteContentUint( (prod[prodIndex].intvl[0].oil_tmp_setpt_f + prod[prodIndex].load_comp_ofs_f), 0,  &put_ptr );
#else
        xmlWriteContentUint( (prod[prodIndex].oil_tmp_setpt_f + prod[prodIndex].load_comp_ofs_f), 0,  &put_ptr );
#endif
        xmlWriteMarkupEndTag( nid_PRODUCT_LOADCOMPOFSF, &put_ptr );

        put_text( sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        xmlWriteMarkupStartTag( nid_PRODUCT_PRODUCTFLAGS, &put_ptr );
        put_text( sCRLF );

        if(prod[prodIndex].product_flags & PRODUCT_FLAG_AIF_DISABLE)
        {
            xmlWriteMarkupStartTag( nid_PRODUCT_AIFDISABLEFLAG, &put_ptr );
            xmlWriteContentText( "true", &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_AIFDISABLEFLAG, &put_ptr );
        }
        else
        {
            xmlWriteMarkupStartTag( nid_PRODUCT_AIFDISABLEFLAG, &put_ptr );
            xmlWriteContentText( "false", &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_AIFDISABLEFLAG, &put_ptr );
        }

        if(prod[prodIndex].product_flags & PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED)
        {
            xmlWriteMarkupStartTag( nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, &put_ptr );
            xmlWriteContentText( "true", &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, &put_ptr );
        }
        else
        {
            xmlWriteMarkupStartTag( nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, &put_ptr );
            xmlWriteContentText( "false", &put_ptr );
            xmlWriteMarkupEndTag( nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, &put_ptr );
        }

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        put_text( sCRLF );
        xmlWriteMarkupEndTag( nid_PRODUCT_PRODUCTFLAGS, &put_ptr );

        put_text( sCRLF );

        xmlWriteMarkupStartTag( nid_PRODUCT_LOADANTICIPSECS, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].load_anticip_secs, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_LOADANTICIPSECS, &put_ptr );
        put_text( sCRLF );

        xmlWriteMarkupStartTag( nid_PRODUCT_COOKINGPCFACTOR, &put_ptr );
        xmlWriteContentUint( prod[prodIndex].cooking_pc_factor, 0,  &put_ptr );
        xmlWriteMarkupEndTag( nid_PRODUCT_COOKINGPCFACTOR, &put_ptr );
        put_text( sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;

        xmlWriteMarkupEndTag( nid_PRODUCT, &put_ptr );
        put_text( sCRLF sCRLF );

        *put_ptr = '\0'; //  Add the NUL terminator
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
    }

    // Cook Menu:
    put_ptr = buffer;

    xmlWriteMarkupStartTag( nid_COOKMENU, &put_ptr );
    put_text( sCRLF );

    // Product button assignments:
    for (i=0; i<NUM_PROD_BTNS; i++)
    {
        xmlWriteMarkupStartTag( nid_BUTTON, &put_ptr );
        xmlWriteMarkupStartTag( nid_BUTTON_ID, &put_ptr );
        xmlWriteContentUint( i+1, 0, &put_ptr );
        xmlWriteMarkupEndTag( nid_BUTTON_ID, &put_ptr );
        xmlWriteMarkupStartTag( nid_BUTTON_LINKTOPROD, &put_ptr );
        xmlWriteContentUint( (sys3.buttonToProductIdx[i])+1, 0, &put_ptr );
        xmlWriteMarkupEndTag( nid_BUTTON_LINKTOPROD, &put_ptr );
        xmlWriteMarkupEndTag( nid_BUTTON, &put_ptr );
        put_text( sCRLF );

        //  Add the NUL terminator
        *put_ptr = '\0';
        f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
        put_ptr = buffer;
    }

    xmlWriteMarkupEndTag( nid_COOKMENU, &put_ptr );
    put_text( sCRLF );

    //  Add the NUL terminator
//    *put_ptr = '\0';
//    f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);

    // Finish:
//	put_ptr = buffer;
    xmlWriteMarkupEndTag( nid_MOV, &put_ptr );
    put_text( sCRLF sCRLF );

    //  NOTE: "CheckSum" must appear in a block separate from and after all the other items
    //  inside the HennyPenny section that contribute to the checksum.  Any items in this
    //  same block will NOT be reflected in the checksum value written into the file.
    xmlWriteCheckSumWithTags( &put_ptr );
    put_text( sCRLF );
    xmlWriteMarkupEndTag( nid_HENNYPENNY, &put_ptr );

    //  Add the NUL terminator
    *put_ptr = '\0';
    f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);

    //  AFTER EACH PIECE WRITTEN ABOVE:
    //  Calculate and return the message length.
    return strlen(buffer);
}

/*-------------------------------------------------------------------------------------------------------
 *	Resets all "tracking" variables that are used when certain tags are found (or not found) within the
 *	XML parsing algorithm.  If nothing like this is needed for your application, it can be deleted.
 *
 * returns	void
 *-----------------------------------------------------------------------------------------------------*/
void resetXmlTagTracking(void)
{
   //GJS  Is this the right place for this function?  Note to self: maybe this belongs in SetPoints.c?
	// Also, may need the "timeout clock" so that message doesn't continually display...?

	isModelSectionTagFound = FALSE;	// Reset flag that the appropriate model info was found.
//	v2_timeout_clk_16hz = 0;
}


/*-------------------------------------------------------------------------------------------------------
 *	Returns whether the specific model that this code was written for has been found or not.  This info
 *	is used to show different status messages.
 *
 *	returns	Boolean value of whether the model XML tag was found or not.
 *-----------------------------------------------------------------------------------------------------*/
uint8_t getIsModelTagFound(void)
{
	return isModelSectionTagFound;
}

/*-------------------------------------------------------------------------------------------------------
 *	Initializes the write set points state machine.
 *
 *
 *	returns		None
 *-----------------------------------------------------------------------------------------------------*/
/* This is used if file chunking is needed.  cjv.
void writeSetPointsInit(void)
{
	writeSetPointStep = 0;
}
*/
