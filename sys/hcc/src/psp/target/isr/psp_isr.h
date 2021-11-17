/***************************************************************************
 *
 *            Copyright (c) 2003-2014 by HCC Embedded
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
 * Vaci Ut 76
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/
#ifndef _PSP_ISR_H
#define _PSP_ISR_H

#include <stdint.h>

#include "../../../version/ver_psp.h"
#ifndef PSP_STM32F207_STM3220GEVAL_FREERTOS_IAR
 #error Incompatible PSP!
#endif
#include "../../../version/ver_psp_isr.h"
#if VER_PSP_ISR_MAJOR != 1 || VER_PSP_ISR_MINOR != 1
 #error Incompatible PSP_ISR version number!
#endif
#include "../../../version/ver_oal_os.h"
#if VER_OAL_FREERTOS_MAJOR != 2 || VER_OAL_FREERTOS_MINOR != 4
 #error Incompatible OAL_FREERTOS version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2 || VER_OAL_MINOR != 3
 #error Incompatible OAL version number!
#endif


#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t  psp_isr_id_t;

#define PSP_ISR_FN( fn ) void( fn ) (void)
#define PSP_ISR_PRE
#define PSP_ISR_POST


/* major USB ID number */
#define USB_ISR  22

/* minor USB ID number */
#define HOST_ISR 3

#define ISR_ID( major, minor ) ( ( ( major ) << 8 ) | ( minor ) )
#define ISR_MAJOR( id )        ( ( ( id ) >> 8 ) & 0xff )
#define ISR_MINOR( id )        ( ( id ) & 0xff )


#ifdef __cplusplus
}
#endif

#endif /* ifndef _PSP_ISR_H */

