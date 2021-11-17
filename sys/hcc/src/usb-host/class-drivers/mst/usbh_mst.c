/***************************************************************************
 *
 *            Copyright (c) 2006-2016 by HCC Embedded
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
#include <stddef.h>
#include <stdint.h>
#include "../../../psp/include/psp_endianness.h"
#include "../../usb-driver/common/usb_host.h"
#include "../../usb-driver/common/usbh_utils.h"
#include "../../../oal/oal_event.h"
#include "../../../api/api_usbh_mst.h"
#include "scsi_com.h"

#include "../../../version/ver_usbh_mst.h"
#if VER_USBH_MST_MAJOR != 3 || VER_USBH_MST_MINOR != 7
 #error Incompatible USBH_MST version number!
#endif
#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_psp_endianness.h"
#if VER_PSP_ENDIANNESS_MAJOR != 1
 #error Incompatible PSP_ENDIANNESS version number!
#endif

#define MST_CLASS            0x08
#define MST_SCLASS_SCSI      0x06   /* SCSI subclass */
#define MST_SCLASS_SFF_8070I 0x05   /* SFF-8070i subclass */
#define MST_SCLASS_ATAPI     0x02   /* ATAPI subclass */
#define MST_PROTOCOL         0x50

#define CBW_SIGNATURE        0x55534243
#define CSW_SIGNATURE        0x55534253

#define USB_RETRY_COUNT      3

#define EP0                  0
#define IN                   1
#define OUT                  2
static const t_usbh_cd_ep_dsc  mst_cd_ep_dsc[] =
{
  USBH_EP_DSC( 1, USBH_TYPE_CONTROL, 0 )
  , USBH_EP_DSC( 1, USBH_TYPE_BULK, USBH_DIR_IN )
  , USBH_EP_DSC( 1, USBH_TYPE_BULK, USBH_DIR_OUT )
  , 0
};

typedef struct
{
  uint8_t          present;
  t_usbh_port_hdl  port_hdl;
  t_usbh_ifc_hdl   ifc_hdl;
  t_usbh_ep_hdl    ep_hdl[3];
  t_usbh_ntf_fn    con_ntf_fn;
  t_scsi_hdl       scsi_hdl;
  uint8_t          nlun;
#if OAL_TASK_POLL_MODE == 0
  oal_event_t      event;
#endif
} t_mst_info;
t_mst_info  mst_info[SCSI_MAX_UNITS];

static uint8_t usb_mst_getnlun ( t_mst_info * mi );

/* class specific requests */
#define RQMST_MASS_STORAGE_RESET 0xffu
#define RQMST_GET_MAX_LUN        0xfeu


static t_usbh_ep_hdl * mst_check ( t_usbh_port_hdl port_hdl
                                  , t_usbh_dsc_par * dsc
                                  , t_usbh_ep_hdl ep0_hdl
                                  , t_usbh_dev_hdl * dev_hdl );
static int mst_connect ( t_usbh_dev_hdl dev_hdl, t_usbh_ifc_hdl ifc_hdl );
static int mst_disconnect ( t_usbh_dev_hdl dev_hdl );


/***** MST CD descriptor *****/
const t_usbh_cd  mst_cd =
{
  0, 0              /* VID, PID */
  , mst_check       /* check */
  , mst_connect     /* connect */
  , mst_disconnect  /* disconnect */
  , NULL            /* descriptor */
  , mst_cd_ep_dsc   /* CD EP dsc */
};


static int usb_mst_transfer ( t_scsi_com_unit_id uid
                             , uint8_t lun_id
                             , uint8_t dir
                             , uint8_t * cmd
                             , uint8_t cmd_length
                             , uint8_t * buf
                             , uint32_t buf_length );
static uint8_t usb_mst_state ( t_scsi_com_unit_id uid );

static const t_scsi_com  mst_scsi_com =
{
  USBH_SCSI_COM_NAME
  , usb_mst_transfer
  , usb_mst_state
};



/*
** mst_check
**
** Check whether current interface is mass storage
**
** Input: port_hdl - port handler
**        dsc - descriptors
**        ep0_hdl - endpoint 0 handler
** Output: dev_hdl - device handler
** Return: NULL - not found
**         otherwise pointer to ep_hdl array
*/
static t_usbh_ep_hdl * mst_check ( t_usbh_port_hdl port_hdl, t_usbh_dsc_par * dsc, t_usbh_ep_hdl ep0_hdl, t_usbh_dev_hdl * dev_hdl )
{
  (void)ep0_hdl;
  if ( ( dsc->ifc->_class == MST_CLASS )
      && ( ( dsc->ifc->sclass == MST_SCLASS_SCSI ) || ( dsc->ifc->sclass == MST_SCLASS_SFF_8070I ) || ( dsc->ifc->sclass == MST_SCLASS_ATAPI ) )
      && ( dsc->ifc->protocol == MST_PROTOCOL ) )
  {
    unsigned int  i;
    for ( i = 0 ; i < SCSI_MAX_UNITS && mst_info[i].present ; i++ )
    {
    }

    if ( i < SCSI_MAX_UNITS )
    {
      mst_info[i].port_hdl = port_hdl;
      *dev_hdl = mst_info + i;
      return mst_info[i].ep_hdl;
    }
  }

  return NULL;
} /* mst_check */


/*
** mst_connect
**
** Connect mass storage device
** Callback function for port manager class driver handler.
**
** Input: dev_hdl - device handler
**        ifc_hdl - interface handler
** Return: USBH_SUCCESS - if found
**         USBH_ERR_NOT_AVAILABLE - not found
*/
static int mst_connect ( t_usbh_dev_hdl dev_hdl, t_usbh_ifc_hdl ifc_hdl )
{
  t_mst_info * mi = (t_mst_info *)dev_hdl;
  int          rc = USBH_ERR_NOT_AVAILABLE;

  if ( ( mi->ep_hdl[EP0] != USBH_EP_HDL_INVALID ) && ( mi->ep_hdl[IN] != USBH_EP_HDL_INVALID ) && ( mi->ep_hdl[OUT] != USBH_EP_HDL_INVALID ) )
  {
    mi->nlun = usb_mst_getnlun( mi );
    if ( mi->nlun )
    {
      mi->ifc_hdl = ifc_hdl;
      mi->scsi_hdl = scsi_open_device( mi->nlun, &mst_scsi_com, (t_scsi_com_unit_id)( mi - mst_info ) );
      if ( mi->scsi_hdl != SCSI_HDL_INVALID )
      {
        mi->present = 1;
        rc = USBH_SUCCESS;
        if ( mi->con_ntf_fn )
        {
          (void)mi->con_ntf_fn( (t_usbh_unit_id)( mi - mst_info ), USBH_NTF_CONNECT );   /* connect notification */
        }
      }
    }
  }

  return rc;
} /* mst_connect */


/*
** mst_disconnect
**
** Input: dev_hdl - device handler
**
** Callback function for usb host class driver handler.
*/
static int mst_disconnect ( t_usbh_dev_hdl dev_hdl )
{
  t_mst_info * mi = (t_mst_info *)dev_hdl;

  if ( mi->con_ntf_fn )
  {
    (void)mi->con_ntf_fn( (t_usbh_unit_id)( mi - mst_info ), USBH_NTF_DISCONNECT );  /* connect notification */
  }

  mi->present = 0;
  scsi_close_device( mi->scsi_hdl );

  return USBH_SUCCESS;
}


/*
** Get current state of the device.
** RETURN: USBH_CONNECTED/USBH_DISCONNECTED/USBH_CHANGED
*/
static uint8_t usb_mst_state ( t_scsi_com_unit_id uid )
{
  t_mst_info * mi = mst_info + (t_usbh_unit_id)uid;
  uint8_t      rc = SCSI_ST_DISCONNECTED;
  uint8_t      frc;

  if ( mi->present )
  {
    frc = usbh_get_dev_state( mi->ifc_hdl );
    if ( frc & USBH_STATE_CONNECTED )
    {
      rc = SCSI_ST_CONNECTED;
      if ( frc & USBH_STATE_CHANGED )
      {
        rc |= SCSI_ST_CHANGED;
      }
    }
  }

  return rc;
} /* usb_mst_state */


/*
** Get number of logical units
*/
static uint8_t usb_mst_getnlun ( t_mst_info * mi )
{
  uint8_t        nlun;
  int            rc;
  unsigned char  setup[8] =
  {
    ( 1 << 7 ) | ( 1 << 5 ) | 1 /* in, class specific, to interface */
    , RQMST_GET_MAX_LUN         /* command */
    , 0, 0                      /* value = 0 */
    , 0, 0                      /* index = 0 */
    , 1, 0                      /* length = 1 */
  };

  rc = usbh_receive_control_b( mi->ep_hdl[EP0], (uint8_t *)setup, &nlun, 1, NULL );
  if ( rc == USBH_SUCCESS )
  {
    ++nlun;
  }
  else if ( rc == USBH_ERR_TRANSFER )
  {
    nlun = 1;
  }
  else
  {
    nlun = 0;
  }

  return nlun;
} /* usb_mst_getnlun */


/*
** Execute mass storage reset
*/
static int usb_mst_reset ( t_mst_info * mi )
{
  unsigned char  setup[8] =
  {
    ( 0 << 7 ) | ( 1 << 5 ) | 1 /*out, class specific, to interface */
    , RQMST_MASS_STORAGE_RESET  /* command */
    , 0, 0                      /* value = 0 */
    , 0, 0                      /* index = 0 */
    , 0, 0                      /* length = 0 */
  };

  return usbh_send_control_b( mi->ep_hdl[EP0], (uint8_t *)setup, NULL, 0, NULL );
}


/*
** Clear stall on IN endpoint
*/
static int usb_mst_clear_stall_rd ( t_mst_info * mi )
{
  return usbh_clear_stall( mi->ep_hdl[EP0], mi->ep_hdl[IN] );
}


/*
** Clear stall on OUT endpoint
*/
static int usb_mst_clear_stall_wr ( t_mst_info * mi )
{
  return usbh_clear_stall( mi->ep_hdl[EP0], mi->ep_hdl[OUT] );
}


/*
** Execute soft reset recovery.
** First reset mass storage and then clear stall on both endpoints
*/
static int usb_mst_soft_reset_recovery ( t_mst_info * mi )
{
  int  rc;

  /* Send "soft" reset. (request on ep 0)*/
  rc = usb_mst_reset( mi );
  if ( rc == USBH_SUCCESS )
  {
    /* Clear stall on bulk in */
    rc = usb_mst_clear_stall_rd( mi );
    if ( rc == USBH_SUCCESS )
    {
      /* Clear stall on bulk out */
      rc = usb_mst_clear_stall_wr( mi );
    }
  }

  return rc;
} /* usb_mst_soft_reset_recovery */


/*
** MST transfer
*/
static int usb_mst_transfer ( t_scsi_com_unit_id uid
                             , uint8_t lun_id
                             , uint8_t dir
                             , uint8_t * cmd
                             , uint8_t cmd_length
                             , uint8_t * buf
                             , uint32_t buf_length )
{
  static uint32_t  tag = 0x0;

  t_mst_info     * mi = mst_info + (t_usbh_unit_id)uid;
  uint8_t          cbw[31];
  uint8_t          csw[13];
  int              retry_cmd, retry_csw;
  uint32_t         r;
  int              rc = ERR_IO_NONE;
  int              frc;
  uint32_t         length;
  t_usbh_transfer  tr;
  uint8_t          b_short_packet;

#if OAL_TASK_POLL_MODE
  oal_event_t * p_event = NULL;
#else
  oal_event_t * p_event = &mi->event;
#endif


  /* Create command block wrapper. */
  PSP_WR_BE32( cbw, CBW_SIGNATURE )   /* signature */
  ;
  tag++;
  PSP_WR_LE32( cbw + 4, tag )
  ;                                 /* TAG */
  PSP_WR_LE32( &cbw[8], buf_length )
  ;                                 /* transfer length */
  if ( dir == DIR_OUT )
  {
    cbw[12] = 0;
  }
  else
  {
    cbw[12] = 0x80;                 /* flags */
  }

  cbw[13] = lun_id;                 /* LUN */
  cbw[14] = cmd_length;             /* command lentgth */

  for ( r = 0 ; r < cmd_length ; r++ )       /* copy command to cbw */
  {
    cbw[15 + r] = *( (uint8_t *)cmd + r );
  }

  while ( r < 16 )                  /* clear the remaining area */
  {
    cbw[15 + r++] = 0;
  }

  b_short_packet = FALSE;
  retry_cmd = USB_RETRY_COUNT;
  while ( retry_cmd-- )
  {
    length = 0;

    /* Send command */
    tr.eph = mi->ep_hdl[OUT];

    tr.buf = cbw;
    tr.size = 31;
    tr.toggle = USBH_TOGGLE_PRESERVE;
    tr.timeout = USBH_TIMEOUT_BULK;
    tr.cb_fn = NULL;
    tr.p_event = p_event;
    if ( usbh_transfer( &tr, USBH_MODE_BLOCK ) != USBH_SUCCESS )   /* command write failed */
    {
      if ( retry_cmd )                                        /* do reset recovery if not expired */
      {
        if ( usb_mst_soft_reset_recovery( mi ) == USBH_SUCCESS )
        {
          continue;                                         /* retry command */
        }
      }

      rc = ERR_IO_REMOVED;
      break;
    }

    /* Send/receive data if needed */
    if ( buf_length && ( dir != DIR_NONE ) )
    {
      tr.buf = buf;
      tr.size = buf_length;
      tr.toggle = USBH_TOGGLE_PRESERVE;
      tr.timeout = USBH_TIMEOUT_BULK;
      tr.cb_fn = NULL;
      tr.p_event = p_event;

      if ( dir == DIR_IN )                                      /* receive */
      {
        tr.eph = mi->ep_hdl[IN];
        frc = usbh_transfer( &tr, USBH_MODE_BLOCK );
        if ( ( frc == USBH_SUCCESS ) || ( frc == USBH_SHORT_PACKET ) )    /* data receive failed */
        {
          length = tr.csize;

          if ( frc == USBH_SHORT_PACKET )
          {
            b_short_packet = TRUE;
          }
        }
        else
        {
          if ( usb_mst_clear_stall_rd( mi ) != USBH_SUCCESS )     /* clear stall */
          {
            rc = ERR_IO_REMOVED;                              /* if failed set error code */
            break;
          }
          else
          {
            rc = ERR_IO_NOT_SUPP;                             /* receive failed, Clear Stall succeeded */
          }
        }
      }
      else                                                  /* send */
      {
        tr.eph = mi->ep_hdl[OUT];
        frc = usbh_transfer( &tr, USBH_MODE_BLOCK );
        if ( frc != USBH_SUCCESS )                              /* data send failed */
        {
          if ( usb_mst_clear_stall_wr( mi ) != USBH_SUCCESS )     /* clear stall */
          {
            rc = ERR_IO_REMOVED;                              /* if failed set error code */
            break;
          }
        }
      }
    }

    /* read CSW */
    retry_csw = 2;
    do
    {
      tr.eph = mi->ep_hdl[IN];
      tr.buf = csw;
      tr.size = 13;
      tr.toggle = USBH_TOGGLE_PRESERVE;
      tr.timeout = USBH_TIMEOUT_BULK;
      tr.cb_fn = NULL;
      tr.p_event = p_event;

      frc = usbh_transfer( &tr, USBH_MODE_BLOCK );
      if ( frc == USBH_SUCCESS )
      {
        break;
      }

      frc = usb_mst_clear_stall_rd( mi );                       /* clear stall */
    }
    while ( --retry_csw && frc == USBH_SUCCESS );

    if ( frc != USBH_SUCCESS )                                  /* check if succeeded */
    {
      rc = ERR_IO_REMOVED;
      break;
    }

    /* retry command in case CSW couldn't be received, bad signature, bad TAG or not meaningful CSW */
    if ( ( retry_csw == 0 )
        || ( PSP_RD_BE32( csw ) != CSW_SIGNATURE )
        || ( tag != PSP_RD_LE32( csw + 4 ) )
        || ( csw[12] >= 2 )
       )
    {
      if ( retry_cmd )                                        /* can be retried? */
      {
        if ( usb_mst_soft_reset_recovery( mi ) == USBH_SUCCESS )  /* yes, execute soft recovery */
        {
          continue;                                         /* succeeded, retry command */
        }
      }

      rc = ERR_IO_REMOVED;                                  /* error occured */
      break;                                                /* stop processing */
    }

    /* Check if transfer is complete */
    if ( ( csw[12] == 0 )
        && (    ( ( dir == DIR_OUT ) && PSP_RD_LE32( csw + 8 ) )
            || ( ( dir == DIR_IN ) && ( ( length != buf_length ) && ( b_short_packet == FALSE ) ) ) )
        && ( rc != ERR_IO_NOT_SUPP )  /* don't retry if device has stalled the request */
       )
    {                                                       /* command is not complete */
      buf += ( buf_length - PSP_RD_LE32( csw + 8 ) );       /* update pointer */
      buf_length -= PSP_RD_LE32( csw + 8 );                 /* decrease length */
      ++retry_cmd;                                          /* increase retry (to ignore it) */
      continue;                                             /* and retry */
    }

    if ( csw[12] == 1 )                                         /* check condition status */
    {
      /* Check if the command was accepted by the device */
      if ( retry_csw == 1 )
      {
        /* Command was refused (STALLed). */
        rc = ERR_IO_NOT_SUPP;
      }
      else
      {
        /* Command was accepted. */
        rc = ERR_IO_CHECK;
      }

      break;
    }

    break;
  }

  return rc;
} /* usb_mst_transfer */



/*
** mst_register_ntf
**
** Register notification
**
** Input: ntf - notification type
**        uid - unit ID
**        ntf_fn - notification function
** Return: 0 - success / other if error
*/
int usbh_mst_register_ntf ( t_usbh_unit_id uid, t_usbh_ntf ntf, t_usbh_ntf_fn ntf_fn )
{
  int  rc = USBH_SUCCESS;

  if ( uid < SCSI_MAX_UNITS )
  {
    t_mst_info * p_mi = mst_info + uid;

    if ( ( ntf == USBH_NTF_CONNECT ) || ( ntf == USBH_NTF_DISCONNECT ) )
    {
      p_mi->con_ntf_fn = ntf_fn;
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }
  else
  {
    rc = USBH_ERR_INVALID;
  }

  return rc;
} /* usbh_mst_register_ntf */


/*
** usbh_mst_present
**
** Check if an mst device is connected or not.
*/
int usbh_mst_present ( t_usbh_unit_id uid )
{
  return (int)mst_info[uid].present;
}


/*
** usbh_mst_get_port_hdl
**
** Get port handler.
**
** Input:  uid - unit ID
** Return: Port handler (or USBH_PORT_HDL_INVALID)
*/
t_usbh_port_hdl usbh_mst_get_port_hdl ( t_usbh_unit_id uid )
{
  t_usbh_port_hdl  rc = USBH_PORT_HDL_INVALID;

  if ( mst_info[uid].present )
  {
    rc = mst_info[uid].port_hdl;
  }

  return rc;
}


/*
** Initialize mass storage module
*/
int usbh_mst_init ( void )
{
  int           rc = USBH_SUCCESS;
  unsigned int  i;
  t_mst_info  * mi;

  for ( i = 0 ; i < SCSI_MAX_UNITS ; i++ )
  {
    mi = mst_info + i;
    mi->present = 0;
    mi->con_ntf_fn = NULL;
#if OAL_TASK_POLL_MODE == 0
    if ( oal_event_create( &mi->event ) != OAL_SUCCESS )
    {
      rc = USBH_ERR_RESOURCE;
    }

#endif
  }

  return rc;
} /* usbh_mst_init */


/*
** usbh_mst_start
**
** Start class driver
**
** Return: USBH_SUCCESS - success / other if error
*/
int usbh_mst_start ( void )
{
  int  rc = USBH_SUCCESS;

  if ( usbh_add_cd( &mst_cd ) != USBH_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  return rc;
}


/*
** usbh_mst_stop
**
** Stop class driver
**
** Return: USBH_SUCCESS - success / other if error
*/
int usbh_mst_stop ( void )
{
  int  rc = USBH_SUCCESS;

  if ( usbh_delete_cd( &mst_cd ) != USBH_SUCCESS )
  {
    rc = USBH_ERR_RESOURCE;
  }

  return rc;
}


/*
** usbh_mst_delete
**
** Delete class driver
**
** Return: USBH_SUCCESS - success / other if error
*/
int usbh_mst_delete ( void )
{
  int  rc = USBH_SUCCESS;

#if OAL_TASK_POLL_MODE == 0
  unsigned int  i;
  t_mst_info  * mi;

  for ( i = 0 ; i < SCSI_MAX_UNITS ; i++ )
  {
    mi = mst_info + i;
    if ( oal_event_delete( &mi->event ) != OAL_SUCCESS )
    {
      rc = USBH_ERR_RESOURCE;
    }
  }

#endif

  return rc;
} /* usbh_mst_delete */


