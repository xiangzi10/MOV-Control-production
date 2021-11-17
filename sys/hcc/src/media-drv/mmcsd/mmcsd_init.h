/***************************************************************************
 *
 *            Copyright (c) 2010-2013 by HCC Embedded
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
#ifndef _MMCSD_INIT_H_
#define _MMCSD_INIT_H_

#include "../../config/config_mdriver_mmcsd.h"

#include "../../version/ver_mmcsd_init.h"
#if VER_MMCSD_INIT_MAJOR != 1 || VER_MMCSD_INIT_MINOR != 0
 #error Incompatible MMCSD_INIT version number!
#endif

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif


/* card types */
#define _T_LOWVOLTAGE              0x80
#define _T_UNKNOWN                 0x00
#define _T_MMC                     0x01
#define _T_SD                      0x02
#define _T_SDV2                    0x04
#define _T_SDHC                    0x08


/* other constants */
#define MMC_RCA                    0u
#define SECTOR_SIZE                512u
#define MAX_MULTIPLE_BLOCKS        65535u


/* MMC/SD command indexes - not command codes! */
#define GO_IDLE_STATE              0
#define SEND_OP_COND               1
#define ALL_SEND_CID               2
#define SET_REL_ADDR               3
#define SWITCH                     4
#define SELECT_CARD                5
#define SEND_IF_COND               6
#define SEND_EXT_CSD               7
#define SEND_CSD                   8
#define STOP_TRANS                 9
#define SEND_STATUS                10
#define BUSTEST_R                  11
#define SET_BLOCK_LEN              12
#define READ_BLOCK                 13
#define READ_MULTIPLE_BLOCK        14
#define BUSTEST_W                  15
#define SET_BLOCK_COUNT            16
#define WRITE_BLOCK                17
#define WRITE_MULTIPLE_BLOCK       18
#define APP_CMD                    19
#define APP_SD_SET_BUS_WIDTH       20
#define APP_SD_SEND_OP_COND        21
#define APP_SD_SET_CLR_CARD_DETECT 22
#define APP_SD_SEND_SCR            23
#define SD_SWITCH_FUNC             24


/* card status */
#define CARD_ST_READY_FOR_DATA     ( 1u << 8 )

#define CARD_ST_MASK               ( 0xfu << 9 )
#define CARD_ST_IDLE               ( 0u << 9 )
#define CARD_ST_READ               ( 1u << 9 )
#define CARD_ST_IDENT              ( 2u << 9 )
#define CARD_ST_STBY               ( 3u << 9 )
#define CARD_ST_TRAN               ( 4u << 9 )
#define CARD_ST_DATA               ( 5u << 9 )
#define CARD_ST_RCV                ( 6u << 9 )
#define CARD_ST_PRG                ( 7u << 9 )
#define CARD_ST_DIS                ( 8u << 9 )

#define CARD_ST_ERROR              0xFDFFE080u

/* card descriptor - fileds will be filled by mmcsd_initcard */
typedef struct
{
  uint32_t * p_resp;      /* all the card's responses come to this buffer
                           * and the EXT_CSD sturcture (512 bytes) must fit too */
  uint32_t   n_sectors;
  uint32_t   rca;         /* address of the card */
  uint32_t   spd;         /* CLK frequency in kHz */
  uint32_t   nac;         /* maximum read wait in clock cycles */
  uint32_t   wnac;        /* maximum write wait in clock cycles */

  uint32_t   cid[4];      /* Card Identification number */

  uint16_t   C_SIZE;      /* device size - C_SIZE field in CSD register */

  uint8_t    initok;      /* card initialized */
  uint8_t    cardtype;
  uint8_t    mmc_version; /* supported MMC version */
  uint8_t    sector_mode; /* sector addressing mode supported 0-no 1-yes */

  uint8_t    TRAN_SPEED;  /* max. bus clock frequency - TRANS_SPEED field in CSD register */
  uint8_t    READ_BL_LEN; /* max. read data block length */
  uint8_t    C_SIZE_MULT; /* device size multiplier */
  uint8_t    TAAC;        /* data read access time 1 */
  uint8_t    NSAC;        /* data read access time 2 */
  uint8_t    R2W_FACTOR;  /* write speed factor */
} t_mmcsd_dsc;


typedef int  t_mmcsd_ret;


/* function prototypes */
void mmcsd_hw_reset ( uint32_t uid );
void mmcsd_hw_set_speed ( uint32_t uid, uint32_t khz );
uint32_t mmcsd_hw_get_speed ( uint32_t uid );
void mmcsd_hw_dwidth ( uint32_t uid, uint32_t n_bits );
t_mmcsd_ret mmcsd_cmd ( uint32_t uid, uint32_t cmd, uint32_t arg, uint32_t * p_resp );
t_mmcsd_ret mmcsd_read_words ( uint32_t uid, uint8_t cmd, uint32_t arg, uint32_t * p_dst, uint32_t blen, uint32_t dlen );
t_mmcsd_ret mmcsd_write_words ( uint32_t uid, uint8_t cmd, uint32_t arg, uint32_t * p_src, uint32_t blen, uint32_t dlen );
t_mmcsd_ret mmcsd_initcard ( uint32_t uid );
uint32_t mmcsd_get_resp_bits ( uint32_t * p_resp, uint8_t start, uint8_t len );


/* global variables */
extern t_mmcsd_dsc  a_mmcsd_dsc[MMCSD_NUM_UNITS];


#endif /* ifndef _MMCSD_INIT_H_ */

/****************************** END OF FILE **********************************/
