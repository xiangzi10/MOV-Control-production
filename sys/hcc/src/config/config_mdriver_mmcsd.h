/***************************************************************************
 *
 *            Copyright (c) 2011-2014 by HCC Embedded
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
#ifndef _CONFIG_MDRIVER_MMCSD_H_
#define _CONFIG_MDRIVER_MMCSD_H_

#include "../version/ver_mdriver_mmcsd.h"
#if VER_MDRIVER_MMCSD_MAJOR != 2 || VER_MDRIVER_MMCSD_MINOR != 11
 #error Incompatible MDRIVER_MMCSD version number!
#endif

/* Number of MMC/SD channels. Don't change this value, it is always 1 for STM32Fxxx */
#define MMCSD_NUM_UNITS              1


/* Valid voltage range.
 * Selects the voltage range in which the signals of unit 1 operate. */
#define MMCSD1_VOLTAGE_RANGE_170_195 0      /* 1.7-1.95V */
#define MMCSD1_VOLTAGE_RANGE_270_360 1      /* 2.7-3.6V */

/* Shall we use 4-bit or 8-bit mode? */
// >>>CONFIG Original had both set to 0.  Old HCC allowed 4-bit, so I've copied that setting.  GJS 06-July-2016
#define MMCSD1_ALLOW_4BIT            1
#define MMCSD1_ALLOW_8BIT            0
// >>>CONFIG End.


/* Set MMCSDx_SPEED_LIMIT to the maximum desired frequency in kHz when
 * testing prototype boards the wiring of which supports only lower speeds.
 * Setting it to 0 will disable speed limit. */
#define MMCSD1_SPEED_LIMIT           0


/* Define how many sectors shall the DMA buffer hold. The DMA buffer
 * is required for non-aligned transfers only */
#define MMCSD_DMA_SECTORS            4


#endif /* _CONFIG_MDRIVER_MMCSD_H_ */
