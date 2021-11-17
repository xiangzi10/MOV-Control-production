/***************************************************************************
 *
 *            Copyright (c) 2009-2015 by HCC Embedded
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
#include "../../../psp/target/usbh_synopsys_otg/psp_usbh_synopsys_otg.h"
#include "../../../psp/include/psp_string.h"
#include "../../../config/config_usbh_synopsys_otg.h"
#include "usbh_synopsys_otg_hub.h"
#include "../common/usb_host.h"
#include "../../../oal/oal_task.h"
#include "../../../oal/oal_event.h"
#include "../../../oal/oal_mutex.h"
#include "../../../oal/oal_isr.h"
#include "usbh_synopsys_otg.h"
#include "usbh_synopsys_otg_hc.h"

#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif
#include "../../../version/ver_psp_usbh_synopsys_otg.h"
#if VER_PSP_USBH_SYNOPSYS_OTG_MAJOR != 5
 #error Incompatible PSP_USBH_SYNOPSYS version number!
#endif
#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif

#define MAX_RETRIES          3

/* timeout in ms for channel response, if no response within this time then treat transfer as erroneous */
#define CHANNEL_TIMEOUT_FSLS 100
#define CHANNEL_TIMEOUT_HS   ( CHANNEL_TIMEOUT_FSLS * 8 )
#define CHANNEL_NYET_RETRY   1

#define TR_REMOVE_TIMEOUT    200
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
 #define FRAME_CNT_MAX       0x3fffu
#endif

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )

/* FS transfer task will wake up itself with this period */
 #define FS_TRANSFER_TASK_SLEEP         100
#else
 #define FS_TRANSFER_TASK_SLEEP         OAL_WAIT_FOREVER
#endif

/* number of channels available for transfers */
#define TRANSFER_CHANNELS               1

/* Minimum poll interval for interrupt endpoints */
#define MIN_INTERVAL_MS                 10 /* in [msec] units */
#define MIN_INTERVAL_125US              80 /* in [125usec] units */

#define ISO_BASE                        0
#define INT_BASE                        MAX_ISO_TRANSFERS
#define NP_BASE                         ( INT_BASE + MAX_INT_TRANSFERS )


#define CONTROL_EP                      ( MAX_DEVICE + 1 )
#define TOTAL_EP                        ( CONTROL_EP + MAX_EP )
#define TOTAL_TRANSFERS                 ( MAX_NP_TRANSFERS + MAX_INT_TRANSFERS + MAX_ISO_TRANSFERS )

#define TR_ST_STOPPED                   0
#define TR_ST_WAITING                   1
#define TR_ST_RUNNING                   2

#define SCHED_INT_OFF                   0
#define SCHED_INT_ON                    1

#define SYNOPSYS_UH_EVENT_TRANSFER_FLAG 1

#if HCC_MEM_ALLOW_DATA_CACHE
 #define SYNOPSYS_UH_MEM_HDL            HCC_MEM_UNCACHED
#else
 #define SYNOPSYS_UH_MEM_HDL            HCC_MEM_DEFAULT
#endif

#define AED_WITH_SPLIT                  ( unit == SYNOPSYS_UH_IDX_HS ) && aed->td.split

#if (SYNOPSYS_UH_FS_USED)
OAL_TASK_DSC( "USBH_SYNOPSYS_UH_TRANSFER_FS"
             , synopsys_uh_transfer_task_fs
             , OAL_HIGHEST_PRIORITY
             , SYNOPSYS_UH_TRANSFER_TASK_STACK_SIZE );
#endif

#if (SYNOPSYS_UH_HS_USED)
OAL_TASK_DSC( "USBH_SYNOPSYS_UH_TRANSFER_HS"
             , synopsys_uh_transfer_task_hs
             , OAL_HIGHEST_PRIORITY
             , SYNOPSYS_UH_TRANSFER_TASK_STACK_SIZE );
#endif


/* FIFO */
typedef struct
{
  uint8_t  r, w;
  void   * ptr[TOTAL_EP];
} t_fifo;

typedef enum
{
  SPLIT_IDLE           = 1
  , SPLIT_WAIT_START_ACK = 101
  , SPLIT_START_ACK_OK   = 201
  , SPLIT_WAIT_CPLT_ACK  = 301
  , SPLIT_CPLT_ACK_OK    = 401
  , SPLIT_DISCONN        = 501
  , SPLIT_NYET_RETRY     = 601
  , SPLIT_STALLED        = 701
} t_split_status;

/* transfer descriptor */
typedef struct
{
  uint8_t   ch;         /* transfer channel */
  uint8_t   ppos;       /* pending position */

  uint8_t   dir;        /* current direction */
  uint8_t   retry;      /* no. retries */
  uint8_t   nak;        /* last transfer was NAK-ed */
  uint16_t  ch_timeout; /* channel timeout */
  uint32_t  timeout;    /* timeout */

  uint16_t  npkt;
  uint32_t  tsize;      /* transfer size */
  uint32_t  cframe;     /* current frame */

#if ( SYNOPSYS_UH_HS_USED && ( FORCE_FSLS_ON_HS == 0 ) )
  uint8_t         split; /* SPLIT transaction */
  t_split_status  split_st;
  uint8_t         split_int_wait;
#endif

  volatile int  rc;     /* transfer completion code */

  uint32_t      hcchar; /* HCCHAR register value */
  uint32_t      hctsiz; /* HCTSIZE register value */
} t_td;


/* endpoint descriptor */
typedef struct
{
  uint8_t           used; /* used entry */

  uint8_t           daddr;    /* device address */
  uint8_t           ep;       /* endpoint address */
  uint8_t           type;     /* endpoint type */
  uint8_t           dir;      /* direction */
  uint16_t          psize;    /* packet size */
  uint32_t          interval; /* poll interval */

  uint8_t           speed;     /* speed */
  uint8_t           hub_daddr; /* HUB address */
  uint8_t           hub_prt;   /* HUB port */
  uint8_t           hub_speed; /* HUB speed */

  uint32_t          nframe; /* no. frames till next transfer - for INT endpoints */
  uint8_t           pid;    /* current PID value */

  t_usbh_transfer * uht; /* transfer */
  t_td              td;  /* current transfer - describes the channel */
} t_ed;


/* UHT driver area */
typedef struct
{
  volatile uint32_t  state; /* state of the transfer */
  t_usbh_transfer  * nuht;  /* next uht - for ISO transfers */
} t_uht_da;

/************************************************************************************************************************/
/********************************************** Local variables *********************************************************/
/************************************************************************************************************************/

static t_ed           ed[SYNOPSYS_UH_HC_COUNT][TOTAL_EP];                /* endpoint descriptor */
static t_ed         * ch_ed[SYNOPSYS_UH_HC_COUNT][TRANSFER_CHANNELS];    /* channel to ed */
static t_ed         * pending_ed[SYNOPSYS_UH_HC_COUNT][TOTAL_TRANSFERS]; /* pending ED list (NP/ISO/INT) */
static unsigned int   np_pending_ed_cnt[SYNOPSYS_UH_HC_COUNT];           /* non periodic pending ED count */
static t_fifo         c_uht[SYNOPSYS_UH_HC_COUNT];                       /* completed UHT */

static oal_task_t     synopsys_uh_task_transfer[SYNOPSYS_UH_HC_COUNT];
#ifdef DEBUG_
oal_task_id_t  synopsys_uh_transfer_task_id[SYNOPSYS_UH_HC_COUNT];
#else
static oal_task_id_t  synopsys_uh_transfer_task_id[SYNOPSYS_UH_HC_COUNT];
#endif
static oal_isr_id_t   synopsys_uh_isr_id[SYNOPSYS_UH_HC_COUNT];

/***** mutexes and events *****/
static oal_mutex_t  synopsys_uh_mutex[SYNOPSYS_UH_HC_COUNT];
static oal_event_t  synopsys_uh_event[SYNOPSYS_UH_HC_COUNT];

const uint32_t      synopsys_base_addr[] =
{
#if (SYNOPSYS_UH_FS_USED)
  SYNOPSYS_UH_BASE_ADDRESS_FS,
#endif
#if (SYNOPSYS_UH_HS_USED)
  SYNOPSYS_UH_BASE_ADDRESS_HS
#endif
};

uint32_t        np_ft_remain[SYNOPSYS_UH_HC_COUNT];

static uint8_t  synopsys_uh_disconn[SYNOPSYS_UH_HC_COUNT];  /* to registrate that the device has been disconnected from the port */

/************************************************************************************************************************/

static void _synopsys_uh_transfer_start ( t_usbh_unit_id unit, t_ed * aed, uint8_t ch );
static void _synopsys_uh_transfer_init ( t_usbh_unit_id unit, t_ed * aed );
static void synopsys_uh_isr_handler ( t_usbh_unit_id unit );

static uint32_t synopsys_get_hfnum ( t_usbh_unit_id unit );

void usbh_synopsys_uh_transfer_task ( t_usbh_unit_id unit );

/************************************************************************************************************************/

static uint32_t synopsys_get_hfnum ( t_usbh_unit_id unit )
{
  uint32_t  hfnum_value;

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    /* This will fill FTREM field, too, which will be untouched. */
    hfnum_value = HCC_OTG_HFNUM( BASE );

    /* Get frame number from external counter */
    HCC_W( hfnum_value, FRNUM, synopsys_uh_hw_get_ms( unit ) );
  }
  else
#endif
  {
    /* Get frame number from internal frame counter */
    hfnum_value = HCC_OTG_HFNUM( BASE );
  }

  return hfnum_value;
} /* synopsys_get_hfnum */


/*
** Push to FIFO
** Write can't overwrite unread data because these functions are used for completed transfers
** and it can't have more elements than TOTAL_EP (if RTOS is used transfer task is always
** the highest priority, so another transfer can't be started before handling the completed transfer)
*/
static void _synopsys_uh_push ( t_fifo * fifo, void * ptr )
{
  fifo->ptr[fifo->w] = ptr;
  if ( ++fifo->w == TOTAL_EP )
  {
    fifo->w = 0;
  }
}


/*
** Pop from FIFO
*/
static void * _synopsys_uh_pop ( t_fifo * fifo )
{
  void * ptr = fifo->ptr[fifo->r];

  if ( ptr )
  {
    fifo->ptr[fifo->r] = NULL;
    if ( ++fifo->r == TOTAL_EP )
    {
      fifo->r = 0;
    }
  }

  return ptr;
}


/*
** Free channel - set waiting state for the belonging transfer
*/
static int _synopsys_uh_free_channel ( t_usbh_unit_id unit, uint8_t ch )
{
  ch_ed[unit][ch]->td.ch = (uint8_t)USBH_INVALID;
  ( (t_uht_da *)ch_ed[unit][ch]->uht->hc_area )->state = TR_ST_WAITING; /* put transfer to waiting state */
  ch_ed[unit][ch] = NULL;                                               /* free channel */
  HCC_Cb( HCC_OTG_HAINTMSK( BASE ), ch );                               /* disable interrupt generation for channel */
  HCC_OTG_HCCHAR( BASE, ch ) = 0;

  return 0;
}


/*
** Remove transfer
** Input: ch - channel
*/
static void _synopsys_uh_remove_transfer ( t_usbh_unit_id unit, uint8_t ch, uint8_t push )
{
  t_ed            * aed = ch_ed[unit][ch];
  t_usbh_transfer * uht = aed->uht;
  uint32_t          timeout;
  uint32_t          hcint_reg;

  if ( ( HCC_OTG_HCCHAR( BASE, ch ) & ( HCC_M( CHENA ) | HCC_M( CHDIS ) ) ) != ( HCC_M( CHENA ) | HCC_M( CHDIS ) ) )
  {
    if ( aed->td.dir == USBH_DIR_IN )
    {
      HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( RXFFLSH, 1 );           /* flush RxFIFO */

      timeout = 0u;
      while ( ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( RXFFLSH ) ) && ( timeout < TR_REMOVE_TIMEOUT ) )
      {
        oal_task_sleep( 1u );
        ++timeout;
      }
    }

    HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS ); /* disable channel */

    timeout = 0u;
    while ( ( timeout < TR_REMOVE_TIMEOUT )
           && ( ( ( HCC_OTG_HCINT( BASE, ch ) & HCC_M( CHH ) ) == 0 )
               || ( HCC_OTG_GINTSTS_HOST( BASE ) & HCC_M( RXFLVL ) ) ) ) /* wait till channel is disabled */
    {
      if ( ( HCC_OTG_GINTSTS_HOST( BASE ) & HCC_M( RXFLVL ) ) != 0u )
      {
        (void)HCC_OTG_GRXSTSP_HOST( BASE );
      }

      oal_task_sleep( 1u );
      ++timeout;
    }
  }

  hcint_reg = HCC_OTG_HCINT( BASE, ch );
  HCC_OTG_HCINT( BASE, ch ) = hcint_reg;          /* clear pending interrupts */
  if ( aed->td.dir != USBH_DIR_IN )
  {                                             /* flush TxFIFO */
    if ( aed->type == USBH_TYPE_ISO )
    {
      HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( TXFNUM, 1 ) | HCC_V( TXFFLSH, 1 );
    }
    else
    {
      HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( TXFFLSH, 1 );
    }

    timeout = 0u;
    while ( ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( TXFFLSH ) ) && ( timeout < TR_REMOVE_TIMEOUT ) )
    {
      oal_task_sleep( 1u );
      ++timeout;
    }
  }
  else
  {
    HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( RXFFLSH, 1 );           /* flush RxFIFO */

    timeout = 0u;
    while ( ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( RXFFLSH ) ) && ( timeout < TR_REMOVE_TIMEOUT ) )
    {
      oal_task_sleep( 1u );
      ++timeout;
    }
  }

  _synopsys_uh_free_channel( unit, ch );

  pending_ed[unit][aed->td.ppos] = NULL;                /* remove from pending list */
  if ( aed->td.ppos >= NP_BASE )
  {
    --np_pending_ed_cnt[unit];
  }

  uht->rc = USBH_ERR_REMOVED;                    /* stop transfer and mark it erroneous */
  aed->uht = NULL;

  if ( push )
  {
    _synopsys_uh_push( &c_uht[unit], uht );
  }
} /* _synopsys_uh_remove_transfer */


/*
** schedule transfers
*/
static unsigned int _synopsys_uh_schedule ( t_usbh_unit_id unit, unsigned int * np_pos )
{
  unsigned int  rc = 0;
  uint8_t       ch;
  unsigned int  pos = ISO_BASE;
  unsigned int  n;

  for ( ch = 0 ; ch_ed[unit][ch] && ch < TRANSFER_CHANNELS ; ch++ )
  {
  }

  if ( ch < TRANSFER_CHANNELS )
  {
    for ( n = 0 ; n < TOTAL_TRANSFERS && ch < TRANSFER_CHANNELS ; n++ )
    {
      if ( ( pending_ed[unit][pos] != NULL ) && ( pending_ed[unit][pos]->used == 0 ) )
      {
        pending_ed[unit][pos] = NULL;
      }

      if ( pending_ed[unit][pos] && ( pending_ed[unit][pos]->nframe == 0 )
          && ( pending_ed[unit][pos]->td.ch == (uint8_t)USBH_INVALID ) )
      {
        if ( ( (t_uht_da *)( pending_ed[unit][pos]->uht->hc_area ) )->state == TR_ST_WAITING )
        {
          for ( ; ch_ed[unit][ch] && ch < TRANSFER_CHANNELS ; ch++ )
          {
          }

          if ( ch == TRANSFER_CHANNELS )
          {
            break;                                      /* no more channels available */
          }

          if ( pending_ed[unit][pos]->td.nak == 0 )
          {
            _synopsys_uh_transfer_init( unit, pending_ed[unit][pos] );
          }
          else
          {
            pending_ed[unit][pos]->td.retry = MAX_RETRIES;
          }

          _synopsys_uh_transfer_start( unit, pending_ed[unit][pos], ch );
          ++rc;
          ++ch;
        }
      }

      /* get next pending position to check, periodic (ISO/INT) transfers are processed in order and */
      /* non-periodic transfers are processed as a ring buffer to equally distribute process time*/
      ++pos;
      if ( pos == MAX_ISO_TRANSFERS + MAX_INT_TRANSFERS )
      {
        pos = *np_pos;
      }

      if ( pos == TOTAL_TRANSFERS )
      {
        pos = NP_BASE;
      }
    }

    if ( pos >= NP_BASE )
    {
      *np_pos = pos;
    }
  }

  return rc;
} /* _synopsys_uh_schedule */

#if (SYNOPSYS_UH_FS_USED)
OAL_ISR_FN( synopsys_uh_isr_handler_fs )
{
  synopsys_uh_isr_handler( SYNOPSYS_UH_IDX_FS );
}
#endif

#if (SYNOPSYS_UH_HS_USED)
OAL_ISR_FN( synopsys_uh_isr_handler_hs )
{
  synopsys_uh_isr_handler( SYNOPSYS_UH_IDX_HS );
}
#endif

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )


/*
** Initiate SPLIT transaction
*/
static void synopsys_uh_initiate_split ( t_usbh_unit_id unit, t_ed * aed, uint8_t complete )
{
  HCC_OTG_HCSPLT( BASE, aed->td.ch ) = HCC_V( SPLITEN, 1u ) | HCC_V( COMPLSPLT, complete ) | HCC_V( XACTPOS, 3u )
                                       | HCC_V( HUBADDR, aed->hub_daddr ) | HCC_V( PRTADDR, aed->hub_prt );
  HCC_OTG_HCCHAR( BASE, aed->td.ch ) = aed->td.hcchar;

  return;
}
#endif


/*
** Synopsys USBH interrupt handler
*/
static void synopsys_uh_isr_handler ( t_usbh_unit_id unit )
{
  static unsigned int  np_pos = NP_BASE;    /* non-periodic position */
  static unsigned int  p_sched_n = 0;       /* periodic schedule required */

  t_ed               * aed;
  uint32_t             aframe;
  uint32_t             rframe;
  uint32_t             sts;
  uint8_t              se = 0;

  uint16_t             size;
  uint16_t             size_tr_rem;         /* remaining size in transfer */
  unsigned int         i;

  volatile int32_t     data;
  uint8_t            * data_u8;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
  uint8_t         handled = 0;
  static uint8_t  frame_used = 0;                /* to indicate that some transaction has been done in the current frame */
#endif

  sts = HCC_OTG_GINTSTS_HOST( BASE );

  rframe = synopsys_get_hfnum( unit );
  aframe = HCC_R( rframe, FRNUM );           /* get current frame number */
  rframe = HCC_R( rframe, FTREM );           /* get remaining time in the current frame */

  if ( sts & ( HCC_M( HPRTINT ) | HCC_M( WKUPINT ) ) )
  {
    synopsys_uh_hub_isr( unit );                  /* host port interrupt */

    if ( sts & HCC_M( WKUPINT ) )
    {
      HCC_OTG_GINTSTS_HOST( BASE ) = HCC_M( WKUPINT ); /* Clear WKUPINT */
    }
  }

  if ( synopsys_uh_connected( unit ) )
  {
    synopsys_uh_disconn[unit] = 0;
  }

  if ( ( synopsys_uh_disconn[unit] == 0 ) ) /* check if connected, unfortunately if a device is unplugged when */
  {                                         /* a transfer is active, channel will not indicate this. */
    /* SOF - check periodic list */
    if ( sts & HCC_M( SOF ) )
    {
      uint32_t      msk;
      uint8_t       ch;
      unsigned int  i;
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
      frame_used = 0;
#endif

      /* Go through PERIODIC transfers */
      for ( i = 0 ; i < MAX_ISO_TRANSFERS + MAX_INT_TRANSFERS ; i++ )
      {
        unsigned int  pos = ISO_BASE + i;
        aed = pending_ed[unit][pos];
        if ( aed )
        {
          {
            if ( aed->nframe && ( --aed->nframe == 0 ) )
            {
              /* needs to be executed in the current frame, so set odd/even execution accordingly */
              if ( aframe & 1 )
              {
                HCC_S( aed->td.hcchar, ODDFRM );
              }
              else
              {
                HCC_C( aed->td.hcchar, ODDFRM );
              }

              ++p_sched_n;                  /* increase no. periodic schedules required */
            }
          }

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
          if ( AED_WITH_SPLIT && aed->td.split_int_wait && ( SPLIT_DISCONN != aed->td.split_st ) )
          {
            /* This is a SPLIT INT transfer on which we have just got an ACK
               --> do a COMPLETE-SPLIT. */
            aed->td.split_int_wait = 0;

            /* initiate a COMPLETE-SPLIT transaction */
            synopsys_uh_initiate_split( unit, aed, 1 );

            frame_used = 1;
          }

#endif
        }
      }

#if ( ONE_NAK_PER_FRAME || ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) )
      for ( i = 0 ; i < MAX_NP_TRANSFERS ; i++ )
      {  /* go through non-periodic transfers and check if any needs to be scheduled */
        unsigned int  pos = NP_BASE + i;
        aed = pending_ed[unit][pos];
        if ( aed )
        {
 #if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
          if ( AED_WITH_SPLIT && ( SPLIT_NYET_RETRY == aed->td.split_st ) )
          {
            /* Go through NON-PERIODIC SPLIT transfers to check whether some of
               them is waiting for a successful COMPLETE-SPLIT ending (the
               previous response from the device was NYET) */
            if ( aed->td.nak == 0 )
            {
              /* This is a SPLIT transaction. Therefore, we can be sure that the
                 device we are communicating with is a FS/LS one behind a HS hub. */
              if ( aed->type != USBH_TYPE_INT )
              {
                aed->td.ch_timeout = CHANNEL_TIMEOUT_HS;  /* reset channel timeout */
              }
              else
              {
                aed->td.ch_timeout = CHANNEL_NYET_RETRY;  /* will be retried in the next frame */
              }

              /* initiate a COMPLETE-SPLIT transaction */
              synopsys_uh_initiate_split( unit, aed, 1 );

              frame_used = 1;
            }
          }

 #endif   /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */
 #if ( ONE_NAK_PER_FRAME )
          if ( aed->nframe && ( --aed->nframe == 0 ) )
          {
            /* needs to be executed in the current frame, so set odd/even execution accordingly */
            if ( aframe & 1 )
            {
              HCC_S( aed->td.hcchar, ODDFRM );
            }
            else
            {
              HCC_C( aed->td.hcchar, ODDFRM );
            }

            ++np_pending_ed_cnt[unit];                /* increase no. periodic schedules required */
          }

 #endif
        }
      }

#endif /* if ONE_NAK_PER_FRAME */

      /* check for timed out transfers - msk contains enabled channels */
      for ( msk = HCC_OTG_HAINTMSK( BASE ), ch = 0 ; msk ; msk >>= 1, ch++ )
      {
        aed = ch_ed[unit][ch];

        /* if transfer is active for this endpoint and timed out */
        if ( aed && aed->td.ch_timeout )
        {
          if ( --aed->td.ch_timeout == 0 )
          {
            /* disable channel and retry transfer - next will be a CHH interrupt that will retry
               the transfer or return with an error */
            if ( ( HCC_OTG_HCCHAR( BASE, ch ) & ( HCC_M( CHENA ) | HCC_M( CHDIS ) ) ) == ( HCC_M( CHENA ) | HCC_M( CHDIS ) ) )
            {
              HCC_OTG_HCCHAR( BASE, ch ) &= ~( HCC_M( CHENA ) | HCC_M( CHDIS ) );
            }

            HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS );
          }
        }
      }

      HCC_OTG_GINTSTS_HOST( BASE ) = HCC_V( SOF, 1 );                 /* clear SOF interrupt */
    }

    /* host channel interrupt */
    if ( sts & ( HCC_M( HCINT ) | HCC_M( RXFLVL ) ) )
    {
      uint8_t           hcint_check = 0;
      uint8_t           ch = 0;
      uint32_t          msk = HCC_OTG_HAINTMSK( BASE );
      uint32_t          cch = HCC_OTG_HAINT( BASE );
      uint32_t          hcint;
      uint32_t          stsr = 0;
      t_usbh_transfer * uht;
      int               rc;

      for ( ; ; )
      {
        if ( sts & HCC_M( RXFLVL ) )          /* RxFIFO non-empty, go through it first */
        {
          stsr = HCC_OTG_GRXSTSP_HOST( BASE );         /* get RX status */
          sts = HCC_OTG_GINTSTS_HOST( BASE );
          ch = HCC_R( stsr, CHNUM );
        }
        else                            /* if RxFIFO empty then remaining channels */
        {                               /* can be processed */
          if ( hcint_check == 0 )
          {
            hcint_check = 1;
            ch = 0;
            cch = HCC_OTG_HAINT( BASE );
          }
          else
          {
            ++ch;
            cch >>= 1;
          }

          for ( ; cch && ( cch & 1 ) == 0 && ch < TRANSFER_CHANNELS ; ch++, cch >>= 1 )
          {
          }

          if ( !cch )
          {
            break;
          }
        }

        hcint = HCC_OTG_HCINT( BASE, ch );
        HCC_OTG_HCINT( BASE, ch ) = hcint;        /* clear interrupt */

        /* in case interrupt was disabled but due to fast connect/disconnect it enters here */
        if ( ( msk & ( 1u << ch ) ) == 0 )
        {
          continue;
        }

        aed = ch_ed[unit][ch];
        uht = aed->uht;
        rc = USBH_PENDING;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        if ( AED_WITH_SPLIT && ( hcint & HCC_M( TXERR ) ) && ( USBH_TYPE_CONTROL == aed->type ) )
        {
          aed->td.split_st = SPLIT_DISCONN;
          aed->td.rc = USBH_ERR_TRANSFER;
        }
        else
#endif

        if ( hcint & HCC_M( XFRC ) )          /* transfer completed */
        {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
          if ( AED_WITH_SPLIT )
          {
            aed->td.split = 0;
            HCC_OTG_HCSPLT( BASE, ch ) = 0;
            HCC_OTG_HCCHAR( BASE, ch ) = 0;
          }

#endif

          if ( aed->td.dir != USBH_DIR_IN ) /* if not OUT transfer */
          {
            if ( aed->type != USBH_TYPE_ISO )
            {                           /* set new PID for non-ISO transfers */
              if ( aed->td.npkt & 1 )
              {
                aed->pid ^= 1;
              }
            }

            uht->csize += aed->td.tsize;
            uht->buf += aed->td.tsize;    /* increase completed size and buffer pointer */
          }

          if ( aed->type == USBH_TYPE_ISO )
          {
            aed->nframe = 1;              /* set next execution time for ISO transfers */

            if ( ( aed->td.dir == USBH_DIR_IN ) && ( uht->iso_pcnt == 1 ) )
            {
              aed->td.rc = USBH_SUCCESS;
            }
          }

          if ( ( uht->csize == uht->size ) || ( aed->td.rc != USBH_PENDING ) )
          {                             /* transfer finished */
            if ( aed->td.rc == USBH_PENDING )
            {
              rc = USBH_SUCCESS;
            }
            else
            {
              rc = aed->td.rc;
            }
          }
          else
          {                             /* not finished - evaluate rest of the channels */
            _synopsys_uh_free_channel( unit, ch );
            if ( ( aed->type == USBH_TYPE_ISO ) && uht->iso_pcnt )
            {
              --uht->iso_pcnt;
            }

            continue;
          }
        }

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        else if ( AED_WITH_SPLIT && ( hcint & HCC_M( ACK ) ) && ( ( aed->td.dir != USBH_DIR_IN ) ) )
        {
          if ( SPLIT_WAIT_START_ACK == aed->td.split_st )
          {
            /* This is the ACK for a START-SPLIT --> send COMPLETE-SPLIT */
            synopsys_uh_initiate_split( unit, aed, 1 );
            aed->td.split_st = SPLIT_WAIT_CPLT_ACK; /* Wait now for COMPLETE-SPLIT to be ACKed */

            frame_used = 1;
          }
        }
#endif
        else if ( ( aed->td.dir == USBH_DIR_IN ) && ( hcint & HCC_M( ACK ) ) ) /* IN ACK-ed transfer */
        {
          size = HCC_R( stsr, BCNT );

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
          handled = 0;

          if ( unit == SYNOPSYS_UH_IDX_HS )
          {
            if ( aed->td.split && ( SPLIT_WAIT_START_ACK == aed->td.split_st ) )
            {
              aed->td.split_st = SPLIT_START_ACK_OK;
              if ( USBH_TYPE_INT == aed->type )
              {
                aed->td.split_int_wait = 1;
              }
              else
              {
                /* This is the ACK for a START-SPLIT --> send COMPLETE-SPLIT */
                synopsys_uh_initiate_split( unit, aed, 1 );
                aed->td.split_st = SPLIT_WAIT_CPLT_ACK; /* Wait now for COMPLETE-SPLIT to be ACKed */

                frame_used = 1;
              }

              handled = 1;
            }
            else
            {
              if ( aed->td.split )
              {
                aed->td.split_st = SPLIT_IDLE;
              }
            }
          }

          if ( ( unit != SYNOPSYS_UH_IDX_HS ) || ( handled == 0 ) )
#endif    /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */
          {
            aed->pid ^= 1; /* save PID */

            if ( ( uht->size - uht->csize ) >= size )   /* does received data fit into the transfer buffer? */
            {
              size_tr_rem = size;
            }
            else
            {
              size_tr_rem = ( uht->size - uht->csize );
            }

            for ( i = 0 ; i < ( size_tr_rem >> 2 ) ; i++ )     /* retrieve data in 32 bit chunks */
            {
              *(uint32_t *)( uht->buf + ( i << 2 ) ) = *( HCC_OTG_DFIFO( BASE, ch ) + i );
            }

            i <<= 2;
            if ( i < size_tr_rem )                            /* if remaining data */
            {
              data = *( HCC_OTG_DFIFO( BASE, ch ) + ( i >> 2 ) );
              data_u8 = (uint8_t *)&data;
              while ( i < size_tr_rem )
              {
                *( uht->buf + i++ ) = *data_u8++;             /* retrieve it */
              }
            }

            aed->td.hctsiz = HCC_OTG_HCTSIZ( BASE, ch ); /* save new HCTSIZ register value */
            uht->csize += size_tr_rem;                   /* increase completed size */

            /* if received more than expected, drop the unnecessary part. */
            if ( size > size_tr_rem )
            {
              size -= size_tr_rem;

              /* read all remaining part in 32bit chunks */
              for ( i = 0 ; i < ( ( size + 3 ) >> 2 ) ; i++ )
              {
                data = *( HCC_OTG_DFIFO( BASE, ch ) + i ); /* dummy read to data */
              }
            }

            /* read size < packet size and transfer is not complete => short packet */
            if ( aed->type != USBH_TYPE_ISO )
            {
              uht->buf += size_tr_rem;

              if ( uht->csize == uht->size )
              {
                aed->td.rc = USBH_SUCCESS;
              }

              if ( ( size_tr_rem < aed->psize ) && ( uht->csize != uht->size ) )
              {
                aed->td.rc = USBH_SHORT_PACKET;
              }
            }
            else
            {
              uht->buf += uht->iso_psize;
              if ( uht->iso_csize )
              {
                *uht->iso_csize = size_tr_rem;
                ++uht->iso_csize;
              }
            }
          }

          if ( aed->td.rc != USBH_PENDING )
          {
            continue;
          }
        }
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        else if ( ( ( aed->type == USBH_TYPE_INT ) || ( aed->type == USBH_TYPE_BULK ) )
                 && AED_WITH_SPLIT
                 && ( ( hcint & HCC_M( NYET ) ) || ( hcint & HCC_M( TXERR ) ) ) )
        {
          if ( hcint & HCC_M( NYET ) )
          {
            /* device is FS/LS behind a HS hub */

            /* Hubs seem not to tolerate immediate retry of Complete Split */
            /* transaction after they have answered with NYET. Therefore, */
            /* we retry it in the next frame. */
            aed->td.ch_timeout = CHANNEL_NYET_RETRY;                    /* will be retried in the next frame. */
            aed->td.split_st = SPLIT_NYET_RETRY;
          }
          else
          {
            aed->td.split_st = SPLIT_DISCONN;
            aed->td.rc = USBH_ERR_TRANSFER;
          }

          continue;
        }
        else if ( hcint & HCC_M( NYET ) && !( hcint & HCC_M( TXERR ) ) )
        {
          if ( ( aed->speed == USBH_HIGH_SPEED ) || ( aed->hub_speed == USBH_HIGH_SPEED ) )
          {
            aed->td.ch_timeout = CHANNEL_TIMEOUT_HS;      /* reset channel timeout */
          }
          else
          {
            aed->td.ch_timeout = CHANNEL_TIMEOUT_FSLS;    /* reset channel timeout */
          }

          aed->td.split_st = SPLIT_NYET_RETRY;
        }
#endif  /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */
        else if ( hcint & HCC_M( NAK ) )                 /* NAK-ed transfer */
        {
          if ( aed->type != USBH_TYPE_INT )             /* not INT transfer */
          {
#if ONE_NAK_PER_FRAME == 0
            if ( aed->td.dir != USBH_DIR_IN )                               /* not IN transfer */
            {                                                               /* so, need to disable channel */
              HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS ); /* and retry transfer */
              aed->td.nak = 1;                                              /* set nak flag, next interrupt will be CHH */
            }
            else
            {
              /* stop current transfer if others are pending or not enough time in the current frame */
              if ( ( p_sched_n + np_pending_ed_cnt[unit] > TRANSFER_CHANNELS ) || ( rframe < np_ft_remain[unit] ) )
              {
                aed->td.nak = 1;                                              /* set NAK flag */
                HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS ); /* disable channel */
              }
              else
              {
                _synopsys_uh_transfer_start( unit, aed, ch );    /* restart transfer */
              }
            }

            continue;
#else                                                                     /* if ONE_NAK_PER_FRAME == 0 */
            HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS ); /* disable channel */
            aed->td.nak = 1;                                              /* set nak flag to indicate it for the next */
            continue;                                                     /* CHH interrupt and continue */
#endif /* if ONE_NAK_PER_FRAME == 0 */
          }
          else
          {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
            if ( AED_WITH_SPLIT )
            {
              aed->td.split_st = SPLIT_IDLE;
            }

#endif
            HCC_OTG_HCCHAR( BASE, ch ) = HCC_M( CHENA ) | HCC_M( CHDIS ); /* disable channel */
            aed->td.nak = 1;                                              /* set nak flag to indicate it for the next */
            continue;                                                     /* CHH interrupt and continue */
          }
        }
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        else if ( AED_WITH_SPLIT && ( hcint & HCC_M( STALL ) ) )    /* STALLed */
        {
          aed->td.split_st = SPLIT_STALLED; /* CHH interrupt will follow */
        }
#endif
        else if ( hcint & HCC_M( CHH ) )              /* erroneous transfer */
        {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
          if ( AED_WITH_SPLIT && !aed->td.nak && ( aed->td.split_st != SPLIT_STALLED )
              && !( hcint & HCC_M( TXERR ) ) && ( SPLIT_DISCONN != aed->td.split_st )
              && ( ( SPLIT_WAIT_CPLT_ACK == aed->td.split_st ) || ( SPLIT_WAIT_START_ACK == aed->td.split_st ) ) )
          {
            /* do a COMPLETE-SPLIT */
            synopsys_uh_initiate_split( unit, aed, 1 );

            if ( SPLIT_WAIT_START_ACK == aed->td.split_st )
            {
              aed->td.split_st = SPLIT_START_ACK_OK;
            }
            else
            {
              aed->td.split_st = SPLIT_CPLT_ACK_OK;
            }

            frame_used = 1;

            rc = USBH_PENDING;
          }
          else
#endif    /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */
          {
            if ( aed->td.dir != USBH_DIR_IN )
            {                                       /* flush TxFIFO */
              if ( aed->type == USBH_TYPE_ISO )
              {
                HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( TXFNUM, 1 ) | HCC_V( TXFFLSH, 1 );
              }
              else
              {
                HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( TXFFLSH, 1 );
              }

              while ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( TXFFLSH ) ) /* wait until FIFO becomes flushed */
              {
              }
            }

            if ( aed->td.nak )                        /* disabled because of a NAK */
            {
#if ONE_NAK_PER_FRAME
              if ( aed->type == USBH_TYPE_INT )         /* INT transfer */
              {
                aed->nframe = aed->interval;          /* so, reset frame counter */
 #if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
                if ( AED_WITH_SPLIT && ( aed->nframe >= 2 ) )
                {
                  aed->nframe -= 2;                   /* needed because of the SPLIT start's */
                }

 #endif
              }
              else
              {
                aed->nframe = 1;                      /* retry in the next frame */
                --np_pending_ed_cnt[unit];
              }

#else                                           /* if ONE_NAK_PER_FRAME */
              if ( aed->type == USBH_TYPE_INT ) /* INT transfer */
              {
                aed->nframe = aed->interval;          /* so, reset frame counter */
 #if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
                if ( ( unit == SYNOPSYS_UH_IDX_HS ) && aed->td.split_st )
                {
                  aed->nframe -= 2;                 /* needed because of the SPLIT start's */
                }

 #endif
              }
              else
              {
                /* restart transfer only if enough channels available and enough time remains */
                if ( ( p_sched_n + np_pending_ed_cnt[unit] <= TRANSFER_CHANNELS )
                    && ( rframe >= np_ft_remain[unit] ) )
                {
                  _synopsys_uh_transfer_start( unit, aed, ch );   /* otherwise, restart transfer if enough channels */
                }
                else
                {
                  _synopsys_uh_free_channel( unit, ch );
                }

                continue;
              }

#endif        /* if ONE_NAK_PER_FRAME */
            }
            else
            {
              if ( ( aed->used && ( aed->uht != NULL ) && ( aed->td.dir == USBH_DIR_IN ) && ( aed->td.rc == USBH_SUCCESS ) ) )
              {
                /* IN transfer is done. */
                rc = USBH_SUCCESS;
              }
              else if ( aed->used )
              {
                /* transfer error occured - restart if error was not stall and retries didn't expire */
                if ( ( hcint & HCC_M( STALL ) ) || ( --aed->td.retry == 0 )
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
                    || ( aed->td.split_st == SPLIT_STALLED )
#endif
                   )
                {
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
                  if ( aed->td.split )
                  {
                    aed->td.split_st = SPLIT_IDLE;
                  }

#endif
                  rc = USBH_ERR_TRANSFER;               /* transfer error */
                  se = 1;
                }
                else
                {
                  _synopsys_uh_transfer_start( unit, aed, ch );    /* restart transfer */
                  continue;
                }
              }
              else
              {
                _synopsys_uh_free_channel( unit, ch );
              }
            }
          }
        }

        /* remove transfer if completed or not completed but INT transfer*/
        if ( ( rc != USBH_PENDING ) || aed->td.nak )
        {
          _synopsys_uh_free_channel( unit, ch );
        }

        if ( rc != USBH_PENDING )
        {
          aed->uht = ( (t_uht_da *)( aed->uht->hc_area ) )->nuht;
          if ( aed->uht == NULL )                   /* there is no next transfer */
          {
            if ( aed->td.ppos >= NP_BASE )
            {
              --np_pending_ed_cnt[unit];                              /* decrease no. NP transfers if needed */
            }

            pending_ed[unit][aed->td.ppos] = NULL;                      /* remove from pending list if no more transfers are pending */
          }

          aed->td.rc = rc;
          _synopsys_uh_push( &c_uht[unit], uht ); /* put UHT to completed FIFO */
          se = 1;                                 /* send event to transfer task if callback required */
        }
      }
    }

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
    if ( ( frame_used == 0u ) && ( p_sched_n || np_pending_ed_cnt[unit] ) )
#else
    if ( p_sched_n || np_pending_ed_cnt[unit] )
#endif
    {
      /* only schedule new transfers if enough time remains in the current frame */
      if ( rframe > np_ft_remain[unit] )
      {
        unsigned int  n_sched;
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        n_sched = _synopsys_uh_schedule( unit, &np_pos );
#else
        n_sched = _synopsys_uh_schedule( unit, &np_pos );
#endif
        p_sched_n = ( n_sched > p_sched_n ) ? 0 : p_sched_n - n_sched;
      }
    }
  }
  else
  {
    uint32_t  msk;
    uint8_t   ch;
    uint8_t   i;

    /* go through all active channels disable them and mark transfer erroneous */
    for ( msk = HCC_OTG_HAINTMSK( BASE ), ch = 0 ; msk ; msk >>= 1, ch++ )
    {
      _synopsys_uh_remove_transfer( unit, ch, 1 );

      /* flush TxFIFO */
      HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( TXFNUM, 1 ) | HCC_V( TXFFLSH, 1 );

      while ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( TXFFLSH ) )
      {
      }

      HCC_OTG_GRSTCTL_HOST( BASE ) = HCC_V( RXFFLSH, 1 );           /* flush RxFIFO */
      while ( HCC_OTG_GRSTCTL_HOST( BASE ) & HCC_M( RXFFLSH ) )
      {
      }

      se = 1;
    }

    for ( i = 0 ; i < TOTAL_EP ; i++ ) /* go through endpoints and stop transfers
                                        assigned to endpoints but not having an active channel */
    {
      if ( ed[unit][i].uht && ( ed[unit][i].td.rc != USBH_ERR_TRANSFER ) )
      {
        t_usbh_transfer * uht = ed[unit][i].uht;
        ed[unit][i].td.rc = USBH_ERR_TRANSFER; /* stop transfer and mark it erroneous */
        _synopsys_uh_push( &c_uht[unit], uht );

        se = 1;
      }
    }

    HCC_OTG_GINTSTS_HOST( BASE ) = HCC_V( SOF, 1 );                   /* clear SOF interrupt */
    HCC_OTG_GINTSTS_HOST( BASE ) = HCC_V( RXFLVL, 1 );                /* clear RXFLVL interrupt */
  }


  if ( se )
  {
    (void)oal_event_set_int(  &synopsys_uh_event[unit]
                            , SYNOPSYS_UH_EVENT_TRANSFER_FLAG
                            , synopsys_uh_transfer_task_id[unit] );              /* schedule transfer task */
  }
} /* synopsys_uh_isr_handler */


/*
** Add endpoint (adds QueueHead to the list).
** INPUT: daddr - device address
**        ep - endpoint number
**        type - USBH_TYPE_CONTROL / USBH_TYPE_BULK / USBH_TYPE_INT / USBH_TYPE_ISO
**        dir - USBH_DIR_ANY / USBH_DIR_SETUP / USBH_DIR_OUT / USBH_DIR_IN
**        psize - maximum packet size
**        interval - poll interval for periodic endpoints
** RETURN: NULL - error / on success pointer to the endpoint
*/
int synopsys_uh_add_ep ( t_usbh_unit_id unit, t_usbh_ep_inf * ep_inf, t_usbh_ep_hub_inf * ep_hub_inf, uint16_t * d_ep_hdl )
{
  int           rc = USBH_SUCCESS;
  unsigned int  i, z, f;
  uint8_t       _type;
  t_ed        * aed;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
  uint8_t  interval_orig;
#endif

  if ( synopsys_uh_hw_state( unit ) == USBH_ERR_SUSPENDED )
  {
    return USBH_ERROR;
  }

  switch ( ep_inf->type )
  {
    case USBH_TYPE_CONTROL:
      _type = HCC_EPTYP_CONTROL;
      break;

    case USBH_TYPE_ISO:
      _type = HCC_EPTYP_ISO;
      break;

    case USBH_TYPE_BULK:
      _type = HCC_EPTYP_BULK;
      break;

    case USBH_TYPE_INT:
      _type = HCC_EPTYP_INTERRUPT;
      break;

    default:
      return USBH_ERROR;
  } /* switch */

  if ( oal_mutex_get( &synopsys_uh_mutex[unit] ) == OAL_SUCCESS )
  {
    z = f = TOTAL_EP;
    for ( i = 0 ; i < TOTAL_EP ; i++ )
    {
      if ( ed[unit][i].used )
      {
        if ( ( ed[unit][i].daddr == ep_inf->daddr ) || ( ep_inf->ep == 0 ) )
        {
          if ( ( ep_inf->ep == 0 ) || ( ed[unit][i].ep == 0 ) )
          {
            z = i;
          }
        }
      }
      else if ( f == TOTAL_EP )
      {
        f = i;
      }
    }

    if ( ( i == TOTAL_EP ) && ( f < TOTAL_EP ) )
    {
      aed = ed[unit] + f;

      aed->uht = NULL;
      aed->used = 1;
      aed->daddr = ep_inf->daddr;
      aed->ep = ep_inf->ep;
      aed->type = ep_inf->type;
      aed->dir = ep_inf->dir;
      aed->psize = ep_inf->psize;
      aed->interval = ep_inf->interval; /* save endpoint informarion */

      /* handle INT OUT endpoints as Bulks */
      if ( ( aed->type == USBH_TYPE_INT ) && ( ep_inf->dir == USBH_DIR_OUT ) )
      {
        aed->type = USBH_TYPE_BULK;
      }

      if ( z < TOTAL_EP )                     /* save hub address and speed if available */
      {
        aed->hub_daddr = ep_hub_inf->hub_daddr;
        aed->speed = ep_hub_inf->dev_speed;
      }

      aed->hub_prt =  ep_hub_inf->hub_port;
      aed->hub_speed = ep_hub_inf->hub_speed;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
      if ( ( unit == SYNOPSYS_UH_IDX_HS ) && ( ( USBH_HIGH_SPEED == aed->speed ) || ( USBH_HIGH_SPEED == aed->hub_speed ) ) )
      {
        if ( ( USBH_HIGH_SPEED == aed->speed ) )
        {
          /* on high speed, we have SOFs for microframes, and ep_inf->interval
             does not contain a value in [msec] but a value with this meaning:
             2^(bInterval-1), in 0.125msec units */
          interval_orig = aed->interval - 1;
          aed->interval = 1;
          while ( interval_orig-- )
          {
            aed->interval <<= 1;
          }
        }
        else if ( USBH_HIGH_SPEED == aed->hub_speed )
        {
          /* FS or LS device behind a HS hub. This means that the interval reported
             by the device must be multiplied by 8. */
          aed->interval *= 8;
        }

        if ( aed->interval < MIN_INTERVAL_125US )
        {
          aed->interval = MIN_INTERVAL_125US;
        }
      }
      else
#endif /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */
      {
        if ( USBH_LOW_SPEED == aed->speed )
        {
          if ( aed->interval < MIN_INTERVAL_MS )
          {
            aed->interval = MIN_INTERVAL_MS;
          }
        }
      }

      aed->nframe = 0;
      aed->pid = 0;                           /* reset PID */

      aed->uht = NULL;

      aed->td.hcchar = HCC_V( CHENA, 1u ) | HCC_V( DAD, ep_inf->daddr ) | HCC_V( MC, 1 )
                       | HCC_V( EPTYP, _type ) | HCC_V( EPNUM, ep_inf->ep ) | HCC_V( MPSIZ, ep_inf->psize );

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
      if ( ( unit == SYNOPSYS_UH_IDX_HS ) && ( USBH_HIGH_SPEED == aed->hub_speed ) && ( USBH_HIGH_SPEED != aed->speed ) )
      {
        aed->td.split = 1;
        aed->td.split_st = SPLIT_IDLE;
      }

#endif
      if ( ep_hub_inf->dev_speed == USBH_LOW_SPEED )
      {
        aed->td.hcchar |= HCC_V( LSDEV, 1 );
      }

      *d_ep_hdl = (uint16_t)f;
    }
    else
    {
      rc = USBH_ERR_NOT_AVAILABLE;
    }


    (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
  }

  return rc;
} /* synopsys_uh_add_ep */



/*
** Remove all endpoints belonging to a device address
** INPUT: daddr - device address
** RERURN: USBH_SUCCESS
*/
int synopsys_uh_del_daddr ( t_usbh_unit_id unit, uint8_t daddr )
{
  int           rc = USBH_ERR_NOT_AVAILABLE;
  t_ed        * aed;
  unsigned int  i;

  if ( synopsys_uh_hw_state( unit ) == USBH_ERR_SUSPENDED )
  {
    return USBH_ERR_SUSPENDED;
  }

  if ( oal_mutex_get( &synopsys_uh_mutex[unit] ) == OAL_SUCCESS )
  {
#if OAL_INTERRUPT_ENABLE
    HCC_C( HCC_OTG_GAHBCFG_HOST( BASE ), GINT ); /* disable interrupts to avoid parallel handling of the endpoint(s) from interrupt */
#endif
    for ( i = 0 ; i < TOTAL_EP ; i++ )
    {
      aed = ed[unit] + i;
      if ( aed->used && ( aed->daddr == daddr ) )    /* this endpoint needs to be deleted */
      {
        rc = USBH_SUCCESS;
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        if ( AED_WITH_SPLIT )
        {
          aed->td.split_st = SPLIT_DISCONN;
        }

#endif

        /* ongoing transfer, need to stop */
        if ( aed->uht )
        {
          t_usbh_transfer * uht;
          uint8_t           ch;

          uht = aed->uht;
          if ( ( (t_uht_da *)( uht->hc_area ) )->state == TR_ST_RUNNING )
          {
            ch = aed->td.ch;
            _synopsys_uh_remove_transfer( unit, ch, 0 );
            usbh_transfer_end( uht );
          }
          else
          {
            uht = aed->uht;
#if ONE_NAK_PER_FRAME == 0
            if ( aed->td.ppos >= NP_BASE )
            {
              --np_pending_ed_cnt[unit];  /* decrease no. NP transfers if needed */
            }

#endif
            pending_ed[unit][aed->td.ppos] = NULL;                    /* remove from pending list if no more transfers are pending */

            uht->rc = USBH_ERR_REMOVED;
            ( (t_uht_da *)( uht->hc_area ) )->state = TR_ST_STOPPED;  /* set stopped state */
            aed->uht = NULL;

            usbh_transfer_end( uht );
          }
        }

        if ( aed->daddr != 0u )
        {
          aed->used = 0;
        }
      }
    }

#if OAL_INTERRUPT_ENABLE
    HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif
    (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
  }
  else
  {
    rc = USBH_ERR_RESOURCE;
  }

  return rc;
} /* synopsys_uh_del_daddr */


/*
** Clear EP toggle value
** INPUT: ep_handle - endpoint handle
** RETURN: USBH_ERR_NOT_AVAILABLE - endpoint not found
**         USBH_SUCCESS
*/
int synopsys_uh_clear_toggle ( t_usbh_unit_id unit, uint16_t ep_handle )
{
  int  rc = USBH_ERR_NOT_AVAILABLE;

  if ( USBH_HC_EP_HDL_DEFAULT == ep_handle )
  {
    ep_handle = 0;
  }

  if ( USBH_HC_EP_HDL_INVALID == ep_handle )
  {
    rc = USBH_ERR_NOT_AVAILABLE;
  }
  else
  {
    if ( ( ( ed[unit] + ep_handle ) >= ed[unit] ) && ( ( ed[unit] + ep_handle ) < ( ed[unit] + TOTAL_EP ) ) )
    {
      if ( oal_mutex_get( &synopsys_uh_mutex[unit] ) == OAL_SUCCESS )
      {
        ( ed[unit] + ep_handle )->pid = 0;
        (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
        rc = USBH_SUCCESS;
      }
      else
      {
        rc = USBH_ERR_RESOURCE;
      }
    }
  }

  return rc;
} /* synopsys_uh_clear_toggle */


/*
** Start transfer
*/
static void _synopsys_uh_transfer_start ( t_usbh_unit_id unit, t_ed * aed, uint8_t ch )
{
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
  uint8_t  tr_started = 0;
#endif
  ch_ed[unit][ch] = aed;                                /* save ed associated to the allocated channel */
  aed->td.nak = 0;
  aed->td.ch = ch;

  if ( aed->speed == USBH_HIGH_SPEED )
  {
    aed->td.ch_timeout = CHANNEL_TIMEOUT_HS;           /* reset channel timeout */
  }
  else
  {
    aed->td.ch_timeout = CHANNEL_TIMEOUT_FSLS;           /* reset channel timeout */
  }

  HCC_OTG_HCTSIZ( BASE, ch ) = aed->td.hctsiz;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
  if ( ( unit == SYNOPSYS_UH_IDX_HS ) && aed->hub_daddr
      && ( USBH_HIGH_SPEED == aed->hub_speed ) && ( USBH_HIGH_SPEED != aed->speed ) )
  {
    aed->td.split = 1;

    if ( ( USBH_TYPE_INT == aed->type ) && ( SPLIT_START_ACK_OK == aed->td.split_st ) )
    {
      synopsys_uh_initiate_split( unit, aed, 1 );
    }
    else if ( SPLIT_DISCONN != aed->td.split_st )
    {
      synopsys_uh_initiate_split( unit, aed, 0 );
      aed->td.split_st = SPLIT_WAIT_START_ACK;
    }

    tr_started = 1;
  }
  else
  {
    aed->td.split = 0;
    HCC_OTG_HCSPLT( BASE, ch ) = 0;
  }

#endif /* if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) ) */

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
  if ( tr_started == 0 )
#endif
  {
    HCC_OTG_HCCHAR( BASE, ch ) = aed->td.hcchar;                    /* start transfer */
  }

  ( (t_uht_da *)aed->uht->hc_area )->state = TR_ST_RUNNING; /* set running transfer state */
  HCC_Sb( HCC_OTG_HAINTMSK( BASE ), ch );                   /* enable interrupt generation for channel i */
  if ( aed->td.dir != USBH_DIR_IN )
  {                                             /* write data to FIFO */
    unsigned int  i;
    for ( i = 0 ; i < ( ( aed->td.tsize + 3 ) >> 2 ) ; i++ )
    {
      *( HCC_OTG_DFIFO( BASE, ch ) + i ) = *(uint32_t *)( aed->uht->buf + ( i << 2 ) );
    }
  }
} /* _synopsys_uh_transfer_start */


/*
** Init transfer
*/
static void _synopsys_uh_transfer_init ( t_usbh_unit_id unit, t_ed * aed )
{
  t_usbh_transfer * uht = aed->uht;
  uint8_t           dpid;

  if ( ( aed->type == USBH_TYPE_ISO ) && uht->iso_pcnt )
  {                                         /* calculate transfer size */
    aed->td.tsize = uht->iso_psize;
  }
  else
  {
    if ( uht->size - uht->csize > aed->psize )
    {
      aed->td.tsize = aed->psize;
    }
    else
    {
      aed->td.tsize = uht->size - uht->csize;
    }
  }

  aed->td.retry = MAX_RETRIES;                /* reset retry counter */

  if ( aed->td.dir == USBH_DIR_SETUP )
  {                                         /* set PID and DIR */
    dpid = HCC_DPID_SETUP;
    HCC_C( aed->td.hcchar, EPDIR );
  }
  else
  {
    if ( aed->td.dir == USBH_DIR_IN )
    {
      HCC_S( aed->td.hcchar, EPDIR );
    }
    else
    {
      HCC_C( aed->td.hcchar, EPDIR );
    }

    if ( aed->pid == 0 )
    {
      dpid = HCC_DPID_DATA0;
    }
    else
    {
      dpid = HCC_DPID_DATA1;
    }
  }

  if ( aed->td.tsize > aed->psize )             /* set no. packets */
  {
    aed->td.npkt = ( aed->td.tsize + aed->psize - 1 ) / aed->psize;
  }
  else
  {
    aed->td.npkt = 1;
  }

  /* HCCHAR is precalculated in add EP and EPDIR is set above and save HCTSIZ */
  aed->td.hctsiz = HCC_V( DPID, dpid ) | HCC_V( PKTCNT, aed->td.npkt ) | HCC_V( XFRSIZ, aed->td.tsize );
  aed->td.cframe = HCC_R( synopsys_get_hfnum( unit ), FRNUM ); /* save current frame for timeout calculation */
} /* _synopsys_uh_transfer_init */


/*
** Transfer task
*/
void usbh_synopsys_uh_transfer_task ( t_usbh_unit_id unit )
{
  oal_event_flags_t  flags;
  t_ed             * aed;
  uint8_t            ch;
  t_usbh_transfer  * uht;
  uint32_t           ed_idx;
  uint32_t           ret_oal;

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
 #if ( OAL_TASK_POLL_MODE != 0 )
  uint16_t         frnum;
  static uint16_t  frnum_prev = 0u;
 #endif
  static uint8_t   b_prev_iter_failed = FALSE;
#endif
  uint8_t          b_pop_transfers;

  b_pop_transfers = FALSE;

  ret_oal = oal_event_get( &synopsys_uh_event[unit], SYNOPSYS_UH_EVENT_TRANSFER_FLAG, &flags, FS_TRANSFER_TASK_SLEEP );

  oal_mutex_get( &synopsys_uh_mutex[unit] );
  oal_mutex_put( &synopsys_uh_mutex[unit] );

#if OAL_INTERRUPT_ENABLE
  HCC_C( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );   /* disable interrupts to protect synopsys_uh_disconn */
#endif

  if ( ( ret_oal == OAL_SUCCESS )
      || ( ( synopsys_uh_connected( unit ) == 0 ) && ( synopsys_uh_disconn[unit] == 0 ) ) )
  {
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
    b_prev_iter_failed = FALSE;
#endif
    if ( synopsys_uh_connected( unit ) == 0 )
    {
      synopsys_uh_disconn[unit] = 1;

      /* end active transfers */
      for ( ch = 0 ; ch < TRANSFER_CHANNELS ; ch++ )
      {
        aed = ch_ed[unit][ch];

        if ( aed != NULL )
        {
          uht = aed->uht;

          if ( uht != NULL )
          {
            if ( ( (t_uht_da *)uht->hc_area )->state == TR_ST_RUNNING )
            {
              _synopsys_uh_remove_transfer( unit, ch, 1 );
            }
          }
        }
      }

      for ( ed_idx = 0 ; ed_idx < TOTAL_EP ; ed_idx++ )
      {
        aed = ed[unit] + ed_idx;
        if ( ( aed->used != 0u ) && ( aed->uht != NULL ) )
        {
          uht = aed->uht;

          pending_ed[unit][aed->td.ppos] = NULL;                    /* remove from pending list if no more transfers are pending */

          uht->rc = USBH_ERR_REMOVED;
          ( (t_uht_da *)( uht->hc_area ) )->state = TR_ST_STOPPED;  /* set stopped state */
          aed->uht = NULL;

          _synopsys_uh_push( &c_uht[unit], uht );

          aed->used = 0;
        }
      }
    }

    b_pop_transfers = TRUE;
  }

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
  else
  {
 #if ( OAL_TASK_POLL_MODE != 0 )
    frnum = HCC_R( synopsys_get_hfnum( unit ), FRNUM );
    if ( (uint32_t)( frnum - frnum_prev ) >= (uint32_t)FS_TRANSFER_TASK_SLEEP )
 #endif
    {
      if ( synopsys_uh_connected( unit ) != 0 )
      {
        if ( b_prev_iter_failed == TRUE )
        {
          if ( HCC_R( HCC_OTG_HFNUM( BASE ), FRNUM ) == FRAME_CNT_MAX )
          {
            for ( ed_idx = 0 ; ed_idx < TOTAL_EP ; ed_idx++ )
            {
              aed = ed[unit] + ed_idx;
              if ( ( aed->used != 0u ) && ( aed->uht != NULL ) )
              {
                uht = aed->uht;

                pending_ed[unit][aed->td.ppos] = NULL;                    /* remove from pending list if no more transfers are pending */

                uht->rc = USBH_ERR_REMOVED;
                ( (t_uht_da *)( uht->hc_area ) )->state = TR_ST_STOPPED;  /* set stopped state */
                aed->uht = NULL;

                _synopsys_uh_push( &c_uht[unit], uht );

                aed->used = 0;
              }
            }

            b_pop_transfers = TRUE;

            cstate[unit] = CSTATE_FORCE_DISCONN;

            (void)oal_event_set( &usbh_pmgr_event
                                , USBH_PMGR_EVENT_FLAG
                                , usbh_pmgr_task_id );
          }

          b_prev_iter_failed = FALSE;
        }
        else
        {
          if ( HCC_R( HCC_OTG_HFNUM( BASE ), FRNUM ) == FRAME_CNT_MAX )
          {
            b_prev_iter_failed = TRUE;
          }
        }

 #if ( OAL_TASK_POLL_MODE != 0 )
        frnum_prev = frnum;
 #endif
      }
      else
      {
        b_prev_iter_failed = FALSE;
      }
    }
  }
#endif /* if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) ) */

  if ( b_pop_transfers == TRUE )
  {
    uht = _synopsys_uh_pop( &c_uht[unit] );

    while ( uht )                           /* while completed transfers */
    {
      t_uht_da * uht_da = (t_uht_da *)uht->hc_area;

      aed = ed[unit] + uht->hc_eph;

      uht_da->state = TR_ST_STOPPED;      /* set stopped state if no more transfers */

      uht->rc = aed->td.rc;

      usbh_transfer_end( uht );
      uht = _synopsys_uh_pop( &c_uht[unit] );           /* get next completed transfer */
    }
  }

#if OAL_INTERRUPT_ENABLE
  HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT ); /* re-enable interrupts */
#endif
} /* usbh_synopsys_uh_transfer_task */

#if (SYNOPSYS_UH_FS_USED)
OAL_TASK_FN( synopsys_uh_transfer_task_fs )
{
  OAL_TASK_PRE;
 #if OAL_TASK_POLL_MODE == 0
  for ( ; ; )
 #endif
  {
    usbh_synopsys_uh_transfer_task( SYNOPSYS_UH_IDX_FS );
  }
}
#endif

#if (SYNOPSYS_UH_HS_USED)
OAL_TASK_FN( synopsys_uh_transfer_task_hs )
{
  OAL_TASK_PRE;
 #if OAL_TASK_POLL_MODE == 0
  for ( ; ; )
 #endif
  {
    usbh_synopsys_uh_transfer_task( SYNOPSYS_UH_IDX_HS );
  }
}
#endif


/*
** Start transfer
** INPUT: uht - transfer descriptor
**        mode - USBH_MODE_BLOCK/USBH_MODE_NON_BLOCK
** RETURN:
*/
int synopsys_uh_transfer_start ( t_usbh_transfer * uht )
{
  int             rc = USBH_SUCCESS;
  t_ed          * aed;
  t_uht_da      * uht_da = (t_uht_da *)( uht->hc_area );
  t_usbh_unit_id  unit = uht->unit;

  if ( synopsys_uh_hw_state( unit ) == USBH_ERR_SUSPENDED )
  {
    return USBH_ERR_SUSPENDED;
  }

  if ( synopsys_uh_connected( unit ) == 0 )
  {
    return USBH_ERR_TRANSFER;
  }

  uht->rc = USBH_PENDING;
  uht_da->nuht = NULL;

  if ( uht->hc_eph == USBH_HC_EP_HDL_DEFAULT )
  {
    uht->hc_eph = 0;
  }
  else if ( uht->hc_eph == USBH_HC_EP_HDL_INVALID )
  {
    rc = USBH_ERR_NOT_AVAILABLE;
  }

  aed = ed[unit] + uht->hc_eph;

  aed->td.rc = uht->rc;

  if ( ( USBH_SUCCESS == rc ) && ( aed >= ed[unit] ) && ( aed < ed[unit] + TOTAL_EP ) )
  {
    if ( ( aed->uht == NULL ) || ( aed->type == USBH_TYPE_ISO ) )
    {
      if ( uht->size == USBH_SIZE_DEFAULT )
      {
        uht->size = aed->psize;
      }

      if ( oal_mutex_get( &synopsys_uh_mutex[unit] ) == OAL_SUCCESS )
      {
#if OAL_INTERRUPT_ENABLE


        /* disable interrupts - to avoid skip of this transfer for ISO endpoints and to avoid scheduling 2 places.
           If active transfer is last in the ISO chain and the completion interrupt occurs while adding nuht then
           this transfer will never be executed. Non periodic transfers will be scheduled from this function if
           scheduling is not active from the interrupt */
        HCC_C( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif

        if ( aed->uht == NULL )   /* there is no active transfer for this endpoint */
        {
          unsigned int  b, n, i;

          aed->uht = uht;
          aed->td.dir = ( aed->dir == USBH_DIR_ANY ) ? uht->dir : aed->dir;
          if ( uht->toggle != USBH_TOGGLE_PRESERVE )
          {
            aed->pid = uht->toggle;
          }

          /* get start position and no. elements for this type of transfer */
          if ( aed->type == USBH_TYPE_INT )
          {
            aed->nframe = aed->interval;  /* set frames left for execution */
            b = INT_BASE;
            n = MAX_INT_TRANSFERS;
          }
          else if ( aed->type == USBH_TYPE_ISO )
          {
            if ( uht->iso_sframe == USBH_ISO_IMMEDIATE )
            {
              aed->nframe = 1;
            }
            else
            {
              aed->nframe = uht->iso_sframe;
            }

            b = ISO_BASE;
            n = MAX_ISO_TRANSFERS;
          }
          else
          {
            aed->nframe = 0;
            b = NP_BASE;
            n = MAX_NP_TRANSFERS;
          }

          for ( i = 0 ; i < n && pending_ed[unit][i + b] ; i++ )
          {
            /* look for an empy position in the pending list */
          }

          if ( i < n )
          {
            if ( ( aed->daddr == 0 ) && ( aed->used == 0 ) ) /* restore ed for daddr0, ep0 to be used */
            {
              aed->used = 1;
            }

            pending_ed[unit][b + i] = aed;                  /* add ED to pending list */
            aed->td.ppos = b + i;                           /* save position in pending list */
            aed->td.ch = (uint8_t)USBH_INVALID;

            _synopsys_uh_transfer_init( unit, aed );  /* initialize transfer - to take load of the interrupt */
            aed->td.nak = 1;                          /* and set NAK field to avoid reiinitialization from interrupt */

            if ( b == NP_BASE )                         /* non periodic transfer */
            {
              ++np_pending_ed_cnt[unit];                  /* increase number of elements in NP list */

              uht_da->state = TR_ST_WAITING;              /* set waiting state, transfer will be started from interrupt */
            }
            else
            {
              uht_da->state = TR_ST_WAITING;
            }

#if OAL_INTERRUPT_ENABLE
            HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif
            (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
          }
          else
          {
#if OAL_INTERRUPT_ENABLE
            HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif
            (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
            rc = USBH_ERR_TRANSFER_FULL;
          }
        }
        else                            /* there is an active transfer for this endpoint */
        {                               /* => set nuht */
          t_usbh_transfer * nuht = aed->uht;
          while ( ( (t_uht_da *)( nuht->hc_area ) )->nuht )
          {
            nuht = ( (t_uht_da *)( nuht->hc_area ) )->nuht;
          }

          ( (t_uht_da *)( nuht->hc_area ) )->nuht = uht;
          uht_da->state = TR_ST_WAITING;
#if OAL_INTERRUPT_ENABLE
          HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif
          (void)oal_mutex_put( &synopsys_uh_mutex[unit] );
        }
      }
      else
      {
        rc = USBH_ERR_RESOURCE;
      }
    }
    else
    {
      rc = USBH_ERR_BUSY;
    }
  }
  else
  {
    rc = USBH_ERR_INVALID;
  }

  return rc;
} /* synopsys_uh_transfer_start */


/*
** Stop transfer
** INPUT: uht - transfer descriptor
**        rc - return code to set
** RETURN: USBH_*
*/
int synopsys_uh_transfer_stop ( t_usbh_transfer * uht, int rc )
{
  int             frc = USBH_ERR_NOT_AVAILABLE;
  t_ed          * aed;
  t_usbh_unit_id  unit = uht->unit;

  if ( oal_mutex_get( &synopsys_uh_mutex[unit] ) == OAL_SUCCESS )
  {
    aed = ed[unit] + uht->hc_eph;
    if ( ( aed->uht == uht ) && ( ( (t_uht_da *)uht->hc_area )->state != TR_ST_STOPPED ) )
    {
      if ( ( (t_uht_da *)( uht->hc_area ) )->state == TR_ST_RUNNING )
      {
        _synopsys_uh_remove_transfer( unit, aed->td.ch, 0 );
        uht->rc = rc;
      }
      else
      {
        uht = aed->uht;
#if ONE_NAK_PER_FRAME == 0
        if ( aed->td.ppos >= NP_BASE )
        {
          --np_pending_ed_cnt[unit];  /* decrease no. NP transfers if needed */
        }

#endif
        pending_ed[unit][aed->td.ppos] = NULL;                    /* remove from pending list if no more transfers are pending */
        uht->rc = rc;
        ( (t_uht_da *)( uht->hc_area ) )->state = TR_ST_STOPPED;  /* set stopped state */
        aed->uht = NULL;
      }

      aed->used = 0;

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
      if ( HCC_R( HCC_OTG_HFNUM( BASE ), FRNUM ) == FRAME_CNT_MAX )
      {
        cstate[unit] = CSTATE_FORCE_DISCONN;
        (void)oal_event_set( &usbh_pmgr_event
                            , USBH_PMGR_EVENT_FLAG
                            , usbh_pmgr_task_id );
      }

#endif

      oal_mutex_put( &synopsys_uh_mutex[unit] );

      usbh_transfer_end( uht );

      frc = USBH_SUCCESS;
    }
    else
    {
      oal_mutex_put( &synopsys_uh_mutex[unit] );
    }
  }
  else
  {
    frc = USBH_ERR_RESOURCE;
  }

  return frc;
} /* synopsys_uh_transfer_stop */


/*
** Delay ms number of milliseconds
*/
void synopsys_uh_delay ( t_usbh_unit_id unit, uint32_t ms )
{
  uint32_t  frnum, afrnum;

  ++ms;
  frnum = HCC_R( synopsys_get_hfnum( unit ), FRNUM );
  while ( ms && synopsys_uh_connected( unit ) )
  {
    afrnum = HCC_R( synopsys_get_hfnum( unit ), FRNUM );
    if ( afrnum != frnum )
    {
      --ms;
      frnum = afrnum;
    }
  }
}


/*
** Set speed,HUB address and HUB speed for endpoint0
*/
int synopsys_uh_set_ep0_hub_inf ( t_usbh_unit_id unit, uint16_t ep0_handle, t_usbh_ep_hub_inf * hub_inf )
{
  int    rc = USBH_ERR_NOT_AVAILABLE;
  t_ed * aed;


  if ( synopsys_uh_hw_state( unit ) == USBH_ERR_SUSPENDED )
  {
    rc = USBH_ERR_SUSPENDED;
  }
  else
  {
    if ( USBH_HC_EP_HDL_DEFAULT == ep0_handle )
    {
      ep0_handle = 0;
    }

    if ( USBH_HC_EP_HDL_INVALID == ep0_handle )
    {
      rc = USBH_ERR_NOT_AVAILABLE;
    }
    else
    {
      aed = ed[unit] + ep0_handle;
      if ( ( aed >= ed[unit] ) && ( aed < ed[unit] + TOTAL_EP ) )
      {
        aed->speed     = hub_inf->dev_speed;
        aed->hub_daddr = hub_inf->hub_daddr;
        aed->hub_prt   = hub_inf->hub_port;
        aed->hub_speed = hub_inf->hub_speed;

#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
        if ( unit == SYNOPSYS_UH_IDX_HS )
        {
          aed->td.split_st = SPLIT_IDLE;
        }

#endif

        if ( USBH_LOW_SPEED == aed->speed )
        {
          aed->td.hcchar |= HCC_M( LSDEV );
        }
        else
        {
          aed->td.hcchar &= ~HCC_M( LSDEV );
        }

        rc = USBH_SUCCESS;
      }
    }
  }

  return rc;
} /* synopsys_uh_set_ep0_hub_inf */


/*
** Get info of an ep_handle
**
** Input: ep_handle - endpoint handler
** Output: daddr - device address
**         ep - endpoint number
**         type - endpoint type
**         dir - endpoint dir
**         psize - default packet size
** Return: USBH_SUCCESS / USB_ERR_NOT_AVAILABLE / USBH_ERR_DIR
*/
int synopsys_uh_get_ep_inf ( t_usbh_unit_id unit, uint16_t ep_handle, t_usbh_ep_inf * ep_inf )
{
  int    rc = USBH_SUCCESS;
  t_ed * aed;

  aed = NULL;

  if ( USBH_HC_EP_HDL_DEFAULT == ep_handle )
  {
    ep_handle = 0;
  }

  if ( USBH_HC_EP_HDL_INVALID == ep_handle )
  {
    rc = USBH_ERR_NOT_AVAILABLE;
  }
  else
  {
    aed = ed[unit] + ep_handle;
  }

  if ( ( USBH_SUCCESS == rc ) && ( aed >= ed[unit] ) && ( aed < ed[unit] + TOTAL_EP ) )
  {
    if ( ep_inf )
    {
      ep_inf->daddr = aed->daddr;
      ep_inf->ep = aed->ep;
      ep_inf->type = aed->type;
      ep_inf->psize = aed->psize;
      ep_inf->dir = aed->dir;
    }
  }
  else
  {
    rc = USBH_ERR_NOT_AVAILABLE;
  }

  return rc;
} /* synopsys_uh_get_ep_inf */


/*
** Init SYNOPSYS
*/
int synopsys_uh_init ( t_usbh_unit_id unit )
{
  int  rc = USBH_SUCCESS;
  int  oal_rc;

  (void)unit;

  rc = synopsys_uh_hw_init( unit ); /* init SYNOPSYS HW */

  if ( rc == USBH_SUCCESS )
  {
    oal_rc = oal_mutex_create( &synopsys_uh_mutex[unit] );

    if ( oal_rc == OAL_SUCCESS )
    {
      oal_rc = oal_event_create( &synopsys_uh_event[unit] );
    }

#if ( SYNOPSYS_UH_FS_USED )
    if ( ( oal_rc == OAL_SUCCESS )
        && ( unit == SYNOPSYS_UH_IDX_FS ) )
    {
      oal_rc = oal_task_create( &synopsys_uh_task_transfer[unit]
                               , &synopsys_uh_transfer_task_fs_dsc
                               , &synopsys_uh_transfer_task_id[unit] );
    }

#endif

#if ( SYNOPSYS_UH_HS_USED )
    if ( ( oal_rc == OAL_SUCCESS )
        && ( unit == SYNOPSYS_UH_IDX_HS ) )
    {
      oal_rc = oal_task_create( &synopsys_uh_task_transfer[unit]
                               , &synopsys_uh_transfer_task_hs_dsc
                               , &synopsys_uh_transfer_task_id[unit] );
    }

#endif

    if ( oal_rc != OAL_SUCCESS )
    {
      rc = USBH_ERR_RESOURCE;
    }
  }

  if ( rc == USBH_SUCCESS )
  {
    rc = synopsys_uh_hub_init( unit );
  }

  if ( rc == USBH_SUCCESS )
  {
    rc = oal_isr_install( &synopsys_uh_hc_isr_dsc[unit], &synopsys_uh_isr_id[unit] );
  }

  return rc;
} /* synopsys_uh_init */

int synopsys_reset_core ( t_usbh_unit_id unit )
{
  int                rc;
  unsigned int       i;
  t_usbh_ep_inf      ep_inf;
  t_usbh_ep_hub_inf  ep_hub_inf;
  uint16_t           d_ep_hdl;

#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    /* Reset USB OTG HS module. */
    HCC_S( HCC_RCC_AHB1RSTR, OTGHSRST );
    HCC_C( HCC_RCC_AHB1RSTR, OTGHSRST );

    /* Select PHY before soft reset to prevent hang up of */
    /* USB core (undocumented). */
 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )
    HCC_OTG_GUSBCFG_HOST( BASE ) |= ( 1 << 6 );   /* FS sel, no ULPI (bit not present in doc) */
 #else
    HCC_OTG_GUSBCFG_HOST( BASE ) |= ( 1 << 4 )             /* ULPI UTMI sel (bit not present in doc) */
                                    | HCC_M( ULPIEVBUSD ); /* external VBUS */
 #endif

    /* Wait until AHB master state machine is idle. */
    /* Operation of PHY selection shall be finished (undocumented as well). */
    /* Otherwise soft reset can hang up of USB core. */
    while ( ( HCC_OTG_GRSTCTL( BASE ) & HCC_AHBIDL ) == 0 )
    {
    }
  }

#endif /* if ( SYNOPSYS_UH_HS_USED ) */

  /* Do a soft reset. This is an autoclear bit. */
  HCC_OTG_GRSTCTL( BASE ) = HCC_CSRST;

  /* Force Host mode */
  HCC_OTG_GUSBCFG_HOST( BASE ) |= HCC_FHMOD;

  /* Force Host Mode bit needs 25ms to take effect */
  oal_task_sleep( 30 );

  /* Wait until AHB master state machine is idle. */
  while ( ( HCC_OTG_GRSTCTL( BASE ) & HCC_AHBIDL ) == 0 )
  {
  }

#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    HCC_OTG_PCGCCTL_HOST( BASE ) = 0;             /* Restart the Phy Clock */
    HCC_OTG_HCFG( BASE )   = 0;                   /* PHY clock running at 48MHz */

    /* Select PHY again as external VBUS selection bit can be cleared during */
    /* soft reset. */
 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )
    HCC_OTG_GUSBCFG_HOST( BASE ) |= ( 1 << 6 );   /* FS sel, no ULPI (bit not present in doc) */
 #else
    HCC_OTG_GUSBCFG_HOST( BASE ) |= ( 1 << 4 )             /* ULPI UTMI sel (bit not present in doc) */
                                    | HCC_M( ULPIEVBUSD ); /* external VBUS */
 #endif
  }

#endif

  psp_memset( ed[unit], 0, sizeof( ed[unit] ) );
  psp_memset( ch_ed[unit], 0, sizeof( ch_ed[unit] ) );
  psp_memset( &pending_ed[unit], 0, sizeof( pending_ed[unit] ) );
  psp_memset( &c_uht[unit], 0, sizeof( c_uht[unit] ) );
  np_pending_ed_cnt[unit] = 0;
  synopsys_uh_disconn[unit] = 0;
  np_ft_remain[unit] = 0;

#if ( SYNOPSYS_UH_FS_USED || ( SYNOPSYS_UH_HS_USED && ( FORCE_FSLS_ON_HS != 0 ) ) )
 #if ( FORCE_FSLS_ON_HS == 0 )
  if ( unit == SYNOPSYS_UH_IDX_FS )
 #endif
  {
    HCC_S( HCC_OTG_GCCFG_HOST( BASE ), PWRDWN );  /* deactivate power down */
    HCC_OTG_HCFG( BASE ) = HCC_V( FSLSPCS, 0 ) | HCC_V( FSLSS, 1 );
  }

#endif

  for ( i = 0 ; i < TRANSFER_CHANNELS ; i++ )       /* enable successful and abnormal completion */
  {                                                 /* interrupts for all channels */
    HCC_OTG_HCINTMSK( BASE, i ) = HCC_M( NAK ) | HCC_M( ACK ) | HCC_M( NYET )
                                  | HCC_M( XFRC ) | HCC_M( CHH ) | HCC_M( TXERR )
                                  | HCC_M( WKUPINT )
#if ( SYNOPSYS_UH_HS_USED && ( 0 == FORCE_FSLS_ON_HS ) )
                                  | HCC_M( STALL )
#endif
    ;
  }

  HCC_OTG_GINTMSK_HOST( BASE ) = 0;
  HCC_OTG_GAHBCFG_HOST( BASE ) = 0;

  HCC_S( HCC_OTG_GINTMSK_HOST( BASE ), HCINT );                     /* enable HCINT interrupts */
  HCC_S( HCC_OTG_GINTMSK_HOST( BASE ), RXFLVL );                    /* enable RXFLVL interrupts */
  HCC_S( HCC_OTG_GINTMSK_HOST( BASE ), SOF );                       /* enable SOF interrupts */
  HCC_S( HCC_OTG_GINTMSK_HOST( BASE ), WKUPINT );                   /* enable WKUPINT interrupts */
#if OAL_INTERRUPT_ENABLE
  HCC_S( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );                      /* enable interrupts */
#endif

  ep_inf.daddr = 0;
  ep_inf.ep = 0;
  ep_inf.type = USBH_TYPE_CONTROL;
  ep_inf.dir = USBH_DIR_ANY;
  ep_inf.psize = 8;
  ep_inf.interval = 0;

  ep_hub_inf.dev_speed = 0;
  ep_hub_inf.hub_daddr = 0;
  ep_hub_inf.hub_port = 0;
  ep_hub_inf.hub_speed = 0;

  rc = synopsys_uh_add_ep( unit, &ep_inf, &ep_hub_inf, &d_ep_hdl );

  if ( rc == USBH_SUCCESS )
  {
    rc = synopsys_uh_hub_start( unit );
  }

  return rc;
} /* synopsys_reset_core */



/*
** Start Synopsys host controller
*/
int synopsys_uh_start ( t_usbh_unit_id unit )
{
  int  rc;

  rc = synopsys_uh_hw_start( unit );    /* Start Synopsys HW */

  if ( rc == USBH_SUCCESS )
  {
    rc = synopsys_reset_core( unit );

    if ( rc == USBH_SUCCESS )
    {
      rc = synopsys_uh_hub_start( unit );   /* start root HUB */

      if ( rc == USBH_SUCCESS )
      {
        synopsys_uh_hub_it_enable( unit ); /* enable hub interrupt */

        rc = oal_isr_enable( synopsys_uh_isr_id[unit] );
      }
    }
  }

  return rc;
} /* synopsys_uh_start */




/*
** Stop Synopsys controller
*/
int synopsys_uh_stop ( t_usbh_unit_id unit )
{
  int  rc;


#if OAL_INTERRUPT_ENABLE
  HCC_C( HCC_OTG_GAHBCFG_HOST( BASE ), GINT );
#endif
  rc = oal_isr_disable( synopsys_uh_hc_isr_dsc->id );               /* disable interrupts */

  if ( rc == OAL_SUCCESS )
  {
    rc = synopsys_uh_hub_stop( unit );                            /* stop HUB */
  }

  if ( rc == USBH_SUCCESS )
  {
    rc = synopsys_uh_hw_stop( unit );                             /* stop HW */

    if ( rc == USBH_SUCCESS )
    {
      oal_task_sleep( 100 ); /* This is to avoid restarting the module too fast after stop */
    }
  }

  return rc;
} /* synopsys_uh_stop */


/*
** Get memory handler
** Input: unit - unit ID
*/
t_hcc_mem_hdl synopsys_uh_get_mem_hdl ( t_usbh_unit_id unit )
{
  (void)unit;
  return SYNOPSYS_UH_MEM_HDL;
}

int synopsys_uh_get_frame_number ( t_usbh_unit_id unit, uint32_t * frame )
{
  uint32_t  rframe;
  uint32_t  hprt;

  rframe = synopsys_get_hfnum( unit );
  *frame = HCC_R( rframe, FRNUM );            /* get current frame number */

  hprt = HCC_R( HCC_OTG_HPRT( BASE ), PSPD );  /* read port speed */
  if ( hprt == HCC_PSPD_HIGH )
  {
    *frame >>= 3;                              /* divide by 8 if high speed */
  }

  return USBH_SUCCESS;
}


/*
** Delete Synopsys HC
*/
int synopsys_uh_delete ( t_usbh_unit_id unit )
{
  int  rc;

  rc = USBH_SUCCESS;

  oal_mutex_get( &synopsys_uh_mutex[unit] );

  if ( oal_task_delete( &synopsys_uh_task_transfer[unit] ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  oal_mutex_put( &synopsys_uh_mutex[unit] );

  if ( oal_mutex_delete( &synopsys_uh_mutex[unit] ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_event_delete( &synopsys_uh_event[unit] ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( oal_isr_delete( synopsys_uh_isr_id[unit] ) != OAL_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  if ( synopsys_uh_hw_delete( unit ) != USBH_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  return rc;
} /* synopsys_uh_delete */

