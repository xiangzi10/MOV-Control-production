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
#include <stdint.h>
#include "../../api/api_mdriver_mmcsd.h"
#include "../../config/config_mdriver_mmcsd.h"
#include "mmcsd_init.h"
#include "../../psp/target/mmcsd/mmcsd_hw.h"
#include "../../psp/include/psp_string.h"

#include "../../version/ver_mmcsd_init.h"
#if VER_MMCSD_INIT_MAJOR != 1 || VER_MMCSD_INIT_MINOR != 0
 #error Incompatible MMCSD_INIT version number!
#endif

#include "../../version/ver_psp_mmcsd_hw.h"
#if ( VER_PSP_MMCSD_HW_MAJOR != 3 )
 #error Incompatible PSP_MMCSD_HW version number!
#endif


#define OCR_VDDMASK_170_195 0x00000080u
#define OCR_VDDMASK_270_360 0x00ff8000u
#define OCR_ACC_MODE_MASK   0x60000000u
#define OCR_ACC_MODE_SECTOR 0x40000000u
#define OCR_PWRUP_READY     0x80000000u

#define ECSD_ADDR_SEC_COUNT ( 212 / 4 )

#define SWITCH_4BIT_MODE    0x03b70100u
#define SWITCH_8BIT_MODE    0x03b70200u


/* time unit constants in TAAC */
static const uint8_t  a_taac_value[16] =
{
  0u, 10u, 12u, 13u, 15u, 20u, 25u, 30u, 35u, 40u, 45u, 50u, 55u, 60u, 70u, 80u
};

/* time unit constants in TRANSPEED */
static const uint8_t  a_transpeed_value[16] =
{
  0u, 10u, 12u, 13u, 15u, 20u, 26u, 30u, 35u, 40u, 45u, 52u, 55u, 60u, 70u, 80u
};

/* test pattern for 4- and 8-bit bus */
static const uint32_t  a_bustest8[] =
{
  0x0000aa55u, 0x00000000u
};
static const uint32_t  a_bustest4[] =
{
  0x0000005a
};



/*****************************************************************************
 * Function name : t_mmcsd_ret mmcsd_initcard ( uint32_t uid )
 *
 * inputs:
 *    uid - MMC/SD unit ID
 * returns:
 *    MMCSD_NO_ERROR of MMCSD_ERR_INIT
 *
 * Description:
 *    Initialize card.
 *
 *****************************************************************************/
t_mmcsd_ret mmcsd_initcard ( uint32_t uid )
{
  uint32_t      i;
  uint32_t      sz_bustest;
  uint32_t    * p_resp;
  uint32_t      vddmask;
  uint32_t      retry;
  uint32_t      spd;
  uint32_t      taac;
  uint32_t      nac;
  uint32_t      wnac;
  uint32_t      speed_limit;
  t_mmcsd_ret   rc;
  t_mmcsd_ret   trc;
  t_mmcsd_dsc * p_dsc;
  uint8_t     * p_bustest;
  uint8_t     * p_status;
  uint8_t       allow_4_bit, allow_8_bit;

  p_dsc = &a_mmcsd_dsc[uid];

  mmcsd_hw_drive_cmd( uid, 0u );        /* switch to open-drain mode on CMD pin */
  mmcsd_hw_set_speed( uid, 100u );      /* set 100Khz */
  p_dsc->spd = 100u;
  p_dsc->nac = 10000u;
  p_dsc->wnac = 25000u;

  vddmask = 0;
  speed_limit = 0u;
  allow_4_bit = 0u;
  allow_8_bit = 0u;
  p_dsc->initok = 0u;
  p_dsc->cardtype = 0u;
  p_dsc->sector_mode = 0u;
  psp_memset( p_dsc->cid, 0u, sizeof( p_dsc->cid ) );

  rc = MMCSD_NO_ERROR;
  p_resp = p_dsc->p_resp;

  if ( mmcsd_cmd( uid, GO_IDLE_STATE, 0, p_resp ) )
  {
    mmcsd_hw_reset( uid );
    mmcsd_cmd( uid, GO_IDLE_STATE, 0, p_resp );
  }

  if ( uid == 0u )
  {
#if MMCSD1_VOLTAGE_RANGE_170_195
    vddmask = OCR_VDDMASK_170_195 | OCR_ACC_MODE_SECTOR;
#elif MMCSD1_VOLTAGE_RANGE_270_360
    vddmask = OCR_VDDMASK_270_360 | OCR_ACC_MODE_SECTOR;
#else
 #error "Set either MMCSD1_VOLTAGE_RANGE_170_195 or MMCSD1_VOLTAGE_RANGE_270_360 in the config file"
#endif

#if MMCSD1_SPEED_LIMIT
    speed_limit = MMCSD1_SPEED_LIMIT;
#endif
#if MMCSD1_ALLOW_4BIT
    allow_4_bit = 1u;
#endif
#if MMCSD1_ALLOW_8BIT
    allow_8_bit = 1u;
#endif
  } /* if ( uid == 0u ) */

#if MMCSD_NUM_UNITS >= 2
  else
  {
    if ( uid == 1u )
    {
 #if MMCSD2_VOLTAGE_RANGE_170_195
      vddmask = OCR_VDDMASK_170_195 | OCR_ACC_MODE_SECTOR;
 #elif MMCSD2_VOLTAGE_RANGE_270_360
      vddmask = OCR_VDDMASK_270_360 | OCR_ACC_MODE_SECTOR;
 #else
  #error "Set either MMCSD2_VOLTAGE_RANGE_170_195 or MMCSD2_VOLTAGE_RANGE_270_360 in the config file"
 #endif

 #if MMCSD2_SPEED_LIMIT
      speed_limit = MMCSD2_SPEED_LIMIT;
 #endif
 #if MMCSD2_ALLOW_4BIT
      allow_4_bit = 1u;
 #endif
 #if MMCSD2_ALLOW_8BIT
      allow_8_bit = 1u;
 #endif
    } /* if ( uid == 1u ) */

 #if MMCSD_NUM_UNITS >= 3
    else
    {
  #if MMCSD3_VOLTAGE_RANGE_170_195
      vddmask = OCR_VDDMASK_170_195 | OCR_ACC_MODE_SECTOR;
  #elif MMCSD3_VOLTAGE_RANGE_270_360
      vddmask = OCR_VDDMASK_270_360 | OCR_ACC_MODE_SECTOR;
  #else
   #error "Set either MMCSD3_VOLTAGE_RANGE_170_195 or MMCSD3_VOLTAGE_RANGE_270_360 in the config file"
  #endif

  #if MMCSD3_SPEED_LIMIT
      speed_limit = MMCSD3_SPEED_LIMIT;
  #endif
  #if MMCSD3_ALLOW_4BIT
      allow_4_bit = 1u;
  #endif
  #if MMCSD3_ALLOW_8BIT
      allow_8_bit = 1u;
  #endif
    } /* else( uid == 1u ) */
 #endif /* #if MMCSD_NUM_UNITS >= 3 */
  } /* else( uid == 0u ) */
#endif /* #if MMCSD_NUM_UNITS >= 2 */

  p_resp[0] = 0;
  retry = 500u;
  trc = mmcsd_cmd( uid, SEND_IF_COND, 0x1a5, p_resp );
  if ( ( trc == 0 ) && ( p_resp[0] == 0x1a5 ) )
  {
    p_dsc->cardtype = _T_SDV2;
    vddmask |= OCR_ACC_MODE_SECTOR;
    trc = 1;
  }
  else
  {
    trc = mmcsd_cmd( uid, SEND_OP_COND, 0, p_resp );
  }

  if ( trc )      /* if SEND_OP_COND failed, check whether it is an SD card */
  {
    (void)mmcsd_cmd( uid, APP_CMD, 0, p_resp );
    trc = mmcsd_cmd( uid, APP_SD_SEND_OP_COND, vddmask, p_resp );
    if ( trc == 0 ) /* Seems to be an SD card */
    {
      while ( ( ( p_resp[0] & 0x80000000 ) == 0 ) && --retry && trc == 0 )     /* wait until the card is busy or an error occurs */
      {
        trc = mmcsd_cmd( uid, APP_CMD, 0, p_resp );
        if ( trc == 0 )
        {
          trc = mmcsd_cmd( uid, APP_SD_SEND_OP_COND, vddmask, p_resp );
        }
      }

      if ( p_dsc->cardtype & _T_SDV2 )
      {
        if ( p_resp[0] & OCR_ACC_MODE_SECTOR )
        {
          p_dsc->cardtype |= _T_SDHC;
          p_dsc->sector_mode = 1u;
        }
      }
      else
      {
        p_dsc->cardtype = _T_SD;
      }
    }
    else
    {
      rc = MMCSD_ERR_INIT;
    }
  }
  else
  {
    p_dsc->cardtype = _T_MMC;
    while ( ( ( p_resp[0] & OCR_PWRUP_READY ) == 0 ) && --retry && trc == 0 )   /* wait while the card is busy or an error occurs */
    {
      trc = mmcsd_cmd( uid, SEND_OP_COND, vddmask, p_resp );
    }

    if ( ( trc == 0 ) && ( ( p_resp[0] & OCR_ACC_MODE_MASK ) == OCR_ACC_MODE_SECTOR ) )
    {
      p_dsc->sector_mode = 1u;
    }
  }

  if ( ( retry == 0u ) || trc )
  {
    rc = MMCSD_ERR_INIT;
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    trc = mmcsd_cmd( uid, ALL_SEND_CID, 0, p_dsc->cid );
    if ( trc == 0 )
    {
      trc = mmcsd_cmd( uid, SET_REL_ADDR, MMC_RCA, p_resp );        /* stby state after this command */
      mmcsd_hw_drive_cmd( uid, 1u );                                /* switch to push-pull mode */
    }

    if ( trc == 0 )
    {
      /* store relative address MMC=0 / SD=given by SD */
      if ( p_dsc->cardtype & _T_MMC )
      {
        p_dsc->rca = MMC_RCA;
      }
      else
      {
        p_dsc->rca = p_resp[0] & 0xffff0000;
      }

      trc = mmcsd_cmd( uid, SEND_CSD, p_dsc->rca, p_resp );  /* get CSD block */
      if ( trc == 0 )
      {
        p_dsc->TRAN_SPEED = mmcsd_get_resp_bits( p_resp, 96, 8 );
        if ( ( p_dsc->cardtype & _T_SDHC ) == 0 )
        {
          p_dsc->TAAC = mmcsd_get_resp_bits( p_resp, 112, 8 );
          p_dsc->NSAC = mmcsd_get_resp_bits( p_resp, 104, 8 );
          p_dsc->READ_BL_LEN = mmcsd_get_resp_bits( p_resp, 80, 4 );
          p_dsc->C_SIZE = mmcsd_get_resp_bits( p_resp, 62, 12 );
          p_dsc->C_SIZE_MULT = mmcsd_get_resp_bits( p_resp, 47, 3 );
          p_dsc->R2W_FACTOR = mmcsd_get_resp_bits( p_resp, 26, 3 );

          p_dsc->n_sectors = 1UL << p_dsc->C_SIZE_MULT;
          p_dsc->n_sectors <<= 2;
          p_dsc->n_sectors <<= p_dsc->READ_BL_LEN;
          p_dsc->n_sectors *= ( p_dsc->C_SIZE + 1 );
          p_dsc->n_sectors >>= 9;
        }
        else
        {
          p_dsc->n_sectors = ( mmcsd_get_resp_bits( p_resp, 48, 22 ) + 1 ) * 1024;
        }

        if ( p_dsc->cardtype & _T_MMC )
        {
          p_dsc->mmc_version = (uint8_t)mmcsd_get_resp_bits( p_resp, 122u, 4u );
        }

        trc = mmcsd_cmd( uid, SELECT_CARD, p_dsc->rca, p_resp ); /* select card and go to transfer state */
      }

      if ( trc == 0 )
      {
        trc = mmcsd_cmd( uid, SET_BLOCK_LEN, SECTOR_SIZE, p_resp );       /* set block length to 512 */
      }

      if ( ( p_dsc->cardtype & _T_MMC ) == 0 )
      {
        /* SD card, 4 bit */
        if ( trc == 0 )
        {
          (void)mmcsd_cmd( uid, APP_CMD, p_dsc->rca, p_resp );
          trc = mmcsd_cmd( uid, APP_SD_SET_CLR_CARD_DETECT, 0x0, p_resp ); /* disconnect SD_DAT[3] pull-up for data transfer */
        }

        if ( allow_4_bit && ( trc == 0 ) )
        {
          (void)mmcsd_cmd( uid, APP_CMD, p_dsc->rca, p_resp );
          trc = mmcsd_cmd( uid, APP_SD_SET_BUS_WIDTH, 0x2, p_resp ); /* set 4 bit mode */
          if ( trc == 0 )
          {
            /* everything went OK so far, set the MMC/SD HW too */
            mmcsd_hw_dwidth( uid, 4u );
          }
        } /* if ( allow_4_bit && ( trc == 0 ) ) */
      }   /* SD card */

      if ( ( p_dsc->cardtype & _T_MMC ) && ( p_dsc->mmc_version >= 4u ) )
      {
        /* read n_sectors from EXD_CSD for high capacity cards */
        if ( p_dsc->sector_mode )
        {
          /* get EXT_CSD block */
          trc = mmcsd_read_words( uid, SEND_EXT_CSD, p_dsc->rca, p_resp, 9u, 512u );

          if ( trc == 0 )
          {
            trc = mmcsd_cmd( uid, SEND_STATUS, p_dsc->rca, p_resp );  /* read status */
          }

          if ( trc == 0 )
          {
            p_dsc->n_sectors = p_resp[ECSD_ADDR_SEC_COUNT];
          }
        } /* sector_mode */

        /* MMC card ought to support 8 bit mode */
        if ( ( trc == 0 ) && ( allow_4_bit || allow_8_bit ) )
        {
          /* change to 8 bit mode and send out the bus test pattern */
          if ( allow_8_bit )
          {
            mmcsd_hw_dwidth( uid, 8u );
            sz_bustest = sizeof( a_bustest8 );
            p_bustest = (uint8_t *)a_bustest8;
          }
          else
          {
            mmcsd_hw_dwidth( uid, 4u );
            sz_bustest = sizeof( a_bustest4 );
            p_bustest = (uint8_t *)a_bustest4;
          }

          trc = mmcsd_write_words( uid, BUSTEST_W, 0u, (uint32_t *)p_bustest, 0u, sz_bustest );

          if ( trc == 0 )
          {
            /* now we issue CMD14 and read back the bus test pattern */
            trc = mmcsd_read_words( uid, BUSTEST_R, 0u, p_resp, 0u, sz_bustest );
          }

          if ( trc == 0 )
          {
            /* let's verify the bus test pattern */
            for ( i = 0 ; i < sz_bustest ; i++ )
            {
              if ( p_bustest[i] )
              {
                if ( p_bustest[i] != ( uint8_t ) ~( ( (uint8_t *)p_resp )[i] ) )
                {
                  break;
                }
              }
            }

            if ( i == sz_bustest )
            {
              if ( allow_8_bit )
              {
                trc = mmcsd_cmd( uid, SWITCH, SWITCH_8BIT_MODE, NULL );     /* set 8 bit mode */
              }
              else
              {
                trc = mmcsd_cmd( uid, SWITCH, SWITCH_4BIT_MODE, NULL );     /* set 8 bit mode */
              }
            }
            else
            {
              mmcsd_hw_dwidth( uid, 1u );                                   /* return to 1 bit mode */
            }
          }
        } /* if ( ( trc == 0 ) && ( allow_4_bit || allow_8_bit ) ) */
      }   /* MMC card */
    }     /* end stby commands no error */

    if ( trc )
    {
      rc = MMCSD_ERR_INIT;
    }
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    spd = 1;
    for ( i = 0 ; i < ( p_dsc->TRAN_SPEED & 0x7 ) ; i++ )
    {
      spd *= 10;
    }

    spd *= a_transpeed_value[( p_dsc->TRAN_SPEED >> 3 ) & 0x0fu];
    spd *= 10;    /* speed in kHz */

    if ( speed_limit )
    {
      if ( spd > speed_limit )
      {
        spd = speed_limit;
      }
    }

    mmcsd_hw_set_speed( uid, spd );
    spd = mmcsd_hw_get_speed( uid );
  }

  /* try to switch to high-speed mode with SD cards */
  if ( ( p_dsc->cardtype & ( _T_SD | _T_SDV2 ) ) && ( rc == MMCSD_NO_ERROR )
      && ( ( speed_limit > 25000u ) || ( speed_limit == 0u ) ) )
  {
    p_dsc->nac = spd * 100;     /* 100 mS */
    p_dsc->wnac = spd * 250;    /* 250 mS */

    /* see if CMD6 is supported */
    trc = mmcsd_cmd( uid, APP_CMD, p_dsc->rca, p_resp );
    if ( trc == 0 )
    {
      p_status = (uint8_t *)p_resp;
      trc = mmcsd_read_words( uid, APP_SD_SEND_SCR, 0u, p_resp, 0u, 8u );
      if ( ( trc != 0 )
          || ( ( p_status[0] & 0x0fu ) < 0x01u )
          || ( ( p_status[0] & 0x0fu ) > 0x02u ) )
      {
        trc = 1;
      }
    }

    /* see if high-speed mode is supported */
    if ( trc == 0 )
    {
      if ( mmcsd_read_words( uid, SD_SWITCH_FUNC, 0x00fffff1u, p_resp, 6u, 64u )
          || ( p_status[16] != 1u ) )
      {
        trc = 1;
      }
    }

    /* switch to high-speed and check the result */
    if ( trc == 0 )
    {
      if ( mmcsd_read_words( uid, SD_SWITCH_FUNC, 0x80fffff1u, p_resp, 6u, 64u )
          || ( p_status[16] != 1u ) )
      {
        trc = 1;
      }
    }

    if ( trc == 0 )
    {
      if ( !speed_limit )
      {
        speed_limit = 50000u;
      }

      mmcsd_hw_set_speed( uid, speed_limit );
      spd = mmcsd_hw_get_speed( uid );
    }
  } /* if( SD card ) */

  if ( rc == MMCSD_NO_ERROR )
  {
    if ( ( p_dsc->cardtype & _T_SDHC ) == 0 )
    {
      taac = 10000000;
      for ( i = 0 ; i < ( p_dsc->TAAC & 0x7 ) ; i++ )
      {
        taac /= 10;
      }

      nac = 10 * ( ( ( spd * a_taac_value[( p_dsc->TAAC >> 3 ) & 0x0fu] + taac - 1 ) / taac ) + ( 100 * p_dsc->NSAC ) );
      wnac = nac * ( 1 << p_dsc->R2W_FACTOR );
    }

    if (  ( p_dsc->cardtype & _T_SDHC )
        || ( ( p_dsc->cardtype & _T_SDV2 ) && ( nac > ( spd / 10 ) ) ) )
    {
      nac = spd * 100;  /* use fixed 100ms (spd in kHz) */
      wnac = spd * 250; /* use fixed 250ms (spd in kHz) */
    }

    p_dsc->spd = spd;
    p_dsc->nac = nac;
    p_dsc->wnac = wnac;
  } /* if ( rc == MMCSD_NO_ERROR ) */

  return rc;
} /* mmcsd_initcard */

