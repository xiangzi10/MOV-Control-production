/***************************************************************************
 *
 *            Copyright (c) 2013-2016 by HCC Embedded
 *
 * This software is copyrighted by and is the sole property of
 * HCC.  All rights, title, ownership, or other interests
 * in the software remain the property of HCC.  This
 * software may only be used in accordance with the corresponding
 * license agreement.  Any unauthorized use, duplication, transmission,
 * distribution, or disclosure of this software is expressly forbidden.
 *
 * This Copyright notice may not be removed or modified without prior
 * written consent of HCC.
 *
 * HCC reserves the right to modify this software without notice.
 *
 * HCC Embedded
 * Budapest 1133
 * Vaci ut 76
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/
#ifndef _FAT_SHJIS_H_
#define _FAT_SHJIS_H_

#include "../../config/config_fat.h"
#include "../../api/api_fat.h"

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8 || VER_FAT_MINOR != 17
 #error "VER_FAT invalid"
#endif


#ifdef __cplusplus
extern "C" {
#endif

#if F_SHIFT_JIS_SUPPORT

 #if HCC_UNICODE

uint32_t shjis_to_unicode ( wchar * p_dst, const char * p_src, uint32_t * p_len_src );
uint32_t unicode_to_shjis ( char * p_dst, const wchar src, uint32_t * p_len_dst );

 #endif  /* HCC_UNICODE */

uint32_t shjis_valid_1st ( uint8_t ch );
uint32_t shjis_valid_2nd ( uint8_t ch );

#endif  /* F_SHIFT_JIS_SUPPORT */

#ifdef __cplusplus
}
#endif


#endif /* ifndef _FAT_SHJIS_H_ */
