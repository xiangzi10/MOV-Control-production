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
#ifndef _USBH_DESC_H
#define _USBH_DESC_H

#include "../../../psp/include/psp_types.h"
#include "../../../psp/include/psp_endianness.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_psp_endianness.h"
#if VER_PSP_ENDIANNESS_MAJOR != 1
 #error Incompatible PSP_ENDIANNESS version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Standard descriptor types */
#define STDDTYPE_DEVICE         1u
#define STDDTYPE_CONFIGURATION  2u
#define STDDTYPE_STRING         3u
#define STDDTYPE_INTERFACE      4u
#define STDDTYPE_ENDPOINT       5u

/* Setup packet fields. */
#define STP_DIR_IN              ( 1u << 7 )
#define STP_DIR_OUT             ( 0u << 7 )
#define STP_TYPE_STD            ( 0u << 5 )
#define STP_TYPE_CLASS          ( 1u << 5 )
#define STP_TYPE_VENDOR         ( 2u << 5 )
#define STP_RECIPIENT_DEVICE    ( 0u << 0 )
#define STP_RECIPIENT_IFC       ( 1u << 0 )
#define STP_RECIPIENT_ENDPT     ( 2u << 0 )
#define STP_RECIPIENT_OTHER     ( 3u << 0 )

/* Standard request values */
#define STDRQ_GET_STATUS        0u
#define STDRQ_CLEAR_FEATURE     1u
#define STDRQ_SET_FEATURE       3u
#define STDRQ_SET_ADDRESS       5u
#define STDRQ_GET_DESCRIPTOR    6u
#define STDRQ_SET_DESCRIPTOR    7u
#define STDRQ_GET_CONFIGURATION 8u
#define STDRQ_SET_CONFIGURATION 9u
#define STDRQ_GET_INTERFACE     10u
#define STDRQ_SET_INTERFACE     11u
#define STDRQ_SYNCH_FRAME       12u

/* Access common properties of USB descriptors. */
#define USBDSC_LENGTH( p )       ( p[0] )
#define USBDSC_TYPE( p )         ( p[1] )

/* Read device descriptor members. */
#define DEVDESC_SIZE 18
#define DEVDESC_BCDUSB( p )      PSP_RD_LE16( p + 2 )
#define DEVDESC_CLASS( p )       ( p[4] )
#define DEVDESC_SCLASS( p )      ( p[5] )
#define DEVDESC_PROTOCOL( p )    ( p[6] )
#define DEVDESC_PACKET_SIZE( p ) ( p[7] )
#define DEVDESC_VID( p )         PSP_RD_LE16( p + 8 )
#define DEVDESC_PID( p )         PSP_RD_LE16( p + 10 )
#define DEVDESC_REV( p )         PSP_RD_LE16( p + 12 )
#define DEVDESC_MANUFACT( p )    ( p[14] )
#define DEVDESC_PRODUCT( p )     ( p[15] )
#define DEVDESC_SERNO( p )       ( p[16] )
#define DEVDESC_NCFG( p )        ( p[17] )

/* Read configuration descriptor members. */
#define CONFDESC_SIZE 9
#define CONFDESC_TOTLENGTH( p )  PSP_RD_LE16( p + 2 )
#define CONFDESC_INTRFACES( p )  ( p[4] )
#define CONFDESC_NDX( p )        ( p[5] )
#define CONFDESC_STR( p )        ( p[6] )
#define CONFDESC_ATTRIB( p )     ( p[7] )
#define CONFDESC_MAX_POW( p )    ( p[8] )

/* Remote Wakeup Attribute capability mask */
#define ATTRIB_REMOTE_WKUP_MASK ( 1u << 5 )

/* Remote Wakeup Attribute feature selector */
#define FEAT_SEL_ENDPOINT_HALT  ( 0u )
#define FEAT_SEL_REMOTE_WAKEUP  ( 1u )
#define FEAT_SEL_TEST_MODE      ( 2u )

/* Read interface descriptor members. */
#define IFCDESC_SIZE            9
#define IFCDESC_NDX( p )       ( p[2] )
#define IFCDESC_ALTERNATE( p ) ( p[3] )
#define IFCDESC_ENDPONTS( p )  ( p[4] )
#define IFCDESC_CLASS( p )     ( p[5] )
#define IFCDESC_SCLASS( p )    ( p[6] )
#define IFCDESC_PROTOCOL( p )  ( p[7] )
#define IFCDESC_STR( p )       ( p[8] )

/* Read endpoint descriptor members. */
#define EPDESC_SIZE 7
#define EPDESC_ADDRESS( p )    ( p[2] )
#define EPDESC_ATTRIB( p )     ( p[3] )
#define EPDESC_PSIZE( p )      PSP_RD_LE16( p + 4 )
#define EPDESC_INTERVAL( p )   ( p[6] )


/* Driver returns information extracted from device descriptors using this
   type. */
typedef struct
{
  uint16_t  vid;
  uint16_t  pid;
  uint16_t  rev;
  uint8_t   _class;
  uint8_t   sclass;
  uint8_t   protocol;
  uint8_t   ncfg;
} t_usbh_dev_dsc;


/* Driver returns information extracted from interface descriptors using this
   type. */
typedef struct
{
  uint8_t  _class;
  uint8_t  sclass;
  uint8_t  protocol;
  uint8_t  ndx;
  uint8_t  alt_set;
  uint8_t  str;
  uint8_t  nep;
} t_usbh_ifc_dsc;


/* Driver returns information extracted from configuration descriptors using
   this type. */
typedef struct
{
  uint8_t  nifc;
  uint8_t  ndx;
  uint8_t  str;
  uint8_t  attrib;
  uint8_t  max_power;
} t_usbh_cfg_dsc;


/* Driver returns information extracted from endpoint descriptors using this
   type. */
typedef struct
{
  uint16_t  psize;
  uint8_t   address;
  uint8_t   type;
  uint8_t   interval;
} t_usbh_ep_dsc;

#ifdef __cplusplus
}
#endif


#endif /* ifndef _USBH_DESC_H */



