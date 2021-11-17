/***************************************************************************
 *
 *            Copyright (c) 2010-2014 by HCC Embedded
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
#include "../../psp/include/psp_types.h"
#include "../../config/config_mdriver_mmcsd.h"
#include "../../psp/target/mmcsd/mmcsd_hw.h"

#include "mmcsd_init.h"
#include "../../api/api_mdriver.h"
#include "../../api/api_mdriver_mmcsd.h"
#include "../../psp/include/psp_string.h"
#include "../../psp/target/dma/dma.h"
#include "../../util/mem/hcc_mem.h"

#include "../../config/config_oal.h"
#include "../../oal/oal_mutex.h"
#include "../../oal/oal_task.h"

#include "../../version/ver_psp_dma.h"
#if VER_PSP_DMA_MAJOR != 1
 #error Incompatible PSP_DMA version number!
#endif

#include "../../version/ver_mdriver_mmcsd.h"
#if VER_MDRIVER_MMCSD_MAJOR != 2 || VER_MDRIVER_MMCSD_MINOR != 11
 #error Incompatible MDRIVER_MMCSD version number!
#endif
#include "../../version/ver_psp_mmcsd_hw.h"
#if VER_PSP_MMCSD_HW_MAJOR != 3
 #error Incompatible MMCSD_HW version number!
#endif

#define  MMCSD_DMA_MAX_TR_SIZE ( 512 * MMCSD_DMA_SECTORS )


/* global descriptor structures for all MMC/SD units */
t_mmcsd_dsc  a_mmcsd_dsc[MMCSD_NUM_UNITS];


typedef enum
{
  mmr_none
  , mmr_r3
  , mmr_short
  , mmr_long
} mmc_response_t;

typedef struct
{
  uint32_t        cmdval;
  uint32_t        clock_stop;
  mmc_response_t  resp_t;
} mmc_cmd_t;


static F_DRIVER                 mmcsd_drv;
static oal_mutex_t              mutex;

static const dma_periph_info_t  mmcsd_dma_dsc =
{
  (void *)&HCC_SDIO_FIFO /* data source address */
  , DMA_BS_8             /* transfer 8 units in one go */
  , DMA_TR_WIDTH32       /* unit width is 32 bits*/
  , 0                    /* do not increment address */
  , DMA_PI_SD            /* peripheral is MCI */
  , MMCSD_DMA_ID_SECONDARY
};

static dma_periph_info_t  memory_dsc =
{
  (void *)NULL            /* destination address */
  , DMA_BS_256            /* burst size */
  , DMA_TR_WIDTH32        /* transfer width */
  , 1                     /* increment address */
  , 0                     /* ignored because of transfer type */
};

void * mmcsd_dma_buf;


#define HCC_MCISTATUS_TXERRORS \
  ( HCC_MCISTATUS_DATACRCFAIL | HCC_MCISTATUS_DATATIMEOUT \
   | HCC_MCISTATUS_TXUNDERRUN | HCC_MCISTATUS_STARTBITERR )
#define HCC_MCISTATUS_RXERRORS \
  ( HCC_MCISTATUS_DATACRCFAIL | HCC_MCISTATUS_DATATIMEOUT \
   | HCC_MCISTATUS_RXOVERRUN | HCC_MCISTATUS_STARTBITERR )
#define HCC_MCISTATUS_CMDERRORS \
  ( HCC_MCISTATUS_CMDCRCFAIL | HCC_MCISTATUS_CMDTIMEOUT )
#define HCC_MCISTATUS_CMDEND \
  ( HCC_MCISTATUS_CMDERRORS \
   | HCC_MCISTATUS_CMDSENT | HCC_MCISTATUS_CMDREND )


/* the following array gives the response type for each of the defined MMC/SD commands */
static const mmc_cmd_t  mmc_commands[] =
{
  {0u, 0u, mmr_none}                    /* GO_IDLE_STATE */
  , {1u, 0u, mmr_r3}                    /* SEND_OP_COND - R3, no CRC */
  , {2u, 0u, mmr_long}                  /* ALL_SEND_CID - R2 */
  , {3u, 0u, mmr_short}                 /* SET_REL_ADDR - R1 */
  , {6u, 0u, mmr_short}                 /* SWITCH - R1B */
  , {7u, 0u, mmr_short}                 /* SELECT_CARD - R1B */
  , {8u, 0u, mmr_short}                 /* SEND_IF_COND - R7 */
  , {8u, 1u, mmr_short}                 /* SEND_EXT_CSD - R1 */
  , {9u, 0u, mmr_long}                  /* SEND_CSD - R2 */
  , {12u, 0u, mmr_short}                /* STOP_TRANS - R1 or R1B */
  , {13u, 0u, mmr_short}                /* SEND_STATUS - R1 */
  , {14u, 1u, mmr_short}                /* BUSTEST_R - R1 */
  , {16u, 0u, mmr_short}                /* SET_BLOCK_LEN - R1 */
  , {17u, 1u, mmr_short}                /* READ_BLOCK - R1 */
  , {18u, 1u, mmr_short}                /* READ_MULTIPLE_BLOCK - R1 */
  , {19u, 0u, mmr_short}                /* BUSTEST_W - R1 */
  , {23u, 0u, mmr_short}                /* SET_BLOCK_COUNT - R1 */
  , {24u, 0u, mmr_short}                /* WRITE_BLOCK - R1 */
  , {25u, 0u, mmr_short}                /* WRITE_MULTIPLE_BLOCK - R1 */
  , {55u, 0u, mmr_short}                /* APP_CMD - R1 */
  , {6u, 0u, mmr_short}                 /* APP_SD_SET_BUS_WIDTH - R1 */
  , {41u, 0u, mmr_r3}                   /* APP_SD_SEND_OP_COND - R3, no CRC */
  , {42u, 0u, mmr_short}                /* APP_SD_SET_CLR_CARD_DETECT - R1 */
  , {51u, 0u, mmr_short}                /* APP_SD_SEND_SCR - R1B */
  , {6u, 0u, mmr_short}                 /* SD_SWITCH_FUNC - R1 */
};


static uint32_t  initted = 0u;


static int mmcsd_write ( F_DRIVER * driver, void * data, unsigned long sector, int cnt );
static int mmcsd_read ( F_DRIVER * driver, void * data, unsigned long sector, int cnt );


/*****************************************************************************
 * Name:
 *    mmcsd_cmd
 * In:
 *    uid     - SDIO unit ID
 *    cmd     - command byte
 *    arg     - argument of the command
 *    p_resp  - buffer for response
 * Out:
 *    MMCSD_ERR_CMD - answer invalid
 *    MMCSD_NO_ERROR - answer valid
 *
 * Description:
 *    Execute a command which does not use the data channel in paralell.
 *    (All non data read operations.)
 *
 * Assumptions:
 *
 *****************************************************************************/
t_mmcsd_ret mmcsd_cmd ( uint32_t uid, uint32_t cmd, uint32_t arg, uint32_t * p_resp )
{
  const mmc_cmd_t * p_req;
  t_mmcsd_ret       rc;
  uint32_t          status;
  uint32_t          cmdval;

  rc = MMCSD_NO_ERROR;
  p_req = &mmc_commands[cmd];

  while ( HCC_SDIO_STA & HCC_MCISTATUS_CMDACTIVE )
  {
    HCC_SDIO_CMD = 0;
  }

  cmdval = p_req->cmdval;
  switch ( p_req->resp_t )
  {
    case mmr_none:
      break;

    case mmr_long:
      cmdval |= HCC_MCICOMMAND_LONGRESP;

    case mmr_r3:
    case mmr_short:
      cmdval |= HCC_MCICOMMAND_RESP;
      break;

    default:
      rc = MMCSD_ERR_CMD;
      break;
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    HCC_SDIO_ARG = arg;

    if ( p_resp != NULL )
    {
      p_resp[0] = p_resp[1] = p_resp[2] = p_resp[3] = 0u;
    }

    /* Clear static status flags. */
    HCC_SDIO_ICR =  HCC_CEATAEND | HCC_SDIOIT | HCC_DBCKENDC | HCC_STBITERRC | HCC_DATAENDC | HCC_CMDSENTC | HCC_CMDRENDC
                   | HCC_RXOVERRC | HCC_TXUNDERRC | HCC_DTIMEOUTC | HCC_CTIMEOUTC | HCC_DCRCFAILC | HCC_DCRCFAIL;
    HCC_SDIO_CMD = cmdval | HCC_MCICOMMAND_ENABLE;

    /* Wait while the command is not sent.  */
    do
    {
      status = HCC_SDIO_STA;
    }
    while ( ( status & HCC_MCISTATUS_CMDEND ) == 0u );

    /* Check outcome. */
    if ( p_req->resp_t == mmr_r3 )
    {
      /* CRC error is OK in R3 response */
      if ( status & HCC_MCISTATUS_CMDTIMEOUT )
      {
        rc = MMCSD_ERR_CMD;
      }
    }
    else
    {
      /* check for both CRC and TIMEOUT errors */
      if ( status & HCC_MCISTATUS_CMDERRORS )
      {
        rc = MMCSD_ERR_CMD;
      }
    }

    if ( rc == MMCSD_NO_ERROR )
    {
      /* Copy response. */
      if ( p_req->resp_t != mmr_none )
      {
        if ( ( HCC_SDIO_RESPCMD != 0x3f ) && ( HCC_SDIO_RESPCMD != p_req->cmdval ) )
        {
          rc = MMCSD_ERR_CMD;
        }
        else
        {
          if ( p_resp != NULL )
          {
            p_resp[0] = HCC_SDIO_RESP1;
            p_resp[1] = HCC_SDIO_RESP2;
            p_resp[2] = HCC_SDIO_RESP3;
            p_resp[3] = HCC_SDIO_RESP4;
          }
        }
      }
    }

    HCC_SDIO_CMD = 0;
    HCC_SDIO_ICR = (uint32_t)0xFFFFFFFF;
  }

  return rc;
} /* mmcsd_cmd */


/*****************************************************************************
 * Name:
 *    mmcsd_getstatus
 * In:
 *    driver - driver structure
 * Out:
 *    F_ST_WPROTECT - card is write protected.
 *    F_ST_MISSING  - card is not connected
 *    F_ST_CHANGED  - card has been changed
 *
 * Description:
 *    Get status of card, missing or/and removed,changed,writeprotected.
 *
 * Assumptions:
 *
 *****************************************************************************/
static long mmcsd_getstatus ( F_DRIVER * driver )
{
  uint32_t      uid;
  long          state;
  t_mmcsd_dsc * p_dsc;

  oal_mutex_get( &mutex );
  state = 0;
  uid = driver->user_data;
  p_dsc = &a_mmcsd_dsc[uid];

  /* Check if card is write protected. */
  if ( mmcsd_hw_get_wp() )
  {
    state |= F_ST_WRPROTECT;
  }

  /* Check if card is connected. */
  if ( mmcsd_hw_get_cd() == 0 )
  {
    p_dsc->initok = 0;
    state |= F_ST_MISSING;
  }
  else
  {
    /* Check if card has been initialized. */
    if ( p_dsc->initok )
    {
      /* Check card status. */
      if ( mmcsd_cmd( uid, SEND_STATUS, p_dsc->rca, p_dsc->p_resp ) == MMCSD_NO_ERROR )
      {
        /* If the card is in idle state then it has not been initialized and the
           value of initok does not reflects the reality. This means the card has
           been changed. */
        if ( ( p_dsc->p_resp[0] & CARD_ST_MASK ) == CARD_ST_IDLE )
        {
          state |= F_ST_CHANGED;
        }
      }
      else
      {
        /* if there is a communication error, then we set F_ST_CHANGED,
         * and try to re-initialize the card */
        p_dsc->initok = 0;
        state |= F_ST_CHANGED;
      }
    }

    /* If the card has been canged, then we need to initialize it. */
    if ( ( state & F_ST_CHANGED ) || !p_dsc->initok )
    {
      if ( mmcsd_initcard( uid ) == MMCSD_NO_ERROR )
      {
        p_dsc->initok = 1u;
      }
      else
      {
        /* Disable MMC clock. */
        HCC_SDIO_CLKCR &= ~HCC_SDIO_CLKCR_EN;
        p_dsc->initok = 0u;
      }
    }


    /* If at this point initok is 0, then we can not communicate with the card
       so we treat it as not connected. */
    if ( !p_dsc->initok )
    {
      state = F_ST_MISSING;
    }
  }

  oal_mutex_put( &mutex );
  return state;
} /* mmcsd_getstatus */


/*****************************************************************************
 * Name:
 *    mmcsd_getphy
 * In:
 *    driver - driver structure
 *    phy - this structure has to be filled with physical information
 * Out:
 *    MMCSD_MO_ERROR           - finished ok.
 *    MMCSD_ERR_NOTINITIALIZED - card is not initialized.
 *
 * Description:
 *    Determinate flash card physicals.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_getphy ( F_DRIVER * driver, F_PHY * phy )
{
  t_mmcsd_dsc * p_dsc;
  int           ret;

  oal_mutex_get( &mutex );
  p_dsc = &a_mmcsd_dsc[driver->user_data];
  if ( p_dsc->initok == 0u )
  {
    ret = MMCSD_ERR_NOTINITIALIZED;
  }
  else
  {
    if ( phy != NULL )
    {
      phy->number_of_cylinders = 0;
      phy->sector_per_track = 63;
      phy->number_of_heads = 255;
      phy->number_of_sectors = p_dsc->n_sectors;
      phy->media_descriptor = 0xf0;
      phy->bytes_per_sector = SECTOR_SIZE;
    }

    ret = MMCSD_NO_ERROR;
  }

  oal_mutex_put( &mutex );
  return ret;
} /* mmcsd_getphy */


/*****************************************************************************
 * Name:
 *    mmc_release
 * In:
 *    driver - pointer to driver to be released
 * Out:
 *    n/a
 *
 * Description:
 *    Release specified driver.
 *
 * Assumptions:
 *
 *****************************************************************************/
static void mmcsd_release ( F_DRIVER * driver )
{
  (void)driver;
  oal_mutex_get( &mutex );

  if ( !initted )
  {
    oal_mutex_put( &mutex );
  }
  else
  {
    dma_stop_transfer( MMCSD_DMA_ID, 1 );

    HCC_SDIO_CMD = 0;
    HCC_SDIO_ARG = 0;
    HCC_SDIO_DCTRL = 0;
    HCC_SDIO_DLEN = 0;
    HCC_SDIO_ICR = 0xffffffff;

    /* Stop MMC bus clock. */
    HCC_SDIO_CLKCR = 0;

    oal_task_sleep( 1 );

    HCC_SDIO_POWER = 0;

    hcc_mem_free( HCC_MEM_DEFAULT, mmcsd_dma_buf );
    mmcsd_dma_buf = NULL;

    /* Turn off MMC card power. */
    mmcsd_hw_power( 0 );

    initted = 0u;
    oal_mutex_put( &mutex );
    (void)oal_mutex_delete( &mutex );
  }
} /* mmcsd_release */


/*****************************************************************************
 * Name:
 *    mmcsd_writesector
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start.
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting a datablock from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_writesector ( F_DRIVER * driver, void * data, unsigned long sector )
{
  int  rc;

  oal_mutex_get( &mutex );

  rc = mmcsd_write( driver, data, sector, 1 );

  oal_mutex_put( &mutex );

  return rc;
} /* mmcsd_writesector */


/*****************************************************************************
 * Name:
 *    mmcsd_writemultiplesector
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start.
 *    cnt    - number of sectors
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting a datablock from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_writemultiplesector ( F_DRIVER * driver, void * data, unsigned long sector, int cnt )
{
  int  rc;

  oal_mutex_get( &mutex );
  rc = MMCSD_NO_ERROR;

  while ( cnt && ( MMCSD_NO_ERROR == rc ) )
  {
    int  chunk_size;

    if ( ( (uint32_t)data & (uint32_t)0x3 ) )     /* buffer is not well-aligned */
    {
      chunk_size = MMCSD_DMA_MAX_TR_SIZE >> 9;
      if ( chunk_size > cnt )
      {
        chunk_size = cnt;
      }
    }
    else /* buffer is well-aligned for DMA */
    {
      chunk_size = cnt;
    }

    rc = mmcsd_write( driver, data, sector, chunk_size );

    cnt -= chunk_size;
    sector += chunk_size;
    data = (void *)( ( (uint8_t *)data ) + ( chunk_size << 9 ) );
  } /* while( cnt ... ) */

  oal_mutex_put( &mutex );
  return rc;
} /* mmcsd_writemultiplesector */


/*****************************************************************************
 * Name:
 *    wait_busy
 * In:
 *    uid - SDIO unit ID
 * Out:
 *    MMCSD_NO_ERROR if no error was found and the card is
 *    ready to accept data
 *
 * Description:
 *    waits for the card to get out of busy - we don't have a direct
 *    method for checking the busy signal.
 *****************************************************************************/
static int wait_busy ( uint32_t uid )
{
  t_mmcsd_dsc * p_dsc;
  int           ret;

  ret = MMCSD_NO_ERROR;
  p_dsc = &a_mmcsd_dsc[uid];
  do
  {
    if ( mmcsd_cmd( uid, SEND_STATUS, p_dsc->rca, p_dsc->p_resp ) != MMCSD_NO_ERROR )
    {
      ret = MMCSD_ERR_CMD;
      break;
    }
  }
  while ( !( p_dsc->p_resp[0] & CARD_ST_READY_FOR_DATA ) );

  if ( ( ( p_dsc->p_resp[0] & CARD_ST_MASK ) != CARD_ST_TRAN )
      && ( ( p_dsc->p_resp[0] & CARD_ST_MASK ) != CARD_ST_PRG ) )
  {
    p_dsc->initok = 0u;
    ret = MMCSD_ERR_CMD;
  }

  return ret;
} /* wait_busy( ) */


/*****************************************************************************
 * Name:
 *    mmcsd_write_block
 * In:
 *    uid - SDIO unit ID
 *    p_src - where to take data words from
 *    blen - block length is 2^blen
 *    dlen - number of BYTES to write
 * Out:
 *    MMCSD_NO_ERROR - if successful
 *    other if any error
 *
 * Description:
 *    send out data to tha card
 *
 * Assumptions:
 *    the command phase has alreday been completed
 *
 *****************************************************************************/
static t_mmcsd_ret mmcsd_write_block ( uint32_t uid, uint32_t * p_src, uint32_t blen, uint32_t dlen )
{
  t_mmcsd_dsc * p_dsc;
  int           rc;

  rc = MMCSD_NO_ERROR;
  p_dsc = &a_mmcsd_dsc[uid];
  memory_dsc.addr = (void *)p_src;

  HCC_SDIO_DTIMER = p_dsc->wnac;
  HCC_SDIO_DLEN = dlen;
  if ( blen > 0u )
  {
    HCC_SDIO_DCTRL = ( blen << 4 );
  }
  else
  {
    HCC_SDIO_DCTRL = ( 0u << 4 ) | HCC_MCIDATACTRL_STREAM;
  }

  if ( dma_start_transfer( MMCSD_DMA_ID, (dma_periph_info_t *)&memory_dsc
                          , (dma_periph_info_t *)&mmcsd_dma_dsc, dlen, DMA_FW_MP_P ) )
  {
    rc = MMCSD_ERR_WRITE;
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    HCC_SDIO_DCTRL |= HCC_MCIDATACTRL_DMAEN | HCC_MCIDATACTRL_ENABLE;

    while ( ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_BUSY
             || ( HCC_SDIO_STA & HCC_MCISTATUS_DATAEND ) == 0 )
           && ( HCC_SDIO_STA & HCC_MCISTATUS_TXERRORS ) == 0 )
    {
    }

    HCC_SDIO_DCTRL &= ~HCC_MCIDATACTRL_ENABLE;

    /* Check outcome. */
    if ( ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_ERROR )
        || ( HCC_SDIO_STA & HCC_MCISTATUS_TXERRORS ) )
    {
      HCC_SDIO_DCTRL = 0;
      dma_stop_transfer( MMCSD_DMA_ID, 1 );
      rc = MMCSD_ERR_WRITE;
    }
  } /* if( rc == MMCSD_NO_ERROR ) */

  return rc;
} /* mmcsd_write_block */


/*****************************************************************************
 * Name:
 *    mmcsd_write_words
 * In:
 *    uid - SDIO unit ID
 *    cmd - MMC/SD command code to send 1st
 *    arg - argument of MMC/SD command
 *    p_src - where to take data words from
 *    blen - block length is 2^blen. If blen==0 stream mode is selected.
 *    dlen - number of BYTES to write
 * Out:
 *    MMCSD_NO_ERROR - if successful
 *    other if any error
 *
 * Description:
 *    Similar to mmcsd_write() but it is possible to start the data transfer
 *    with a different command. Also it is possible to select block mode or
 *    stream mode (see blen).
 *
 * Assumptions:
 *    the card has come out of busy
 *
 *****************************************************************************/
t_mmcsd_ret mmcsd_write_words ( uint32_t uid, uint8_t cmd, uint32_t arg, uint32_t * p_src, uint32_t blen, uint32_t dlen )
{
  t_mmcsd_ret  ret;

  ret = mmcsd_cmd( uid, cmd, arg, NULL );
  if ( ret == MMCSD_NO_ERROR )
  {
    ret = mmcsd_write_block( uid, p_src, blen, dlen );
  }

  return ret;
} /* mmcsd_write_words */


/*****************************************************************************
 * Name:
 *    mmcsd_write
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start.
 *    cnt    - number of sectors to write
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting a datablock from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_write ( F_DRIVER * driver, void * data, unsigned long sector, int cnt )
{
  uint32_t      uid, dlen, cmd, arg;
  t_mmcsd_dsc * p_dsc;
  int           rc;
  uint8_t       multi;

  rc = MMCSD_NO_ERROR;
  uid = driver->user_data;
  p_dsc = &a_mmcsd_dsc[uid];
  multi = 0;

  HCC_SDIO_DCTRL = 0;
  dlen = 0u;

  /* card missing */
  if ( !mmcsd_hw_get_cd() )
  {
    p_dsc->initok = 0;
    rc = MMCSD_ERR_NOTPLUGGED;
  }

  /* card is write protected */
  if ( mmcsd_hw_get_wp() )
  {
    rc = MMCSD_ERR_WRITEPROTECT;
  }

  /* card is not in the right state */
  if ( !p_dsc->initok )
  {
    rc = MMCSD_ERR_NOTINITIALIZED;
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    /* Check if we can use multisector write. */
    multi = ( cnt > 1 );

    while ( HCC_SDIO_STA & HCC_MCISTATUS_CMDACTIVE )
    {
      HCC_SDIO_CMD = 0;
    }

    /* Configure next block write command. */
    if ( multi )
    {
      cmd = WRITE_MULTIPLE_BLOCK;
      dlen = cnt << 9;              /* cnt*512 */
    }
    else
    {
      cmd = WRITE_BLOCK;
      dlen = 512;
    }

    if ( p_dsc->sector_mode == 0u )
    {
      arg = sector << 9;
    }
    else
    {
      arg = sector;
    }

    if ( mmcsd_cmd( uid, cmd, arg, NULL ) != MMCSD_NO_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }

    if ( HCC_SDIO_RESP1 & CARD_ST_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }
  } /* if( rc == MMCSD_NO_ERROR ) */

  if ( rc == MMCSD_NO_ERROR )
  {
    if ( ( (uint32_t)data & (uint32_t)0x3 ) )     /* buffer is not well-aligned */
    {
      psp_memcpy( mmcsd_dma_buf, data, dlen );

      /* write from internal buffer */
      rc = mmcsd_write_block( uid, mmcsd_dma_buf, 9u, dlen );
    }
    else
    {
      /* write directly from user buffer */
      rc = mmcsd_write_block( uid, data, 9u, dlen );
    }
  }

  if ( multi && ( rc == MMCSD_NO_ERROR ) )
  {
    if ( mmcsd_cmd( uid, STOP_TRANS, 0u, NULL ) != MMCSD_NO_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }

    /* Check outcome. */
    if ( ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_ERROR )
        || ( HCC_SDIO_STA & HCC_MCISTATUS_TXERRORS ) )
    {
      HCC_SDIO_DCTRL = 0;
      dma_stop_transfer( MMCSD_DMA_ID, 1 );
      rc = MMCSD_ERR_CMD;
    }
  } /* if( multi ... ) */

  /* wait for end */
  if ( rc == MMCSD_NO_ERROR )
  {
    if ( wait_busy( uid ) != MMCSD_NO_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }
  }

  /* clear errors before return */
  HCC_SDIO_ICR = (uint32_t)0xFFFFFFFF;

  return rc;
}     /* mmcsd_write */


/*****************************************************************************
 * Name:
 *    mmcsd_readsector
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start read card.
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting a datablock from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_readsector ( F_DRIVER * driver, void * data, unsigned long sector )
{
  int  rc;

  oal_mutex_get( &mutex );

  rc = mmcsd_read( driver, data, sector, 1 );

  oal_mutex_put( &mutex );

  return rc;
} /* mmcsd_readsector */


/*****************************************************************************
 * Name:
 *    mmcsd_readmultiplesector
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start read card.
 *    cnt    - number of setcors to be read
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting datablocks from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_readmultiplesector ( F_DRIVER * driver, void * data, unsigned long sector, int cnt )
{
  int  rc;
  int  chunk_size;

  oal_mutex_get( &mutex );
  rc = MMCSD_NO_ERROR;

  while ( cnt && ( MMCSD_NO_ERROR == rc ) )
  {
    if ( ( (uint32_t)data & (uint32_t)0x3 ) )     /* buffer is not well-aligned */
    {
      chunk_size = MMCSD_DMA_MAX_TR_SIZE >> 9;
      if ( chunk_size > cnt )
      {
        chunk_size = cnt;
      }
    }
    else /* buffer is well-aligned for DMA */
    {
      chunk_size = cnt;
    }

    rc = mmcsd_read( driver, data, sector, chunk_size );

    cnt -= chunk_size;
    sector += chunk_size;
    chunk_size <<= 9;
    data = (void *)( ( (uint8_t *)data ) + chunk_size );
  } /* while( cnt ... ) */

  oal_mutex_put( &mutex );
  return rc;
} /* mmcsd_readmultiplesector */


/*****************************************************************************
 * Name:
 *    mmcsd_read_block
 * In:
 *    uid - SDIO unit ID
 *    p_dst - where to put data words
 *    blen - block length is 2^blen
 *    dlen - number of BYTES to read
 * Out:
 *    MMCSD_NO_ERROR - if successful
 *    other if any error
 *
 * Description:
 *    read data from the card
 *
 * Assumptions:
 *    the command phase has alreday been completed
 *
 *****************************************************************************/
static t_mmcsd_ret mmcsd_read_block ( uint32_t uid, uint32_t * p_dst, uint32_t blen, uint32_t dlen )
{
  t_mmcsd_dsc * p_dsc;
  int           rc;

  rc = MMCSD_NO_ERROR;
  p_dsc = &a_mmcsd_dsc[uid];
  memory_dsc.addr = (void *)p_dst;


  /* We add 50 to nac because we start data channel before command channel
     is started. nac is counted from the end of the command so we need to add
     at least 48+2 bit times to the timeout. */
  HCC_SDIO_DTIMER = p_dsc->nac + 50u;
  HCC_SDIO_DLEN = dlen;

  if ( blen > 0u )
  {
    HCC_SDIO_DCTRL = ( blen << 4 ) | HCC_MCIDATACTRL_FROM_CARD;
  }
  else
  {
    HCC_SDIO_DCTRL = ( 0u << 4 ) | HCC_MCIDATACTRL_STREAM | HCC_MCIDATACTRL_FROM_CARD;
  }

  if ( dma_start_transfer( MMCSD_DMA_ID, (dma_periph_info_t *)&memory_dsc
                          , (dma_periph_info_t *)&mmcsd_dma_dsc, dlen, DMA_FW_PM_P ) )
  {
    rc = MMCSD_ERR_CMD;
  }

  if ( rc == MMCSD_NO_ERROR )
  {
    HCC_SDIO_DCTRL |= HCC_MCIDATACTRL_DMAEN | HCC_MCIDATACTRL_ENABLE;

    while ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_BUSY
           && ( HCC_SDIO_STA & ( HCC_MCISTATUS_RXERRORS | HCC_MCISTATUS_CMDTIMEOUT ) ) == 0 )
    {
    }

    while ( ( HCC_SDIO_STA & ( HCC_MCISTATUS_RXERRORS | HCC_MCISTATUS_CMDTIMEOUT
                              | HCC_MCISTATUS_DATAEND ) ) == 0u )
    {
    }

    HCC_SDIO_DCTRL &= ~HCC_MCIDATACTRL_ENABLE;
    if ( ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_ERROR )
        || ( HCC_SDIO_STA & ( HCC_MCISTATUS_RXERRORS | 0x3f ) ) )
    {
      rc = MMCSD_ERR_CMD;
    }
  } /* if( rc == MMCSD_NO_ERROR ) */

  return rc;
} /* mmcsd_read_block */


/*****************************************************************************
 * Name:
 *    mmcsd_read_words
 * In:
 *    uid - SDIO unit ID
 *    cmd - MMC/SD command to send out
 *    arg - argument of MMC/SD command
 *    p_dst - where to put data words
 *    blen - block length is 2^blen. If blen==0 stream mode is selected.
 *    dlen - number of BYTES to write
 * Out:
 *    MMCSD_NO_ERROR - if successful
 *    other if any error
 *
 * Description:
 *    Similar to mmcsd_read() but it is possible to start the data transfer
 *    with a different command. Also it is possible to select block mode or
 *    stream mode (see blen).
 *
 * Assumptions:
 *    the card has come out of busy
 *
 *****************************************************************************/
t_mmcsd_ret mmcsd_read_words ( uint32_t uid, uint8_t cmd, uint32_t arg, uint32_t * p_dst, uint32_t blen, uint32_t dlen )
{
  t_mmcsd_ret  ret;

  ret = mmcsd_cmd( uid, cmd, arg, NULL );
  if ( ret == MMCSD_NO_ERROR )
  {
    ret = mmcsd_read_block( uid, p_dst, blen, dlen );
  }

  return ret;
} /* mmcsd_read_words */


/*****************************************************************************
 * Name:
 *    mmcsd_read
 * In:
 *    driver - driver structure
 *    data   - pointer where to store received data (512bytes)
 *    sector - sector number where to start read card.
 *    cnt    - number of setcors to be read
 * Out:
 *    0 - if successful
 *    other if any error (crc,timeouts)
 *
 * Description:
 *    Getting datablocks from the card.
 *
 * Assumptions:
 *
 *****************************************************************************/
static int mmcsd_read ( F_DRIVER * driver, void * data, unsigned long sector, int cnt )
{
  uint32_t      uid, cmd, arg, dlen;
  t_mmcsd_dsc * p_dsc;
  int           rc;
  uint8_t       multi;

  rc = MMCSD_NO_ERROR;
  uid = driver->user_data;
  p_dsc = &a_mmcsd_dsc[uid];

  if ( !mmcsd_hw_get_cd() )
  {
    p_dsc->initok = 0u;
    rc = MMCSD_ERR_NOTPLUGGED;
  }

  if ( !p_dsc->initok )
  {
    rc = MMCSD_ERR_NOTINITIALIZED;
  }

  multi = ( cnt > 1 );

  HCC_SDIO_DCTRL = 0;
  HCC_SDIO_DLEN = 0;

  if ( rc == MMCSD_NO_ERROR )
  {
    if ( multi )
    {
      cmd = READ_MULTIPLE_BLOCK;
      dlen = cnt << 9;              /* cnt*512 */
    }
    else
    {
      cmd = READ_BLOCK;
      dlen = 512u;
    }

    if ( p_dsc->sector_mode == 0u )
    {
      arg = sector << 9;
    }
    else
    {
      arg = sector;
    }

    if ( mmcsd_cmd( uid, cmd, arg, NULL ) != MMCSD_NO_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }

    if ( HCC_SDIO_RESP1 & CARD_ST_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }
  } /* if( rc == MMCSD_NO_ERROR ) */

  if ( rc == MMCSD_NO_ERROR )
  {
    if ( ( (uint32_t)data & (uint32_t)0x3 ) )     /* buffer not well-aligned? */
    {
      /* read to internal buffer */
      rc = mmcsd_read_block( uid, mmcsd_dma_buf, 9u, dlen );

      if ( rc == MMCSD_NO_ERROR )
      {
        /* copy data from internal buffer to user buffer */
        psp_memcpy( data, mmcsd_dma_buf, dlen );
      }
    }
    else
    {
      /* read directly to user buffer */
      rc = mmcsd_read_block( uid, data, 9u, dlen );
    }
  }

  if ( multi && ( rc == MMCSD_NO_ERROR ) )
  {
    if ( mmcsd_cmd( uid, STOP_TRANS, 0u, NULL ) != MMCSD_NO_ERROR )
    {
      rc = MMCSD_ERR_CMD;
    }

    /* Check outcome. */
    if ( ( dma_get_status( MMCSD_DMA_ID ) == DMA_CHNST_ERROR )
        || ( HCC_SDIO_STA & HCC_MCISTATUS_RXERRORS ) )
    {
      HCC_SDIO_DCTRL = 0;
      dma_stop_transfer( MMCSD_DMA_ID, 1 );
      rc = MMCSD_ERR_CMD;
    }
  } /* if( multi ... ) */

  /* clear errors before return */
  HCC_SDIO_ICR = (uint32_t)0xFFFFFFFF;

  return rc;
}     /* mmcsd_read */


/*************************************************************************
 * Function name : uint32_t get_resp_bits( uint32_t *p_csd, uint8_t start, uint8_t len )
 *
 * inputs:
 *     p_csd     : address of mmcsd_dsc.CSD array
 *     st        : start bit (max. 127)
 *     len       : length of data needed in bits
 *
 * returns       : decoded value
 *
 * Description   : gets specified bits from bitspace *p_resp
 *                 bits described in MMC specification. (e.g. CSD_STRUCTURE: st=126, len=2)
 **************************************************************************/
uint32_t mmcsd_get_resp_bits ( uint32_t * p_resp, uint8_t start, uint8_t len )
{
  uint32_t  dst, tmp, t_left, t_act;

  dst = 0;

  tmp = 127 - ( start + len - 1 );
  p_resp += ( tmp >> 5 );
  tmp &= 31;
  t_left = 32 - tmp;

  t_act = *p_resp++;
  for ( ; tmp ; tmp-- )
  {
    t_act <<= 1;
  }

  while ( len )
  {
    dst <<= 1;
    if ( t_left == 0 )
    {
      t_left = 32;
      t_act = *p_resp++;
    }

    if ( t_act & 0x80000000 )
    {
      dst |= 1;
    }

    t_act <<= 1;
    --t_left;
    --len;
  }

  return dst;
} /* get_resp_bits */


/*****************************************************************************
 * Name:
 *    mmcsd_initfunc
 * In:
 *    driver_param - identifier for device identification (not used)
 * Out:
 *    F_DRIVER* - pointer to allocated driver descriptor.
 *
 * Description:
 *    Allocate and initialize new driver for specified device.
 *
 * Assumptions:
 *
 *****************************************************************************/
F_DRIVER * mmcsd_initfunc ( unsigned long driver_param )
{
  F_DRIVER * ret;

  ret = NULL;
  if ( driver_param == 0u )
  {
    if ( !initted )
    {
      mmcsd_hw_init();
      dma_init();
      mmcsd_dma_buf = hcc_mem_alloc( HCC_MEM_DEFAULT, MMCSD_DMA_MAX_TR_SIZE, 32 );
      if ( mmcsd_dma_buf != NULL )
      {
        if ( oal_mutex_create( &mutex ) == OAL_SUCCESS )
        {
          a_mmcsd_dsc[0].initok = 0u;
          initted = 1u;
        }
        else
        {
          hcc_mem_free( HCC_MEM_DEFAULT, mmcsd_dma_buf );
          mmcsd_dma_buf = NULL;
        }
      }
    }

    if ( initted )
    {
      ret = &mmcsd_drv;
      mmcsd_drv.user_data = 0u;
      a_mmcsd_dsc[0].p_resp = (uint32_t *)mmcsd_dma_buf;

      /* Power on card. */
      HCC_SDIO_POWER = HCC_MCIPOWER_PWR_UP;
      mmcsd_hw_power( 1 );
      oal_task_sleep( 1 );  /* delay between power up stages */
      HCC_SDIO_POWER = HCC_MCIPOWER_PWR_ON;
      HCC_SDIO_ICR = (uint32_t)0xFFFFFFFF;

      /* Fill driver descriptor. */
      mmcsd_drv.readsector = mmcsd_readsector;
      mmcsd_drv.writesector = mmcsd_writesector;
      mmcsd_drv.readmultiplesector = mmcsd_readmultiplesector;
      mmcsd_drv.writemultiplesector = mmcsd_writemultiplesector;
      mmcsd_drv.getstatus = mmcsd_getstatus;
      mmcsd_drv.getphy = mmcsd_getphy;
      mmcsd_drv.release = mmcsd_release;
    } /* if( initted ) */
  }   /* if( driver_param == 0u ) */

  return ret;
} /* mmcsd_initfunc */

