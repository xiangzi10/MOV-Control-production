/***************************************************************************
 *
 *            Copyright (c) 2006-2014 by HCC Embedded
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
#include "../../../psp/include/psp_types.h"
#include "../../../psp/include/psp_endianness.h"
#include "../../../psp/include/psp_string.h"
#include "../../../config/config_usb_host.h"
#include "../../../oal/oal_task.h"
#include "usb_host.h"
#include "usbh_utils.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_psp_endianness.h"
#if VER_PSP_ENDIANNESS_MAJOR != 1
 #error Incompatible PSP_ENDIANNESS version number!
#endif
#include "../../../version/ver_psp_string.h"
#if VER_PSP_STRING_MAJOR != 1
 #error Incompatible PSP_STRING version number!
#endif


typedef struct
{
  t_usbh_ep_hdl  ep0_hdl;                 /* EP0 handler */
  uint8_t        psize_sh;                /* EP0 packet size is 2^psize_sh */

  uint8_t        cfg_idx;                     /* configuration index */
  uint16_t       cfg_size;                    /* configuration descriptor size */
  uint16_t       cfg_pos;                     /* absolute position in the config descriptor */
  uint16_t       buf_pos;                     /* position in the buffer */
  uint16_t       valid_size;                  /* valid no. bytes in the buffer */
  uint8_t        buf[USBH_CFG_DESC_BUF_SIZE]; /* buffer for the data */
} t_cfg_info;
static t_cfg_info  cfg_info;              /* config descriptor information */



/*
** usbh_fill_setup_packet
** Fill setup packet.
**
** INPUT: dir - direction: STP_DIR_*
**        type - type: STP_TYPE_*
**        recipient - STP_RECIPIENT_*
**        req - request: STDRQ_*
**        val - value
**        idx - index
**        len - length
** OUTPUT: dst - destination address
**
*/
void usbh_fill_setup_packet ( uint8_t * dst, uint8_t dir, uint8_t type, uint8_t recipient, uint8_t req, uint16_t val, uint16_t idx, uint16_t len )
{
  dst[0] = (uint8_t)( dir | type | recipient );
  dst[1] = req;
  PSP_WR_LE16( dst + 2, val )
  ;
  PSP_WR_LE16( dst + 4, idx )
  ;
  PSP_WR_LE16( dst + 6, len )
  ;
}


/*
** usbh_clear_stall
** Clear stall
**
** INPUT: ep0_hdl - endpoint 0 handle
**        ep_hdl - stalled endpoint handle
** RETURN: USBH_*
*/
int usbh_clear_stall ( t_usbh_ep_hdl ep0_hdl, t_usbh_ep_hdl ep_hdl )
{
  uint8_t        setup[8];
  t_usbh_ep_inf  ep_inf;
  int            rc;

  rc = usbh_get_ep_inf( ep_hdl, &ep_inf );
  if ( rc == USBH_SUCCESS )
  {
    if ( ep_inf.dir == USBH_DIR_IN )
    {
      ep_inf.ep |= 0x80;
    }

    usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_ENDPT
                           , STDRQ_CLEAR_FEATURE, FEAT_SEL_ENDPOINT_HALT, ep_inf.ep, 0 );
    rc = usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );
    if ( rc == USBH_SUCCESS )
    {
      rc = usbh_clear_toggle( ep_hdl );
    }
  }

  return rc;
} /* usbh_clear_stall */


/*
** usbh_rwkup_enable
** Enable Remote Wakeup on the device
**
** INPUT: ep0_hdl - ep0 handle
** RETURN: USBH_*
*/
int usbh_rwkup_enable ( t_usbh_ep_hdl ep0_hdl )
{
  uint8_t  setup[8];

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_SET_FEATURE, FEAT_SEL_REMOTE_WAKEUP, 0, 0 );

  return usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );
} /* usbh_rwkup_enable */


/*
** usbh_rwkup_disable
** Disable Remote Wakeup on the device
**
** INPUT: ep0_hdl - ep0 handle
** RETURN: USBH_*
*/
int usbh_rwkup_disable ( t_usbh_ep_hdl ep0_hdl )
{
  uint8_t  setup[8];

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_CLEAR_FEATURE, FEAT_SEL_REMOTE_WAKEUP, 0, 0 );

  return usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );
} /* usbh_rwkup_disable */


/*
** usbh_test_mode_enable
** Enable test mode in the device
**
** INPUT: ep0_hdl - ep0 handle
** RETURN: USBH_*
*/
int usbh_test_mode_enable ( t_usbh_ep_hdl ep0_hdl, t_usbh_test_mode mode )
{
  uint8_t  setup[8];

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_SET_FEATURE, FEAT_SEL_TEST_MODE, (uint16_t)( (uint16_t)mode << 8 ), 0 );

  return usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );
} /* usbh_test_mode_enable */


/*
** usbh_get_dev_dsc
** Get device descriptor
**
** INPUT: ep0_hdl - endpoint 0 handle
** OUTPUT: res - pointer to device descriptor structure
** RETURN: USBH_*
*/
int usbh_get_dev_dsc ( t_usbh_ep_hdl ep0_hdl, t_usbh_dev_dsc * res )
{
  uint8_t  setup[8];
  uint8_t  dev_dsc[DEVDESC_SIZE];
  int      rc;

  usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_GET_DESCRIPTOR, ( STDDTYPE_DEVICE << 8 ) | 0, 0
                         , DEVDESC_SIZE );

  rc = usbh_receive_control_b( ep0_hdl, setup, dev_dsc, DEVDESC_SIZE, NULL );
  if ( rc == USBH_SUCCESS )
  {
    /* Check returned descriptor type and length (ignore extra bytes). */
    if ( ( USBDSC_TYPE( dev_dsc ) == STDDTYPE_DEVICE )
        && ( USBDSC_LENGTH( dev_dsc ) == DEVDESC_SIZE ) )
    {
      res->_class = DEVDESC_CLASS( dev_dsc );
      res->sclass = DEVDESC_SCLASS( dev_dsc );
      res->protocol = DEVDESC_PROTOCOL( dev_dsc );
      res->rev = DEVDESC_REV( dev_dsc );
      res->vid = DEVDESC_VID( dev_dsc );
      res->pid = DEVDESC_PID( dev_dsc );
      res->ncfg = DEVDESC_NCFG( dev_dsc );
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_get_dev_dsc */


/*
** usbh_get_cfg_dsc
** Get configuration descriptor
**
** INPUT: ep0_hdl - endpoint 0 handle
**        idx - index
** OUTPUT: res - pointer to configuration descriptor structure
** RETURN: USBH_*
*/
int usbh_get_cfg_dsc ( t_usbh_ep_hdl ep0_hdl, uint8_t idx, t_usbh_cfg_dsc * res )
{
  uint8_t        setup[8];
  t_usbh_ep_inf  ep0_inf;
  int            rc;

  usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_GET_DESCRIPTOR, (uint16_t)( ( STDDTYPE_CONFIGURATION << 8 ) | idx )
                         , 0, CONFDESC_SIZE );
  rc = usbh_receive_control_b( ep0_hdl, setup, &cfg_info.buf[0], CONFDESC_SIZE, NULL );  /* get configuration descriptor */
  if ( rc == USBH_SUCCESS )
  {
    /* decode configuration descriptor elements */
    res->nifc = CONFDESC_INTRFACES( cfg_info.buf );
    res->ndx = CONFDESC_NDX( cfg_info.buf );
    res->str = CONFDESC_STR( cfg_info.buf );
    res->attrib = CONFDESC_ATTRIB( cfg_info.buf );
    res->max_power = CONFDESC_MAX_POW( cfg_info.buf );

    rc = usbh_get_ep_inf( ep0_hdl, &ep0_inf );
    if ( rc == USBH_SUCCESS )
    {
      cfg_info.ep0_hdl = ep0_hdl;
      cfg_info.cfg_idx = idx;
      if ( ep0_inf.psize != 0 )
      {
        cfg_info.psize_sh = 3;
        ep0_inf.psize >>= 4;
        do
        {
          ep0_inf.psize >>= 1;
          ++cfg_info.psize_sh;
        }
        while ( ep0_inf.psize != 0 );
      }
      else
      {
        rc = USBH_ERROR;
      }

      cfg_info.cfg_size = CONFDESC_TOTLENGTH( &cfg_info.buf[0] );
      cfg_info.cfg_pos = 0;
      cfg_info.buf_pos = 0;
      cfg_info.valid_size = 0;
    }
  }

  return rc;
} /* usbh_get_cfg_dsc */


/*
** usbh_get_next_cfg_dsc
**
** Get the pointer to the next descriptor within the configuration descriptor.
** This function works with any config descriptor size even if size of
** cfg_info.buf is smaller. For the first time it'll read the max. possible
** bytes from the descriptor to the buffer. If the next descriptor overflows
** the buffer then valid bytes will be copied to the beginning, config descriptor
** will be read again, it'll drop the needless packets and read the max. possible
** packets to the free portion of the buffer.
** NOTE that usbh_get_cfg_dsc must always be called before this function!
**
** Return: pointer to next descriptor or NULL if error or no more descriptors
*/
uint8_t * usbh_get_next_cfg_dsc ( void )
{
  uint8_t        * rc;                   /* return pointer */
  int              frc;                  /* function call return value */
  t_usbh_transfer  uht;                  /* transfer descriptor */
  uint8_t          setup[8];             /* setup packet */
  uint16_t         req_size;             /* requested size */
  uint32_t         tmp_size;             /* read size for read size and drop size */
  uint16_t         cfg_pos;              /* position in the config descriptor */
  uint16_t         free_size_fp;         /* full packets free size */
  uint8_t          act_dsc_size;         /* following descritor size */

  tmp_size = 0;
  rc = NULL;
  if ( cfg_info.cfg_pos < cfg_info.cfg_size )        /* if config descriptor not fully processed */
  {
    frc = USBH_SUCCESS;
    act_dsc_size = cfg_info.buf[cfg_info.buf_pos];   /* get next descriptor size */

    /* check if next data chunk(s) needs to be read over the USB */
    if ( ( cfg_info.buf_pos == cfg_info.valid_size )                        /* all data processed in the buffer */
        || ( ( cfg_info.buf_pos + act_dsc_size ) > cfg_info.valid_size ) )  /* next descriptor overflows */
    {
      if ( cfg_info.buf_pos < cfg_info.valid_size )           /* check if there is remaining valid data */
      {
        cfg_info.valid_size -= cfg_info.buf_pos;              /* keep valid data size */
        psp_memcpy( (void *)cfg_info.buf, (void *)( cfg_info.buf + cfg_info.buf_pos ), cfg_info.valid_size );
      }
      else
      {
        cfg_info.valid_size = 0;
      }

      cfg_info.buf_pos = 0;                                   /* reset position in the buffer */

      /* calculate total read data from the config descriptor */
      cfg_pos = (uint16_t)( cfg_info.cfg_pos + cfg_info.valid_size );

      /* calculate size of full EP0 packets that fits in the available free space */
      free_size_fp = (uint16_t)( ( USBH_CFG_DESC_BUF_SIZE - cfg_info.valid_size ) & ~( ( 1u << cfg_info.psize_sh ) - 1 ) );
      if ( ( USBH_CFG_DESC_BUF_SIZE - cfg_info.valid_size ) > ( cfg_info.cfg_size - cfg_pos ) )
      {                                                       /* check if total remaining size fits in free space */
        req_size = (uint16_t)( cfg_info.cfg_size - cfg_pos ); /* if yes, set requested size to it */
      }
      else
      {
        req_size = free_size_fp;                              /* otherwise set it to full packets */
      }

      if ( free_size_fp )                                     /* check space for at least one full packet */
      {                                                       /* space available */
        usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                               , STDRQ_GET_DESCRIPTOR
                               , (uint16_t)( ( STDDTYPE_CONFIGURATION << 8 ) | cfg_info.cfg_idx )
                               , 0, (uint16_t)( cfg_pos + req_size ) );

        /* send configuration descriptor setup packet */
        uht.eph = cfg_info.ep0_hdl;
        uht.dir = USBH_DIR_SETUP;
        uht.toggle = USBH_TOGGLE_0;
        uht.buf = setup;
        uht.size = 8;
        uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
        uht.cb_fn = NULL;
        uht.p_event = NULL;
        frc = usbh_transfer( &uht, USBH_MODE_BLOCK );

        /* set toggle to 1 for the first data packet, all consequent reads should preserve toggle */
        uht.toggle = USBH_TOGGLE_1;
        while ( cfg_pos && ( frc == USBH_SUCCESS ) )          /* need to drop incoming packets */
        {
          if ( free_size_fp < cfg_pos )                       /* calculate the amount of data */
          {                                                   /* to drop in one go */
            tmp_size = free_size_fp;                          /* can be multiple packets */
          }
          else
          {
            tmp_size = cfg_pos;                               /* only one packet */
          }

          /* data transaction */
          uht.dir = USBH_DIR_IN;
          uht.buf = &cfg_info.buf[cfg_info.valid_size];
          uht.size = tmp_size;
          uht.timeout = USBH_TIMEOUT_CONTROL_IN;
          frc = usbh_transfer( &uht, USBH_MODE_BLOCK );
          cfg_pos -= uht.csize;
          uht.toggle = USBH_TOGGLE_PRESERVE;                  /* preserve toggle for the transfers */
        }

        if ( ( frc == USBH_SUCCESS ) && ( cfg_pos == 0 ) )    /* could drop all the packets */
        {
          /* read useful data */
          uht.dir = USBH_DIR_IN;
          uht.buf = &cfg_info.buf[cfg_info.valid_size];
          uht.size = req_size;
          uht.timeout = USBH_TIMEOUT_CONTROL_IN;
          frc = usbh_transfer( &uht, USBH_MODE_BLOCK );
          tmp_size = uht.csize;
          if ( frc == USBH_SHORT_PACKET )
          {
            frc = USBH_SUCCESS;
          }
        }

        /* status change */
        if ( frc == USBH_SUCCESS )
        {
          uht.dir = USBH_DIR_OUT;
          uht.toggle = USBH_TOGGLE_1;
          uht.buf = NULL;
          uht.size = 0;
          uht.timeout = USBH_TIMEOUT_CONTROL_NODATA;
          frc = usbh_transfer( &uht, USBH_MODE_BLOCK );
        }

        if ( frc == USBH_SUCCESS )                           /* if all succeeded */
        {
          if ( tmp_size == req_size )                        /* if obtained the required amount of bytes */
          {
            if ( cfg_info.cfg_pos == 0 )                     /* this is the first read */
            {
              cfg_info.cfg_pos = CONFDESC_SIZE;
              cfg_info.buf_pos = CONFDESC_SIZE;              /* set positions to skip config descriptor */
            }

            if ( cfg_info.valid_size == 0 )
            {
              act_dsc_size = cfg_info.buf[cfg_info.buf_pos]; /* set current descriptor size */
            }

            cfg_info.valid_size += tmp_size;                 /* increase valid size by read bytes */
          }
          else
          {
            frc = USBH_ERROR;                                /* set error - incorrect no. bytes read */
          }
        }
      }
      else
      {
        frc = USBH_ERROR;                                    /* set error - not enough space for a full packet */
      }
    }

    if ( frc == USBH_SUCCESS )
    {
      if ( ( cfg_info.buf_pos + act_dsc_size ) <= cfg_info.valid_size )
      {                                                      /* if following descriptor fits in */
        rc = &cfg_info.buf[cfg_info.buf_pos];                /* then set return pointer */
        cfg_info.buf_pos += act_dsc_size;
        cfg_info.cfg_pos += act_dsc_size;                    /* and increase positions */
      }
    }
  }

  return rc;
} /* usbh_get_next_cfg_dsc */


/*
** usbh_get_string_dsc
** Get string descriptor
**
** INPUT: ep0_hdl - endpoint 0 handle
**        idx - index
**        lang_id - language ID or USBH_LANG_ID_DEFAULT to use the first one.
**        mlen - maximum length
** OUTPUT: str - pointre to string
** RETURN: USBH_*
**
*/
int usbh_get_string_dsc ( t_usbh_ep_hdl ep0_hdl, uint16_t idx, uint16_t lang_id, uint8_t * str, uint16_t mlen )
{
  uint8_t   setup[8];
  uint32_t  length;
  int       rc = USBH_SUCCESS;

  if ( idx > 255 )                  /* special descriptor requested, maximum no. string */
  {                                 /* descriptors can't be more than 255 (uint8_t) */
    uint8_t  dev_dsc[DEVDESC_SIZE];
    usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                           , STDRQ_GET_DESCRIPTOR, ( STDDTYPE_DEVICE << 8 ) | 0, 0
                           , DEVDESC_SIZE );

    /* get device descriptor */
    rc = usbh_receive_control_b( ep0_hdl, setup, dev_dsc, DEVDESC_SIZE, NULL );
    if ( rc == USBH_SUCCESS )
    {
      switch ( idx )
      {
        case USBH_STR_MANUFACTURER:
          idx = DEVDESC_MANUFACT( dev_dsc );
          break;

        case USBH_STR_PRODUCT:
          idx = DEVDESC_PRODUCT( dev_dsc );
          break;

        case USBH_STR_SERIAL:
          idx = DEVDESC_SERNO( dev_dsc );
          break;

        default:
          rc = USBH_ERR_NOT_AVAILABLE;
          break;
      } /* switch */

      if ( idx == 0 )                   /* can't be zero (it always holds language ID-s) */
      {
        rc = USBH_ERR_NOT_AVAILABLE;
      }
    }
  }

  if ( rc == USBH_SUCCESS )
  {
    if ( ( lang_id == USBH_LANG_ID_DEFAULT ) && idx )
    {                               /* need to work out default language ID */
      uint8_t  def_id[64];

      usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                             , STDRQ_GET_DESCRIPTOR, (uint16_t)( STDDTYPE_STRING << 8 )
                             , 0, 4 );

      rc = usbh_receive_control_b( ep0_hdl, setup, def_id, 4, &length );
      if ( ( rc == USBH_SUCCESS ) || ( rc == USBH_SHORT_PACKET ) )
      {
        lang_id = PSP_RD_LE16( def_id + 2 );
      }
      else
      {
        rc = USBH_ERR_NOT_AVAILABLE;
      }
    }

    if ( rc == USBH_SUCCESS )
    {
      usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                             , STDRQ_GET_DESCRIPTOR, (uint16_t)( ( STDDTYPE_STRING << 8 ) | idx )
                             , lang_id, mlen );

      rc = usbh_receive_control_b( ep0_hdl, setup, str, (uint32_t)mlen, &length );
      if ( ( rc != USBH_SUCCESS ) && ( rc != USBH_SHORT_PACKET ) )
      {
        rc = USBH_ERR_NOT_AVAILABLE;
      }
    }
  }

  return rc;
} /* usbh_get_string_dsc */


/*
** usbh_set_config
** Set configuration
**
** INPUT: ep0_hdl - endpoint 0 handle
**        cfg - configuration number
** RETURN: USBH_*
*/
int usbh_set_config ( t_usbh_ep_hdl ep0_hdl, uint8_t cfg )
{
  uint8_t  setup[8];
  int      rc;

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_SET_CONFIGURATION, cfg, 0, 0 );

  rc = usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );

  return rc;
}


/*
** usbh_set_address
** Set address
**
** INPUT: ep0_hdl - endpoint 0 handle
**        daddr - device address
** RETURN: USBH_*
*/
int usbh_set_address ( t_usbh_ep_hdl ep0_hdl, uint8_t daddr )
{
  uint8_t  setup[8];
  int      rc;

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_SET_ADDRESS, daddr, 0, 0 );

  rc = usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );

  if ( rc == USBH_SUCCESS )
  {
    oal_task_sleep( 2 );   /* wait 2ms after set address to provide some */
  }                        /* time to the device for internal operations */

  return rc;
}


/*
** usbh_set_alt_ifc
** Set alternate interface
**
** INPUT: ep0_hdl - endpoint 0 handle
**        ifc - interface number
**        alt - alternate interface
** RETURN: USBH_*
*/
int usbh_set_alt_ifc ( t_usbh_ep_hdl ep0_hdl, uint8_t ifc, uint8_t alt )
{
  uint8_t  setup[8];
  int      rc;

  usbh_fill_setup_packet( setup, STP_DIR_OUT, STP_TYPE_STD, STP_RECIPIENT_IFC
                         , STDRQ_SET_INTERFACE, alt, ifc, 0 );

  rc = usbh_send_control_b( ep0_hdl, setup, NULL, 0, NULL );

  return rc;
}


/*
** usbh_get_ep0_max_packet_size
** Get maximum packet size of endpoint 0
**
** INPUT: ep0_hdl - endpoint 0 handle
** OUTPUT: psize - pointer to max. packet size
** RETURN: USBH_*
*/
int usbh_get_ep0_max_packet_size ( t_usbh_ep_hdl ep0_hdl, uint16_t * psize )
{
  uint8_t  setup[8];
  uint8_t  dev_dsc[8];
  int      rc;

  usbh_fill_setup_packet( setup, STP_DIR_IN, STP_TYPE_STD, STP_RECIPIENT_DEVICE
                         , STDRQ_GET_DESCRIPTOR, ( STDDTYPE_DEVICE << 8 ) | 0, 0, 8 );

  /* no retry needed, done from port manager combined with reset */
  rc = usbh_receive_control_b( ep0_hdl, setup, dev_dsc, 8, NULL );
  if ( rc == USBH_SUCCESS )
  {
    /* Check returned descriptor type and length (ignore extra bytes). */
    if ( ( USBDSC_TYPE( dev_dsc ) == STDDTYPE_DEVICE ) && ( USBDSC_LENGTH( dev_dsc ) <= 18 ) )
    {
      *psize = dev_dsc[7];
    }
    else
    {
      rc = USBH_ERR_INVALID;
    }
  }

  return rc;
} /* usbh_get_ep0_max_packet_size */


/*
** usbh_get_ifc_dsc
** Decode interface descriptor
**
** INPUT: dsc - pointer to descriptor
** OUTPUT: res - pointer to interface descriptor structure
*/
void usbh_get_ifc_dsc ( uint8_t * dsc, t_usbh_ifc_dsc * res )
{
  res->_class = IFCDESC_CLASS( dsc );
  res->sclass = IFCDESC_SCLASS( dsc );
  res->protocol = IFCDESC_PROTOCOL( dsc );
  res->ndx = IFCDESC_NDX( dsc );
  res->alt_set = IFCDESC_ALTERNATE( dsc );
  res->str = IFCDESC_STR( dsc );
  res->nep = IFCDESC_ENDPONTS( dsc );
}


/*
** usbh_get_ep_dsc
** Decode endpoint descriptor
**
** INPUT: dsc - pointer to descriptor
** OUTPUT: res - pointer to endpoint descriptor structure
*/
void usbh_get_ep_dsc ( uint8_t * dsc, t_usbh_ep_dsc * res )
{
  res->address = EPDESC_ADDRESS( dsc );
  res->type = EPDESC_ATTRIB( dsc );
  res->interval = EPDESC_INTERVAL( dsc );
  res->psize = EPDESC_PSIZE( dsc );
}



