/*
//  readWriteSetpts.c                          (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  This file contains functions that allow data that was from a USB drive,
//  to be verified prior to being written to the control product parameter area.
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
//#include "HpCommonDefs.h" //>>> Greg's version of MyDefs.h.
#include "Products.h"
#include "ProdProg.h"
#include "Prog.h"
#include "Put.h"
#include "XmlTagHandlers.h"
#include "xmlParse.h"

#if 0
//#include "ExtCom.h"      /*  External Communications  */
#include "MyDefs.H"
#include "tk_TimeKeeper.H"
#include "sysParms.H"
#include "spkrctrl.h"

#endif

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


// >>> This was used by CFA project.  Would like somthing like this called
// >>> "date exported".  >>> cjv.
//char settings_version_from_data[SETTINGS_VERSION_SIZE];
//uint8_t  got_settings_version_from_data;

uint8_t alarmIndex;
int16_t loadCompReferenceF;

uint8_t menuChange;
uint8_t menuBuffer[NUM_PROD_BTNS]; // <-- Currently only used for reading in temporary product button assignments.
uint8_t buttonIndex;
#define INVALID_BTN 0xFF

//#pragma codeseg( ReadWriteSetpts_Code )

//#pragma function=banked


// ......................................................................................


// ......................................................................................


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

      //  If enabled, this special checksum value will always be accepted as good.
      #if BACKDOOR_CHECKSUM_ENABLED == TRUE
      if ( checkSumFromData == 93745320 )
      {
         resultCode = xsc_OK;
      }
      #endif
      // >>> .......................................................................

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
   erase_prod_record(&prog_prod, 99);   //start with "blank" product record (minimums)
   prog_prod_num = 99;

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
		prog_prod.load_comp_ofs_f = loadCompReferenceF - prog_prod.oil_tmp_setpt_f;		
	}		

	
	if (prog_prod_num > MAX_PROD_INDEX)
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
	memcpy(menuBuffer, sys3.prod_btn_assign, NUM_PROD_BTNS);
	
	return ( xsc_OK );
}

XmlStatus cookMenu_finish( void )
{
	if (menuChange) 
	{	
		// Get new values.
		memcpy(sys3.prod_btn_assign, menuBuffer, NUM_PROD_BTNS);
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
      if ((prodNum >  NUM_PRODS) || (prodNum < 1))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod_num = prodNum-1;     //save the product number for the finishing routine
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

XmlStatus product_cook_timeSecs_setValue( char* text )
{
   int16_t cookTimeSecs;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &cookTimeSecs);

   if (resultCode == xsc_OK)
   {
      if ((cookTimeSecs >  max_cook_secs) || (cookTimeSecs < 0))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.cook_secs = cookTimeSecs;    
      }    
   }
   return (resultCode);
}      
      


//.......................................................................................

XmlStatus product_cook_tmpF_setValue( char* text )
{
   int16_t cookTmpF;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &cookTmpF);

   if (resultCode == xsc_OK)
   {
      if ((cookTmpF > max_setpt_tmp_f) || (cookTmpF < min_setpt_tmp_f))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.oil_tmp_setpt_f = cookTmpF;    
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
   if ( alarmIndex < PROD_REC_NUM_ALARMS )
	{
      resultCode = ConvertTextToNumber( text, &alarmSecs);

      if (resultCode == xsc_OK)
      {
         if ((alarmSecs > prog_prod.cook_secs) || (alarmSecs < 0))   //can't have alarms outside the total cook time
         {
             resultCode = xsc_NUMBER_OUT_OF_RANGE; 
         }    
         else
         {
				prog_prod.alarm[alarmIndex].secs = alarmSecs;
            alarmIndex++;
				//prog_prod.alarm[prog_prod.num_of_alarms].secs = alarmSecs;
            //prog_prod.num_of_alarms++;    
         }    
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


//.......................................................................................
/*
XmlStatus product_cfaLdCmp_setValue( char* text )
{
   int16_t cfaLdCmp;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &cfaLdCmp);

      if (resultCode == xsc_OK)
      {
         if ((cfaLdCmp >  max_load_comp_cfa) || (cfaLdCmp < 0))
         {
             resultCode = xsc_NUMBER_OUT_OF_RANGE; 
         }    
         else
         {
             prog_prod.load_comp_cfa = cfaLdCmp;
         }    
      }
      return (resultCode);
}      
*/

//.......................................................................................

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

//.......................................................................................
/*
XmlStatus product_newOilPcnt_setValue( char* text )
{
   int16_t newOilPcnt;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &newOilPcnt);

   if (resultCode == xsc_OK)
   {
      if ((newOilPcnt >  max_oil_life_time_adj_pcnt) || (newOilPcnt < min_oil_life_time_adj_pcnt))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.new_oil_time_adj_pcnt = newOilPcnt;    
      }    
   }
   return (resultCode);
}
*/

//.......................................................................................
/*
XmlStatus product_slowWarnSecs_setValue( char* text )
{
   int16_t slowWarnSecs;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &slowWarnSecs);

   if (resultCode == xsc_OK)
   {
      if ((slowWarnSecs >  max_intvl_secs) || (slowWarnSecs < 0 ))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.slow_cook_warning_secs = slowWarnSecs;    
      }    
   }
   return (resultCode);
}
*/

//.......................................................................................
/*
XmlStatus product_discardWarnSecs_setValue( char* text )
{
   int16_t discardWarnSecs;
   
   XmlStatus resultCode = xsc_OK;
   
   resultCode = ConvertTextToNumber( text, &discardWarnSecs);

   if (resultCode == xsc_OK)
   {
      if ((discardWarnSecs >  max_intvl_secs) || (discardWarnSecs < 0 ))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.discard_warning_secs = discardWarnSecs;    
      }    
   }
   return (resultCode);
}
*/

//.......................................................................................

/*
XmlStatus product_dropDetectEnabled_setValue( char* text )
{
      XmlStatus resultCode = xsc_OK;
      if (strcmp(text, "true") == 0)
      {
            prog_prod.drop_detect_enabled = TRUE;
      }       
      else if (strcmp(text, "false") == 0)
      {
            prog_prod.drop_detect_enabled = FALSE;
      }
      else 
      {
         resultCode = xsc_INVALID_VALUE;       
      }
      return (resultCode);
}
*/

//.......................................................................................
/*
XmlStatus product_loadingTimeSecs_setValue( char* text )
{
   int16_t loadingTimeSecs;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToNumber( text, &loadingTimeSecs);

   if (resultCode == xsc_OK)
   {
      if ((loadingTimeSecs >  max_drop_detect_window_secs) || (loadingTimeSecs < 0 ))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.loading_time_secs = loadingTimeSecs;    
      }    
   }
   return (resultCode);
}
*/

//.......................................................................................
/*
XmlStatus product_oilWearFactor1D_setValue( char* text )
{
   int16_t oilWearFactor1D;
   float   oilWearFactor;
   
   XmlStatus resultCode = xsc_OK;

   resultCode = ConvertTextToFloat( text, &oilWearFactor);

   if (resultCode == xsc_OK)
   {
      oilWearFactor1D = (uint8_t)((oilWearFactor * 10)+0.5);
      if ((oilWearFactor1D >  max_oil_wear_factor_1d) || (oilWearFactor1D < 0 ))
      {
          resultCode = xsc_NUMBER_OUT_OF_RANGE; 
      }    
      else
      {
          prog_prod.oil_wear_factor_1d = oilWearFactor1D;    
      }    
   }
   return (resultCode);
}
*/

//.......................................................................................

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
		if ((prodNum >  (NUM_PRODS+1)) || (prodNum < 1) || (buttonIndex >= NUM_PROD_BTNS))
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

//.......................................................................................
/*
XmlStatus product_filterInclude_setValue( char* text )
{
      XmlStatus resultCode = xsc_OK;
      if (strcmp(text, "true") == 0)
      {
            prog_prod.filter_include = TRUE;
      }       
      else if (strcmp(text, "false") == 0)
      {
            prog_prod.filter_include = FALSE;
      }
      else 
      {
         resultCode = xsc_INVALID_VALUE;       
      }
      return (resultCode);
}
*/

//.......................................................................................
// This function saves the serial number of the fryer that wrote the XML file
// to USB.  It also, will save other information if the XML file is generated
// from a website program or from HP manufacturing.
// I have no where to save this information on the control yet for EEx.
// This function is from the CFA project that uses sys.filesource to save the
// incoming value.  >>> cjv.

/*
XmlStatus fileSource_setValue( char* textPtr )
{
   uint8_t i=0;
   char temp_text[sizeof(sys.filesource)];
   
   XmlStatus resultCode = xsc_OK;
      
   memset(&temp_text[0],' ',sizeof(sys.filesource));  // set to all blanks
   
   while ( (*textPtr != '\0') && (resultCode == xsc_OK) && (i < sizeof(sys.filesource) ) )
   {
      if (*textPtr < ' ')  
      {
          resultCode = xsc_INVALID_TEXT_CHAR;
      }
      else
      {
          temp_text[i] = *textPtr;
          i++;
          textPtr++;
      }
   }
   if ((resultCode == xsc_OK) && (i >= 1) && (xmlGetProcessingCode() == xpc_UPDATE))
   {
      memcpy(sys.filesource, temp_text, sizeof(sys.filesource)); 
      finish_sys_edit_and_save(0);
   }   
   return (resultCode);
}
*/
//.......................................................................................

/*WARN: textPtr not needed in this function, but is needed as a parameter to follow the format of
 * function pointers to which this function must conform.
 */
XmlStatus generator_setValue( char* textPtr )
{
      XmlStatus resultCode = xsc_OK;
      return (resultCode);
}
//.......................................................................................

// Will use this as "date exported" on EEX. 
// Be sure to remove CFA rules.  >>> cjv.
/*
XmlStatus version_setValue( char* textPtr )
{
   uint8_t i=0;
      
   XmlStatus resultCode = xsc_OK;
      
   memset(&settings_version_from_data[0],' ',sizeof(sys.settings_version));  // set to all blanks
   
   while ( (*textPtr != '\0') && (resultCode == xsc_OK) && (i < sizeof(sys.settings_version) ) )
   {
      if (*textPtr < ' ')  
      {
          resultCode = xsc_INVALID_TEXT_CHAR;
      }
      else if (((*textPtr < '0') || (*textPtr > '9')) && (i<=7))
      {
          resultCode = xsc_INVALID_NUMBER_FORMAT;      //version is supposed to be in YYYYMMDDa
                                                       //first 8 digits should be numbers, a=LETTER
      }
      else
      {
          settings_version_from_data[i] = *textPtr;
          i++;
          textPtr++;
          got_settings_version_from_data = TRUE;
      }
   }

   if ((got_settings_version_from_data) && (resultCode == xsc_OK))
   {
      if (memcmp(settings_version_from_data, sys.settings_version, (SETTINGS_VERSION_SIZE-1))  < 0)
      {
         resultCode =  xsc_CANT_LOAD_OLDER_VERSION;
      }   
      else if (settings_version_from_data[SETTINGS_VERSION_SIZE-1] >= 'X')
      {
         resultCode =  xsc_CANT_LOAD_ALTERED_VERSION;
      }
      else if (xmlGetProcessingCode() == xpc_UPDATE)
      {
         // Save version number with X in last character to show update not complete
         memcpy(sys.settings_version, settings_version_from_data, sizeof(sys.settings_version));
         sys.settings_version[SETTINGS_VERSION_SIZE-1] = 'X'; 
         finish_sys_edit_and_save(0);
      }
   }      
   return (resultCode);
}
*/
//.......................................................................................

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


//#pragma memory=constseg(XML_Const)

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
   nid_PRODUCT_COOKSECS,
   nid_PRODUCT_OILTEMPSETPTF,
   nid_PRODUCT_LOADCOMP,
   nid_PRODUCT_LOADCOMPOFSF,
	nid_PRODUCT_LOADANTICIPSECS,
	nid_PRODUCT_COOKINGPCFACTOR,
	nid_PRODUCT_ALARM,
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

const XmlNodeId eexMaxNodeId = nid_MAX_VALUE;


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

const XmlNodeId product_children[] = 
   {  nid_PRODUCT_ID, nid_PRODUCT_NAME, nid_PRODUCT_COOKSECS, nid_PRODUCT_OILTEMPSETPTF, 
      nid_PRODUCT_LOADCOMP, nid_PRODUCT_LOADCOMPOFSF, nid_PRODUCT_LOADANTICIPSECS,
      nid_PRODUCT_COOKINGPCFACTOR, nid_PRODUCT_ALARM, nid_PRODUCT_ALARM_TIMESECS,
      nid_PRODUCT_QUALTMRSECS, nid_PRODUCT_PRODUCTFLAGS, 0 };

const XmlNodeId product_flags_children[] = 
   { nid_PRODUCT_AIFDISABLEFLAG, nid_PRODUCT_INPUTQUANTITYREQUIREDFLAG, 0 };

const XmlNodeId product_name_children[] = 
   { nid_PRODUCT_NAME_LONG, nid_PRODUCT_NAME_ABBREV, 0 };

const XmlNodeId product_alarm_children[] = 
   { nid_PRODUCT_ALARM_TIMESECS, 0 };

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

        [nid_PRODUCT_COOKSECS] =
            {"TimeSecs", NULL, NULL, product_cook_timeSecs_setValue,
             NULL},

        [nid_PRODUCT_OILTEMPSETPTF] =
            {"TmpF", NULL, NULL, product_cook_tmpF_setValue,
             NULL},

        [nid_PRODUCT_ALARM] =
            {"Alarm", NULL, NULL, NULL,
             &product_alarm_children},

        [nid_PRODUCT_ALARM_TIMESECS] =
            {"TimeSecs", NULL, NULL, product_alarm_timeSecs_setValue,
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

        [nid_PRODUCT_LOADCOMP] =
            {"HpLdCmp", NULL, NULL, product_hpLdCmp_setValue,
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

//#pragma memory=default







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
	uint8_t   prodIndex;
   uint8_t          i;
	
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
	//>>> xmlResetOutputCrc(CFA_CRC_SEED);
	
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

   	*put_ptr = '\0'; //  Add the NUL terminator		
		f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
		put_ptr = buffer;
		
      xmlWriteMarkupStartTag( nid_PRODUCT_COOKSECS, &put_ptr );
      xmlWriteContentUint( prod[prodIndex].cook_secs, 0,  &put_ptr );
      xmlWriteMarkupEndTag( nid_PRODUCT_COOKSECS, &put_ptr );

      xmlWriteMarkupStartTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
      xmlWriteContentUint( prod[prodIndex].oil_tmp_setpt_f, 0,  & put_ptr );
      xmlWriteMarkupEndTag( nid_PRODUCT_OILTEMPSETPTF, &put_ptr );
      put_text( sCRLF );

   	*put_ptr = '\0'; //  Add the NUL terminator		
      f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
		put_ptr = buffer;
		
		for ( i = 0; i <= PROD_REC_MAX_ALARM; i++) 
      {
       xmlWriteMarkupStartTag( nid_PRODUCT_ALARM, &put_ptr );

       xmlWriteMarkupStartTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );
       xmlWriteContentUint( prod[prodIndex].alarm[i].secs, 0,  &put_ptr );
       xmlWriteMarkupEndTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );

       xmlWriteMarkupEndTag( nid_PRODUCT_ALARM, &put_ptr );
      }      

      put_text( sCRLF );

		// >>> Check out PROD_REC_MAX_ALARM for the next statement, value = 1; so it looks like this code
		// >>> would never run??? cjv.

		for ( i = 2; i <= PROD_REC_MAX_ALARM; i++ ) 
      {
       xmlWriteMarkupStartTag( nid_PRODUCT_ALARM, &put_ptr);

       xmlWriteMarkupStartTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );
       xmlWriteContentUint( prod[prodIndex].alarm[i].secs, 0,  &put_ptr );
       xmlWriteMarkupEndTag( nid_PRODUCT_ALARM_TIMESECS, &put_ptr );

       xmlWriteMarkupEndTag( nid_PRODUCT_ALARM, &put_ptr );
      }      

      put_text( sCRLF );

   	*put_ptr = '\0'; //  Add the NUL terminator		
      f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
		put_ptr = buffer;
		
		xmlWriteMarkupStartTag( nid_PRODUCT_QUALTMRSECS, &put_ptr );
      xmlWriteContentUint( prod[prodIndex].quality_secs, 0,  &put_ptr );
      xmlWriteMarkupEndTag( nid_PRODUCT_QUALTMRSECS, &put_ptr );

      put_text( sCRLF );

      xmlWriteMarkupStartTag( nid_PRODUCT_LOADCOMP, &put_ptr );
      xmlWriteContentUint( prod[prodIndex].load_comp, 0,  &put_ptr );
      xmlWriteMarkupEndTag( nid_PRODUCT_LOADCOMP, &put_ptr );

      put_text( sCRLF );

   	*put_ptr = '\0'; //  Add the NUL terminator		
		f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
		put_ptr = buffer;		
		
      xmlWriteMarkupStartTag( nid_PRODUCT_LOADCOMPOFSF, &put_ptr );
      xmlWriteContentUint( (prod[prodIndex].oil_tmp_setpt_f + prod[prodIndex].load_comp_ofs_f), 0,  &put_ptr );
      xmlWriteMarkupEndTag( nid_PRODUCT_LOADCOMPOFSF, &put_ptr );

      put_text( sCRLF );

		xmlWriteMarkupStartTag( nid_PRODUCT_PRODUCTFLAGS, &put_ptr );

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

      xmlWriteMarkupEndTag( nid_PRODUCT_PRODUCTFLAGS, &put_ptr );

      put_text( sCRLF );
		
		xmlWriteMarkupStartTag( nid_PRODUCT_LOADANTICIPSECS, &put_ptr );
		xmlWriteContentUint( prod[prodIndex].load_anticip_secs, 0,  &put_ptr );
		xmlWriteMarkupEndTag( nid_PRODUCT_LOADANTICIPSECS, &put_ptr );
		
		xmlWriteMarkupStartTag( nid_PRODUCT_COOKINGPCFACTOR, &put_ptr );
		xmlWriteContentUint( prod[prodIndex].cooking_pc_factor, 0,  &put_ptr );
		xmlWriteMarkupEndTag( nid_PRODUCT_COOKINGPCFACTOR, &put_ptr );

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
		xmlWriteContentUint( (sys3.prod_btn_assign[i])+1, 0, &put_ptr );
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
//   *put_ptr = '\0';
//	f_write(buffer, sizeof(char), strlen(buffer), fileSetPoints);
	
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
