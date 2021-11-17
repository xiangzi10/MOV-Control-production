#include <stdint.h>
#include <stm32f2xx.h>
#include "CRC_public.h"

uint16_t calcd_checkvalue2( void *start_ptr2, uint16_t num_bytes2)
{
	uint8_t   *dataPtr;
   uint16_t  count;
//	uint8_t	 data;

   dataPtr = start_ptr2;
   count = num_bytes2;
	
	CRC_ResetDR();	
	
	while ( count > 0 )
   {
//		data = *dataPtr++;
//		CRC_CalcCRC((uint32_t)data);
		CRC_CalcCRC((uint32_t)*dataPtr++);
		count--;
	}	
	return ((uint16_t)CRC_GetCRC()); 
}


void initCRC (void)
{
	RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_CRC, ENABLE);	
}	